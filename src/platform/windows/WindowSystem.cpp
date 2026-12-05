#include "WindowSystem.h"
#include <QDir>
#include <QJsonObject>
#include <QFileInfo>
#include <QDebug>
#include <QElapsedTimer>
#include <windows.h>
#include <dwmapi.h>
#include <shobjidl.h>
#include <shlguid.h>
#include <knownfolders.h>
#include <propkey.h>
#include <appmodel.h>
#include <shellapi.h>
namespace {
QString className(HWND w) {wchar_t b[256]{}; GetClassNameW(w,b,256); return QString::fromWCharArray(b);}
bool eligible(HWND w) {
    if(!IsWindowVisible(w) || GetAncestor(w,GA_ROOT)!=w) return false;
    const auto style=GetWindowLongPtrW(w,GWL_EXSTYLE);
    if(style&WS_EX_TOOLWINDOW || style&WS_EX_NOACTIVATE) return false;
    if(GetWindow(w,GW_OWNER) && !(style&WS_EX_APPWINDOW)) return false;
    DWORD pid=0; GetWindowThreadProcessId(w,&pid); if(pid==GetCurrentProcessId()) return false;
    DWORD cloaked=0; DwmGetWindowAttribute(w,DWMWA_CLOAKED,&cloaked,sizeof(cloaked));
    const auto cls=className(w);
    return !cloaked && GetWindowTextLengthW(w)>0 && cls!="Shell_TrayWnd" && cls!="Shell_SecondaryTrayWnd" && cls!="Progman" && cls!="WorkerW";
}
bool same(HWND w,const QJsonObject &r) {
    DWORD pid=0; GetWindowThreadProcessId(w,&pid);
    return IsWindow(w) && QString::number(pid)==r["pid"].toString() && className(w)==r["class"].toString();
}
QString canonicalFile(const QString &path) {
    const auto native=QDir::toNativeSeparators(path).toStdWString();
    HANDLE file=CreateFileW(native.c_str(),0,FILE_SHARE_READ|FILE_SHARE_WRITE|FILE_SHARE_DELETE,nullptr,OPEN_EXISTING,FILE_ATTRIBUTE_NORMAL,nullptr);
    if(file==INVALID_HANDLE_VALUE) return QDir::cleanPath(path);
    wchar_t value[32768]{}; const DWORD length=GetFinalPathNameByHandleW(file,value,32768,FILE_NAME_NORMALIZED|VOLUME_NAME_DOS); CloseHandle(file);
    if(!length || length>=32768) return QDir::cleanPath(path);
    QString result=QString::fromWCharArray(value,int(length));
    if(result.startsWith("\\\\?\\UNC\\")) result="\\\\"+result.mid(8);
    else if(result.startsWith("\\\\?\\")) result=result.mid(4);
    return QDir::fromNativeSeparators(result);
}
}
namespace WindowSystem {
QString applicationId(quintptr handle) {
    IPropertyStore *store=nullptr; QString result;
    if(SUCCEEDED(SHGetPropertyStoreForWindow(HWND(handle),IID_PPV_ARGS(&store)))) {
        PROPVARIANT v{}; if(SUCCEEDED(store->GetValue(PKEY_AppUserModel_ID,&v)) && v.vt==VT_LPWSTR) result=QString::fromWCharArray(v.pwszVal);
        PropVariantClear(&v); store->Release();
    }
    if(!result.isEmpty()) return result;
    DWORD pid=0; GetWindowThreadProcessId(HWND(handle),&pid); HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid); if(!p) return {};
    wchar_t value[1024]{}; UINT32 length=1024;
    if(GetApplicationUserModelId(p,&length,value)==ERROR_SUCCESS) result=QString::fromWCharArray(value);
    CloseHandle(p); return result;
}
static IShellItem *packageItem(const QString &path) {
    const QString prefix="shell:AppsFolder\\";
    if(!path.startsWith(prefix) || !path.mid(prefix.size()).contains('!')) return nullptr;
    IShellItem *item=nullptr; const auto id=path.mid(prefix.size());
    if(FAILED(SHCreateItemInKnownFolder(FOLDERID_AppsFolder,0,reinterpret_cast<LPCWSTR>(id.utf16()),IID_PPV_ARGS(&item)))) return nullptr;
    return item;
}
bool knownPackagedApplication(const QString &path) {auto item=packageItem(path); if(!item) return false; item->Release(); return true;}
bool launchPackagedApplication(const QString &path) {
    if(!knownPackagedApplication(path)) return false;
    IApplicationActivationManager *manager=nullptr;
    if(FAILED(CoCreateInstance(CLSID_ApplicationActivationManager,nullptr,CLSCTX_LOCAL_SERVER,IID_PPV_ARGS(&manager)))) return false;
    const auto id=path.mid(QStringLiteral("shell:AppsFolder\\").size()); DWORD pid=0;
    const auto hr=manager->ActivateApplication(reinterpret_cast<LPCWSTR>(id.utf16()),nullptr,AO_NONE,&pid); manager->Release(); return SUCCEEDED(hr);
}
QImage applicationIcon(const QString &path) {
    auto item=packageItem(path); if(!item) return {};
    IShellItemImageFactory *factory=nullptr; QImage result;
    if(SUCCEEDED(item->QueryInterface(IID_PPV_ARGS(&factory)))) {
        HBITMAP bitmap=nullptr;
        if(SUCCEEDED(factory->GetImage(SIZE{32,32},SIIGBF_ICONONLY,&bitmap))) {result=QImage::fromHBITMAP(bitmap); DeleteObject(bitmap);} factory->Release();
    }
    item->Release(); return result;
}
QVariantList packagedApplications() {
    const HRESULT initialized=CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED); QVariantList result;
    IShellItem *folder=nullptr;
    if(SUCCEEDED(SHCreateItemInKnownFolder(FOLDERID_AppsFolder,0,nullptr,IID_PPV_ARGS(&folder)))) {
        IEnumShellItems *items=nullptr;
        if(SUCCEEDED(folder->BindToHandler(nullptr,BHID_EnumItems,IID_PPV_ARGS(&items)))) {
            IShellItem *item=nullptr;
            while(items->Next(1,&item,nullptr)==S_OK) {
                PWSTR name=nullptr,id=nullptr;
                if(SUCCEEDED(item->GetDisplayName(SIGDN_NORMALDISPLAY,&name)) && SUCCEEDED(item->GetDisplayName(SIGDN_PARENTRELATIVEPARSING,&id))) {
                    const QString key=QString::fromWCharArray(id);
                    if(key.contains('!')) result.append(QVariantMap{{"name",QString::fromWCharArray(name)},{"path","shell:AppsFolder\\"+key}});
                }
                CoTaskMemFree(name); CoTaskMemFree(id); item->Release();
            }
            items->Release();
        }
        folder->Release();
    }
    if(SUCCEEDED(initialized)) CoUninitialize(); return result;
}
QString executable(quintptr handle) {
    DWORD pid=0; GetWindowThreadProcessId(HWND(handle),&pid);
    HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid); if(!p) return {};
    wchar_t path[32768]; DWORD count=32768;
    const bool ok=QueryFullProcessImageNameW(p,0,path,&count); CloseHandle(p);
    return ok?QDir::fromNativeSeparators(QString::fromWCharArray(path,int(count))):QString{};
}
QVariantList windows() {
    QVariantList result;
    EnumWindows([](HWND w,LPARAM data)->BOOL {
        if(!eligible(w)) return TRUE;
        wchar_t title[1024]{}; GetWindowTextW(w,title,1024);
        const auto id=reinterpret_cast<quintptr>(w);
        const auto appid=applicationId(id);
        static_cast<QVariantList *>(reinterpret_cast<void *>(data))->append(QVariantMap{
            {"handle",QString::number(id)},{"title",QString::fromWCharArray(title)},
            {"path",appid.contains('!')?"shell:AppsFolder\\"+appid:executable(id)},{"active",GetForegroundWindow()==w},{"minimized",bool(IsIconic(w))}});
        return TRUE;
    },reinterpret_cast<LPARAM>(&result));
    return result;
}
bool activate(quintptr id) {HWND w=HWND(id); if(!IsWindow(w)) return false; if(IsIconic(w)) ShowWindowAsync(w,SW_RESTORE); return SetForegroundWindow(w)!=FALSE;}
bool minimize(quintptr id) {return IsWindow(HWND(id)) && ShowWindowAsync(HWND(id),SW_MINIMIZE);}
bool close(quintptr id) {return IsWindow(HWND(id)) && PostMessageW(HWND(id),WM_CLOSE,0,0);}
qintptr launchFile(const QString &path) {const auto native=QDir::toNativeSeparators(path).toStdWString(); return reinterpret_cast<qintptr>(ShellExecuteW(nullptr,L"open",native.c_str(),nullptr,nullptr,SW_SHOWNORMAL));}
QString resolveShortcut(const QString &path) {
    if(path.startsWith("shell:AppsFolder\\")) return path;
    if(QFileInfo(path).suffix().compare("lnk",Qt::CaseInsensitive)) return canonicalFile(path);
    IShellLinkW *link=nullptr;
    if(FAILED(CoCreateInstance(CLSID_ShellLink,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&link)))) return path;
    IPersistFile *file=nullptr; QString result=path;
    if(SUCCEEDED(link->QueryInterface(IID_PPV_ARGS(&file)))) {
        if(SUCCEEDED(file->Load(reinterpret_cast<LPCWSTR>(path.utf16()),STGM_READ))) {
            wchar_t value[32768]{};
            if(SUCCEEDED(link->GetPath(value,32768,nullptr,SLGP_RAWPATH)) && value[0]) result=QDir::fromNativeSeparators(QString::fromWCharArray(value));
        }
        file->Release();
    }
    link->Release(); return canonicalFile(result);
}
QImage icon(quintptr id) {
    HWND w=HWND(id); if(!IsWindow(w)) return {};
    DWORD_PTR value=0;
    SendMessageTimeoutW(w,WM_GETICON,ICON_SMALL2,0,SMTO_ABORTIFHUNG|SMTO_BLOCK,50,&value);
    HICON h=reinterpret_cast<HICON>(value);
    if(!h) h=reinterpret_cast<HICON>(GetClassLongPtrW(w,GCLP_HICONSM));
    if(!h) h=reinterpret_cast<HICON>(GetClassLongPtrW(w,GCLP_HICON));
    if(!h) return {};
    return QImage::fromHICON(h);
}
QString fullscreenMonitor() {
    HWND w=GetForegroundWindow(); if(!eligible(w)) return {};
    RECT rect{}; GetWindowRect(w,&rect); MONITORINFOEXW info{}; info.cbSize=sizeof(info);
    if(!GetMonitorInfoW(MonitorFromWindow(w,MONITOR_DEFAULTTONEAREST),&info)) return {};
    return rect.left<=info.rcMonitor.left && rect.top<=info.rcMonitor.top && rect.right>=info.rcMonitor.right && rect.bottom>=info.rcMonitor.bottom?QString::fromWCharArray(info.szDevice):QString{};
}
bool fullscreenForeground() {return !fullscreenMonitor().isEmpty();}
static QStringList activeModifiers() {
    QStringList result;for(const auto key:QList<QPair<int,QString>>{{VK_CONTROL,"Ctrl"},{VK_MENU,"Alt"},{VK_SHIFT,"Shift"},{VK_LWIN,"Left Win"},{VK_RWIN,"Right Win"}})if(GetAsyncKeyState(key.first)&0x8000)result.append(key.second);return result;
}
QVariantMap desktopSnapshot() {
    POINT point{0,0}; MONITORINFO info{sizeof(info)}; GetMonitorInfoW(MonitorFromPoint(point,MONITOR_DEFAULTTOPRIMARY),&info);
    QVariantList shells; for(const auto &r:taskbars()) shells.append(r.toObject().toVariantMap());
    struct ExplorerWindows {DWORD pid=0; int folders=0,dialogs=0;} state;
    for(const auto &v:shells) if(v.toMap()["class"]=="Shell_TrayWnd") state.pid=v.toMap()["pid"].toString().toULong();
    if(state.pid) EnumWindows([](HWND w,LPARAM data)->BOOL {
        auto s=reinterpret_cast<ExplorerWindows *>(data); DWORD pid=0; GetWindowThreadProcessId(w,&pid);
        if(pid!=s->pid || !IsWindowVisible(w)) return TRUE;
        auto c=className(w); if(c=="CabinetWClass"||c=="ExploreWClass") ++s->folders;
        if(c=="OperationStatusWindow"||c=="#32770") ++s->dialogs; return TRUE;
    },reinterpret_cast<LPARAM>(&state));
    return {{"activeModifiers",activeModifiers()},{"monitorX",int(info.rcMonitor.left)},{"monitorY",int(info.rcMonitor.top)},{"monitorWidth",int(info.rcMonitor.right-info.rcMonitor.left)},{"monitorHeight",int(info.rcMonitor.bottom-info.rcMonitor.top)},{"taskbars",shells},{"explorerFolders",state.folders},{"explorerDialogs",state.dialogs},{"workX",int(info.rcWork.left)},{"workY",int(info.rcWork.top)},{"workWidth",int(info.rcWork.right-info.rcWork.left)},{"workHeight",int(info.rcWork.bottom-info.rcWork.top)}};
}
QJsonArray capture(const QList<quintptr> &handles) {
    QJsonArray result;
    for(auto h:handles) {HWND w=HWND(h); if(!IsWindow(w)) continue; DWORD pid=0; GetWindowThreadProcessId(w,&pid);
        result.append(QJsonObject{{"handle",QString::number(h)},{"pid",QString::number(pid)},{"class",className(w)},{"visible",bool(IsWindowVisible(w))}});
    } return result;
}
QJsonArray taskbars() {
    QList<quintptr> ids;
    EnumWindows([](HWND w,LPARAM data)->BOOL {const auto c=className(w); if(c=="Shell_TrayWnd" || c=="Shell_SecondaryTrayWnd") reinterpret_cast<QList<quintptr> *>(data)->append(quintptr(w)); return TRUE;},reinterpret_cast<LPARAM>(&ids));
    auto result=capture(ids); APPBARDATA data{sizeof(data)};
    const int state=int(SHAppBarMessage(ABM_GETSTATE,&data));
    for(int i=0;i<result.size();++i) {auto item=result[i].toObject(); if(item["class"]=="Shell_TrayWnd") {item["taskbarState"]=state;result[i]=item;}}
    return result;
}
bool hideCaptured(const QJsonArray &records) {
    bool ok=true;
    // Journal + ready Watchdog already exist before this reversible change.
    for(const auto &v:records) {const auto r=v.toObject();if(r.contains("taskbarState") && r["class"]=="Shell_TrayWnd") {
        HWND w=HWND(r["handle"].toString().toULongLong());if(!same(w,r)) return false;
        APPBARDATA data{sizeof(data)};data.hWnd=w;data.lParam=r["taskbarState"].toInt()|ABS_AUTOHIDE;SHAppBarMessage(ABM_SETSTATE,&data);
    }}
    for(const auto &v:records) {auto r=v.toObject(); HWND w=HWND(r["handle"].toString().toULongLong());
        if(same(w,r) && r["visible"].toBool()) {ShowWindow(w,SW_HIDE); ok=ok&&!IsWindowVisible(w);}
    } return ok;
}
bool hideReappeared(const QJsonArray &records,quintptr handle) {
    for(const auto &v:records) {const auto r=v.toObject();if(r["handle"].toString().toULongLong()!=handle) continue;
        HWND w=HWND(handle);if(!same(w,r)||!r["visible"].toBool()) return false;
        // Use the same visibility primitive as capture/recovery, after the
        // event transaction. A successful SetWindowPos(SWP_HIDEWINDOW) does
        // not prove visibility changed during a remote reveal/move.
        if(IsWindowVisible(w))return ShowWindowAsync(w,SW_HIDE)!=FALSE;
        return true; // final visibility is verified after the event burst
    }return false;
}
bool startMenuVisible() {
    bool found=false;EnumWindows([](HWND w,LPARAM data)->BOOL {
        if(!IsWindowVisible(w))return TRUE;DWORD cloaked=0;DwmGetWindowAttribute(w,DWMWA_CLOAKED,&cloaked,sizeof(cloaked));if(cloaked)return TRUE;
        if(QFileInfo(executable(quintptr(w))).fileName().compare("StartMenuExperienceHost.exe",Qt::CaseInsensitive)==0){*reinterpret_cast<bool *>(data)=true;return FALSE;}return TRUE;
    },reinterpret_cast<LPARAM>(&found));return found;
}
bool toggleDesktop() {
    // Documented Windows+D toggle, preserving the shell's own restoration stack.
    // Shell.Application.ToggleDesktop returned success without acting on this
    // installation; do not report that no-op as a working Show Desktop action.
    if(GetAsyncKeyState(VK_CONTROL)&0x8000||GetAsyncKeyState(VK_MENU)&0x8000||GetAsyncKeyState(VK_SHIFT)&0x8000||GetAsyncKeyState(VK_LWIN)&0x8000||GetAsyncKeyState(VK_RWIN)&0x8000)return false;
    INPUT keys[4]{};for(auto &key:keys)key.type=INPUT_KEYBOARD;
    keys[0].ki.wVk=VK_LWIN;keys[0].ki.wScan=WORD(MapVirtualKeyW(VK_LWIN,MAPVK_VK_TO_VSC));keys[0].ki.dwFlags=KEYEVENTF_EXTENDEDKEY;
    keys[1].ki.wVk='D';keys[1].ki.wScan=WORD(MapVirtualKeyW('D',MAPVK_VK_TO_VSC));
    keys[2]=keys[1];keys[2].ki.dwFlags=KEYEVENTF_KEYUP;
    keys[3]=keys[0];keys[3].ki.dwFlags=KEYEVENTF_EXTENDEDKEY|KEYEVENTF_KEYUP;
    const auto sent=SendInput(4,keys,sizeof(INPUT));
    if(sent!=4){INPUT up[2]{keys[2],keys[3]};SendInput(2,up,sizeof(INPUT));}
    return sent==4;
}
bool modifiersReleased() {return activeModifiers().isEmpty();}
QVariantMap workspaceContext(const QString &monitor) {
    HWND foreground=GetForegroundWindow();
    const auto cls=className(foreground);
    bool desktop=foreground&&(cls=="Progman"||cls=="WorkerW"||foreground==GetShellWindow());
    struct Context {QString monitor;bool maximized=false,application=false;} context{monitor};
    EnumWindows([](HWND window,LPARAM param)->BOOL {
        auto state=reinterpret_cast<Context *>(param);
        if(!eligible(window)||IsIconic(window))return TRUE;
        MONITORINFOEXW info{};info.cbSize=sizeof(info);
        if(GetMonitorInfoW(MonitorFromWindow(window,MONITOR_DEFAULTTONEAREST),&info)&&state->monitor==QString::fromWCharArray(info.szDevice)) {
            state->application=true;state->maximized=state->maximized||bool(IsZoomed(window));
        }return TRUE;
    },reinterpret_cast<LPARAM>(&context));
    return {{"desktop",desktop||!context.application},{"maximized",context.maximized}};
}
bool openStartMenu() {
    // Documented Ctrl+Esc shortcut; no private shell interfaces or key hooks.
    if(GetAsyncKeyState(VK_CONTROL)&0x8000 || GetAsyncKeyState(VK_MENU)&0x8000 || GetAsyncKeyState(VK_SHIFT)&0x8000 || GetAsyncKeyState(VK_LWIN)&0x8000 || GetAsyncKeyState(VK_RWIN)&0x8000) return false;
    INPUT keys[4]{};for(auto &key:keys) key.type=INPUT_KEYBOARD;
    keys[0].ki.wVk=VK_CONTROL;keys[1].ki.wVk=VK_ESCAPE;
    keys[2].ki.wVk=VK_ESCAPE;keys[2].ki.dwFlags=KEYEVENTF_KEYUP;
    keys[3].ki.wVk=VK_CONTROL;keys[3].ki.dwFlags=KEYEVENTF_KEYUP;
    const auto sent=SendInput(4,keys,sizeof(INPUT));
    if(sent!=4) {INPUT up[2]{keys[2],keys[3]};SendInput(2,up,sizeof(INPUT));}
    return sent==4;
}
bool restoreCaptured(const QJsonArray &records) {
    bool ok=true;
    for(const auto &v:records) {const auto r=v.toObject();if(r.contains("taskbarState") && r["class"]=="Shell_TrayWnd") {
        // Taskbar state is global to this interactive shell, including after
        // Explorer restart. Do not address a reused old HWND.
        HWND current=FindWindowW(L"Shell_TrayWnd",nullptr);
        if(current) {APPBARDATA data{sizeof(data)};data.hWnd=current;data.lParam=r["taskbarState"].toInt();SHAppBarMessage(ABM_SETSTATE,&data);}
        else ok=false;
    }}
    for(const auto &v:records) {auto r=v.toObject(); HWND w=HWND(r["handle"].toString().toULongLong());
        if(same(w,r) && r["visible"].toBool()) {ShowWindow(w,SW_SHOWNOACTIVATE); ok=ok&&IsWindowVisible(w);}
    } return ok;
}
bool capturedRestored(const QJsonArray &records) {
    for(const auto &value:records){const auto record=value.toObject();
        if(record.contains("taskbarState")&&record["class"]=="Shell_TrayWnd"){
            HWND current=FindWindowW(L"Shell_TrayWnd",nullptr);if(!current)return false;
            APPBARDATA data{sizeof(data)};data.hWnd=current;
            if(int(SHAppBarMessage(ABM_GETSTATE,&data))!=record["taskbarState"].toInt())return false;
            if(record["visible"].toBool()&&!IsWindowVisible(current))return false;
        }
        HWND original=HWND(record["handle"].toString().toULongLong());
        if(same(original,record)&&record["visible"].toBool()&&!IsWindowVisible(original))return false;
    }return true;
}
bool restoreCapturedStable(const QJsonArray &records,int timeoutMs) {
    if(records.isEmpty())return true;QElapsedTimer elapsed;elapsed.start();
    do {
        if(restoreCaptured(records)) {
            // Explorer may finish removing dead AppBars after the first reply.
            // Keep the journal until visibility AND autohide stay restored.
            Sleep(150);if(capturedRestored(records)){Sleep(150);if(capturedRestored(records))return true;}
        }
        Sleep(100);
    }while(elapsed.elapsed()<timeoutMs);return false;
}
quintptr createProbeWindow() {
    WNDCLASSW cls{}; cls.lpfnWndProc=DefWindowProcW; cls.hInstance=GetModuleHandleW(nullptr); cls.lpszClassName=L"FluxBarRecoveryProbe"; RegisterClassW(&cls);
    HWND w=CreateWindowExW(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,cls.lpszClassName,L"Recovery probe",WS_POPUP,-30000,-30000,10,10,nullptr,nullptr,cls.hInstance,nullptr);
    ShowWindow(w,SW_SHOWNOACTIVATE); return quintptr(w);
}
bool visible(quintptr h) {return IsWindowVisible(HWND(h));}
void destroyProbeWindow(quintptr h) {DestroyWindow(HWND(h));}
void unregisterAppBar(quintptr h) {APPBARDATA d{sizeof(d)}; d.hWnd=HWND(h); SHAppBarMessage(ABM_REMOVE,&d);}
}

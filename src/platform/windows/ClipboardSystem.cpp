#include "ClipboardSystem.h"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <QBuffer>
#include <QDir>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <cstring>
#include <limits>
#include <algorithm>
#include <utility>

namespace {
constexpr qsizetype MaximumImageBytes=2*1024*1024;
struct ClipboardLock {bool opened=false;explicit ClipboardLock(HWND window){opened=OpenClipboard(window)!=FALSE;}~ClipboardLock(){if(opened)CloseClipboard();}};
QString ownerName(HWND window){
    DWORD pid=0;GetWindowThreadProcessId(window,&pid);if(!pid)return {};
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);if(!process)return {};
    wchar_t path[32768];DWORD length=32768;const bool ok=QueryFullProcessImageNameW(process,0,path,&length)!=FALSE;CloseHandle(process);
    return ok?QString::fromWCharArray(path,int(length)):QString{};
}
QVariantMap privacyFlags(){
    QVariantMap flags;
    const UINT exclude=RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
    if(IsClipboardFormatAvailable(exclude))flags["exclude"]=true;
    for(const auto &[name,key]:{std::pair{L"CanIncludeInClipboardHistory","historyAllowed"},std::pair{L"CanUploadToCloudClipboard","cloudAllowed"}}){
        const auto format=RegisterClipboardFormatW(name);if(!IsClipboardFormatAvailable(format))continue;
        HANDLE data=GetClipboardData(format);if(!data||GlobalSize(data)<sizeof(DWORD)){flags["invalid"]=true;continue;}
        const auto value=static_cast<const DWORD *>(GlobalLock(data));if(!value){flags["invalid"]=true;continue;}
        if(*value>1)flags["invalid"]=true;else flags[key]=(*value!=0);GlobalUnlock(data);
    }
    return flags;
}
QImage imageSnapshot(){
    const UINT format=IsClipboardFormatAvailable(CF_DIBV5)?CF_DIBV5:CF_DIB;
    if(!IsClipboardFormatAvailable(format))return {};
    const HANDLE data=GetClipboardData(format);const SIZE_T bytes=data?GlobalSize(data):0;
    // Read only bounded, uncompressed 24/32-bit DIBs. Other encodings are skipped.
    if(bytes<sizeof(BITMAPINFOHEADER)||bytes>16*1024*1024)return {};
    const auto memory=static_cast<const unsigned char *>(GlobalLock(data));if(!memory)return {};
    QImage snapshot;
    BITMAPINFOHEADER header{};std::memcpy(&header,memory,sizeof header);
    if(header.biSize>=sizeof header&&header.biSize<=bytes&&header.biWidth>0&&header.biWidth<=4096&&header.biHeight!=0&&header.biHeight!=std::numeric_limits<LONG>::min()&&qAbs(header.biHeight)<=4096&&header.biPlanes==1&&(header.biBitCount==24||header.biBitCount==32)&&header.biCompression==BI_RGB&&header.biClrUsed==0){
        const qint64 width=header.biWidth,height=qAbs(header.biHeight),stride=((width*header.biBitCount+31)/32)*4;
        if(width*height<=4*1024*1024&&qint64(header.biSize)+height*stride<=qint64(bytes)){
            QImage image(int(width),int(height),QImage::Format_RGB32);
            if(!image.isNull())for(int y=0;y<height;++y){
                const auto source=memory+header.biSize+(header.biHeight>0?height-1-y:y)*stride;
                auto dest=reinterpret_cast<QRgb *>(image.scanLine(y));
                for(int x=0;x<width;++x){const auto pixel=source+x*(header.biBitCount/8);dest[x]=qRgb(pixel[2],pixel[1],pixel[0]);}
            }
            snapshot=std::move(image);
        }
    }
    GlobalUnlock(data);return snapshot;
}
bool place(UINT format,const QByteArray &bytes){
    const HGLOBAL memory=GlobalAlloc(GMEM_MOVEABLE,SIZE_T(bytes.size()));if(!memory)return false;
    const auto target=GlobalLock(memory);if(!target){GlobalFree(memory);return false;}
    std::memcpy(target,bytes.constData(),size_t(bytes.size()));GlobalUnlock(memory);
    if(SetClipboardData(format,memory))return true;GlobalFree(memory);return false;
}
}
ClipboardSystem::ClipboardSystem(QObject *parent):QObject(parent){}
ClipboardSystem::~ClipboardSystem(){configure(false);}
bool ClipboardSystem::permitted(const QVariantMap &flags,const QString &owner,const QStringList &excludedApps){
    if(owner.isEmpty()||flags.value("exclude").toBool()||flags.value("invalid").toBool()||(flags.contains("historyAllowed")&&!flags["historyAllowed"].toBool())||(flags.contains("cloudAllowed")&&!flags["cloudAllowed"].toBool()))return false;
    const auto normalized=QDir::fromNativeSeparators(owner);
    for(const auto &excluded:excludedApps){const auto name=QDir::fromNativeSeparators(excluded.trimmed());if(!name.isEmpty()&&(normalized.compare(name,Qt::CaseInsensitive)==0||QFileInfo(normalized).fileName().compare(name,Qt::CaseInsensitive)==0))return false;}
    return true;
}
void ClipboardSystem::configure(bool enabled,const QStringList &excludedApps){
    m_excluded=excludedApps;
    if(!enabled){if(m_window){if(m_listening)RemoveClipboardFormatListener(HWND(m_window));DestroyWindow(HWND(m_window));m_window=0;m_listening=false;}return;}
    if(m_window){if(!m_listening)m_listening=AddClipboardFormatListener(HWND(m_window))!=FALSE;return;}
    WNDCLASSEXW klass{sizeof klass};klass.lpfnWndProc=reinterpret_cast<WNDPROC>(&ClipboardSystem::windowProcedure);klass.hInstance=GetModuleHandleW(nullptr);klass.lpszClassName=L"FluxBarPrivateClipboard";
    if(!RegisterClassExW(&klass)&&GetLastError()!=ERROR_CLASS_ALREADY_EXISTS)return;
    const auto window=CreateWindowExW(0,klass.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,klass.hInstance,this);
    if(!window)return;
    if(!AddClipboardFormatListener(window)){DestroyWindow(window);return;}m_window=quintptr(window);m_listening=true;
    // Enabling records only future changes, never the existing clipboard.
}
qintptr ClipboardSystem::windowProcedure(quintptr handle,quint32 message,quintptr wparam,qintptr lparam){
    const auto window=HWND(handle);
    if(message==WM_NCCREATE){const auto create=reinterpret_cast<CREATESTRUCTW *>(lparam);SetWindowLongPtrW(window,GWLP_USERDATA,LONG_PTR(create->lpCreateParams));}
    if(message==WM_CLIPBOARDUPDATE){const auto self=reinterpret_cast<ClipboardSystem *>(GetWindowLongPtrW(window,GWLP_USERDATA));if(self)self->capture();return 0;}
    return DefWindowProcW(window,message,WPARAM(wparam),LPARAM(lparam));
}
void ClipboardSystem::capture(){
    if(!m_listening)return;
    QVariantMap entry;
    QImage image;
    {
    ClipboardLock lock{HWND(m_window)};if(!lock.opened)return;
    const auto owner=GetClipboardOwner();if(owner==HWND(m_window))return;
    const auto name=ownerName(owner);if(!permitted(privacyFlags(),name,m_excluded))return;
    if(IsClipboardFormatAvailable(CF_UNICODETEXT)){
        const HANDLE data=GetClipboardData(CF_UNICODETEXT);const SIZE_T size=data?GlobalSize(data):0;
        if(size>=sizeof(wchar_t)&&size<=256*1024&&size%sizeof(wchar_t)==0){
            const auto text=static_cast<const wchar_t *>(GlobalLock(data));
            if(text){const auto end=std::find(text,text+size/sizeof(wchar_t),wchar_t(0));if(end!=text+size/sizeof(wchar_t)){const auto value=QString::fromWCharArray(text,int(end-text));if(!value.isEmpty()&&value.toUtf8().size()<=256*1024)entry={{"kind","text"},{"text",value}};}GlobalUnlock(data);}
        }
    }else{
        image=imageSnapshot();
    }
    // A delayed renderer can add a confidentiality format while rendering.
    if(!permitted(privacyFlags(),name,m_excluded))return;
    }
    // Release the OS lock before persistence or notifying consumers.
    if(!image.isNull()){
        QByteArray png;QBuffer output(&png);output.open(QIODevice::WriteOnly);
        if(image.save(&output,"PNG")&&png.size()<=MaximumImageBytes)entry={{"kind","image"},{"png",png}};
    }
    if(!entry.isEmpty())emit captured(entry);
}
bool ClipboardSystem::copy(const QVariantMap &entry){
    const bool temporary=!m_window;
    if(temporary){configure(true,m_excluded);if(m_listening){RemoveClipboardFormatListener(HWND(m_window));m_listening=false;}}
    if(!m_window)return false;
    // The owner window is kept until the service is reconfigured, so delayed
    // clipboard notifications from this explicit copy are recognized as ours.
    QByteArray payload;UINT format=CF_UNICODETEXT;
    if(entry["kind"]=="text"){
        const auto text=entry["text"].toString();if(text.toUtf8().size()>256*1024)return false;
        payload=QByteArray(reinterpret_cast<const char *>(text.utf16()),(text.size()+1)*qsizetype(sizeof(char16_t)));
    }else if(entry["kind"]=="image"){
        const auto png=entry["png"].toByteArray();if(png.size()>MaximumImageBytes)return false;
        QBuffer input;input.setData(png);input.open(QIODevice::ReadOnly);QImageReader reader(&input,"PNG");const auto size=reader.size();
        if(!size.isValid()||size.width()>4096||size.height()>4096||qint64(size.width())*size.height()>4*1024*1024)return false;
        const auto image=reader.read().convertToFormat(QImage::Format_RGB32);if(image.isNull())return false;
        BITMAPINFOHEADER header{};header.biSize=sizeof header;header.biWidth=image.width();header.biHeight=-image.height();header.biPlanes=1;header.biBitCount=32;header.biCompression=BI_RGB;
        payload.resize(sizeof header+image.sizeInBytes());std::memcpy(payload.data(),&header,sizeof header);std::memcpy(payload.data()+sizeof header,image.constBits(),size_t(image.sizeInBytes()));format=CF_DIB;
    }else return false;
    // An explicit recopy owns the clipboard; no simulated paste or key input.
    ClipboardLock lock{HWND(m_window)};if(!lock.opened||!EmptyClipboard())return false;
    const DWORD zero=0;const QByteArray marker(reinterpret_cast<const char *>(&zero),sizeof zero);
    const auto exclusion=RegisterClipboardFormatW(L"ExcludeClipboardContentFromMonitorProcessing");
    // Fail closed: never publish the private payload without the exclusion flag.
    if(!exclusion||!place(exclusion,marker))return false;
    return place(format,payload);
}

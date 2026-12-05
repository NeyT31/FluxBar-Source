#include "DesktopWindowSystem.h"
#include <windows.h>
#include <dwmapi.h>

namespace DesktopWindowSystem {
bool ordinaryWindow(quintptr handle, const QSet<quintptr> &excluded) {
    const auto window=reinterpret_cast<HWND>(handle);
    if(!window || excluded.contains(handle) || !IsWindow(window) || !IsWindowVisible(window)
       || IsIconic(window) || GetAncestor(window,GA_ROOT)!=window || window==GetShellWindow()) return false;
    const auto style=GetWindowLongPtrW(window,GWL_EXSTYLE);
    if(style&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST)) return false;
    if(GetWindow(window,GW_OWNER) && !(style&WS_EX_APPWINDOW)) return false;
    DWORD cloaked=0;
    if(SUCCEEDED(DwmGetWindowAttribute(window,DWMWA_CLOAKED,&cloaked,sizeof(cloaked))) && cloaked) return false;
    wchar_t name[256]{};
    GetClassNameW(window,name,256);
    // Ordinary applications may legitimately have no window title.
    return wcscmp(name,L"Progman") && wcscmp(name,L"WorkerW")
        && wcscmp(name,L"Shell_TrayWnd") && wcscmp(name,L"Shell_SecondaryTrayWnd");
}

bool placeBehindApplications(const QList<quintptr> &handles) {
    if(handles.isEmpty()) return true;
    QSet<quintptr> excluded(handles.cbegin(),handles.cend());
    struct Enumeration {QSet<quintptr> excluded,candidates;} snapshot{excluded,{}};
    // EnumWindows is resilient to windows being destroyed during enumeration.
    // Its callback order is not used as a documented z-order guarantee.
    if(!EnumWindows([](HWND window,LPARAM data)->BOOL {
        auto &state=*reinterpret_cast<Enumeration *>(data);
        const auto id=reinterpret_cast<quintptr>(window);
        if(ordinaryWindow(id,state.excluded)) state.candidates.insert(id);
        return TRUE;
    },reinterpret_cast<LPARAM>(&snapshot))) return false;

    HWND anchor=nullptr;
    QSet<quintptr> visited;
    auto current=GetTopWindow(nullptr);
    constexpr int limit=32768;
    while(current && visited.size()<limit) {
        const auto id=reinterpret_cast<quintptr>(current);
        if(visited.contains(id)) return false; // Concurrent z-order change; retry on the next event.
        visited.insert(id);
        if(snapshot.candidates.contains(id) && ordinaryWindow(id,excluded)) anchor=current;
        current=GetWindow(current,GW_HWNDNEXT);
    }
    if(current) return false;
    if(anchor && !ordinaryWindow(reinterpret_cast<quintptr>(anchor),excluded)) return false;
    bool ok=true;
    for(const auto id:handles) {
        const auto window=reinterpret_cast<HWND>(id);
        if(!IsWindow(window) || !IsWindowVisible(window)) continue;
        // Never allow a topmost owner to silently promote a desktop widget.
        const auto owner=GetWindow(window,GW_OWNER);
        if(owner && (GetWindowLongPtrW(owner,GWL_EXSTYLE)&WS_EX_TOPMOST)) {ok=false;continue;}
        if(!SetWindowPos(window,anchor?anchor:HWND_NOTOPMOST,0,0,0,0,
                         SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_NOOWNERZORDER)) ok=false;
        else anchor=window; // Keep stable sibling order immediately below the applications.
    }
    return ok;
}
}

#include <QCoreApplication>
#include <QTimer>
#include <QFile>
#include <windows.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <QJsonDocument>
#include <QJsonObject>
int main(int argc,char **argv) {
    QCoreApplication app(argc,argv);
    WNDCLASSW cls{}; cls.hInstance=GetModuleHandleW(nullptr); cls.lpszClassName=L"FluxBarWindowFixture"; cls.hIcon=LoadIconW(nullptr,IDI_APPLICATION);
    cls.lpfnWndProc=[](HWND w,UINT msg,WPARAM wp,LPARAM lp)->LRESULT {if(msg==WM_CLOSE) {DestroyWindow(w); return 0;} return DefWindowProcW(w,msg,wp,lp);};
    RegisterClassW(&cls);
    const bool appbar=app.arguments().contains("--appbar");
    const bool fullscreen=app.arguments().contains("--fullscreen");
    const bool maximized=app.arguments().contains("--maximize");
    HWND first=CreateWindowExW(appbar?WS_EX_TOOLWINDOW:0,cls.lpszClassName,L"FluxBar fixture one",appbar||fullscreen?WS_POPUP:WS_OVERLAPPEDWINDOW,100,100,300,160,nullptr,nullptr,cls.hInstance,nullptr);
    HWND second=CreateWindowExW(0,cls.lpszClassName,L"FluxBar fixture two",WS_OVERLAPPEDWINDOW,120,120,300,160,nullptr,nullptr,cls.hInstance,nullptr);
    HWND tool=CreateWindowExW(WS_EX_TOOLWINDOW,cls.lpszClassName,L"FluxBar ignored tool",WS_OVERLAPPEDWINDOW,140,140,100,100,nullptr,nullptr,cls.hInstance,nullptr);
    ShowWindow(first,SW_SHOWNOACTIVATE); ShowWindow(second,SW_SHOWNOACTIVATE); ShowWindow(tool,SW_SHOWNOACTIVATE);
    if(fullscreen) {MONITORINFO info{sizeof(info)}; GetMonitorInfoW(MonitorFromWindow(first,MONITOR_DEFAULTTOPRIMARY),&info); SetWindowPos(first,HWND_TOP,info.rcMonitor.left,info.rcMonitor.top,info.rcMonitor.right-info.rcMonitor.left,info.rcMonitor.bottom-info.rcMonitor.top,SWP_SHOWWINDOW); ShowWindow(second,SW_HIDE); ShowWindow(tool,SW_HIDE); SetForegroundWindow(first);}
    if(maximized) {
        ShowWindow(second,SW_HIDE);ShowWindow(tool,SW_HIDE);ShowWindow(first,SW_MAXIMIZE);
        QTimer::singleShot(400,&app,[&]{RECT rect{};DwmGetWindowAttribute(first,DWMWA_EXTENDED_FRAME_BOUNDS,&rect,sizeof(rect));QFile report(app.arguments().value(2));if(report.open(QIODevice::WriteOnly)) report.write(QJsonDocument(QJsonObject{{"bottom",int(rect.bottom)},{"top",int(rect.top)}}).toJson());});
    }
    bool registered=false;
    if(app.arguments().size()==3 && app.arguments()[1]=="--appbar") {
        APPBARDATA d{sizeof(d)}; d.hWnd=first; d.uCallbackMessage=WM_APP+20;
        registered=SHAppBarMessage(ABM_NEW,&d)!=0;
        MONITORINFO info{sizeof(info)}; GetMonitorInfoW(MonitorFromWindow(first,MONITOR_DEFAULTTOPRIMARY),&info);
        d.uEdge=ABE_BOTTOM; d.rc=info.rcMonitor; SHAppBarMessage(ABM_QUERYPOS,&d); d.rc.top=d.rc.bottom-50; SHAppBarMessage(ABM_SETPOS,&d);
        SetWindowPos(first,HWND_TOPMOST,d.rc.left,d.rc.top,d.rc.right-d.rc.left,d.rc.bottom-d.rc.top,SWP_NOACTIVATE);
        SHAppBarMessage(ABM_WINDOWPOSCHANGED,&d);
        QFile ready(app.arguments()[2]); if(registered && ready.open(QIODevice::WriteOnly)) ready.write(QByteArray::number(quintptr(first)));
    }
    QTimer timer; timer.setInterval(100); QObject::connect(&timer,&QTimer::timeout,&app,[&]{if(!IsWindow(first)&&(fullscreen||maximized||!IsWindow(second))) app.quit();}); timer.start();
    QTimer::singleShot(20000,&app,&QCoreApplication::quit);
    const int result=app.exec(); if(registered) {APPBARDATA d{sizeof(d)}; d.hWnd=first; SHAppBarMessage(ABM_REMOVE,&d);} if(IsWindow(first)) DestroyWindow(first); if(IsWindow(second)) DestroyWindow(second); if(IsWindow(tool)) DestroyWindow(tool); return result;
}

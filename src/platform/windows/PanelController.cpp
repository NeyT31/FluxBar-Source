#include "PanelController.h"
#include <QGuiApplication>
#include <QScreen>
#include <QTimer>
#include <QPainterPath>
#include <QRegion>
#include <windows.h>
#include <shellapi.h>
#include <dwmapi.h>
PanelController::PanelController(SettingsManager *s,QObject *p):QObject(p),m_settings(s) {
    connect(s,&SettingsManager::changed,this,&PanelController::position);
    connect(qGuiApp,&QGuiApplication::screenAdded,this,[this]{reconnectScreens();});
    connect(qGuiApp,&QGuiApplication::screenRemoved,this,[this]{reconnectScreens();});
    m_reposition.setSingleShot(true); m_reposition.setInterval(40); connect(&m_reposition,&QTimer::timeout,this,&PanelController::position);
    m_callback=RegisterWindowMessageW(L"FluxBar.AppBar.v2");
    m_taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");
    qGuiApp->installNativeEventFilter(this); reconnectScreens();
}
PanelController::~PanelController() {unregisterBar(); qGuiApp->removeNativeEventFilter(this);}
void PanelController::unregisterBar() {
    if(m_registered && m_appBarHandle) {APPBARDATA barData{sizeof(barData)}; barData.hWnd=HWND(m_appBarHandle); SHAppBarMessage(ABM_REMOVE,&barData); m_registered=false; emit monitorsChanged();}
}
QStringList PanelController::monitors() const {QStringList names; for(auto s:QGuiApplication::screens()) names<<s->name(); return names;}
void PanelController::attach(QQuickWindow *w) {m_window=w; if(QGuiApplication::platformName()=="windows") m_handle=quintptr(w->winId()); position();}
void PanelController::setContentWidth(int value) {Q_UNUSED(value)}
int PanelController::availableWidth() const {auto screen=QGuiApplication::screens().value(m_settings->monitor(),QGuiApplication::primaryScreen()); return screen?screen->geometry().width():900;}
int PanelController::availableHeight() const {auto screen=QGuiApplication::screens().value(m_settings->monitor(),QGuiApplication::primaryScreen()); return screen?qMax(200,screen->availableGeometry().height()-24):700;}
QVariantMap PanelController::nativeGeometry() const {
    if(!m_handle||QGuiApplication::platformName()!="windows") return {};
    RECT r{};MONITORINFO info{sizeof(info)};if(!GetWindowRect(HWND(m_handle),&r)||!GetMonitorInfoW(MonitorFromWindow(HWND(m_handle),MONITOR_DEFAULTTONEAREST),&info)) return {};
    return {{"top",int(r.top)},{"bottom",int(r.bottom)},{"left",int(r.left)},{"right",int(r.right)},{"monitorBottom",int(info.rcMonitor.bottom)}};
}
QPointF PanelController::popupPosition(int width,int height) const {
    auto screen=m_window?m_window->screen():QGuiApplication::primaryScreen(); if(!screen || !m_window) return {};
    auto area=screen->availableGeometry();
    return QPointF(qMax(area.x(),qMin(m_window->x()+(m_window->width()-width)/2,area.x()+area.width()-width)),qMax(area.y(),m_window->y()-height-12));
}
QPointF PanelController::tooltipPosition(QQuickItem *anchor,int width,int height) const {
    if(!anchor || !anchor->window()) return {};
    auto screen=anchor->window()->screen(); if(!screen) return {};
    const auto area=screen->geometry().adjusted(8,8,-8,-8);
    const auto top=anchor->mapToGlobal(QPointF(anchor->width()/2,0));
    const auto bottom=anchor->mapToGlobal(QPointF(0,anchor->height()));
    qreal y=top.y()-height-8; if(y<area.top()) y=bottom.y()+8;
    return QPointF(qBound(qreal(area.left()),top.x()-width/2.0,qreal(qMax(area.left(),area.right()-width+1))),qBound(qreal(area.top()),y,qreal(qMax(area.top(),area.bottom()-height+1))));
}
void PanelController::setGroupRects(const QVariantList &rects) {
    m_groupRects=rects;
    if(!m_window || QGuiApplication::platformName()!="windows") return;
    QRegion region;
    if(m_settings->visual()["panelMode"].toInt()!=0) {m_window->setMask(QRegion(QRect(0,0,m_window->width(),m_window->height())));return;}
    for(const auto &v:rects) {const auto r=v.toMap(); QPainterPath path;const double radius=r["square"].toBool()?0:m_settings->radius();path.addRoundedRect(r["x"].toDouble(),r["y"].toDouble(),r["width"].toDouble(),r["height"].toDouble(),radius,radius); region|=QRegion(path.toFillPolygon().toPolygon());}
    if(!region.isEmpty() && region!=m_window->mask()) m_window->setMask(region);
}
void PanelController::styleWindow(QObject *object) {
    auto window=qobject_cast<QWindow *>(object); if(!window || QGuiApplication::platformName()!="windows") return;
    const BOOL dark=TRUE; HWND handle=HWND(window->winId()); DwmSetWindowAttribute(handle,DWMWA_USE_IMMERSIVE_DARK_MODE,&dark,sizeof(dark));
}
void PanelController::reconnectScreens() {
    for(const auto &c:m_connections) disconnect(c); m_connections.clear();
    for(auto screen:QGuiApplication::screens()) {
        m_connections.append(connect(screen,&QScreen::geometryChanged,this,[this]{m_reposition.start();}));
        m_connections.append(connect(screen,&QScreen::availableGeometryChanged,this,[this]{if(!m_positioning) m_reposition.start();}));
        m_connections.append(connect(screen,&QScreen::logicalDotsPerInchChanged,this,[this]{position();}));
    } position(); emit monitorsChanged();
}
void PanelController::position() {
    if(m_released || m_positioning || !m_window || QGuiApplication::screens().isEmpty()) return;
    m_positioning=true;
    auto screen=QGuiApplication::screens().value(m_settings->monitor(),QGuiApplication::primaryScreen());
    if(m_window->screen()!=screen) unregisterBar();
    m_window->setScreen(screen);
    const auto area=screen->geometry(); int height=m_settings->panelHeight()+m_settings->bottomMargin();LONG physicalHeight=qRound(height*screen->devicePixelRatio());
    const bool native=QGuiApplication::platformName()=="windows";
    if(native) m_handle=quintptr(m_window->winId());
    if((!m_settings->appBar() && !m_replacement) || m_safe) unregisterBar();
    if(native && (m_settings->appBar() || m_replacement) && !m_safe) {
        // A separate, non-visible HWND owns the reservation. The QML window
        // always spans the complete monitor, including transparent gaps.
        if(!m_reservationWindow) {m_reservationWindow=new QWindow; m_reservationWindow->QObject::setParent(this); m_reservationWindow->setFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowDoesNotAcceptFocus); m_reservationWindow->create(); m_appBarHandle=quintptr(m_reservationWindow->winId());}
        if(m_reservationWindow->screen()!=screen) {unregisterBar();m_reservationWindow->setScreen(screen);m_appBarHandle=quintptr(m_reservationWindow->winId());}
        HWND w=HWND(m_appBarHandle); APPBARDATA barData{sizeof(barData)}; barData.hWnd=w; barData.uCallbackMessage=m_callback;
        if(!m_registered) {m_registered=SHAppBarMessage(ABM_NEW,&barData)!=0; emit monitorsChanged(); if(!m_registered) m_reposition.start(250);}
        if(m_registered) {
            struct Target {QString name; RECT rect{}; bool found=false;} target{screen->name()};
            EnumDisplayMonitors(nullptr,nullptr,[](HMONITOR monitor,HDC,LPRECT,LPARAM param)->BOOL {
                auto t=reinterpret_cast<Target *>(param); MONITORINFOEXW info{}; info.cbSize=sizeof(info);
                if(GetMonitorInfoW(monitor,&info) && t->name==QString::fromWCharArray(info.szDevice)) {t->rect=info.rcMonitor; t->found=true;} return TRUE;
            },reinterpret_cast<LPARAM>(&target));
            if(!target.found) {MONITORINFO info{sizeof(info)}; GetMonitorInfoW(MonitorFromWindow(HWND(m_handle),MONITOR_DEFAULTTONEAREST),&info); target.rect=info.rcMonitor;}
            barData.uEdge=ABE_BOTTOM; barData.rc=target.rect; const auto pixels=LONG(qRound(height*screen->devicePixelRatio()));
            SHAppBarMessage(ABM_QUERYPOS,&barData);
            // Reserve only the part not already covered at this edge by Explorer
            // or another AppBar. Never subtract availableGeometry / our own area.
            const LONG occupied=qMax(0L,target.rect.bottom-barData.rc.bottom);
            if(m_replacement){
                struct Floor {RECT monitor;LONG height=0;} floor{target.rect};
                EnumWindows([](HWND window,LPARAM param)->BOOL {auto value=reinterpret_cast<Floor *>(param);wchar_t name[64]{};GetClassNameW(window,name,64);if(wcscmp(name,L"Shell_TrayWnd")&&wcscmp(name,L"Shell_SecondaryTrayWnd"))return TRUE;RECT rect{};if(!GetWindowRect(window,&rect))return TRUE;const LONG size=rect.bottom-rect.top;if(size>0&&size<(value->monitor.bottom-value->monitor.top)/3&&std::abs(rect.left-value->monitor.left)<=2&&std::abs(rect.right-value->monitor.right)<=2&&std::abs(rect.top-value->monitor.bottom)<=size+2)value->height=qMax(value->height,size);return TRUE;},reinterpret_cast<LPARAM>(&floor));
                // If Explorer switches auto-hide off, its existing reservation
                // is a floor. Cover it instead of leaving a thin empty band.
                physicalHeight=qMax(physicalHeight,qMin(occupied,floor.height));height=qRound(physicalHeight/screen->devicePixelRatio());
            }
            barData.rc.top=barData.rc.bottom-qMax(0L,pixels-occupied);
            SHAppBarMessage(ABM_SETPOS,&barData);
            RECT current{};GetWindowRect(w,&current);
            if(!EqualRect(&current,&barData.rc)) SetWindowPos(w,nullptr,barData.rc.left,barData.rc.top,barData.rc.right-barData.rc.left,barData.rc.bottom-barData.rc.top,SWP_NOACTIVATE|SWP_NOZORDER);
        }
    }
    m_window->setGeometry(area.x(),area.y()+area.height()-height,area.width(),height);
    if(native) {
        // Round the monitor-edge rectangle once in physical pixels. Rounding
        // Qt position and size independently can leave a seam at fractional DPI.
        MONITORINFO monitor{sizeof(monitor)};GetMonitorInfoW(MonitorFromWindow(HWND(m_handle),MONITOR_DEFAULTTONEAREST),&monitor);
        const LONG pixels=physicalHeight;RECT desired{monitor.rcMonitor.left,monitor.rcMonitor.bottom-pixels,monitor.rcMonitor.right,monitor.rcMonitor.bottom},current{};
        GetWindowRect(HWND(m_handle),&current);if(!EqualRect(&desired,&current)) SetWindowPos(HWND(m_handle),nullptr,desired.left,desired.top,desired.right-desired.left,pixels,SWP_NOACTIVATE|SWP_NOZORDER);
        // A backdrop on the entire native window fills gaps between islands.
        // Use per-group QML surfaces and a native input/shape mask instead.
        HWND w=HWND(m_window->winId()); const int type=1;
        const BOOL dark=TRUE; DwmSetWindowAttribute(w,DWMWA_USE_IMMERSIVE_DARK_MODE,&dark,sizeof(dark));
        DwmSetWindowAttribute(w,DWMWA_SYSTEMBACKDROP_TYPE,&type,sizeof(type));
        const bool available=false;
        MARGINS margins{0,0,0,0}; DwmExtendFrameIntoClientArea(w,&margins);
        if(m_backdrop!=available) {m_backdrop=available; emit monitorsChanged();}
    }
    m_positioning=false;
    setGroupRects(m_groupRects);
    const QSize available(availableWidth(),availableHeight());
    if(available!=m_lastAvailable) {m_lastAvailable=available; emit monitorsChanged();}
}
bool PanelController::nativeEventFilter(const QByteArray &,void *message,qintptr *) {
    auto msg=static_cast<MSG *>(message);
    if(msg->message==m_taskbarCreated) {m_registered=false; m_reposition.start(200);}
    // Never call winId() from a native callback: during teardown that recreates
    // a platform window recursively. Match the handle acquired at attach time.
    if(!m_registered || !m_handle || msg->hwnd!=HWND(m_appBarHandle)) return false;
    if(msg->message==m_callback && msg->wParam==ABN_POSCHANGED && !m_positioning) m_reposition.start();
    if(msg->message==m_callback && msg->wParam==ABN_FULLSCREENAPP) SetWindowPos(HWND(m_handle),msg->lParam?HWND_BOTTOM:HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    if(msg->message==WM_WINDOWPOSCHANGED && !m_positioning) {APPBARDATA barData{sizeof(barData)}; barData.hWnd=msg->hwnd; SHAppBarMessage(ABM_WINDOWPOSCHANGED,&barData);}
    if(msg->message==WM_ACTIVATE) {APPBARDATA barData{sizeof(barData)}; barData.hWnd=msg->hwnd; barData.lParam=LOWORD(msg->wParam)!=WA_INACTIVE; SHAppBarMessage(ABM_ACTIVATE,&barData);}
    return false;
}


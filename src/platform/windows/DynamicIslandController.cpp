#include "DynamicIslandController.h"
#include <QGuiApplication>
#include <QEvent>
#include <QScreen>
#include <QPainterPath>
#include <QQuickItem>
#include <QSet>
#include <windows.h>
#include <shellapi.h>
#include <dwmapi.h>
#include <QDateTime>
#include <algorithm>
DynamicIslandController *DynamicIslandController::s_owner=nullptr;
DynamicIslandController::DynamicIslandController(SettingsManager *s,QObject *p):QObject(p),m_settings(s) {
    m_callback=RegisterWindowMessageW(L"FluxBar.Island.AppBar.v4");m_taskbarCreated=RegisterWindowMessageW(L"TaskbarCreated");qGuiApp->installNativeEventFilter(this);qGuiApp->installEventFilter(this);
    m_mouse.setInterval(10);connect(&m_mouse,&QTimer::timeout,this,&DynamicIslandController::outsideClick);
    m_retry.setSingleShot(true);m_retry.setInterval(150);connect(&m_retry,&QTimer::timeout,this,&DynamicIslandController::position);
    m_eventTimer.setSingleShot(true);connect(&m_eventTimer,&QTimer::timeout,this,&DynamicIslandController::nextEvent);
    connect(s,&SettingsManager::changed,this,[this]{if(!m_settings->islandEnabled())setExpanded(false);filterEvents();position();emit changed();});
    auto screens=[this]{for(const auto &c:m_screenConnections) disconnect(c);m_screenConnections.clear();for(auto screen:QGuiApplication::screens()) {m_screenConnections.append(connect(screen,&QScreen::geometryChanged,this,[this]{position();emit changed();}));m_screenConnections.append(connect(screen,&QScreen::logicalDotsPerInchChanged,this,[this]{position();emit changed();}));}position();emit changed();};
    connect(qGuiApp,&QGuiApplication::screenAdded,this,[screens]{screens();});connect(qGuiApp,&QGuiApplication::screenRemoved,this,[screens]{screens();});screens();
}
DynamicIslandController::~DynamicIslandController() {release();qGuiApp->removeNativeEventFilter(this);qGuiApp->removeEventFilter(this);}
int DynamicIslandController::maximumWidth() const {auto s=QGuiApplication::screens().value(m_settings->monitor(),QGuiApplication::primaryScreen());return s?qMax(160,s->geometry().width()-24):600;}
int DynamicIslandController::maximumHeight() const {auto s=QGuiApplication::screens().value(m_settings->monitor(),QGuiApplication::primaryScreen());return s?qMax(160,s->geometry().height()-m_settings->islandTopMargin()-m_settings->panelHeight()-m_settings->bottomMargin()-16):700;}
void DynamicIslandController::attach(QObject *object) {
    m_window=qobject_cast<QQuickWindow *>(object);if(!m_window) return;if(QGuiApplication::platformName()=="windows") m_handle=quintptr(m_window->winId());
    connect(m_window,&QWindow::widthChanged,this,[this]{position();});connect(m_window,&QWindow::heightChanged,this,[this]{position();});
    connect(m_window,&QWindow::visibleChanged,this,[this](bool visible){if(!visible) setExpanded(false);position();});position();
}
void DynamicIslandController::setExpanded(bool value) {if(value&&(!m_settings->islandEnabled()||suppressed()||(!m_desktop&&m_settings->visual()["islandBehavior"].toInt()==2))) return;if(m_expanded==value) return;m_expanded=value;
    m_down=m_externalMouse&&bool(GetAsyncKeyState(VK_LBUTTON)&0x8000);if(value&&m_externalMouse) {s_owner=this;m_hook=SetWindowsHookExW(WH_MOUSE_LL,&DynamicIslandController::mouseHook,GetModuleHandleW(nullptr),0);if(!m_hook) m_mouse.start();}
    else {m_mouse.stop();if(m_hook) {UnhookWindowsHookEx(m_hook);m_hook=nullptr;}if(s_owner==this) s_owner=nullptr;}emit changed();}
void DynamicIslandController::setFullscreen(bool value) {if(m_fullscreen==value) return;m_fullscreen=value;if(suppressed()) setExpanded(false);position();emit changed();}
void DynamicIslandController::setDesktop(bool value) {if(m_desktop==value)return;m_desktop=value;if(suppressed()||(!value&&m_settings->visual()["islandBehavior"].toInt()==2))setExpanded(false);position();emit changed();}
bool DynamicIslandController::eventAllowed(const QVariantMap &event) const{return !event["title"].toString().isEmpty()&&m_settings->islandEventAllowed(event.value("kind","context").toString());}
QVariantMap DynamicIslandController::configuredEvent(QVariantMap event) const{
    const auto kind=event.value("kind","context").toString();event["kind"]=kind;
    event["priority"]=m_settings->islandEventPolicy(kind).value("priority",0);return event;
}
void DynamicIslandController::filterEvents(){
    for(auto it=m_recent.begin();it!=m_recent.end();)if(!m_settings->islandEventAllowed(m_recentKinds.value(it.key(),"context"))){m_recentKinds.remove(it.key());it=m_recent.erase(it);}else ++it;
    for(int i=m_queue.size()-1;i>=0;--i)if(!eventAllowed(m_queue[i]))m_queue.removeAt(i);else m_queue[i]=configuredEvent(m_queue[i]);
    std::stable_sort(m_queue.begin(),m_queue.end(),[](const auto &a,const auto &b){return a.value("priority").toInt()>b.value("priority").toInt();});
    if(!eventAllowed(m_event)){m_event.clear();m_eventTimer.stop();}
    else m_event=configuredEvent(m_event);
    if(!m_event.isEmpty()&&!m_queue.isEmpty()&&m_queue.first().value("priority").toInt()>m_event.value("priority").toInt()){
        const auto interrupted=m_event;m_event.clear();m_queue.append(interrupted);
        std::stable_sort(m_queue.begin(),m_queue.end(),[](const auto &a,const auto &b){return a.value("priority").toInt()>b.value("priority").toInt();});
    }
    if(m_event.isEmpty())nextEvent();
}
void DynamicIslandController::nextEvent(){
    m_event.clear();m_eventTimer.stop();
    while(!m_queue.isEmpty()){auto next=m_queue.takeFirst();if(eventAllowed(next)){m_event=configuredEvent(next);break;}}
    if(!m_event.isEmpty())m_eventTimer.start(qBound(1500,m_event.value("ttl",4000).toInt(),6000));emit changed();
}
void DynamicIslandController::presentEvent(const QVariantMap &event) {
    if(!eventAllowed(event)||event["title"].toString().size()>1024||event.value("id",event["title"]).toString().size()>1024)return;
    const auto configured=configuredEvent(event);const auto kind=configured["kind"].toString();
    const auto now=QDateTime::currentMSecsSinceEpoch();const auto key=kind+":"+event.value("id",event["title"]).toString();
    for(auto i=m_recent.begin();i!=m_recent.end();) {if(now-i.value()>30000){m_recentKinds.remove(i.key());i=m_recent.erase(i);}else ++i;}
    if(m_recent.contains(key))return;
    if(m_recent.size()>=256){const auto oldest=std::min_element(m_recent.begin(),m_recent.end());if(oldest!=m_recent.end()){m_recentKinds.remove(oldest.key());m_recent.erase(oldest);}}
    m_recent[key]=now;m_recentKinds[key]=kind;
    if(!m_event.isEmpty()&&configured.value("priority").toInt()>m_event.value("priority").toInt()){m_queue.prepend(m_event);m_event.clear();}
    m_queue.append(configured);std::stable_sort(m_queue.begin(),m_queue.end(),[](const auto &a,const auto &b){return a.value("priority").toInt()>b.value("priority").toInt();});while(m_queue.size()>8)m_queue.removeLast();
    if(m_event.isEmpty())nextEvent();
}
void DynamicIslandController::outsideClick() {
    const bool down=bool(GetAsyncKeyState(VK_LBUTTON)&0x8000);
    if(down&&!m_down&&m_window) {POINT p{};GetCursorPos(&p);if(!containsNativePoint(p))setExpanded(false);}
    m_down=down;
}
void DynamicIslandController::unregisterBar() {m_reserveKey.clear();if(m_registered&&m_proxyHandle) {APPBARDATA d{sizeof(d)};d.hWnd=HWND(m_proxyHandle);SHAppBarMessage(ABM_REMOVE,&d);m_registered=false;}}
void DynamicIslandController::release() {setExpanded(false);m_released=true;m_mouse.stop();m_retry.stop();unregisterBar();}
void DynamicIslandController::position() {
    if(m_released||m_positioning||!m_window) return;m_positioning=true;
    auto screen=QGuiApplication::screens().value(m_settings->monitor(),QGuiApplication::primaryScreen());if(!screen) {m_positioning=false;return;}
    const auto area=screen->geometry();m_window->setScreen(screen);m_window->setPosition(area.x()+(area.width()-m_window->width())/2,area.y()+m_settings->islandTopMargin());
    if(QGuiApplication::platformName()=="windows") {
        const int none=1;m_handle=quintptr(m_window->winId());HWND handle=HWND(m_handle);DwmSetWindowAttribute(handle,DWMWA_SYSTEMBACKDROP_TYPE,&none,sizeof(none));
        // Union regions explicitly: overlapping subpaths with the default
        // odd-even polygon conversion cut a horizontal hole through the island.
        QPainterPath path;
        const auto radius=m_expanded?22:qMin(18.0,m_window->height()/2.0);
        path.addRoundedRect(0,0,m_window->width(),m_window->height(),radius,radius);
        QRegion mask(path.toFillPolygon().toPolygon());
        if(m_settings->visual()["islandAttached"].toBool()&&m_settings->islandTopMargin()==0)
            mask|=QRegion(0,0,m_window->width(),qCeil(radius));
        if(mask!=m_window->mask()) m_window->setMask(mask);
        if(!m_settings->islandEnabled()||!m_window->isVisible()||!m_settings->islandReserve()||suppressed()||m_safe) unregisterBar();
        else {
            if(!m_proxy) {m_proxy=new QWindow;m_proxy->QObject::setParent(this);m_proxy->setFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowDoesNotAcceptFocus);m_proxy->create();}
            if(m_proxy->screen()!=screen) {unregisterBar();m_proxy->setScreen(screen);}m_proxyHandle=quintptr(m_proxy->winId());
            APPBARDATA d{sizeof(d)};d.hWnd=HWND(m_proxyHandle);d.uCallbackMessage=m_callback;
            if(!m_registered) {m_registered=SHAppBarMessage(ABM_NEW,&d)!=0;if(!m_registered) m_retry.start(250);}
            const auto reserveKey=screen->name()+QString::number(screen->devicePixelRatio())+":"+QString::number(compactReservationHeight())+":"+QString::number(m_settings->islandTopMargin());
            if(m_registered&&m_reserveKey!=reserveKey) {m_reserveKey=reserveKey;MONITORINFO info{sizeof(info)};GetMonitorInfoW(MonitorFromWindow(handle,MONITOR_DEFAULTTONEAREST),&info);d.uEdge=ABE_TOP;d.rc=info.rcMonitor;SHAppBarMessage(ABM_QUERYPOS,&d);
                // Reserve the compact idle state (58 DIPs plus 2-DIP gap),
                // independent of media transitions and expanded calendar height.
                const int compact=qRound((compactReservationHeight()+2+m_settings->islandTopMargin())*screen->devicePixelRatio());d.rc.bottom=d.rc.top+compact;SHAppBarMessage(ABM_SETPOS,&d);
                RECT before{};GetWindowRect(d.hWnd,&before);if(!EqualRect(&before,&d.rc)) SetWindowPos(d.hWnd,nullptr,d.rc.left,d.rc.top,d.rc.right-d.rc.left,d.rc.bottom-d.rc.top,SWP_NOACTIVATE|SWP_NOZORDER);
            }
        }
    }
    m_positioning=false;
}
bool DynamicIslandController::nativeEventFilter(const QByteArray &,void *message,qintptr *) {auto msg=static_cast<MSG *>(message);if(msg->message==m_taskbarCreated) {m_registered=false;m_retry.start(200);}if(m_registered&&msg->hwnd==HWND(m_proxyHandle)&&msg->message==m_callback&&msg->wParam==ABN_POSCHANGED&&!m_positioning) {m_reserveKey.clear();m_retry.start();}return false;}

LRESULT CALLBACK DynamicIslandController::mouseHook(int code,WPARAM message,LPARAM data) {
    auto owner=s_owner;
    if(code==HC_ACTION && owner && owner->m_expanded && owner->m_handle && (message==WM_LBUTTONDOWN||message==WM_RBUTTONDOWN||message==WM_MBUTTONDOWN)) {
        if(!owner->containsNativePoint(reinterpret_cast<MSLLHOOKSTRUCT *>(data)->pt))QMetaObject::invokeMethod(owner,[owner]{owner->setExpanded(false);},Qt::QueuedConnection);
    }
    return CallNextHookEx(nullptr,code,message,data);
}
bool DynamicIslandController::eventFilter(QObject *object,QEvent *event) {
    auto eventWindow=qobject_cast<QWindow *>(object);
    if(object==m_window||(eventWindow&&ownsWindow(eventWindow))){
        switch(event->type()){
        case QEvent::Enter:case QEvent::Leave:case QEvent::MouseMove:
        case QEvent::HoverEnter:case QEvent::HoverLeave:case QEvent::HoverMove:
        case QEvent::Move:case QEvent::Resize:case QEvent::Show:case QEvent::Hide:
            // Native mask/resize can synthesize Leave while the pointer remains
            // inside. Coalesce the event burst and use the final logical geometry.
            if(!m_pointerPending){m_pointerPending=true;QTimer::singleShot(0,this,&DynamicIslandController::updatePointer);}break;
        default:break;
        }
    }
    if(m_expanded && event->type()==QEvent::MouseButtonPress) {if(eventWindow&&!ownsWindow(eventWindow))setExpanded(false);}
    return false;
}
void DynamicIslandController::updatePointer(){
    m_pointerPending=false;bool within=pointerInside();
    if(within==m_pointerWithin)return;m_pointerWithin=within;emit pointerChanged();
}
int DynamicIslandController::compactReservationHeight() const{return m_compactReservationHeight>0?m_compactReservationHeight:qRound(58*m_settings->islandSize()/100.0);}
void DynamicIslandController::setCompactReservationHeight(int logicalHeight){
    if(logicalHeight<24||logicalHeight>600||m_compactReservationHeight==logicalHeight)return;
    m_compactReservationHeight=logicalHeight;position();emit changed();
}
void DynamicIslandController::registerTransient(QObject *object){
    if(!object)return;for(int i=m_transients.size()-1;i>=0;--i){if(!m_transients[i])m_transients.removeAt(i);else if(m_transients[i]==object)return;}
    m_transients.append(object);updatePointer();
}
void DynamicIslandController::unregisterTransient(QObject *object){for(int i=m_transients.size()-1;i>=0;--i)if(!m_transients[i]||m_transients[i]==object)m_transients.removeAt(i);updatePointer();}
bool DynamicIslandController::ownsWindow(QWindow *window) const{
    if(!window||window->type()==Qt::ToolTip||window->flags().testFlag(Qt::WindowTransparentForInput))return false;
    QSet<QWindow *> visited;
    for(auto current=window;current&&!visited.contains(current);current=current->transientParent()){
        if(current==m_window)return true;visited.insert(current);
        for(const auto &object:m_transients){if(!object)continue;auto owned=qobject_cast<QWindow *>(object.data());
            if(auto item=qobject_cast<QQuickItem *>(object.data()))owned=item->window();if(owned&&current==owned)return true;}
    }return false;
}
bool DynamicIslandController::containsNativePoint(POINT point) const{
    for(auto window:QGuiApplication::topLevelWindows())if(window->isVisible()&&ownsWindow(window)){
        RECT rect{};if(GetWindowRect(reinterpret_cast<HWND>(window->winId()),&rect)&&PtInRect(&rect,point))return true;
    }return false;
}
bool DynamicIslandController::pointerInside() const{
    const auto point=QCursor::pos();
    for(auto window:QGuiApplication::topLevelWindows())if(window->isVisible()&&ownsWindow(window)&&window->geometry().contains(point)){
        if(window->mask().isEmpty()||window->mask().contains(window->mapFromGlobal(point)))return true;
    }return false;
}

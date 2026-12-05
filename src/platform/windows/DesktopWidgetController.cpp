#include "DesktopWidgetController.h"
#include "DesktopWindowSystem.h"
#include "storage/SettingsManager.h"
#include "widgets/WidgetCatalog.h"
#include "widgets/WidgetEngine.h"
#include <QEvent>
#include <QGuiApplication>
#include <QPainterPath>
#include <QQuickWindow>
#include <QRegion>
#include <QScreen>
#include <QScopedValueRollback>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <limits>

namespace {
bool finite(QPointF point) {return std::isfinite(point.x()) && std::isfinite(point.y())
    && qAbs(point.x())<1000000 && qAbs(point.y())<1000000;}
QSize minimumFor(const QVariantMap &entry) {
    const auto metadata=WidgetCatalog::definition(entry["typeId"].toString(),false);
    const bool compact=entry["format"]=="compact";
    return {metadata.value(compact?"minWidth":"minExpandedWidth",compact?38:160).toInt(),
            metadata.value(compact?"minHeight":"minExpandedHeight",compact?32:100).toInt()};
}
QSize maximumFor(const QVariantMap &entry) {
    const auto metadata=WidgetCatalog::definition(entry["typeId"].toString(),false);
    const bool compact=entry["format"]=="compact";
    return {qMin(compact?240:1600,metadata.value("maxWidth",720).toInt()),
            qMin(compact?80:1200,metadata.value("maxHeight",720).toInt())};
}
}

DesktopWidgetController::DesktopWidgetController(SettingsManager *settings,WidgetEngine *engine,QObject *parent)
    :QObject(parent),m_settings(settings),m_engine(engine) {
    // First explicit sync comes from QML after its factory connections exist.
    m_engine->setSurfaceActive("desktop",false);
    connect(m_engine,&WidgetEngine::instancesChanged,this,[this]{if(m_ready)sync();});
    connect(m_engine,&WidgetEngine::interactiveChangeChanged,this,[this]{
        if(gestureActive() && m_engine->interactiveInstanceId()!=m_gesture.id) {
            m_gesture={};emit gestureChanged();
        }
    });
    connect(m_engine,&WidgetEngine::editModeChanged,this,[this]{if(!m_engine->editMode())cancelGesture();});
    connect(m_settings,&SettingsManager::changed,this,[this]{if(!m_error.isEmpty())emit errorChanged();if(m_ready)sync();});
    connect(qGuiApp,&QGuiApplication::screenAdded,this,[this]{reconnectScreens();if(m_ready)sync();});
    connect(qGuiApp,&QGuiApplication::screenRemoved,this,[this]{cancelGesture();reconnectScreens();if(m_ready)sync();});
    reconnectScreens();
    qGuiApp->installEventFilter(this);
}

DesktopWidgetController::~DesktopWidgetController() {
    m_destroying=true;
    qGuiApp->removeEventFilter(this);
    cancelGesture();
    for(const auto &connections:m_windowConnections)for(const auto &connection:connections)disconnect(connection);
    for(const auto &window:m_windows)if(window)window->hide();
    m_engine->setSurfaceActive("desktop",false);
}

QString DesktopWidgetController::error() const {
    if(m_error.isEmpty())return {};
    return m_settings->language()=="ru"
        ?QStringLiteral("Не удалось изменить виджет рабочего стола. Проверьте параметры и доступ к настройкам.")
        :QStringLiteral("Unable to update the desktop widget. Check its settings and configuration access.");
}
bool DesktopWidgetController::fail(const QString &message) {
    if(m_error!=message){m_error=message;emit errorChanged();}return false;
}
void DesktopWidgetController::clearError(){if(!m_error.isEmpty()){m_error.clear();emit errorChanged();}}
void DesktopWidgetController::setSafeMode(bool enabled){if(m_safe!=enabled){m_safe=enabled;if(!m_safe)queueRelayer();}}

QVariantMap DesktopWidgetController::desktopEntry(const QString &id) const {
    const auto entry=m_engine->instance(id);
    return entry["zone"]=="desktop" && entry["enabled"].toBool()?entry:QVariantMap{};
}

QScreen *DesktopWidgetController::screenFor(const QVariantMap &entry) const {
    const auto name=entry["desktop"].toMap()["screen"].toString();
    const auto screens=QGuiApplication::screens();
    for(auto screen:screens)if(screen->name()==name)return screen;
    return screens.value(m_settings->monitor(),QGuiApplication::primaryScreen());
}

QVariantList DesktopWidgetController::screens() const {
    QVariantList result;
    for(auto screen:QGuiApplication::screens()){
        const auto geometry=screen->geometry(),available=screen->availableGeometry();
        result.append(QVariantMap{{"name",screen->name()},
            {"label",QStringLiteral("%1 · %2 × %3").arg(screen->name()).arg(geometry.width()).arg(geometry.height())},
            {"x",geometry.x()},{"y",geometry.y()},{"width",geometry.width()},{"height",geometry.height()},
            {"availableX",available.x()},{"availableY",available.y()},
            {"availableWidth",available.width()},{"availableHeight",available.height()}});
    }
    return result;
}

QRect DesktopWidgetController::constrainedRect(QRect requested,QRect available,QSize minimum,
                                              QSize maximum,bool snap,Qt::Edges edges) {
    if(available.isEmpty())return {};
    const int minWidth=qBound(1,minimum.width(),available.width()),minHeight=qBound(1,minimum.height(),available.height());
    const int maxWidth=qBound(minWidth,maximum.width(),available.width()),maxHeight=qBound(minHeight,maximum.height(),available.height());
    const int right=requested.x()+requested.width(),bottom=requested.y()+requested.height();
    auto grid=[](int value,int origin){return origin+qRound((value-origin)/8.0)*8;};
    int x=requested.x(),y=requested.y(),width=requested.width(),height=requested.height();
    if(snap) {
        if(!edges){x=grid(x,available.x());y=grid(y,available.y());}
        if(edges.testFlag(Qt::LeftEdge)){x=grid(x,available.x());width=right-x;}
        else if(edges.testFlag(Qt::RightEdge))width=grid(width,0);
        if(edges.testFlag(Qt::TopEdge)){y=grid(y,available.y());height=bottom-y;}
        else if(edges.testFlag(Qt::BottomEdge))height=grid(height,0);
        // Prefer screen edges within ten logical pixels, even if not on the grid.
        if(!edges && qAbs(x-available.left())<=10)x=available.left();
        if(!edges && qAbs(y-available.top())<=10)y=available.top();
        if(!edges && qAbs(x+width-(available.x()+available.width()))<=10)x=available.x()+available.width()-width;
        if(!edges && qAbs(y+height-(available.y()+available.height()))<=10)y=available.y()+available.height()-height;
    }
    width=qBound(minWidth,width,maxWidth);height=qBound(minHeight,height,maxHeight);
    if(edges.testFlag(Qt::LeftEdge))x=right-width;
    if(edges.testFlag(Qt::TopEdge))y=bottom-height;
    x=qBound(available.x(),x,available.x()+available.width()-width);
    y=qBound(available.y(),y,available.y()+available.height()-height);
    return {x,y,width,height};
}

bool DesktopWidgetController::place(const QString &id,const QVariantMap &entry) {
    auto window=m_windows.value(id);
    auto screen=screenFor(entry);
    if(!window || !screen)return false;
    const auto options=entry["desktop"].toMap();
    const auto origin=screen->geometry().topLeft();
    const QRect requested(origin+QPoint(qRound(options["x"].toDouble()),qRound(options["y"].toDouble())),
                          QSize(entry.value("width",320).toInt(),entry.value("height",240).toInt()));
    // Screen fallback and work-area changes are display-only, never an implicit save.
    const auto rect=constrainedRect(requested,screen->availableGeometry(),minimumFor(entry),maximumFor(entry),false);
    if(rect.isEmpty())return false;
    if(window->screen()!=screen)window->setScreen(screen);
    if(window->geometry()!=rect)window->setGeometry(rect);
    QPainterPath shape;const auto radius=qMin(18.0,qMin(rect.width(),rect.height())/2.0);
    shape.addRoundedRect(QRectF(0,0,rect.width(),rect.height()),radius,radius);
    const QRegion mask(shape.toFillPolygon().toPolygon());
    if(window->mask()!=mask)window->setMask(mask);
    return true;
}

void DesktopWidgetController::sync() {
    if(m_destroying)return;
    m_ready=true;
    if(m_syncing){m_syncAgain=true;return;}
    QScopedValueRollback<bool> guard(m_syncing,true);
    do {
        m_syncAgain=false;
        QSet<QString> wanted;
        m_order.clear();
        const auto entries=m_engine->zoneInstances("desktop");
        for(const auto &value:entries){const auto id=value.toMap()["instanceId"].toString();wanted.insert(id);m_order.append(id);}
        for(const auto &id:m_windows.keys())if(!wanted.contains(id)){
            if(m_gesture.id==id)cancelGesture();
            if(auto window=m_windows.value(id))window->hide();
            detach(id);emit removeRequested(id);
        }
        for(const auto &id:m_pending.values())if(!wanted.contains(id)){m_pending.remove(id);emit removeRequested(id);}
        for(const auto &value:entries){
            const auto entry=value.toMap();const auto id=entry["instanceId"].toString();
            if(m_windows.value(id))place(id,entry);
            else if(!m_pending.contains(id)){m_pending.insert(id);emit createRequested(id);}
        }
        updateSurfaceActive();
    } while(m_syncAgain);
    queueRelayer();
}

bool DesktopWidgetController::attach(const QString &id,QObject *object) {
    const auto window=qobject_cast<QQuickWindow *>(object);
    if(!window || desktopEntry(id).isEmpty()){m_pending.remove(id);return fail("Desktop window or instance is unavailable");}
    if(m_windows.value(id))return m_windows.value(id)==window?true:fail("A desktop window already exists for this instance");
    for(const auto &existing:m_windows)if(existing==window)return fail("Desktop window already belongs to another instance");
    window->hide();window->setTransientParent(nullptr);
    window->setFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowDoesNotAcceptFocus);
    window->setColor(Qt::transparent);
    m_windows.insert(id,window);m_pending.remove(id);
    m_windowConnections[id].append(connect(window,&QObject::destroyed,this,[this,id]{detach(id);}));
    m_windowConnections[id].append(connect(window,&QWindow::visibleChanged,this,[this,id](bool visible){
        if(!visible && m_gesture.id==id)cancelGesture();updateSurfaceActive();if(visible)queueRelayer();
    }));
    if(!place(id,desktopEntry(id))){detach(id);return fail("No screen is available for this desktop widget");}
    window->show();updateSurfaceActive();queueRelayer();clearError();return true;
}

void DesktopWidgetController::detach(const QString &id) {
    // Drop registration before cancellation publishes the rolled-back model.
    // A reentrant factory may already attach a replacement for a destroyed
    // window; the old window's cleanup must never remove that replacement.
    const auto window=m_windows.take(id);
    const auto connections=m_windowConnections.take(id);
    for(const auto &connection:connections)disconnect(connection);
    m_pending.remove(id);
    if(window)window->hide();
    if(m_gesture.id==id)cancelGesture();
    if(!m_destroying)updateSurfaceActive();
}

bool DesktopWidgetController::beginGesture(const QString &id,Qt::Edges edges,QPointF point) {
    if(!finite(point))return fail("Invalid desktop pointer coordinates");
    const auto entry=desktopEntry(id);const auto window=m_windows.value(id);
    if(!m_engine->editMode() || entry.isEmpty() || entry["desktop"].toMap()["locked"].toBool()
       || !window || !window->isVisible())return fail("Unlock the desktop widget and enable editing before moving it");
    if((edges.testFlag(Qt::LeftEdge)&&edges.testFlag(Qt::RightEdge))
       ||(edges.testFlag(Qt::TopEdge)&&edges.testFlag(Qt::BottomEdge)))return fail("Conflicting desktop resize edges");
    cancelGesture();
    if(!m_engine->beginInteractiveChange(id))return fail(m_engine->errorDetails());
    m_gesture={id,point,window->geometry(),edges};emit gestureChanged();clearError();return true;
}
bool DesktopWidgetController::beginMove(const QString &id,QPointF point){return beginGesture(id,{},point);}
bool DesktopWidgetController::beginResize(const QString &id,int edges,QPointF point) {
    const auto known=int(Qt::LeftEdge|Qt::TopEdge|Qt::RightEdge|Qt::BottomEdge);
    if(!edges || (edges&~known))return fail("Invalid desktop resize edges");
    return beginGesture(id,Qt::Edges(edges),point);
}

bool DesktopWidgetController::updateGesture(QPointF point) {
    if(!gestureActive() || !finite(point))return fail("No valid desktop gesture is active");
    const auto entry=desktopEntry(m_gesture.id);
    if(entry.isEmpty() || !m_engine->editMode() || entry["desktop"].toMap()["locked"].toBool()
       || m_engine->interactiveInstanceId()!=m_gesture.id){cancelGesture();return fail("Desktop widget changed during the gesture");}
    const auto delta=(point-m_gesture.pointer).toPoint();
    auto requested=m_gesture.geometry;
    const auto edges=m_gesture.edges;
    if(!edges)requested.translate(delta);
    else {
        if(edges.testFlag(Qt::LeftEdge))requested.setLeft(requested.left()+delta.x());
        if(edges.testFlag(Qt::RightEdge))requested.setRight(requested.right()+delta.x());
        if(edges.testFlag(Qt::TopEdge))requested.setTop(requested.top()+delta.y());
        if(edges.testFlag(Qt::BottomEdge))requested.setBottom(requested.bottom()+delta.y());
    }
    auto screen=screenFor(entry);
    if(!edges){
        if(auto target=QGuiApplication::screenAt(point.toPoint()))screen=target;
        else { // Mixed-DPI layouts may contain logical gaps between monitors.
            qint64 nearest=std::numeric_limits<qint64>::max();
            for(auto candidate:QGuiApplication::screens()){
                const auto rect=candidate->geometry();
                const auto x=qBound(rect.left(),qRound(point.x()),rect.right());
                const auto y=qBound(rect.top(),qRound(point.y()),rect.bottom());
                const auto dx=qint64(x)-qRound(point.x()),dy=qint64(y)-qRound(point.y());
                const auto distance=dx*dx+dy*dy;
                if(distance<nearest){nearest=distance;screen=candidate;}
            }
        }
    }
    if(!screen){cancelGesture();return fail("No screen is available for this desktop widget");}
    auto desktop=entry["desktop"].toMap();
    const auto rect=constrainedRect(requested,screen->availableGeometry(),minimumFor(entry),maximumFor(entry),desktop["snap"].toBool(),edges);
    const auto local=rect.topLeft()-screen->geometry().topLeft();
    desktop["screen"]=screen->name();desktop["x"]=local.x();desktop["y"]=local.y();
    QVariantMap patch{{"desktop",desktop}};
    if(edges){patch["width"]=rect.width();patch["height"]=rect.height();}
    if(!m_engine->previewInstance(m_gesture.id,patch))return fail(m_engine->errorDetails());
    clearError();return true;
}

bool DesktopWidgetController::endGesture(bool commit) {
    if(!gestureActive())return false;
    m_gesture={};emit gestureChanged();
    if(!commit){m_engine->cancelInteractiveChange();clearError();return true;}
    if(!m_engine->commitInteractiveChange())return fail(m_engine->errorDetails());
    clearError();return true;
}
void DesktopWidgetController::cancelGesture(){if(gestureActive())endGesture(false);}

void DesktopWidgetController::reconnectScreens() {
    for(const auto &connection:m_screenConnections)disconnect(connection);m_screenConnections.clear();
    for(auto screen:QGuiApplication::screens()){
        auto update=[this]{cancelGesture();emit screensChanged();if(m_ready)sync();};
        m_screenConnections.append(connect(screen,&QScreen::geometryChanged,this,update));
        m_screenConnections.append(connect(screen,&QScreen::availableGeometryChanged,this,update));
        m_screenConnections.append(connect(screen,&QScreen::logicalDotsPerInchChanged,this,update));
    }
    emit screensChanged();
}
void DesktopWidgetController::updateSurfaceActive() {
    bool active=false;for(const auto &window:m_windows)if(window&&window->isVisible()){active=true;break;}
    m_engine->setSurfaceActive("desktop",active);
}
void DesktopWidgetController::queueRelayer() {
    if(m_destroying || m_relayerQueued)return;
    m_relayerQueued=true;QTimer::singleShot(0,this,[this]{m_relayerQueued=false;relayer();});
}
void DesktopWidgetController::relayer() {
    if(m_destroying || m_safe || QGuiApplication::platformName()!="windows")return;
    QList<quintptr> handles;
    for(const auto &id:m_order)if(auto window=m_windows.value(id);window&&window->isVisible())handles.append(quintptr(window->winId()));
    // A transient concurrent native change can invalidate an anchor. The next
    // existing window/screen event retries; no busy timer or focus change.
    if(!handles.isEmpty()){
        if(!DesktopWindowSystem::placeBehindApplications(handles))fail("Windows declined desktop window ordering");
        else if(m_error=="Windows declined desktop window ordering")clearError();
    }
}
bool DesktopWidgetController::eventFilter(QObject *object,QEvent *event) {
    const auto window=qobject_cast<QWindow *>(object);
    if(window && (event->type()==QEvent::Show || event->type()==QEvent::WindowActivate)){
        // Existing WindowManager WinEvent hooks skip this process. Studio and
        // Settings must still cover desktop widgets when shown or activated.
        queueRelayer();
    }
    return false;
}

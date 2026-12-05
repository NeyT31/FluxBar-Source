#include <QtTest>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QJsonArray>
#include <QQuickWindow>
#include <QScreen>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <windows.h>
#include "platform/windows/DesktopWidgetController.h"
#include "platform/windows/DesktopWindowSystem.h"
#include "storage/SettingsManager.h"
#include "widgets/WidgetEngine.h"

namespace {
struct Fixture {
    QTemporaryDir directory;
    QString path=directory.filePath("settings.json");
    SettingsManager settings{path};
    WidgetEngine engine{&settings};
    DesktopWidgetController desktop{&settings,&engine};
    Fixture(){desktop.setSafeMode(true);engine.applyConfiguration({{"version",1},{"instances",QJsonArray{}}});}
    QString add(){return engine.add("cpu","desktop");}
    bool unlock(const QString &id,bool snap=true){auto options=engine.instance(id)["desktop"].toMap();options["locked"]=false;options["snap"]=snap;return engine.updateInstance(id,{{"desktop",options}});}
};
QByteArray bytes(const QString &path){QFile file(path);return file.open(QIODevice::ReadOnly)?file.readAll():QByteArray{};}
bool below(quintptr lower,quintptr upper) {
    QSet<quintptr> visited;
    auto window=reinterpret_cast<HWND>(upper);
    for(int count=0;window && count<32768;++count){
        const auto id=reinterpret_cast<quintptr>(window);
        if(visited.contains(id))return false;
        visited.insert(id);if(id==lower)return true;window=GetWindow(window,GW_HWNDNEXT);
    }
    return false;
}
}

class DesktopTests:public QObject {
    Q_OBJECT
private slots:
    void geometryUsesDipsAvailableAreaAndClampsAfterSnap(){
        const QRect monitor(-1920,0,1536,864),available(-1920,32,1536,785);
        const auto placed=DesktopWidgetController::constrainedRect({-1900,10,320,240},available,{160,100},{720,720},false);
        QCOMPARE(placed,QRect(-1900,32,320,240));QVERIFY(available.contains(placed));
        // A right/bottom bound which is not a multiple of eight must win over the grid.
        const QRect odd(100,50,503,307);
        const auto snapped=DesktopWidgetController::constrainedRect({594,341,160,100},odd,{160,100},{720,720},true);
        QCOMPARE(snapped.right(),odd.right());QCOMPARE(snapped.bottom(),odd.bottom());QVERIFY(odd.contains(snapped));
        const auto small=DesktopWidgetController::constrainedRect({0,0,320,240},{-40,-60,90,70},{160,100},{720,720},true);
        QCOMPARE(small,QRect(-40,-60,90,70));
        const auto resized=DesktopWidgetController::constrainedRect({160,130,451,277},odd,{160,100},{720,720},true,Qt::RightEdge|Qt::BottomEdge);
        QVERIFY(odd.contains(resized));QVERIFY(resized.width()>=160);QVERIFY(resized.height()>=100);
        const auto left=DesktopWidgetController::constrainedRect({188,130,212,180},odd,{160,100},{720,720},true,Qt::LeftEdge);
        QCOMPARE(left.x()+left.width(),400);QVERIFY(odd.contains(left));
        QCOMPARE(monitor.size(),QSize(1536,864)); // No physical-pixel multiplication.
    }

    void lifecycleKeepsWindowIdentityAndStopsTheLastDesktopDemand(){
        Fixture f;const auto id=f.add();QVERIFY(!id.isEmpty());
        QSignalSpy create(&f.desktop,&DesktopWidgetController::createRequested),remove(&f.desktop,&DesktopWidgetController::removeRequested);
        // Construction and model changes before QML is ready must not lose requests.
        QCOMPARE(create.count(),0);f.desktop.sync();QCOMPARE(create.count(),1);
        f.desktop.sync();QCOMPARE(create.count(),1);QVERIFY(!f.engine.requested("cpu"));
        QQuickWindow owner,window,duplicate;owner.setFlags(Qt::Tool|Qt::WindowStaysOnTopHint);
        window.setTransientParent(&owner);
        const auto area=QGuiApplication::primaryScreen()->availableGeometry();
        QVERIFY(f.desktop.attach(id,&window));QVERIFY(window.isVisible());QVERIFY(!window.transientParent());
        QVERIFY(window.flags().testFlag(Qt::WindowDoesNotAcceptFocus));QVERIFY(!window.flags().testFlag(Qt::WindowStaysOnTopHint));
        QVERIFY(f.engine.requested("cpu"));QVERIFY(area.contains(window.geometry()));
        QVERIFY(!window.mask().contains(QPoint(0,0)));QVERIFY(window.mask().contains(QPoint(window.width()/2,window.height()/2)));
        QVERIFY(!f.desktop.attach(id,&duplicate));QVERIFY(!duplicate.isVisible());QVERIFY(f.desktop.attach(id,&window));
        QVERIFY(f.engine.updateInstance(id,{{"width",336}}));QCOMPARE(create.count(),1);QCOMPARE(window.width(),336);
        QVERIFY(f.engine.updateInstance(id,{{"enabled",false}}));QCOMPARE(remove.count(),1);QVERIFY(!window.isVisible());QVERIFY(!f.engine.requested("cpu"));
        QVERIFY(f.engine.updateInstance(id,{{"enabled",true}}));QCOMPARE(create.count(),2);QVERIFY(f.desktop.attach(id,&window));
        QVERIFY(f.engine.move(id,"bottom.left"));QCOMPARE(remove.count(),2);QVERIFY(!window.isVisible());
    }

    void fallbackDoesNotRewriteScreenCoordinatesOrReserveWorkspace(){
        Fixture f;const auto id=f.add();
        auto options=f.engine.instance(id)["desktop"].toMap();options["screen"]="FluxBar-test-missing-monitor";options["x"]=-90000;options["y"]=90000;
        QVERIFY(f.engine.updateInstance(id,{{"desktop",options}}));
        const auto document=f.settings.document();const auto file=bytes(f.path);
        const auto screen=QGuiApplication::primaryScreen();const auto area=screen->availableGeometry();
        QQuickWindow window;f.desktop.sync();QVERIFY(f.desktop.attach(id,&window));
        QVERIFY(window.screen()->availableGeometry().contains(window.geometry()));
        QCOMPARE(f.settings.document(),document);QCOMPARE(bytes(f.path),file);QCOMPARE(screen->availableGeometry(),area);
        const auto screens=f.desktop.screens();QCOMPARE(screens.size(),QGuiApplication::screens().size());
        const auto row=screens.first().toMap();QVERIFY(row.contains("availableWidth"));QVERIFY(row.contains("name"));
        f.desktop.sync();QCOMPARE(f.settings.document(),document);
    }

    void moveAndResizePreviewCommitOnceAndUndoExactly(){
        Fixture f;const auto id=f.add();QVERIFY(f.unlock(id));f.engine.setEditMode(true);
        QQuickWindow window;f.desktop.sync();QVERIFY(f.desktop.attach(id,&window));
        const auto before=f.settings.document();const auto entry=f.engine.instance(id);const auto file=bytes(f.path);
        const auto start=QPointF(window.geometry().topLeft()+QPoint(18,16));
        QSignalSpy writes(&f.settings,&SettingsManager::changed),creates(&f.desktop,&DesktopWidgetController::createRequested);
        QVERIFY(f.desktop.beginMove(id,start));QVERIFY(f.desktop.gestureActive());
        QVERIFY(f.desktop.updateGesture(start+QPointF(63,47)));QVERIFY(f.desktop.updateGesture(start+QPointF(88,64)));
        QCOMPARE(writes.count(),0);QCOMPARE(bytes(f.path),file);QCOMPARE(f.settings.document(),before);
        QCOMPARE(f.engine.instance(id)["desktop"].toMap()["locked"],entry["desktop"].toMap()["locked"]);
        QVERIFY(f.desktop.endGesture());QCOMPARE(writes.count(),1);QVERIFY(!f.desktop.gestureActive());QCOMPARE(creates.count(),0);
        QVERIFY(f.engine.undo());QCOMPARE(f.settings.document(),before);
        const auto size=window.size();const auto corner=QPointF(window.geometry().bottomRight());
        QVERIFY(f.desktop.beginResize(id,int(Qt::RightEdge|Qt::BottomEdge),corner));
        QVERIFY(f.desktop.updateGesture(corner+QPointF(41,25)));QVERIFY(window.width()>=size.width());
        QCOMPARE(writes.count(),2); // Only the preceding undo wrote the document.
        QVERIFY(f.desktop.endGesture());QCOMPARE(writes.count(),3);QVERIFY(f.engine.undo());QCOMPARE(f.settings.document(),before);
    }

    void lockEditModeCancellationAndExternalChangesAreEnforced(){
        Fixture f;const auto id=f.add();QQuickWindow window;f.desktop.sync();QVERIFY(f.desktop.attach(id,&window));
        const auto pointer=QPointF(window.geometry().topLeft()+QPoint(10,10));
        QVERIFY(!f.desktop.beginMove(id,pointer));f.engine.setEditMode(true);QVERIFY(!f.desktop.beginMove(id,pointer));
        QVERIFY(f.unlock(id,false));
        QVERIFY(!f.desktop.beginResize(id,int(Qt::LeftEdge|Qt::RightEdge),pointer));
        QVERIFY(!f.desktop.beginResize(id,0,pointer));
        const auto before=f.settings.document();const auto rect=window.geometry();
        QVERIFY(f.desktop.beginMove(id,pointer));QVERIFY(f.desktop.updateGesture(pointer+QPointF(40,40)));
        f.desktop.cancelGesture();QVERIFY(!f.desktop.gestureActive());QCOMPARE(f.settings.document(),before);QCOMPARE(window.geometry(),rect);
        QVERIFY(f.desktop.beginMove(id,pointer));QVERIFY(f.desktop.updateGesture(pointer+QPointF(32,32)));
        f.engine.setEditMode(false);QVERIFY(!f.desktop.gestureActive());QCOMPARE(window.geometry(),rect);QCOMPARE(f.settings.document(),before);
        f.engine.setEditMode(true);QVERIFY(f.desktop.beginMove(id,pointer));QVERIFY(f.desktop.updateGesture(pointer+QPointF(24,24)));
        f.settings.setTheme("minimal");QVERIFY(!f.desktop.gestureActive());QCOMPARE(window.geometry(),rect);
        QVERIFY(f.desktop.beginMove(id,pointer));window.hide();QVERIFY(!f.desktop.gestureActive());QVERIFY(!f.engine.interactiveChange());
    }

    void failedSaveRollsBackVisibleGeometryAndPreservesHistory(){
        Fixture f;const auto id=f.add();QVERIFY(f.unlock(id,false));f.engine.setEditMode(true);
        QQuickWindow window;f.desktop.sync();QVERIFY(f.desktop.attach(id,&window));
        const auto before=f.settings.document();const auto rect=window.geometry();const auto file=bytes(f.path);
        const auto pointer=QPointF(rect.topLeft()+QPoint(16,16));
        QVERIFY(f.desktop.beginMove(id,pointer));QVERIFY(f.desktop.updateGesture(pointer+QPointF(72,40)));
        const auto parked=f.path+".parked";QVERIFY(QFile::rename(f.path,parked));QVERIFY(QDir().mkdir(f.path));
        QSignalSpy changed(&f.settings,&SettingsManager::changed);
        QVERIFY(!f.desktop.endGesture());QVERIFY(!f.desktop.gestureActive());QVERIFY(!f.desktop.error().isEmpty());
        QCOMPARE(changed.count(),0);QCOMPARE(f.settings.document(),before);QCOMPARE(window.geometry(),rect);QCOMPARE(bytes(parked),file);
        QVERIFY(QDir().rmdir(f.path));QVERIFY(QFile::rename(parked,f.path));
        QVERIFY(f.desktop.beginMove(id,pointer));QVERIFY(f.desktop.updateGesture(pointer+QPointF(48,24)));QVERIFY(f.desktop.endGesture());
        QVERIFY(f.desktop.error().isEmpty());QVERIFY(f.engine.undo());QCOMPARE(f.settings.document(),before);
    }

    void deletingWindowCancelsItsGestureAndDetachesWithoutDanglingPointers(){
        Fixture f;const auto id=f.add();QVERIFY(f.unlock(id));f.engine.setEditMode(true);f.desktop.sync();
        auto window=new QQuickWindow;QVERIFY(f.desktop.attach(id,window));
        QVERIFY(f.desktop.beginMove(id,QPointF(window->geometry().topLeft())));delete window;
        QVERIFY(!f.desktop.gestureActive());QVERIFY(!f.engine.interactiveChange());QVERIFY(!f.engine.requested("cpu"));
        QQuickWindow replacement;f.desktop.sync();QVERIFY(f.desktop.attach(id,&replacement));QVERIFY(replacement.isVisible());
    }

    void nativeLayerIncludesOwnNormalWindowsWithoutActivation(){
        if(QGuiApplication::platformName()!="windows")QSKIP("Windows-only z-order check");
        QQuickWindow normal,tool,widget;
        // An untitled ordinary window must cover widgets too. Create it hidden
        // and show through the documented no-activation API, without focus input.
        normal.setTitle("");normal.setFlags(Qt::Window|Qt::FramelessWindowHint);
        normal.setGeometry(20,20,160,100);
        ShowWindow(reinterpret_cast<HWND>(normal.winId()),SW_SHOWNOACTIVATE);
        tool.setTitle("FluxBar desktop owned tool fixture");tool.setFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowDoesNotAcceptFocus);tool.show();
        widget.setFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowDoesNotAcceptFocus);widget.setGeometry(30,30,160,100);widget.show();
        QCoreApplication::processEvents();
        const auto normalId=quintptr(normal.winId()),widgetId=quintptr(widget.winId());
        QVERIFY(DesktopWindowSystem::ordinaryWindow(normalId));QVERIFY(!DesktopWindowSystem::ordinaryWindow(quintptr(tool.winId())));
        const auto foreground=GetForegroundWindow();
        QVERIFY(DesktopWindowSystem::placeBehindApplications({widgetId}));QVERIFY(below(widgetId,normalId));QCOMPARE(GetForegroundWindow(),foreground);
        QVERIFY(!(GetWindowLongPtrW(reinterpret_cast<HWND>(widgetId),GWL_EXSTYLE)&WS_EX_TOPMOST));
    }
};

QTEST_MAIN(DesktopTests)
#include "tst_desktop.moc"

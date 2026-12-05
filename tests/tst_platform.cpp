#include <QtTest>
#include <QApplication>
#include <QProcess>
#include <QTemporaryDir>
#include <QQuickWindow>
#include <QScreen>
#include <QQuickItem>
#include <QQmlEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQuickStyle>
#include <QScopeGuard>
#include <QJsonDocument>
#include <QJsonObject>
#include "platform/windows/IconProviders.h"
#include "services/ClockService.h"
#include "services/HardwareMonitor.h"
#include "widgets/WidgetManager.h"
#include "core/ThemeManager.h"
#include "platform/windows/PanelController.h"
#include "platform/windows/WindowManager.h"
#include "platform/windows/WindowSystem.h"
#include "platform/windows/RecoveryManager.h"
class PlatformTests: public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {QQuickStyle::setStyle("Basic");}
    void replacementStartupGatesAndCancellation() {
        QTemporaryDir dir;RecoveryManager recovery(dir.filePath("unused-recovery.json"));
        QSignalSpy ready(&recovery,&RecoveryManager::replacementReady);
        recovery.setSafeMode(true);recovery.requestReplacement();
        QVERIFY(!recovery.busy());QCOMPARE(ready.count(),0);
        recovery.setSafeMode(false);recovery.requestReplacement();QVERIFY(recovery.busy());
        QTRY_COMPARE_WITH_TIMEOUT(ready.count(),1,15000);
        QVERIFY(recovery.validated());QVERIFY(!recovery.active());
        QVERIFY(!QFile::exists(dir.filePath("unused-recovery.json")));
        recovery.requestReplacement();QVERIFY(recovery.busy());recovery.restore();
        QTRY_VERIFY_WITH_TIMEOUT(!recovery.busy(),15000);
        QCOMPARE(ready.count(),1);QVERIFY(!recovery.active());
    }
    void watchdogRejectsIncompatibleProtocol() {
        QTemporaryDir dir;QProcess helper;
        helper.start(QCoreApplication::applicationDirPath()+"/FluxBarWatchdog.exe",{"0",dir.filePath("absent.json"),"unused-token","--recovery-protocol=unsupported"});
        QVERIFY(helper.waitForStarted());QVERIFY(helper.waitForFinished(5000));QCOMPARE(helper.exitCode(),2);
    }
    void trayHelperPipeLifetime() {
        QProcess helper;helper.start(QCoreApplication::applicationDirPath()+"/FluxBarShellHelper.exe",{"--tray-server"});QVERIFY(helper.waitForStarted());
        const auto cleanup=qScopeGuard([&]{if(helper.state()!=QProcess::NotRunning){helper.kill();helper.waitForFinished(1000);}});
        QTRY_VERIFY_WITH_TIMEOUT(helper.canReadLine()||helper.state()==QProcess::NotRunning,5000);
        const auto ready=QJsonDocument::fromJson(helper.readLine()).object();QVERIFY(ready["ready"].toBool());QCOMPARE(helper.state(),QProcess::Running);
        helper.closeWriteChannel();QVERIFY(helper.waitForFinished(2000));QCOMPARE(helper.exitStatus(),QProcess::NormalExit);QCOMPARE(helper.exitCode(),0);
    }
    void transparentIslandsAndMargin() {
        QTemporaryDir dir; SettingsManager settings(dir.filePath("settings.json")); settings.setBottomMargin(12);
        settings.setVisual("panelMode",0);
        QQuickWindow window; window.setColor(Qt::transparent); window.setFlags(Qt::Tool|Qt::FramelessWindowHint); window.show();
        PanelController panel(&settings); panel.attach(&window);
        panel.setGroupRects({QVariantMap{{"x",0},{"y",0},{"width",100},{"height",46}},QVariantMap{{"x",112},{"y",0},{"width",100},{"height",46}}});
        QVERIFY(window.mask().contains(QPoint(50,22))); QVERIFY(!window.mask().contains(QPoint(106,22))); QVERIFY(window.mask().contains(QPoint(150,22)));
        QCOMPARE(window.screen()->geometry().y()+window.screen()->geometry().height()-window.y()-window.height(),0);
        QCOMPARE(window.width(),window.screen()->geometry().width());
        QCOMPARE(window.height(),settings.panelHeight()+12);
        QVERIFY(!window.mask().contains(QPoint(50,settings.panelHeight()+4)));
        const auto geometry=window.geometry(),work=window.screen()->availableGeometry();
        settings.setVisual("panelMode",1);QVERIFY(window.mask().contains(QPoint(106,22)));QVERIFY(window.mask().contains(QPoint(50,settings.panelHeight()+4)));QCOMPARE(window.geometry(),geometry);QCOMPARE(window.screen()->availableGeometry(),work);
        settings.setVisual("panelMode",2);QVERIFY(window.mask().contains(QPoint(106,22)));QCOMPARE(window.geometry(),geometry);
    }
    void fullscreenDetection() {
        QTemporaryDir dir; SettingsManager settings(dir.filePath("settings.json")); LauncherService launcher(&settings); WindowManager manager(&launcher,&settings);
        QProcess fixture; fixture.start(QCoreApplication::applicationDirPath()+"/FluxBarWindowFixture.exe",{"--fullscreen"}); QVERIFY(fixture.waitForStarted());
        const auto cleanup=qScopeGuard([&]{if(fixture.state()!=QProcess::NotRunning) {fixture.terminate(); if(!fixture.waitForFinished(1000)) {fixture.kill(); fixture.waitForFinished(1000);}}});
        QString handle;
        auto find=[&]{manager.refresh(); for(const auto &group:manager.applications()) for(const auto &v:group.toMap()["windows"].toList()) if(v.toMap()["title"]=="FluxBar fixture one") {handle=v.toMap()["handle"].toString(); return true;} return false;};
        QTRY_VERIFY_WITH_TIMEOUT(find(),5000); manager.activateWindow(handle);
        if(!manager.error().isEmpty()) QSKIP("Windows denied fixture activation");
        QTRY_VERIFY_WITH_TIMEOUT((manager.refresh(),manager.fullscreen()),3000);
        manager.closeWindow(handle); QTRY_VERIFY_WITH_TIMEOUT(fixture.state()==QProcess::NotRunning,3000);
        manager.refresh(); QVERIFY(!manager.fullscreen());
    }
    void nativeShowDesktopRoundTrip() {
        QProcess fixture;fixture.start(QCoreApplication::applicationDirPath()+"/FluxBarWindowFixture.exe");QVERIFY(fixture.waitForStarted());
        bool desktopShown=false;const auto cleanup=qScopeGuard([&]{if(desktopShown)WindowSystem::toggleDesktop();fixture.kill();fixture.waitForFinished(2000);});
        quintptr handle=0;auto find=[&]{for(const auto &v:WindowSystem::windows())if(v.toMap()["title"]=="FluxBar fixture one"){handle=v.toMap()["handle"].toString().toULongLong();return true;}return false;};QTRY_VERIFY(find());
        QQuickWindow tool;tool.setFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowStaysOnTopHint|Qt::WindowDoesNotAcceptFocus);tool.resize(100,30);tool.show();QVERIFY(QTest::qWaitForWindowExposed(&tool));
        // This scenario tests Win+D after activation, not permission to steal
        // foreground focus from a different interactive application.
        if(!WindowSystem::activate(handle)&&GetForegroundWindow()!=HWND(handle))
            QSKIP("Windows denied fixture activation; native Show Desktop was not exercised");
        QTest::qWait(150);
        auto modifiersUp=[] {return !(GetAsyncKeyState(VK_CONTROL)&0x8000)&&!(GetAsyncKeyState(VK_MENU)&0x8000)&&!(GetAsyncKeyState(VK_SHIFT)&0x8000)&&!(GetAsyncKeyState(VK_LWIN)&0x8000)&&!(GetAsyncKeyState(VK_RWIN)&0x8000);};
        QTRY_VERIFY2_WITH_TIMEOUT(modifiersUp(),"Shell shortcut is blocked while a modifier key is held",5000);
        QVERIFY(WindowSystem::toggleDesktop());desktopShown=true;
        QTest::qWait(500);wchar_t foregroundClass[128]{};GetClassNameW(GetForegroundWindow(),foregroundClass,128);qInfo()<<"SHOW_DESKTOP_CONTEXT"<<QString::fromWCharArray(foregroundClass)<<WindowSystem::workspaceContext(tool.screen()->name())<<bool(IsIconic(HWND(handle)))<<bool(IsWindowVisible(HWND(handle)));
        QTRY_VERIFY_WITH_TIMEOUT(WindowSystem::workspaceContext(tool.screen()->name())["desktop"].toBool(),3000);QVERIFY(tool.isVisible());QVERIFY(!IsIconic(HWND(tool.winId())));
        RECT toolRect{};GetWindowRect(HWND(tool.winId()),&toolRect);const POINT center{(toolRect.left+toolRect.right)/2,(toolRect.top+toolRect.bottom)/2};QCOMPARE(GetAncestor(WindowFromPoint(center),GA_ROOT),HWND(tool.winId()));
        QTRY_VERIFY2_WITH_TIMEOUT(modifiersUp(),"Shell shortcut is blocked while a modifier key is held",5000);
        QVERIFY(WindowSystem::toggleDesktop());desktopShown=false;
        QTRY_VERIFY2_WITH_TIMEOUT(modifiersUp(),"Injected Show Desktop shortcut left a modifier pressed",5000);
        QTRY_VERIFY_WITH_TIMEOUT(!IsIconic(HWND(handle))&&IsWindowVisible(HWND(handle)),3000);
        QTRY_VERIFY_WITH_TIMEOUT(!WindowSystem::workspaceContext(tool.screen()->name())["desktop"].toBool(),3000);
    }
    void widgetDragChangesOrder() {
        QTemporaryDir dir; SettingsManager settings(dir.filePath("settings.json")); WidgetManager widgets(&settings);
        ThemeManager theme(&settings); HardwareMonitor hardware; hardware.configure(true,true); ClockService clock;
        QQmlEngine engine; engine.addImageProvider("appicon",new AppIcons); engine.addImageProvider("windowicon",new WindowIcons);
        auto ctx=engine.rootContext(); ctx->setContextProperty("settings",&settings); ctx->setContextProperty("widgetManager",&widgets);
        ctx->setContextProperty("theme",&theme); ctx->setContextProperty("hardware",&hardware); ctx->setContextProperty("clockService",&clock);
        QQuickWindow window; window.setGeometry(100,100,250,80); window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
        QQmlComponent component(&engine,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/components/BarWidget.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));
        auto cpu=qobject_cast<QQuickItem *>(component.createWithInitialProperties({{"widgetId","cpu"},{"zone","right"}}));
        auto ram=qobject_cast<QQuickItem *>(component.createWithInitialProperties({{"widgetId","ram"},{"zone","right"}}));
        QVERIFY(cpu && ram); cpu->setParentItem(window.contentItem()); cpu->setParent(window.contentItem()); cpu->setPosition({10,20});
        ram->setParentItem(window.contentItem()); ram->setParent(window.contentItem()); ram->setPosition({120,20});
        QTest::qWait(150);
        const QPoint start(54,38), end(164,38);
        QTest::mousePress(&window,Qt::LeftButton,Qt::NoModifier,start);
        for(int i=1;i<=12;++i) QTest::mouseMove(&window,start+(end-start)*i/12,30);
        QTest::mouseRelease(&window,Qt::LeftButton,Qt::NoModifier,end);
        QCOMPARE(widgets.widgets()[4].toMap()["id"].toString(),QString("ram"));
        widgets.engine()->setEditMode(true);
        QTest::mousePress(&window,Qt::LeftButton,Qt::NoModifier,start);
        for(int i=1;i<=12;++i) QTest::mouseMove(&window,start+(end-start)*i/12,30);
        QTest::mouseRelease(&window,Qt::LeftButton,Qt::NoModifier,end);
        QTRY_COMPARE_WITH_TIMEOUT(widgets.widgets()[4].toMap()["id"].toString(),QString("cpu"),3000);
        SettingsManager reloaded(dir.filePath("settings.json")); WidgetManager restored(&reloaded);
        QCOMPARE(restored.widgets()[4].toMap()["id"].toString(),QString("cpu"));
    }
    void applicationDragChangesOrder() {
        QTemporaryDir dir; const auto first=QCoreApplication::applicationDirPath()+"/FluxBarWindowFixture.exe",second=dir.filePath("DragFixture.exe");
        QVERIFY(QFile::copy(first,second)); QProcess firstHost,secondHost;
        const auto cleanup=qScopeGuard([&]{for(auto p:{&firstHost,&secondHost}) {if(p->state()!=QProcess::NotRunning) {p->terminate(); if(!p->waitForFinished(1000)) {p->kill(); p->waitForFinished(1000);}}}});
        firstHost.start(first); secondHost.start(second); QVERIFY(firstHost.waitForStarted()); QVERIFY(secondHost.waitForStarted());
        SettingsManager settings(dir.filePath("settings.json"));
        settings.setPins({QVariantMap{{"path",first},{"name","First"}},QVariantMap{{"path",second},{"name","Second"}}});
        ThemeManager theme(&settings); LauncherService launcher(&settings); WindowManager manager(&launcher,&settings);
        auto ready=[&]{manager.refresh(); auto a=manager.applications(); return a.size()>=2 && a[0].toMap()["running"].toBool() && a[1].toMap()["running"].toBool();};
        QTRY_VERIFY_WITH_TIMEOUT(ready(),5000); const auto secondKey=manager.applications()[1].toMap()["key"];
        QQmlEngine engine; engine.addImageProvider("appicon",new AppIcons); engine.addImageProvider("windowicon",new WindowIcons);
        auto ctx=engine.rootContext(); ctx->setContextProperty("settings",&settings); ctx->setContextProperty("theme",&theme);
        ctx->setContextProperty("launcher",&launcher); ctx->setContextProperty("windowManager",&manager);
        QQuickWindow window; window.setGeometry(100,100,650,70); window.show(); QVERIFY(QTest::qWaitForWindowExposed(&window));
        QQmlComponent component(&engine,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/components/AppDock.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));
        auto dock=qobject_cast<QQuickItem *>(component.create()); QVERIFY(dock); dock->setParentItem(window.contentItem()); dock->setParent(window.contentItem());
        QTest::qWait(200); const QPoint start(25,23),end(67,23);
        QTest::mousePress(&window,Qt::LeftButton,Qt::NoModifier,start);
        for(int i=1;i<=12;++i) QTest::mouseMove(&window,start+(end-start)*i/12,30);
        QTest::mouseRelease(&window,Qt::LeftButton,Qt::NoModifier,end);
        QTRY_COMPARE_WITH_TIMEOUT(manager.applications()[0].toMap()["key"],secondKey,3000);
        SettingsManager reloaded(dir.filePath("settings.json")); QCOMPARE(reloaded.applicationOrder()[0],secondKey);
    }
    void appbarCrashReleases() {
        QTemporaryDir dir; const auto ready=dir.filePath("ready.txt");
        QQuickWindow observer; observer.setFlags(Qt::Tool|Qt::FramelessWindowHint); observer.setGeometry(0,0,10,10); observer.show();
        QVERIFY(QTest::qWaitForWindowExposed(&observer));
        auto screen=QGuiApplication::primaryScreen(); const auto before=screen->availableGeometry();
        QProcess fixture; fixture.start(QCoreApplication::applicationDirPath()+"/FluxBarWindowFixture.exe",{"--appbar",ready});
        const auto cleanup=qScopeGuard([&]{if(fixture.state()!=QProcess::NotRunning) {fixture.kill(); fixture.waitForFinished(2000);} QFile f(ready); if(f.open(QIODevice::ReadOnly)) {auto id=f.readAll().toULongLong(); if(id) WindowSystem::unregisterAppBar(id);}});
        QVERIFY(fixture.waitForStarted()); QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(ready),5000);
        QTRY_VERIFY_WITH_TIMEOUT(screen->availableGeometry().height()<before.height(),5000);
        fixture.kill(); QVERIFY(fixture.waitForFinished(3000));
        QTRY_COMPARE_WITH_TIMEOUT(screen->availableGeometry(),before,5000);
    }
    void appbarReservesAndReleases() {
        QTemporaryDir dir; SettingsManager settings(dir.filePath("settings.json"));
        auto screen=QGuiApplication::primaryScreen(); const auto before=screen->availableGeometry();
        QQuickWindow window; window.setFlags(Qt::Tool|Qt::FramelessWindowHint); window.setGeometry(before.x(),before.y(),400,46); window.show();
        PanelController controller(&settings); controller.attach(&window); settings.setAppBar(true);
        QVERIFY(controller.appBarActive());
        QTRY_COMPARE_WITH_TIMEOUT(screen->availableGeometry().bottom(),qMin(before.bottom(),screen->geometry().bottom()-settings.panelHeight()-settings.bottomMargin()),5000);
        const auto reserved=screen->availableGeometry();for(int i=0;i<8;++i) settings.setRadius(12+i);QTest::qWait(250);QCOMPARE(screen->availableGeometry(),reserved);
        settings.setAppBar(false); QVERIFY(!controller.appBarActive());
        QTRY_COMPARE_WITH_TIMEOUT(screen->availableGeometry(),before,5000);
    }
    void realWindowsGroupActivateClose() {
        QTemporaryDir dir; SettingsManager settings(dir.filePath("settings.json")); settings.setPins({});
        LauncherService launcher(&settings); WindowManager manager(&launcher,&settings);
        QProcess fixture; fixture.start(QCoreApplication::applicationDirPath()+"/FluxBarWindowFixture.exe"); QVERIFY(fixture.waitForStarted());
        auto fixtureGroup=[&]()->QVariantMap {manager.refresh(); for(const auto &v:manager.applications()) if(v.toMap()["path"].toString().endsWith("FluxBarWindowFixture.exe",Qt::CaseInsensitive)) return v.toMap(); return {};};
        QTRY_COMPARE_WITH_TIMEOUT(fixtureGroup()["windows"].toList().size(),2,5000);
        auto group=fixtureGroup(); const auto windows=group["windows"].toList();
        auto handle=windows.first().toMap()["handle"].toString();
        QVERIFY(!WindowSystem::icon(handle.toULongLong()).isNull());
        manager.activateWindow(handle);
        if(manager.error().isEmpty()) QTRY_VERIFY_WITH_TIMEOUT(fixtureGroup()["active"].toBool(),2000);
        else qWarning("Activation was declined by foreground policy; error is exposed");
        launcher.togglePin(group["path"].toString(),"Fixture"); manager.refresh(); QVERIFY(fixtureGroup()["pinned"].toBool()); QCOMPARE(fixtureGroup()["windows"].toList().size(),2);
        auto all=manager.applications();
        if(all.size()>1) {
            auto target=all.first().toMap()["key"].toString(); if(target==group["key"].toString()) target=all.last().toMap()["key"].toString();
            const int expected=int(std::find_if(all.begin(),all.end(),[&](const QVariant &v){return v.toMap()["key"].toString()==target;})-all.begin());
            manager.moveApplication(group["key"].toString(),target);
            QCOMPARE(manager.applications()[expected].toMap()["key"],group["key"]);
            QVERIFY(!settings.applicationOrder().isEmpty());
        }
        manager.closeWindow(handle); QTRY_COMPARE_WITH_TIMEOUT(fixtureGroup()["windows"].toList().size(),1,3000);
        manager.closeWindow(windows.last().toMap()["handle"].toString());
        QTRY_VERIFY_WITH_TIMEOUT(fixture.state()==QProcess::NotRunning,5000);
        QVERIFY(!fixtureGroup()["running"].toBool());
    }
};
QTEST_MAIN(PlatformTests)
#include "tst_platform.moc"

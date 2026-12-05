#include <QApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QTimer>
#include <QTime>
#include <QSet>
#include <QLockFile>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QDir>
#include <QSystemTrayIcon>
#include <QMenu>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QScreen>
#include <memory>
#include <QElapsedTimer>
#include <algorithm>
#include <QFileIconProvider>
#include <QQuickImageProvider>
#include "storage/SettingsManager.h"
#include "widgets/WidgetManager.h"
#include "core/ThemeManager.h"
#include "core/SettingsWindowController.h"
#include "core/ConfigurationHistory.h"
#include "core/SmartProfileManager.h"
#include "core/PanelLayout.h"
#include "core/IslandEventRouter.h"
#include "plugins/PluginManager.h"
#include "platform/windows/DynamicIslandController.h"
#include "platform/windows/DesktopWidgetController.h"
#include "services/ProductivityService.h"
#include "services/ResourceMonitorService.h"
#include "services/NativeControlsService.h"
#include "services/OnlineWidgetService.h"
#include "services/HardwareMonitor.h"
#include "services/ClockService.h"
#include "services/AmbientService.h"
#include "services/LauncherService.h"
#include "services/SystemWidgets.h"
#include "services/MediaService.h"
#include "integrations/CodexAdapter.h"
#include "platform/windows/PanelController.h"
#include "platform/windows/WindowManager.h"
#include "platform/windows/WindowSystem.h"
#include "platform/windows/RecoveryManager.h"
#include "platform/windows/ShellIntegration.h"

#include "platform/windows/IconProviders.h"
int main(int argc,char **argv) {
    QQuickWindow::setDefaultAlphaBuffer(true);
    QApplication app(argc,argv);
    QCoreApplication::setOrganizationName("FluxBar");
    QCoreApplication::setApplicationName("FluxBar");
    QCoreApplication::setApplicationVersion("0.0.7");
    QApplication::setWindowIcon(QIcon(":/qt/qml/FluxBar/assets/fluxbar.svg"));
    QApplication::setQuitOnLastWindowClosed(false);
    QQuickStyle::setStyle("Basic");
    const bool smoke=app.arguments().contains("--smoke-test");
    QString config,captureDir,desktopFile,shellMode,shellFile,smokeKind;
    for(int i=1;i+1<argc;++i) {
        if(QString::fromLocal8Bit(argv[i])=="--config") config=QString::fromLocal8Bit(argv[i+1]);
        if(QString::fromLocal8Bit(argv[i])=="--capture-dir") captureDir=QString::fromLocal8Bit(argv[i+1]);
        if(QString::fromLocal8Bit(argv[i])=="--desktop-state") desktopFile=QString::fromLocal8Bit(argv[i+1]);
        if(QString::fromLocal8Bit(argv[i])=="--shell-probe") shellMode=QString::fromLocal8Bit(argv[i+1]);
        if(QString::fromLocal8Bit(argv[i])=="--probe-report") shellFile=QString::fromLocal8Bit(argv[i+1]);
        if(QString::fromLocal8Bit(argv[i])=="--smoke-kind") smokeKind=QString::fromLocal8Bit(argv[i+1]);
    }
    std::unique_ptr<QTemporaryDir> smokeDirectory;
    if(smoke){smokeDirectory=std::make_unique<QTemporaryDir>();if(!smokeDirectory->isValid())return 1;if(config.isEmpty())config=smokeDirectory->filePath("settings.json");}
    const QString data=QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
    QDir().mkpath(data);
    if(!desktopFile.isEmpty()) {
        auto snapshot=WindowSystem::desktopSnapshot(); snapshot["dpr"]=QGuiApplication::primaryScreen()->devicePixelRatio();
        QSaveFile report(desktopFile); if(!report.open(QIODevice::WriteOnly)) return 8;
        report.write(QJsonDocument::fromVariant(snapshot).toJson()); return report.commit()?0:8;
    }
    const auto journal=data+"/active-recovery.json";
    if(app.arguments().contains("--restore-taskbar")) return RecoveryManager::restoreJournal(journal)?0:5;
    QLockFile lock(data+"/fluxbar.lock");
    if(!smoke && !lock.tryLock(100)) {qWarning("FluxBar is already running"); return 2;}
    if(!smoke && !RecoveryManager::restoreJournal(journal)) {qWarning("Cannot restore the previous taskbar session"); return 5;}
    SettingsManager settings(config);
    PluginManager plugins(&settings,smoke?smokeDirectory->filePath("plugins"):QString{});
    WidgetManager widgets(&settings);
    auto widgetEngine=widgets.engine();
    plugins.attachEngine(widgetEngine);
    ThemeManager theme(&settings);
    HardwareMonitor hardware;
    ClockService clock;
    AmbientService ambient;
    LauncherService launcher(&settings);
    SystemWidgets systemWidgets;
    MediaService media;
    CodexAdapter codex;
    ProductivityService productivity(smoke?smokeDirectory->filePath("productivity.json"):QString{},nullptr,!smoke);
    ResourceMonitorService resourceMonitor;
    NativeControlsService nativeControls;
    OnlineWidgetService onlineWidgets(smoke?smokeDirectory->filePath("online"):QString{},!smoke);
    QObject::connect(&systemWidgets,&SystemWidgets::changed,&resourceMonitor,[&]{resourceMonitor.setGpuData(systemWidgets.gpu());});
    WindowManager windows(&launcher,&settings);
    ShellIntegration shellIntegration(&settings);
    RecoveryManager recovery(smoke ? data+"/smoke-recovery-unused.json" : journal);
    QObject::connect(&shellIntegration,&ShellIntegration::replacementPrepared,&recovery,&RecoveryManager::enableReplacement);
    QObject::connect(&recovery,&RecoveryManager::replacementReady,&shellIntegration,&ShellIntegration::prepareReplacement);
    QObject::connect(&recovery,&RecoveryManager::changed,&shellIntegration,[&]{if(!recovery.active()&&!recovery.busy())shellIntegration.endReplacement();});
    const bool safe=smoke || app.arguments().contains("--safe-mode"); recovery.setSafeMode(safe);
    SettingsWindowController settingsWindows;
    SettingsWindowController studioWindows;
    SmartProfileManager profiles(&settings,widgetEngine);
    DesktopWidgetController desktopWidgets(&settings,widgetEngine);
    desktopWidgets.setSafeMode(safe);
    QObject::connect(&windows,&WindowManager::changed,&desktopWidgets,&DesktopWidgetController::relayer);
    PanelLayout panelLayout;DynamicIslandController island(&settings);island.setSafeMode(safe);
    IslandEventRouter islandEvents;
    QObject::connect(&islandEvents,&IslandEventRouter::eventReady,&island,&DynamicIslandController::presentEvent);
    QObject::connect(&productivity,&ProductivityService::eventReady,&island,[&](QVariantMap event){
        if(event["kind"]=="timer-finished")event["title"]=settings.language()=="ru"?QStringLiteral("Таймер завершён"):QStringLiteral("Timer finished");
        else if(event["kind"]=="task-reminder")event["title"]=event["text"].toString();
        island.presentEvent(event);
    });
    QObject::connect(&app,&QCoreApplication::aboutToQuit,&island,&DynamicIslandController::release);
    QObject::connect(&windows,&WindowManager::changed,&island,[&]{island.setFullscreen(windows.fullscreen());island.setDesktop(windows.desktop());});island.setFullscreen(windows.fullscreen());island.setDesktop(windows.desktop());
    PanelController panel(&settings);
    panel.setSafeMode(safe);
    QObject::connect(&recovery,&RecoveryManager::changed,&panel,[&]{panel.setReplacementActive(recovery.active());});
    QObject::connect(&app,&QCoreApplication::aboutToQuit,&panel,&PanelController::release);
    QObject::connect(&app,&QCoreApplication::aboutToQuit,&recovery,&RecoveryManager::restore);
    QTimer shellCheck; shellCheck.setInterval(1000); QObject::connect(&shellCheck,&QTimer::timeout,&recovery,&RecoveryManager::checkExplorer);
    QObject::connect(&recovery,&RecoveryManager::changed,&shellCheck,[&]{if(recovery.active()) shellCheck.start(); else shellCheck.stop();});
    auto configure=[&]{
        hardware.configure(widgetEngine->requested("cpu"),widgetEngine->requested("ram"));
        clock.configure(widgets.clockRequested(),settings.language());
        int sources=((widgetEngine->requested("gpu")||widgetEngine->requested("thermal"))?SystemSampler::Gpu:0)|(widgetEngine->requested("network")?SystemSampler::Network:0)|((widgetEngine->requested("battery")||widgetEngine->requested("power")||profiles.requiresBattery())?SystemSampler::Battery:0)|(widgetEngine->requested("happ")?SystemSampler::Happ:0);
        systemWidgets.configure(sources,settings.networkInterface());
        QStringList sessions;for(const auto &value:widgetEngine->instances()){const auto row=value.toMap();if(widgetEngine->instanceRequested(row["instanceId"].toString())&&row["typeId"]=="music")sessions.append(row["settings"].toMap()["session"].toString());}sessions.removeDuplicates();
        media.configureSessions(sessions);media.configure(widgets.musicRequested());codex.configure(widgetEngine->requested("codex"),settings.codexPath());recovery.setLanguage(settings.language());
        ambient.configure(widgetEngine->requested("weather"),widgetEngine->requested("screen"),settings.weatherPlace());
        QVariantList activeInstances,personalInstances;
        for(const auto &value:widgetEngine->instances()){
            const auto row=value.toMap();if(!row["enabled"].toBool())continue;
            const auto type=row["typeId"].toString();
            if(widgetEngine->instanceRequested(row["instanceId"].toString()))activeInstances.append(value);
            // Running user timers remain enabled in the background. Clipboard
            // privacy is the union of enabled policies while any view requests it.
            if(widgetEngine->instanceRequested(row["instanceId"].toString())||type=="focus"||(type=="clipboard"&&widgetEngine->requested(type)))personalInstances.append(value);
        }
        if(profiles.requiresProcesses())activeInstances.append(QVariantMap{{"instanceId","policy:profiles/process"},{"typeId","process"},{"enabled",true},{"refreshMs",5000},{"settings",QVariantMap{{"sort","cpu"},{"limit",50}}}});
        islandEvents.configure(activeInstances,settings.language());
        productivity.configure(personalInstances);resourceMonitor.configure(activeInstances);
        nativeControls.configure(activeInstances);onlineWidgets.configure(activeInstances);
        plugins.configure(activeInstances);
    };
    QObject::connect(widgetEngine,&WidgetEngine::changed,&app,configure); configure();
    QObject::connect(&widgets,&WidgetManager::changed,&app,configure);
    auto resourceEvents=[&]{for(const auto &value:widgetEngine->instances()){
        const auto row=value.toMap();const auto type=row["typeId"].toString();
        if(type=="thermal"||type=="storage")islandEvents.observe(row["instanceId"].toString(),resourceMonitor.dataFor(type,row["settings"].toMap(),row["instanceId"].toString()));
    }};
    auto githubEvents=[&]{for(const auto &value:widgetEngine->instances()){
        const auto row=value.toMap();if(row["typeId"]=="github")islandEvents.observe(row["instanceId"].toString(),onlineWidgets.dataFor("github",row["settings"].toMap(),row["instanceId"].toString()));
    }};
    QObject::connect(&resourceMonitor,&ResourceMonitorService::changed,&islandEvents,resourceEvents);
    QObject::connect(&onlineWidgets,&OnlineWidgetService::changed,&islandEvents,githubEvents);
    auto powerPolicy=[&]{int interval=3600000;for(const auto &id:QStringList{"gpu","thermal","network","battery","power","happ"})if(widgetEngine->requested(id))interval=qMin(interval,widgetEngine->interval(id));if(profiles.requiresBattery())interval=qMin(interval,5000);systemWidgets.setPollInterval(qMax(theme.lowPower()?5000:1000,interval));media.setPollInterval(qMax(theme.lowPower()?5000:1000,widgetEngine->interval("music")));hardware.setPollInterval(qMax(theme.lowPower()?5000:1000,qMin(widgetEngine->interval("cpu"),widgetEngine->interval("ram"))));codex.setPollInterval(widgetEngine->interval("codex"));ambient.setPollIntervals(widgetEngine->interval("weather"),widgetEngine->interval("screen"));};
    QObject::connect(&theme,&ThemeManager::changed,&app,powerPolicy);QObject::connect(widgetEngine,&WidgetEngine::changed,&app,powerPolicy);powerPolicy();
    QObject::connect(&profiles,&SmartProfileManager::changed,&profiles,[configure,powerPolicy]{configure();powerPolicy();});
    auto profileContext=[&]{
        const auto battery=systemWidgets.battery();const int ac=battery.value("ac",-1).toInt();
        const auto batteryState=battery["state"].toString();
        const bool observedPower=(ac==0||ac==1)&&(batteryState=="ready"||batteryState=="notPresent"||batteryState=="unavailable");
        QVariantList applications;
        for(const auto &value:windows.applications()){
            const auto row=value.toMap();if(!row["running"].toBool())continue;
            applications.append(QVariantMap{{"key",row["key"]},{"path",row["path"]},{"running",true},{"active",row["active"]}});
        }
        const auto processes=resourceMonitor.snapshot()["process"].toMap();
        if(profiles.requiresProcesses()){
            for(const auto &path:processes["runningPaths"].toStringList())applications.append(QVariantMap{{"key",path},{"path",path},{"running",true},{"active",false}});
            for(const auto &name:processes["runningNames"].toStringList())applications.append(QVariantMap{{"key",name},{"path",name},{"running",true},{"active",false}});
        }
        std::sort(applications.begin(),applications.end(),[](const auto &a,const auto &b){return a.toMap()["key"].toString()<b.toMap()["key"].toString();});
        const auto time=QTime::currentTime();
        QVariantMap profileData{{"applications",applications},{"fullscreen",windows.fullscreen()},
            {"power",observedPower?(ac==1?"ac":"battery"):"unknown"},
            {"batteryPercent",batteryState=="ready"?battery.value("percent",-1):QVariant(-1)},
            {"minuteOfDay",time.hour()*60+time.minute()},
            {"processesKnown",!profiles.requiresProcesses()||processes["metadataComplete"].toBool()},
            {"additionalMonitor",QGuiApplication::screens().size()>1}};
        if(batteryState=="ready"||batteryState=="notPresent")profileData["batteryPresent"]=battery["present"];
        profiles.setContext(profileData);
    };
    QObject::connect(&windows,&WindowManager::changed,&profiles,profileContext);
    QObject::connect(&systemWidgets,&SystemWidgets::changed,&profiles,profileContext);
    QObject::connect(&resourceMonitor,&ResourceMonitorService::changed,&profiles,profileContext);
    QObject::connect(&app,&QGuiApplication::screenAdded,&profiles,[profileContext](QScreen *){profileContext();});
    QObject::connect(&app,&QGuiApplication::screenRemoved,&profiles,[profileContext](QScreen *){profileContext();});
    profileContext();
    auto profileEditorState=[&]{
        const auto settingsWindow=qobject_cast<QWindow *>(settingsWindows.window());
        const auto studioWindow=qobject_cast<QWindow *>(studioWindows.window());
        profiles.setEditorActive((settingsWindow&&settingsWindow->isActive())||(studioWindow&&studioWindow->isActive()));
    };
    QSet<QWindow *> watchedEditors;
    auto watchProfileEditors=[&]{
        for(const auto controller:{&settingsWindows,&studioWindows}){
            const auto editor=qobject_cast<QWindow *>(controller->window());
            if(!editor||watchedEditors.contains(editor))continue;
            watchedEditors.insert(editor);
            QObject::connect(editor,&QWindow::activeChanged,&profiles,profileEditorState);
            QObject::connect(editor,&QObject::destroyed,&profiles,[&,editor]{watchedEditors.remove(editor);profileEditorState();});
        }
        profileEditorState();
    };
    QObject::connect(&settingsWindows,&SettingsWindowController::changed,&profiles,watchProfileEditors);
    QObject::connect(&studioWindows,&SettingsWindowController::changed,&profiles,watchProfileEditors);
    QObject::connect(&media,&MediaService::changed,&island,[&,previous=QString{}]() mutable {
        const auto data=media.data();const auto key=data["trackKey"].toString();
        if(data["state"]=="ready"&&!previous.isEmpty()&&key!=previous)island.presentEvent({{"id","track:"+key},{"kind","music-track"},{"priority",0},{"title",data["title"]},{"source","music"}});
        previous=data["state"]=="ready"?key:QString{};
    });
    QObject::connect(&systemWidgets,&SystemWidgets::changed,&island,[&,lastAc=-1,lastPercent=-1.0]() mutable {
        const auto b=systemWidgets.battery();if((!widgetEngine->requested("battery")&&!widgetEngine->requested("power"))||b["state"]!="ready")return;
        const int ac=b.value("ac",-1).toInt();const double percent=b.value("percent",-1).toDouble();const bool ru=settings.language()=="ru";
        if(lastAc>=0&&(ac==0||ac==1)&&lastAc!=ac)island.presentEvent({{"id",QString("power:%1").arg(ac)},{"kind","power-change"},{"source","power"},{"priority",1},{"title",ac==1?(ru?"Подключено питание":"Power connected"):(ru?"Питание от батареи":"On battery power")}});
        if(percent>=0&&percent<=15&&(lastPercent>15||lastPercent<0))island.presentEvent({{"id","battery-low"},{"kind","battery-low"},{"source","battery"},{"priority",3},{"title",(ru?"Низкий заряд · ":"Low battery · ")+QString::number(qRound(percent))+"%"}});
        lastAc=ac;lastPercent=percent;
    });
    QObject::connect(&codex,&CodexAdapter::changed,&island,[&,previous=-1.0,reset=-1.0]() mutable {
        if(codex.state()!="ready"){previous=-1;return;}const auto now=codex.primaryRemaining();const bool ru=settings.language()=="ru";
        if(now>=0&&now<=10&&(previous<0||previous>10))island.presentEvent({{"id","codex-low"},{"kind","codex-low"},{"source","codex"},{"priority",2},{"title",(ru?"Codex · осталось ":"Codex · remaining ")+QString::number(qRound(now))+"%"}});
        if(previous>=0&&now>previous&&codex.primaryReset()>reset)island.presentEvent({{"id","codex-reset"},{"kind","codex-reset"},{"source","codex"},{"priority",1},{"title",ru?"Лимит Codex восстановлен":"Codex limit restored"}});
        previous=now;reset=codex.primaryReset();
    });
    QObject::connect(&systemWidgets,&SystemWidgets::changed,&island,[&,previous=-1]()mutable{
        const auto data=systemWidgets.happ();if(data["state"]=="disabled"||!data.contains("running")){previous=-1;return;}
        const int running=data["running"].toBool()?1:0;const bool ru=settings.language()=="ru";
        if(previous>=0&&previous!=running)island.presentEvent({{"id",QString("happ-client-%1").arg(running)},{"kind",running?"happ-client-started":"happ-client-stopped"},{"priority",0},{"source","happ-client"},{"title",running?(ru?"Клиент Happ запущен":"Happ client started"):(ru?"Клиент Happ закрыт":"Happ client closed")}});
        previous=running;
    });
    ConfigurationHistory configurationHistory(&settings);
    QQmlApplicationEngine engine;
    engine.addImageProvider("appicon",new AppIcons);
    engine.addImageProvider("windowicon",new WindowIcons);
    auto context=engine.rootContext();
    context->setContextProperty("settings",&settings); context->setContextProperty("widgetManager",&widgets);
    context->setContextProperty("widgetEngine",widgetEngine);
    context->setContextProperty("theme",&theme); context->setContextProperty("hardware",&hardware);
    context->setContextProperty("clockService",&clock); context->setContextProperty("launcher",&launcher);
    context->setContextProperty("ambientService",&ambient);
    context->setContextProperty("panelController",&panel);
    context->setContextProperty("panelLayout",&panelLayout);context->setContextProperty("islandController",&island);
    context->setContextProperty("settingsWindowController",&settingsWindows);
    context->setContextProperty("studioWindowController",&studioWindows);
    context->setContextProperty("desktopWidgetController",&desktopWidgets);
    context->setContextProperty("configurationHistory",&configurationHistory);
    context->setContextProperty("profileManager",&profiles);
    context->setContextProperty("pluginManager",&plugins);
    context->setContextProperty("windowManager",&windows);
    context->setContextProperty("shellIntegration",&shellIntegration);
    context->setContextProperty("recovery",&recovery);
    context->setContextProperty("systemWidgets",&systemWidgets);
    context->setContextProperty("mediaService",&media);
    context->setContextProperty("codex",&codex);
    context->setContextProperty("productivityService",&productivity);
    context->setContextProperty("resourceMonitorService",&resourceMonitor);
    context->setContextProperty("nativeControlsService",&nativeControls);
    context->setContextProperty("onlineWidgetService",&onlineWidgets);
    bool qmlWarning=false;
    QObject::connect(&engine,&QQmlEngine::warnings,&app,[&](const QList<QQmlError> &){qmlWarning=true;});
    engine.loadFromModule("FluxBar","Main");
    if(engine.rootObjects().isEmpty()) return 1;
    auto window=qobject_cast<QQuickWindow *>(engine.rootObjects().first());
    if(!window) return 1;
    panel.attach(window);
    const bool launchReplacement=!safe&&!app.arguments().contains("--independent")&&
        (settings.replaceOnLaunch()||app.arguments().contains("--replace-taskbar"));
    if(launchReplacement)QTimer::singleShot(100,&recovery,&RecoveryManager::requestReplacement);
    struct FrameStats {QElapsedTimer clock;QList<double> intervals;qint64 previous=0;int frames=0;};
    auto frames=std::make_shared<FrameStats>();
    if(smoke&&!captureDir.isEmpty()) if(auto islandWindow=window->findChild<QQuickWindow *>("dynamicIslandWindow")) {
        frames->clock.start();QObject::connect(islandWindow,&QQuickWindow::frameSwapped,&app,[frames]{const auto now=frames->clock.nsecsElapsed();if(frames->frames>0){const double ms=double(now-frames->previous)/1000000;if(ms>=1&&ms<100)frames->intervals.append(ms);}frames->previous=now;++frames->frames;},Qt::QueuedConnection);
    }
    if(!shellMode.isEmpty()) {
        if(shellFile.isEmpty() || !QStringList{"normal","crash","explorer","state"}.contains(shellMode)) return 9;
        settings.setAppBar(true);
        auto probe=std::make_shared<std::pair<bool,bool>>(false,false);
        auto stateExercised=std::make_shared<bool>(false);
        auto writeProbe=[&,stateExercised](const QString &phase){
            auto snapshot=WindowSystem::desktopSnapshot(); snapshot["phase"]=phase; snapshot["pid"]=double(QCoreApplication::applicationPid());
            snapshot["watchdogPid"]=double(recovery.watchdogPid()); snapshot["islandReservationActive"]=island.reservationActive();snapshot["replacementActive"]=recovery.active(); snapshot["appBarActive"]=panel.appBarActive(); const auto frame=panel.nativeGeometry();snapshot["panelTop"]=frame["top"];snapshot["panelBottom"]=frame["bottom"];snapshot["panelHeight"]=frame["bottom"].toInt()-frame["top"].toInt();
            snapshot["stateChangeExercised"]=*stateExercised;
            snapshot["modifiersReleased"]=WindowSystem::modifiersReleased();
            snapshot["qtModifiers"]=int(QGuiApplication::queryKeyboardModifiers());
            snapshot["shellInputError"]=windows.error();
            QSaveFile report(shellFile); if(report.open(QIODevice::WriteOnly)) {report.write(QJsonDocument::fromVariant(snapshot).toJson()); report.commit();}
        };
        QObject::connect(&recovery,&RecoveryManager::changed,&app,[&,probe,writeProbe,stateExercised]{
            if(!launchReplacement && recovery.validated() && !recovery.active() && !probe->first && !recovery.busy()) {probe->first=true; recovery.enableReplacement();}
            else if(recovery.active() && !probe->second) {
                probe->second=true;
                if(shellMode=="state"){
                    QTimer::singleShot(500,&app,[stateExercised]{auto records=WindowSystem::taskbars();for(int i=0;i<records.size();++i){auto record=records[i].toObject();record["visible"]=false;if(record.contains("taskbarState"))record["taskbarState"]=0;records[i]=record;}WindowSystem::restoreCaptured(records);for(const auto &value:WindowSystem::taskbars())if(value.toObject().contains("taskbarState")&&value.toObject()["taskbarState"].toInt()==0)*stateExercised=true;});
                    QTimer::singleShot(800,&windows,&WindowManager::showDesktop);QTimer::singleShot(1200,&windows,&WindowManager::showDesktop);
                    QTimer::singleShot(2200,&app,[writeProbe]{writeProbe("active");});QTimer::singleShot(3000,&app,&QCoreApplication::quit);
                }else QTimer::singleShot(800,&app,[writeProbe]{writeProbe("active");});
                if(shellMode=="normal") QTimer::singleShot(1500,&app,&QCoreApplication::quit);
            } else if(probe->second && !recovery.active() && shellMode=="explorer") {
                auto finish=new QTimer(&app);finish->setInterval(100);
                QObject::connect(finish,&QTimer::timeout,&app,[&,writeProbe,finish]{if(panel.appBarActive() && !WindowSystem::taskbars().isEmpty()) {finish->stop();writeProbe("restored");app.quit();}});finish->start();
            }
        });
        QTimer::singleShot(25000,&app,[&]{recovery.restore(); app.exit(10);});
        if(!launchReplacement)QTimer::singleShot(100,&recovery,&RecoveryManager::validate);
    }
    QSystemTrayIcon tray(QIcon(":/qt/qml/FluxBar/assets/fluxbar.svg"));
    QMenu menu;
    auto settingsAction=menu.addAction("",[&]{QMetaObject::invokeMethod(window,"openSettings");});
    menu.addAction("FluxBar Studio",[&]{QMetaObject::invokeMethod(window,"openStudio");});
    auto showAction=menu.addAction("",[&]{window->show();});
    auto restoreAction=menu.addAction("",&recovery,&RecoveryManager::restore);
    menu.addSeparator();
    auto exitAction=menu.addAction("",&app,&QCoreApplication::quit);
    auto translateTray=[&]{const bool ru=settings.language()=="ru"; settingsAction->setText(ru?"Настройки FluxBar":"FluxBar settings"); showAction->setText(ru?"Показать панель":"Show panel"); restoreAction->setText(ru?"Вернуть панель Windows":"Restore Windows taskbar"); exitAction->setText(ru?"Выход":"Exit");};
    QObject::connect(&settings,&SettingsManager::changed,&app,translateTray); translateTray();
    tray.setContextMenu(&menu); tray.setToolTip({});
    if(!smoke) tray.show();
    if(app.arguments().contains("--settings"))
        QTimer::singleShot(400,[&]{QMetaObject::invokeMethod(window,"openSettings");});
    if(app.arguments().contains("--studio"))
        QTimer::singleShot(400,[&]{QMetaObject::invokeMethod(window,"openStudio");});
    if(!safe&&settings.islandEnabled()&&settings.islandWidgets()["weather"].toBool()&&!settings.weatherOnboardingDone()&&settings.weatherPlace().isEmpty())
        QTimer::singleShot(650,[&]{settingsWindows.open();if(settingsWindows.window())settingsWindows.window()->setProperty("section",3);});
    if(smoke) {
        QTimer::singleShot(500,[&]{QMetaObject::invokeMethod(window,"smokeExercise");if(app.arguments().contains("--smoke-island-expanded")) QMetaObject::invokeMethod(window,"smokeExpandIsland"); if(!smokeKind.isEmpty()) QMetaObject::invokeMethod(window,"showDetails",Q_ARG(QVariant,smokeKind)); if(app.arguments().contains("--smoke-scroll")) QMetaObject::invokeMethod(window,"smokeScroll");});
        QTimer::singleShot(4500,[&]{
            const bool metrics=hardware.cpuState()==(widgetEngine->requested("cpu")?"ready":"disabled") && hardware.ramState()==(widgetEngine->requested("ram")?"ready":"disabled");
            bool captured=true;
            if(!captureDir.isEmpty()) {
                QDir().mkpath(captureDir);
                captured=window->grabWindow().save(captureDir+"/panel.png");
                for(auto top:QGuiApplication::topLevelWindows()) {
                    auto w=qobject_cast<QQuickWindow *>(top); if(!w) continue;
                    if(w->isVisible() && w->objectName()=="dynamicIslandWindow") w->grabWindow().save(captureDir+"/island.png");
                    if(w->isVisible() && w->objectName()=="overflowWindow") w->grabWindow().save(captureDir+"/overflow.png");
                    if(w->isVisible() && w->objectName()=="settingsWindow") w->grabWindow().save(captureDir+"/settings.png");
                    if(w->isVisible() && w->objectName()=="detailsWindow") w->grabWindow().save(captureDir+"/details.png");
                }
                const auto screen=window->screen(); auto state=WindowSystem::desktopSnapshot();
                state["dpr"]=window->devicePixelRatio(); state["width"]=window->width(); state["height"]=window->height();
                state["screenWidth"]=screen->geometry().width(); state["contentLimit"]=panel.availableWidth(); state["maskRects"]=window->mask().rectCount();
                state["bottomMargin"]=settings.bottomMargin(); state["monitorBottomGap"]=screen->geometry().y()+screen->geometry().height()-window->y()-window->height();
                const auto frame=panel.nativeGeometry();state["nativeBottomGap"]=frame.isEmpty()?-1:frame["monitorBottom"].toInt()-frame["bottom"].toInt();
                state["overflowWidgets"]=window->property("overflowWidgetCount").toInt();state["overflowApps"]=window->property("overflowAppCount").toInt();state["startCenter"]=window->property("startCenter").toDouble();state["layoutHealthy"]=window->property("layoutHealthy").toBool();
                auto intervals=frames->intervals;std::sort(intervals.begin(),intervals.end());state["islandFrames"]=frames->frames;state["activeFrameSamples"]=intervals.size();if(!intervals.isEmpty()){state["activeFrameMedianMs"]=intervals[intervals.size()/2];state["activeFrameP95Ms"]=intervals[qMin(intervals.size()-1,qRound(intervals.size()*0.95))];}
                QSaveFile report(captureDir+"/layout.json"); if(report.open(QIODevice::WriteOnly)) {report.write(QJsonDocument::fromVariant(state).toJson()); report.commit();}
            }
            qInfo("FLUXBAR_SMOKE qml=%s metrics=%s",qmlWarning?"warning":"clean",metrics?"ready":"unavailable");
            app.exit(qmlWarning || !metrics || !captured ? 3:0);
        });
    }
    return app.exec();
}

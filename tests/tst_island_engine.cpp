#include <QtTest>
#include <QFile>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QQuickWindow>
#include <QQuickItem>
#include <QQuickStyle>
#include <QScreen>
#include <QSignalSpy>
#include <QTemporaryDir>
#include "core/ConfigurationHistory.h"
#include "core/SmartProfileManager.h"
#include "widgets/WidgetManager.h"
#include "platform/windows/DynamicIslandController.h"

namespace {
struct Fixture {
    QTemporaryDir directory;QString path=directory.filePath("settings.json");
    SettingsManager settings{path};WidgetManager widgets{&settings};
    WidgetEngine *engine=widgets.engine();ConfigurationHistory history{&settings};
};
QByteArray bytes(const QString &path){QFile file(path);return file.open(QIODevice::ReadOnly)?file.readAll():QByteArray{};}
QJsonObject row(const QString &id,const QString &type,const QString &zone){return WidgetEngine::createInstance(type,zone,0,id);}
bool configure(WidgetEngine *engine,const QJsonArray &rows){return engine->applyConfiguration({{"version",1},{"instances",rows}});}
QJsonObject legacyGeometry(QJsonObject config){auto rows=config["instances"].toArray();for(int i=0;i<rows.size();++i){auto item=rows[i].toObject();
    if(QStringList{"island:codex","island:happ","island:screen","island:weather","island:hover-weather","island:hover-screen"}.contains(item["instanceId"].toString())){
        item["format"]="expanded";item["width"]=320;item["height"]=240;rows[i]=item;}}
    config["instances"]=rows;return config;}
QVariantMap fixtureEvent(const QString &id,const QString &kind){return {{"id",id},{"kind",kind},{"title","Fixture event"},{"ttl",1500}};}
}
class IslandEngineTests:public QObject {
    Q_OBJECT
private slots:
    void initTestCase(){QQuickStyle::setStyle("Basic");QQuickWindow::setDefaultAlphaBuffer(true);}
    void freshMigrationDoesNotManufactureAnAbsentProfileSection(){
        Fixture f;QVERIFY(!f.settings.document().contains("smartProfiles"));
        SmartProfileManager profiles(&f.settings,f.engine);
        QVERIFY2(profiles.errorDetails().isEmpty(),qPrintable(profiles.errorDetails()));
        QCOMPARE(profiles.profiles().size(),5);QCOMPARE(profiles.activeProfileId(),QString("default:everyday"));
    }
    void detailsLeaseChangesDemandWithoutModelsHistoryOrDisabledBypass(){
        Fixture f;f.settings.setVisual("islandContext",false);QVERIFY(configure(f.engine,{row("cpu-detail","cpu","island.expanded")}));
        f.widgets.setIslandViewState(true,false,false,false,true);QVERIFY(!f.engine->requested("cpu"));
        const auto config=f.engine->configuration();const auto saved=bytes(f.path);const auto undo=f.history.undoCount();
        QSignalSpy writes(&f.settings,&SettingsManager::changed),models(f.engine,&WidgetEngine::instancesChanged),demands(f.engine,&WidgetEngine::demandsChanged);
        QVERIFY(f.engine->setInstanceViewActive("cpu-detail",true));QVERIFY(f.engine->requested("cpu"));QCOMPARE(demands.count(),1);
        QVERIFY(f.engine->setInstanceViewActive("cpu-detail",true));QCOMPARE(demands.count(),1);
        QVERIFY(f.engine->beginEditorChange("cpu-detail"));QVERIFY(f.engine->previewInstance("cpu-detail",{{"width",336}}));
        f.widgets.setIslandViewState(false,false,false,false,false);QVERIFY(f.engine->interactiveChange());f.engine->cancelInteractiveChange();
        QVERIFY(f.engine->setInstanceViewActive("cpu-detail",false));QVERIFY(!f.engine->requested("cpu"));
        QCOMPARE(writes.count(),0);QCOMPARE(f.history.undoCount(),undo);QCOMPARE(bytes(f.path),saved);QCOMPARE(f.engine->configuration(),config);
        // Model changes above come only from the deliberately exercised editor preview.
        models.clear();QVERIFY(f.engine->setInstanceViewActive("cpu-detail",true));QCOMPARE(models.count(),0);
        QVERIFY(f.engine->updateInstance("cpu-detail",{{"enabled",false}}));QVERIFY(!f.engine->requested("cpu"));
        QVERIFY(f.engine->setInstanceViewActive("cpu-detail",false));QVERIFY(!f.engine->setInstanceViewActive("missing",true));
    }
    void visibleZonesAndIndependentSemanticConsumersShareRealSources(){
        Fixture f;f.settings.setVisual("islandContext",false);
        QVERIFY(configure(f.engine,{row("weather-hover","weather","island.hover"),row("cpu-card","cpu","island.expanded"),
            row("screen-card","screen","island.expanded"),row("music-card","music","island.expanded"),row("calendar-card","calendar","island.expanded")}));
        f.widgets.setIslandViewState(true,false,false,false,true);
        QVERIFY(!f.engine->requested("weather"));QVERIFY(!f.engine->requested("cpu"));QVERIFY(f.engine->requested("screen"));QVERIFY(f.widgets.musicRequested());QVERIFY(f.widgets.clockRequested());
        f.widgets.setIslandViewState(true,true,false,false,true);QVERIFY(f.engine->requested("weather"));
        f.widgets.setIslandViewState(true,false,true,false,true);QVERIFY(!f.engine->requested("weather"));QVERIFY(f.engine->requested("cpu"));
        f.widgets.setIslandViewState(true,false,false,true,true);QVERIFY(f.engine->requested("calendar"));QVERIFY(!f.engine->requested("cpu"));
        f.widgets.setIslandViewState(false,false,false,false,false);QVERIFY(!f.widgets.clockRequested());QVERIFY(f.widgets.musicRequested());QVERIFY(f.engine->requested("screen"));
        QVERIFY(f.engine->setInstanceViewActive("music-card",true));QVERIFY(f.engine->setInstanceViewActive("music-card",false));QVERIFY(f.widgets.musicRequested());
        QVERIFY(f.engine->updateInstance("music-card",{{"enabled",false}}));QVERIFY(!f.widgets.musicRequested());
        QVERIFY(f.engine->updateInstance("screen-card",{{"enabled",false}}));QVERIFY(!f.engine->requested("screen"));
        f.settings.setIslandEnabled(false);QVERIFY(!f.widgets.clockRequested());QVERIFY(!f.widgets.musicRequested());
    }
    void eventPoliciesKeepOnlyEnabledSemanticConsumersAndOptedInGithub(){
        Fixture f;
        auto github=row("github-events","github","island.expanded");auto options=github["settings"].toObject();options["includeNotifications"]=false;github["settings"]=options;
        QVERIFY(configure(f.engine,{row("codex-events","codex","island.expanded"),row("happ-events","happ","island.expanded"),
            row("battery-events","battery","island.expanded"),row("thermal-events","thermal","island.expanded"),row("disk-events","storage","island.expanded"),github}));
        f.widgets.setIslandViewState(false,false,false,false,false);
        QVERIFY(f.engine->requested("codex"));QVERIFY(f.engine->requested("happ"));QVERIFY(f.engine->requested("thermal"));QVERIFY(f.engine->requested("storage"));QVERIFY(!f.engine->requested("github"));
        QVERIFY(f.settings.setIslandEventPolicy("codex-reset",{{"enabled",false}}));QVERIFY(f.engine->requested("codex"));
        QVERIFY(f.settings.setIslandEventPolicy("codex-low",{{"enabled",false}}));QVERIFY(!f.engine->requested("codex"));
        options["includeNotifications"]=true;QVERIFY(f.engine->updateInstance("github-events",{{"settings",options.toVariantMap()}}));QVERIFY(f.engine->requested("github"));
        QVERIFY(f.settings.setIslandEventPolicy("github-notification",{{"enabled",false}}));QVERIFY(!f.engine->requested("github"));
        QVERIFY(f.engine->updateInstance("thermal-events",{{"enabled",false}}));QVERIFY(!f.engine->requested("thermal"));
        f.settings.setVisual("islandContext",false);QVERIFY(!f.engine->requested("happ"));QVERIFY(!f.engine->requested("battery"));QVERIFY(!f.engine->requested("storage"));
        f.widgets.setIslandViewState(true,false,true,false,true);QVERIFY(f.engine->requested("storage")); // Actual view is independent of notification permission.
    }
    void policiesAreAtomicBoundedAndFilterBeforeDedupAndQueue(){
        Fixture f;DynamicIslandController island(&f.settings);island.setSafeMode(true);island.setExternalMouseMonitoring(false);
        const auto before=f.settings.document();QVERIFY(!f.settings.setIslandEventPolicy("happ-connected",{{"enabled",true}}));
        QVERIFY(!f.settings.setIslandEventPolicy("codex-low",{{"priority",11}}));QVERIFY(!f.settings.setIslandEventPolicy("codex-low",{{"enabled","true"}}));QCOMPARE(f.settings.document(),before);
        QVERIFY(f.settings.setIslandEventPolicy("codex-low",{{"enabled",false}}));island.presentEvent(fixtureEvent("same-id","codex-low"));QVERIFY(island.event().isEmpty());
        QVERIFY(f.settings.setIslandEventPolicy("codex-low",{{"enabled",true},{"priority",1}}));island.presentEvent(fixtureEvent("same-id","codex-low"));QCOMPARE(island.event()["kind"].toString(),QString("codex-low"));
        QVERIFY(f.settings.setIslandEventPolicy("github-notification",{{"priority",9}}));island.presentEvent(fixtureEvent("github-new","github-notification"));QCOMPARE(island.event()["priority"].toInt(),9);
        QVERIFY(f.settings.setIslandEventPolicy("github-notification",{{"enabled",false}}));QCOMPARE(island.event()["kind"].toString(),QString("codex-low"));
        QVERIFY(f.settings.setIslandEventPolicy("codex-low",{{"enabled",false}}));QVERIFY(island.event().isEmpty());
        island.presentEvent(fixtureEvent("unknown","vpn-connected"));QVERIFY(island.event().isEmpty());
        f.settings.setVisual("islandContext",false);island.presentEvent(fixtureEvent("blocked","battery-low"));QVERIFY(island.event().isEmpty());
        QCOMPARE(f.settings.islandEventKinds().size(),13);
    }
    void transientMenusKeepIslandOpenButTransparentTooltipsDoNot(){
        Fixture f;DynamicIslandController island(&f.settings);island.setSafeMode(true);island.setExternalMouseMonitoring(false);
        QQuickWindow window,menu,outside,tooltip;window.setFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowDoesNotAcceptFocus);window.setGeometry(120,0,320,58);window.show();island.attach(&window);
        menu.setFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowDoesNotAcceptFocus);menu.setGeometry(130,100,160,100);menu.setTransientParent(&window);menu.show();
        outside.setFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowDoesNotAcceptFocus);outside.setGeometry(350,150,160,100);outside.show();
        island.setExpanded(true);QVERIFY(island.expanded());QTest::mouseClick(&menu,Qt::LeftButton,Qt::NoModifier,QPoint(30,30));QVERIFY(island.expanded());
        menu.setTransientParent(nullptr);island.registerTransient(menu.contentItem());QTest::mouseClick(&menu,Qt::LeftButton,Qt::NoModifier,QPoint(30,30));QVERIFY(island.expanded());
        island.unregisterTransient(menu.contentItem());QTest::mouseClick(&outside,Qt::LeftButton,Qt::NoModifier,QPoint(30,30));QVERIFY(!island.expanded());
        tooltip.setFlags(Qt::ToolTip|Qt::FramelessWindowHint|Qt::WindowDoesNotAcceptFocus|Qt::WindowTransparentForInput);tooltip.setTransientParent(&window);tooltip.setGeometry(140,90,120,40);tooltip.show();
        island.setExpanded(true);QTest::mouseClick(&tooltip,Qt::LeftButton,Qt::NoModifier,QPoint(20,20));QVERIFY(!island.expanded());
    }
    void compactReservationUsesCommittedTargetNotMorphOrEvents(){
        Fixture f;DynamicIslandController island(&f.settings);island.setSafeMode(true);island.setExternalMouseMonitoring(false);
        QQuickWindow window;window.setFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowDoesNotAcceptFocus);window.resize(300,58);window.show();island.attach(&window);
        const auto available=window.screen()->availableGeometry();const auto saved=bytes(f.path);
        island.setCompactReservationHeight(72);QCOMPARE(island.compactReservationHeight(),72);
        for(int i=0;i<8;++i){window.resize(300+i*10,100+i*25);island.presentEvent(fixtureEvent(QString::number(i),"context"));}
        island.setExpanded(true);QCOMPARE(island.compactReservationHeight(),72);QVERIFY(!island.reservationActive());QCOMPARE(window.screen()->availableGeometry(),available);QCOMPARE(bytes(f.path),saved);
        island.setCompactReservationHeight(0);QCOMPARE(island.compactReservationHeight(),72);island.setCompactReservationHeight(90);QCOMPARE(island.compactReservationHeight(),90);
    }
    void migrationIsAtomicBackedUpIdempotentAndPreservesCustomGeometry(){
        QJsonObject old;
        {Fixture seed;SmartProfileManager profiles(&seed.settings,seed.engine);old=seed.settings.document();old.remove("islandEngineLayoutVersion");old["widgetEngine"]=legacyGeometry(old["widgetEngine"].toObject());
            auto section=old["smartProfiles"].toObject();auto profilesRows=section["profiles"].toArray();for(int i=0;i<profilesRows.size();++i){auto profile=profilesRows[i].toObject();auto payload=profile["payload"].toObject();payload["widgetEngine"]=legacyGeometry(payload["widgetEngine"].toObject());profile["payload"]=payload;profilesRows[i]=profile;}section["profiles"]=profilesRows;old["smartProfiles"]=section;}
        auto config=old["widgetEngine"].toObject();auto rows=config["instances"].toArray();for(int i=0;i<rows.size();++i){auto item=rows[i].toObject();if(item["instanceId"]=="island:happ"){item["format"]="custom";rows[i]=item;}}config["instances"]=rows;old["widgetEngine"]=config;
        QTemporaryDir directory;const auto path=directory.filePath("settings.json");const auto original=QJsonDocument(old).toJson();QFile file(path);QVERIFY(file.open(QIODevice::WriteOnly));QCOMPARE(file.write(original),qint64(original.size()));file.close();
        SettingsManager settings(path);QSignalSpy writes(&settings,&SettingsManager::changed);WidgetManager widgets(&settings);
        QCOMPARE(writes.count(),1);QCOMPARE(widgets.engine()->instance("island:codex")["width"].toInt(),176);QCOMPARE(widgets.engine()->instance("island:codex")["height"].toInt(),64);
        QCOMPARE(widgets.engine()->instance("island:hover-weather")["width"].toInt(),196);QCOMPARE(widgets.engine()->instance("island:hover-screen")["width"].toInt(),120);
        QCOMPARE(widgets.engine()->instance("island:happ")["format"].toString(),QString("custom"));QCOMPARE(widgets.engine()->instance("island:happ")["height"].toInt(),240);
        QCOMPARE(bytes(path+".island-engine-v1.backup"),original);QCOMPARE(settings.document()["islandEngineLayoutVersion"].toInt(),1);
        for(const auto &profile:settings.document()["smartProfiles"].toObject()["profiles"].toArray())for(const auto &widget:profile.toObject()["payload"].toObject()["widgetEngine"].toObject()["instances"].toArray())
            if(widget.toObject()["instanceId"]=="island:codex")QCOMPARE(widget.toObject()["width"].toInt(),176);
        const auto final=bytes(path);SettingsManager reloaded(path);WidgetManager again(&reloaded);QCOMPARE(bytes(path),final);
    }
    void oldProfileImportsNormalizeCardsAndKeepOptionalPolicyCompatible(){
        Fixture f;SmartProfileManager profiles(&f.settings,f.engine);
        QVERIFY2(profiles.errorDetails().isEmpty(),qPrintable(profiles.errorDetails()));
        auto exported=QJsonDocument::fromJson(profiles.exportProfile("default:everyday").toUtf8()).object();auto profile=exported["profile"].toObject();auto payload=profile["payload"].toObject();
        payload["widgetEngine"]=legacyGeometry(payload["widgetEngine"].toObject());payload.remove("islandEventPolicies");profile["payload"]=payload;exported["profile"]=profile;
        QVERIFY(f.settings.setIslandEventPolicy("codex-low",{{"enabled",false}}));const auto imported=profiles.importProfile(QString::fromUtf8(QJsonDocument(exported).toJson()));QVERIFY2(!imported.isEmpty(),qPrintable(profiles.errorDetails()));
        QVERIFY(profiles.applyProfile(imported));QCOMPARE(f.engine->instance("island:codex")["width"].toInt(),176);QVERIFY(!f.settings.islandEventPolicy("codex-low")["enabled"].toBool());QVERIFY(!profiles.modified());
        QVERIFY(profiles.saveCurrent(imported));const auto current=QJsonDocument::fromJson(profiles.exportProfile(imported).toUtf8()).object();QVERIFY(current["profile"].toObject()["payload"].toObject().contains("islandEventPolicies"));
    }
};
QTEST_MAIN(IslandEngineTests)
#include "tst_island_engine.moc"

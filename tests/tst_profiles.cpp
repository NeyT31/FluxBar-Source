#include <QtTest>
#include <QDir>
#include <QDateTime>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include "core/ConfigurationHistory.h"
#include "core/SmartProfileManager.h"
#include "storage/SettingsManager.h"
#include "widgets/WidgetEngine.h"

namespace {
struct Fixture {
    QTemporaryDir directory;
    QString path=directory.filePath("settings.json");
    SettingsManager settings{path};
    WidgetEngine engine{&settings};
    SmartProfileManager profiles{&settings,&engine};
    ConfigurationHistory history{&settings};
};
QByteArray bytes(const QString &path){QFile file(path);return file.open(QIODevice::ReadOnly)?file.readAll():QByteArray{};}
QVariantMap rule(const QString &profile,const QVariantMap &conditions,int priority=100,const QString &id={}){
    QVariantMap value{{"name","Fixture rule"},{"profileId",profile},{"enabled",true},{"priority",priority},{"conditions",conditions}};
    if(!id.isEmpty())value["id"]=id;return value;
}
QVariantMap context(){return {{"applications",QVariantList{QVariantMap{{"path","C:/Fixture/code.exe"},{"key","C:/Fixture/code.exe"},{"running",true},{"active",true}}}},{"processesKnown",true},
    {"fullscreen",true},{"power","battery"},{"batteryPercent",15},{"batteryPresent",true},{"minuteOfDay",1410},{"additionalMonitor",true}};}
}

class ProfileTests:public QObject {
    Q_OBJECT
private slots:
    void defaultsPreserveCurrentConfigurationAndNeverEnableCollectors(){
        QTemporaryDir directory;SettingsManager settings(directory.filePath("settings.json"));WidgetEngine engine(&settings);
        settings.setTheme("fluent");settings.setPanelHeight(52);settings.setOpacity(0.73);
        const auto clipboard=engine.add("clipboard","desktop");QVERIFY(!clipboard.isEmpty());QVERIFY(engine.updateInstance(clipboard,{{"enabled",false}}));
        const auto github=engine.add("github","bottom.right");QVERIFY(!github.isEmpty());QVERIFY(engine.updateInstance(github,{{"enabled",false}}));
        const auto before=settings.document(),configuration=engine.configuration();
        SmartProfileManager profiles(&settings,&engine);
        QCOMPARE(profiles.profiles().size(),5);QCOMPARE(profiles.activeProfileId(),QString("default:everyday"));QVERIFY(!profiles.modified());
        QVERIFY(!profiles.automaticEnabled());QVERIFY(!profiles.requiresBattery());QCOMPARE(engine.configuration(),configuration);
        auto after=settings.document();after.remove("smartProfiles");auto original=before;original.remove("smartProfiles");QCOMPARE(after,original);
        for(const auto &value:settings.document()["smartProfiles"].toObject()["profiles"].toArray())
            QCOMPARE(value.toObject()["payload"].toObject()["widgetEngine"].toObject(),configuration);
        QVERIFY(!engine.requested("clipboard"));QVERIFY(!engine.requested("github"));
        const auto first=profiles.profiles().first().toMap()["name"].toString();settings.setLanguage("en");QCOMPARE(profiles.profiles().first().toMap()["name"].toString(),QString("Everyday"));
        QVERIFY(!first.isEmpty());
    }
    void crudAndLocalFileRoundTripDoNotApplyImportedConfiguration(){
        Fixture f;const auto created=f.profiles.createProfile("Рабочий профиль");QVERIFY(!created.isEmpty());QCOMPARE(f.profiles.profiles().size(),6);
        QVERIFY(f.profiles.renameProfile(created,"<b>Plain profile</b>"));
        const auto copy=f.profiles.duplicateProfile(created);QVERIFY(!copy.isEmpty());QVERIFY(copy!=created);QCOMPARE(f.profiles.profiles().size(),7);
        const auto before=f.settings.document();const auto exported=f.profiles.exportProfile(created);QVERIFY(!exported.isEmpty());
        const auto imported=f.profiles.importProfile(exported);QVERIFY(!imported.isEmpty());QVERIFY(imported!=created);QCOMPARE(f.profiles.activeProfileId(),QString("default:everyday"));
        auto expected=before;expected["smartProfiles"]=f.settings.document()["smartProfiles"];QCOMPARE(f.settings.document(),expected);
        const auto path=f.directory.filePath("profile.json");QVERIFY(f.profiles.exportFile(created,QUrl::fromLocalFile(path)));
        QVERIFY(!f.profiles.importFile(QUrl::fromLocalFile(path)).isEmpty());
        QVERIFY(!f.profiles.exportFile(created,QUrl("https://example.invalid/profile.json")));
        QVERIFY(f.profiles.importFile(QUrl("https://example.invalid/profile.json")).isEmpty());
        QVERIFY(f.profiles.removeProfile(copy));QVERIFY(f.profiles.removeProfile(imported));
        QVERIFY(!f.profiles.renameProfile(created,QString(81,'x')));QVERIFY(!f.profiles.removeProfile("missing"));
    }
    void hotSwitchIsOneAtomicWriteAndPreservesProtectedRootAndHistory(){
        Fixture f;f.settings.setTheme("minimal");f.settings.setPanelHeight(64);QVERIFY(f.engine.updateInstance("legacy:cpu",{{"enabled",false}}));
        const auto target=f.profiles.createProfile("Quiet");QVERIFY(!target.isEmpty());
        f.settings.setTheme("fluent");f.settings.setPanelHeight(48);QVERIFY(f.engine.updateInstance("legacy:cpu",{{"enabled",true}}));
        auto current=f.settings.document();
        current["replaceOnLaunch"]=true;current["codexPath"]="C:/Fixture/private-codex.exe";current["autostart"]=true;
        current["recovery"]=QJsonObject{{"fixture",true}};current["plugins"]=QJsonObject{{"installed",QJsonArray{"fixture-plugin"}}};
        current["credentials"]=QJsonObject{{"fixture","local-only"}};current["permissions"]=QJsonObject{{"fixture",true}};
        current["weatherPlace"]=QJsonObject{{"name","Fixture city"}};QVERIFY(f.settings.commitDocument(current));
        const auto before=f.settings.document();const auto undo=f.history.undoCount();QSignalSpy changed(&f.settings,&SettingsManager::changed),demands(&f.engine,&WidgetEngine::demandsChanged);
        QVERIFY(f.profiles.applyProfile(target));QCOMPARE(changed.count(),1);QCOMPARE(f.history.undoCount(),undo+1);
        QCOMPARE(f.settings.theme(),QString("minimal"));QCOMPARE(f.settings.panelHeight(),64);QVERIFY(!f.engine.requested("cpu"));QCOMPARE(demands.count(),1);
        for(const auto &key:QStringList{"replaceOnLaunch","codexPath","autostart","recovery","plugins","credentials","permissions","weatherPlace"})QCOMPARE(f.settings.document()[key],before[key]);
        QVERIFY(f.profiles.manualOverride());QVERIFY(f.history.undo());QCOMPARE(f.settings.document(),before);QVERIFY(f.engine.requested("cpu"));
        QVERIFY(f.history.redo());QVERIFY(!f.engine.requested("cpu"));
        QVERIFY(f.profiles.removeProfile(target));QVERIFY(f.profiles.activeProfileId().isEmpty());QCOMPARE(f.settings.theme(),QString("minimal"));
    }
    void savingCurrentProfileTracksActualCommittedPresentation(){
        Fixture f;f.settings.setTheme("minimal");const auto id=f.profiles.createProfile("Edited profile");QVERIFY(!id.isEmpty());
        QVERIFY(f.profiles.applyProfile(id));QVERIFY(!f.profiles.modified());f.settings.setOpacity(0.65);QVERIFY(f.profiles.modified());
        QSignalSpy writes(&f.settings,&SettingsManager::changed);QVERIFY(f.profiles.saveCurrent(id));QCOMPARE(writes.count(),1);QVERIFY(!f.profiles.modified());
        const auto exported=QJsonDocument::fromJson(f.profiles.exportProfile(id).toUtf8()).object();
        QCOMPARE(exported["profile"].toObject()["payload"].toObject()["opacity"].toDouble(),0.65);
    }
    void failedSavePreservesCurrentLayoutProfilesAndManualPriority(){
        Fixture f;const auto target=QString("default:minimal");const auto before=f.settings.document();const auto original=bytes(f.path);const auto parked=f.path+".parked";
        const auto undo=f.history.undoCount();QVERIFY(QFile::rename(f.path,parked));QVERIFY(QDir().mkdir(f.path));
        QSignalSpy changed(&f.settings,&SettingsManager::changed);
        QVERIFY(!f.profiles.applyProfile(target));QCOMPARE(f.settings.document(),before);QCOMPARE(changed.count(),0);QVERIFY(!f.profiles.manualOverride());QCOMPARE(f.history.undoCount(),undo);
        QVERIFY(!f.profiles.renameProfile("default:everyday","Failed rename"));QCOMPARE(f.settings.document(),before);QCOMPARE(bytes(parked),original);QVERIFY(!f.profiles.error().isEmpty());
        QVERIFY(QDir().rmdir(f.path));QVERIFY(QFile::rename(parked,f.path));QVERIFY(f.profiles.applyProfile(target));QVERIFY(f.profiles.error().isEmpty());
    }
    void importsCannotChangeProtectedFieldsUnknownVersionsOrExceedBounds(){
        Fixture f;const auto exported=QJsonDocument::fromJson(f.profiles.exportProfile("default:everyday").toUtf8()).object();const auto before=f.settings.document();
        for(const auto &key:QStringList{"replaceOnLaunch","codexPath","plugins","credentials","autostart","recovery"}){
            auto imported=exported;auto profile=imported["profile"].toObject();auto payload=profile["payload"].toObject();payload[key]="fixture";profile["payload"]=payload;imported["profile"]=profile;
            QVERIFY(f.profiles.importProfile(QString::fromUtf8(QJsonDocument(imported).toJson())).isEmpty());QCOMPARE(f.settings.document(),before);
        }
        auto future=exported;future["version"]=2;QVERIFY(f.profiles.importProfile(QString::fromUtf8(QJsonDocument(future).toJson())).isEmpty());
        QVERIFY(f.profiles.importProfile(QString(SmartProfileManager::MaximumImportBytes+1,'x')).isEmpty());QCOMPARE(f.settings.document(),before);
        auto nested=exported;auto record=nested["profile"].toObject();QJsonObject deep;for(int i=0;i<20;++i)deep={{"nested",deep}};record["payload"]=deep;nested["profile"]=record;
        QVERIFY(f.profiles.importProfile(QString::fromUtf8(QJsonDocument(nested).toJson())).isEmpty());QCOMPARE(f.settings.document(),before);
        auto malicious=exported;record=malicious["profile"].toObject();auto payload=record["payload"].toObject();auto engine=payload["widgetEngine"].toObject();auto rows=engine["instances"].toArray();auto widget=rows.first().toObject();widget["token"]="test-only-not-a-secret";rows[0]=widget;engine["instances"]=rows;payload["widgetEngine"]=engine;record["payload"]=payload;malicious["profile"]=record;
        QVERIFY(f.profiles.importProfile(QString::fromUtf8(QJsonDocument(malicious).toJson())).isEmpty());QCOMPARE(f.settings.document(),before);
    }
    void unsupportedPersistedVersionIsPreservedWithoutDefaultOverwrite(){
        QTemporaryDir directory;const auto path=directory.filePath("settings.json");SettingsManager settings(path);WidgetEngine engine(&settings);
        QVERIFY(settings.setSection("smartProfiles",QJsonObject{{"version",99},{"future","preserve me"}}));const auto before=settings.document();const auto saved=bytes(path);
        SmartProfileManager profiles(&settings,&engine);QVERIFY(profiles.profiles().isEmpty());QVERIFY(!profiles.error().isEmpty());
        QVERIFY(profiles.createProfile("Rejected").isEmpty());QVERIFY(!profiles.applyProfile("default:everyday"));QCOMPARE(settings.document(),before);QCOMPARE(bytes(path),saved);
    }
    void matchingRequiresRealKnownContextAndAllConditions(){
        auto actual=context();const QVariantMap conditions{{"runningApp","CODE.EXE"},{"foregroundApp","code.exe"},{"fullscreen",true},{"power","battery"},{"batteryBelow",20},{"timeStart","22:00"},{"timeEnd","07:00"},{"additionalMonitor",true}};
        QVERIFY(SmartProfileManager::matches(conditions,actual));QVERIFY(!SmartProfileManager::matches(conditions,{}));QVERIFY(!SmartProfileManager::matches({},actual));
        actual["fullscreen"]=false;QVERIFY(!SmartProfileManager::matches(conditions,actual));actual=context();actual["power"]="unknown";QVERIFY(!SmartProfileManager::matches(conditions,actual));
        actual=context();actual["batteryPercent"]=-1;QVERIFY(!SmartProfileManager::matches(conditions,actual));actual=context();actual["batteryPresent"]=false;QVERIFY(!SmartProfileManager::matches(conditions,actual));
        actual=context();actual["processesKnown"]=false;QVERIFY(!SmartProfileManager::matches(conditions,actual));
        actual=context();actual["minuteOfDay"]=420;QVERIFY(!SmartProfileManager::matches(conditions,actual));actual=context();actual["minuteOfDay"]=30;QVERIFY(SmartProfileManager::matches(conditions,actual));
        actual=context();auto apps=actual["applications"].toList();auto app=apps.first().toMap();app["active"]=false;apps[0]=app;actual["applications"]=apps;QVERIFY(!SmartProfileManager::matches(conditions,actual));
        QVERIFY(SmartProfileManager::matches({{"runningApp","code.exe"}},actual));QVERIFY(!SmartProfileManager::matches({{"timeStart","25:00"},{"timeEnd","07:00"}},context()));
    }
    void ruleValidationAndDeletionAreAtomicAndBounded(){
        Fixture f;const auto before=f.settings.document();
        for(const auto &invalid:QList<QVariantMap>{rule("missing",{{"fullscreen",true}}),rule("default:gaming",{}),rule("default:gaming",{{"timeStart","22:00"}}),rule("default:gaming",{{"batteryBelow",0}}),rule("default:gaming",{{"fullscreen",true}},1001)})
            QVERIFY(f.profiles.upsertRule(invalid).isEmpty());QCOMPARE(f.settings.document(),before);
        const auto added=f.profiles.upsertRule(rule("default:gaming",{{"fullscreen",true}},321));QVERIFY(!added.isEmpty());QCOMPARE(f.profiles.rules().size(),1);
        const auto updated=f.profiles.upsertRule(rule("default:gaming",{{"additionalMonitor",true}},123,added));QCOMPARE(updated,added);QCOMPARE(f.profiles.rules().size(),1);
        QVERIFY(f.profiles.removeProfile("default:gaming"));QVERIFY(f.profiles.rules().isEmpty());
        auto section=f.settings.document()["smartProfiles"].toObject();auto profiles=section["profiles"].toArray();auto base=profiles.first().toObject();
        while(profiles.size()<SmartProfileManager::MaximumProfiles){auto copy=base;copy["id"]="limit:"+QString::number(profiles.size());copy["builtinKey"]="";copy["name"]="Fixture";profiles.append(copy);}section["profiles"]=profiles;QVERIFY(f.settings.setSection("smartProfiles",section));
        const auto full=f.settings.document();QVERIFY(f.profiles.createProfile("Too many").isEmpty());QCOMPARE(f.settings.document(),full);
    }
    void unknownPowerWaitsForSampleWithoutFallbackFlash(){
        Fixture f;auto section=f.settings.document()["smartProfiles"].toObject();section["activeProfileId"]="default:gaming";QVERIFY(f.settings.setSection("smartProfiles",section));
        QVERIFY(!f.profiles.upsertRule(rule("default:powerSaving",{{"power","battery"},{"batteryBelow",20}},200)).isEmpty());
        f.profiles.setContext({{"power","unknown"},{"batteryPercent",-1}});f.profiles.setAutomaticEnabled(true);QVERIFY(f.profiles.requiresBattery());
        const auto before=f.settings.document();QTest::qWait(1800);QCOMPARE(f.settings.document(),before);QVERIFY(f.profiles.pendingProfileId().isEmpty());
        f.profiles.setContext(context());QTRY_COMPARE_WITH_TIMEOUT(f.profiles.activeProfileId(),QString("default:powerSaving"),4000);
    }
    void priorityDebounceAndCooldownPreventRapidSwitching(){
        Fixture f;QVERIFY(!f.profiles.upsertRule(rule("default:gaming",{{"fullscreen",true}},10)).isEmpty());
        QVERIFY(!f.profiles.upsertRule(rule("default:development",{{"fullscreen",true},{"foregroundApp","code.exe"}},90)).isEmpty());
        f.profiles.setContext(context());f.profiles.setAutomaticEnabled(true);QCOMPARE(f.profiles.pendingProfileId(),QString("default:development"));
        QTest::qWait(600);auto other=context();other["applications"]=QVariantList{};f.profiles.setContext(other);QCOMPARE(f.profiles.pendingProfileId(),QString("default:gaming"));
        QTest::qWait(950);QCOMPARE(f.profiles.activeProfileId(),QString("default:everyday"));
        QTRY_COMPARE_WITH_TIMEOUT(f.profiles.activeProfileId(),QString("default:gaming"),2500);
        f.profiles.setContext(context());QTest::qWait(400);QCOMPARE(f.profiles.activeProfileId(),QString("default:gaming"));
        QTRY_COMPARE_WITH_TIMEOUT(f.profiles.activeProfileId(),QString("default:development"),14000);QVERIFY(!f.profiles.manualOverride());
    }
    void manualPauseAndEditorsStopAutomationAndItsExtraBatteryConsumer(){
        Fixture f;QVERIFY(!f.profiles.upsertRule(rule("default:powerSaving",{{"power","battery"}},200)).isEmpty());
        QVERIFY(!f.profiles.upsertRule(rule("default:development",{{"runningApp","code.exe"}},100)).isEmpty());
        f.profiles.setContext({{"power","unknown"}});f.profiles.setAutomaticEnabled(true);QVERIFY(f.profiles.requiresBattery());
        QVERIFY(f.profiles.requiresProcesses());
        QVERIFY(f.profiles.applyProfile("default:development"));QVERIFY(f.profiles.manualOverride());QVERIFY(!f.profiles.requiresBattery());
        QVERIFY(!f.profiles.requiresProcesses());
        f.profiles.pauseAutomation(0);QVERIFY(f.profiles.automationPaused());QCOMPARE(f.profiles.pausedUntil(),qint64(0));QVERIFY(!f.profiles.requiresBattery());
        f.profiles.resumeAutomatic();QVERIFY(!f.profiles.automationPaused());QVERIFY(!f.profiles.manualOverride());QVERIFY(f.profiles.requiresBattery());
        f.profiles.setEditorActive(true);QVERIFY(!f.profiles.requiresBattery());f.profiles.setEditorActive(false);QVERIFY(f.profiles.requiresBattery());
        f.engine.setEditMode(true);QVERIFY(!f.profiles.requiresBattery());f.engine.setEditMode(false);QVERIFY(f.profiles.requiresBattery());
        QVERIFY(f.engine.beginEditorChange("legacy:cpu"));QVERIFY(!f.profiles.requiresBattery());f.engine.cancelInteractiveChange();QVERIFY(f.profiles.requiresBattery());
        f.profiles.pauseAutomation(1);QVERIFY(f.profiles.pausedUntil()>QDateTime::currentSecsSinceEpoch());QVERIFY(!f.profiles.requiresBattery());
        f.profiles.setAutomaticEnabled(false);f.profiles.resumeAutomatic();QVERIFY(!f.profiles.requiresBattery());
    }
    void editorDeferralCancelsPendingSwitchUntilEditingFinishes(){
        Fixture f;QVERIFY(!f.profiles.upsertRule(rule("default:gaming",{{"fullscreen",true}},100)).isEmpty());
        f.profiles.setEditorActive(true);f.profiles.setContext(context());f.profiles.setAutomaticEnabled(true);QVERIFY(f.profiles.pendingProfileId().isEmpty());
        QTest::qWait(1700);QCOMPARE(f.profiles.activeProfileId(),QString("default:everyday"));
        f.engine.setEditMode(true);f.profiles.setEditorActive(false);QVERIFY(f.profiles.pendingProfileId().isEmpty());f.engine.setEditMode(false);QCOMPARE(f.profiles.pendingProfileId(),QString("default:gaming"));
        QVERIFY(f.engine.beginEditorChange("legacy:cpu"));QVERIFY(f.profiles.pendingProfileId().isEmpty());f.engine.cancelInteractiveChange();
        QTRY_COMPARE_WITH_TIMEOUT(f.profiles.activeProfileId(),QString("default:gaming"),4000);
    }
};
QTEST_GUILESS_MAIN(ProfileTests)
#include "tst_profiles.moc"

#include <QtTest>
#include <QTemporaryDir>
#include <QJsonDocument>
#include <QProcess>
#include <memory>
#include <atomic>
#include <QScopeGuard>
#include <QtConcurrent>
#include <QImage>
#include "platform/windows/MediaSystem.h"
#include "services/SystemWidgets.h"
#include "services/AmbientService.h"
#include "services/MediaService.h"
#include "integrations/CodexAdapter.h"
#include "storage/SettingsManager.h"
#include "widgets/WidgetManager.h"
class SystemTests: public QObject {
    Q_OBJECT
private slots:
    void ambientSourcesAndWeatherValidation() {
        AmbientService service;service.configure(true,true,{});QVERIFY(service.screenActive());QCOMPARE(service.weather()["state"].toString(),QString("unconfigured"));
        service.configure(false,false,{});QVERIFY(!service.screenActive());QCOMPARE(service.weather()["state"].toString(),QString("disabled"));service.searchLocations("London");QCOMPARE(service.searchState(),QString("idle"));
        QCOMPARE(AmbientService::parseWeather({})["state"].toString(),QString("unavailable"));
        const QJsonObject current{{"temperature_2m",8.5},{"apparent_temperature",6.2},{"weather_code",3},{"time","2026-12-02T18:00"}};
        const auto result=AmbientService::parseWeather({{"current",current}});QCOMPARE(result["state"].toString(),QString("ready"));QCOMPARE(result["temperature"].toDouble(),8.5);
        auto missing=current;missing.remove("weather_code");QCOMPARE(AmbientService::parseWeather({{"current",missing}})["state"].toString(),QString("unavailable"));
    }
    void rateMath() {
        QCOMPARE(SystemSampler::bytesPerSecond(1000,3000,2),1000.0);
        QCOMPARE(SystemSampler::bytesPerSecond(3000,3,2),-1.0);
        QCOMPARE(SystemSampler::bytesPerSecond(0,10,0),-1.0);
        QCOMPARE(SystemSampler::bytesPerSecond(0,0,2),0.0);
    }
    void quotaParsingNeverFillsMissingValues() {
        QCOMPARE(CodexAdapter::remaining({}),-1.0);
        QCOMPARE(CodexAdapter::remaining({{"usedPercent",QJsonValue::Null}}),-1.0);
        QCOMPARE(CodexAdapter::remaining({{"usedPercent",25}}),75.0);
        QCOMPARE(CodexAdapter::remaining({{"usedPercent",0}}),100.0);
        QCOMPARE(CodexAdapter::remaining({{"usedPercent",110}}),0.0);
        QJsonObject primary{{"primary",QJsonObject{{"usedPercent",50}}}};
        QCOMPARE(CodexAdapter::bucket({{"rateLimitsByLimitId",QJsonObject{{"codex",primary}}}}),primary);
    }
    void dimensionsAndDisabledIntegrationDefaults() {
        QTemporaryDir dir; SettingsManager settings(dir.filePath("settings.json")); WidgetManager widgets(&settings);
        QCOMPARE(settings.bottomMargin(),3); QVERIFY(settings.appBar()); settings.setBottomMargin(-1); QCOMPARE(settings.bottomMargin(),0); settings.setBottomMargin(100); QCOMPARE(settings.bottomMargin(),40);
        settings.setIconSize(100); QCOMPARE(settings.iconSize(),32);
        QVERIFY(widgets.enabled("codex")); QVERIFY(widgets.enabled("happ")); QVERIFY(!widgets.enabled("music"));
        widgets.setSize("gpu",120); widgets.setRegion("gpu","left");
        SettingsManager other(dir.filePath("settings.json"));WidgetManager restored(&other);
        QCOMPARE(restored.engine()->instance("legacy:gpu")["width"].toInt(),120);QCOMPARE(restored.engine()->instance("legacy:gpu")["zone"].toString(),QString("bottom.left"));
    }
    void liveSystemAndShutdown() {
        SystemWidgets system; system.configure(SystemSampler::Gpu|SystemSampler::Network|SystemSampler::Battery|SystemSampler::Happ);
        QTRY_VERIFY_WITH_TIMEOUT(system.network()["state"]!="loading",10000);
        QTRY_VERIFY_WITH_TIMEOUT(system.gpu()["state"]!="loading",10000);
        QVERIFY(system.active());
        if(system.network()["state"]=="ready") {QVERIFY(system.network()["receivedBps"].toDouble()>=0); QVERIFY(system.network()["sentBps"].toDouble()>=0);}
        if(system.gpu()["usage"].isValid() && system.gpu()["usage"].toDouble()>=0) QVERIFY(system.gpu()["usage"].toDouble()<=100);
        QVERIFY(!system.happ()["connectionVerified"].toBool());
        qInfo().noquote()<<"SYSTEM_SAMPLE"<<QJsonDocument::fromVariant(QVariantMap{{"gpu",system.gpu()},{"network",system.network()},{"battery",system.battery()},{"happ",system.happ()}}).toJson(QJsonDocument::Compact);
        system.configure(0); QVERIFY(!system.active()); QCOMPARE(system.gpu()["state"].toString(),"disabled"); QCOMPARE(system.network()["state"].toString(),"disabled");
        QTest::qWait(250); QCOMPARE(system.gpu()["state"].toString(),"disabled");
    }
    void mediaCapabilitiesAndDisable() {
        MediaService media; media.configure(true);
        QTRY_VERIFY_WITH_TIMEOUT(media.data()["state"]!="loading",12000);
        QVERIFY((QStringList{"ready","idle","unavailable"}.contains(media.data()["state"].toString())));
        qInfo()<<"MEDIA_STATE"<<media.data()["state"];
        media.configure(false); QVERIFY(!media.active()); QCOMPARE(media.data()["state"].toString(),"disabled");
    }
    void liveCodexRead() {
        if(!qEnvironmentVariableIsSet("FLUXBAR_TEST_CODEX")) QSKIP("Live account test is opt-in");
        CodexAdapter adapter; adapter.configure(true);
        QTRY_VERIFY_WITH_TIMEOUT(adapter.state()!="loading",25000);
        QCOMPARE(adapter.state(),"ready"); QVERIFY(adapter.primaryRemaining()>=0); QVERIFY(adapter.primaryReset()>0);
        qInfo()<<"CODEX_LIVE_READY"<<adapter.primaryRemaining()<<adapter.secondaryRemaining();
        adapter.configure(false); QCOMPARE(adapter.state(),"disabled"); QCOMPARE(adapter.primaryRemaining(),-1.0);
    }
    void rapidMediaCommandsPreserveOrderAndTarget() {
        const auto count=std::make_shared<std::atomic<int>>(0);
        MediaService media([count](const QString &target, const QString &, const QString &command) {
            if(command.isEmpty()) return QVariantMap{{"state","ready"},{"sessionId","player-A"}};
            // Simulate Windows switching its current player while a command is queued.
            return QVariantMap{{"state","ready"},{"sessionId","player-B"},{"target",target},
                               {"command",command},{"sequence",++(*count)}};
        });
        media.setPollInterval(60000);
        media.configure(true);
        QTRY_COMPARE(media.data().value("sessionId").toString(),QString("player-A"));
        QStringList commands,targets;
        connect(&media,&MediaService::changed,this,[&]{
            const auto data=media.data();
            if(data.contains("command")) {
                commands.append(data.value("command").toString());
                targets.append(data.value("target").toString());
            }
        });
        media.command("next");media.command("next");media.command("next");
        QTRY_COMPARE(commands,(QStringList{"next","next","next"}));
        QCOMPARE(targets,(QStringList{"player-A","player-A","player-A"}));
        QCOMPARE(count->load(),3);
    }
    void isolatedMediaSessionCommandsAndArtwork() {
        QTemporaryDir dir; const auto art=dir.filePath("cover.png"),ready=dir.filePath("ready.txt");
        QImage cover(32,32,QImage::Format_RGB32);cover.fill(QColor("#608c7b"));QVERIFY(cover.save(art));
        QProcess fixture;fixture.start(QCoreApplication::applicationDirPath()+"/FluxBarMediaFixture.exe",{ready,QDir::toNativeSeparators(art)});QVERIFY(fixture.waitForStarted());
        const auto cleanup=qScopeGuard([&]{fixture.kill();fixture.waitForFinished(3000);});
        QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(ready) || fixture.state()==QProcess::NotRunning,5000);
        QVERIFY2(QFile::exists(ready),"SMTC fixture could not register");
        auto read=[](const QString &id=QString{},const QString &command=QString{}) {auto f=QtConcurrent::run([=]{return MediaSystem::read(id,{},command);});f.waitForFinished();return f.result();};
        QVariantMap data;QString id;
        auto find=[&]{data=read();for(const auto &v:data["sessions"].toList()) {auto s=v.toMap()["id"].toString();if(s.contains("FluxBarMediaFixture",Qt::CaseInsensitive)) {id=s;return true;}}return false;};
        QTRY_VERIFY_WITH_TIMEOUT(find(),5000);
        // SMTC can publish metadata before the thumbnail becomes available.
        QTRY_VERIFY_WITH_TIMEOUT((data=read(id))["artwork"].toString().startsWith("data:image/"),5000);
        QCOMPARE(data["title"].toString(),QString("FluxBar QA track"));const auto uri=data["artwork"].toString();const auto decoded=QImage::fromData(QByteArray::fromBase64(uri.section(',',1).toLatin1()));QVERIFY(!decoded.isNull());QVERIFY(decoded.pixelColor(0,0).green()>decoded.pixelColor(0,0).red());QVERIFY(data["playing"].toBool());
        QVERIFY(read(id,"toggle")["commandAccepted"].toBool());
        QTRY_VERIFY_WITH_TIMEOUT(!(data=read(id))["playing"].toBool(),3000);
        QVERIFY(read(id,"next")["commandAccepted"].toBool());QTRY_COMPARE_WITH_TIMEOUT(read(id)["title"].toString(),QString("FluxBar QA next"),3000);
        QVERIFY(read(id,"previous")["commandAccepted"].toBool());QTRY_COMPARE_WITH_TIMEOUT(read(id)["title"].toString(),QString("FluxBar QA previous"),3000);
        QVERIFY(read(id,"toggle")["commandAccepted"].toBool());QTRY_VERIFY_WITH_TIMEOUT(read(id)["playing"].toBool(),3000);
    }
};
QTEST_GUILESS_MAIN(SystemTests)
#include "tst_system.moc"

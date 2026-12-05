#include <QtTest>
#include <QSignalSpy>
#include <QProcess>
#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <limits>
#include "services/NativeControlsService.h"

namespace {
QVariantMap instance(const QString &id,const QString &type,QVariantMap options={}){
    return {{"instanceId",id},{"typeId",type},{"enabled",true},{"refreshMs",60000},{"settings",options}};
}
QVariantMap endpoint(const QString &id,double volume){return {{"id",id},{"name","Injected test endpoint"},{"state","ready"},{"volume",volume},{"muted",false},{"canVolume",true},{"peak",0.25}};}
QVariantMap reading(double volume=40){return {{"audio",QVariantMap{{"state","ready"},{"outputDefault","speakers"},{"inputDefault","microphone"},
    {"outputs",QVariantList{endpoint("speakers",volume),endpoint("headphones",20)}},{"inputs",QVariantList{endpoint("microphone",50)}},
    {"sessions",QVariantList{QVariantMap{{"id","test-session"},{"endpoint","speakers"},{"name","Test-only session"},{"volume",50},{"muted",false}}}}}},
    {"display",QVariantMap{{"state","ready"},{"defaultId","wmi:test"},{"monitors",QVariantList{QVariantMap{{"id","wmi:test"},{"state","ready"},{"brightness",60},{"canSet",true}}}}}},
    {"power",QVariantMap{{"state","ready"},{"activeId","{381b4222-f694-41f0-9685-ff5bb260df2e}"},{"schemes",QVariantList{QVariantMap{{"id","{381b4222-f694-41f0-9685-ff5bb260df2e}"},{"name","Test-only balanced"}}}}}}};}
}
class NativeControlsTests final:public QObject {
    Q_OBJECT
private slots:
    void copiesShareOneReadAndSelectionsRemainIndependent(){
        int reads=0;NativeControlsService service([&](const QVariantMap&r){if(r["op"]=="read")++reads;return reading();});
        service.configure({instance("a","audio"),instance("b","audio",{{"outputDevice","headphones"}}),instance("d","display")});
        QTRY_COMPARE(reads,1);QTRY_VERIFY(!service.busy());
        QCOMPARE(service.dataFor("audio",{},"a")["output"].toMap()["volume"].toInt(),40);
        QCOMPARE(service.dataFor("audio",{{"outputDevice","headphones"}},"b")["output"].toMap()["volume"].toInt(),20);
        QCOMPARE(service.dataFor("audio",{{"outputDevice","disconnected"}},"a")["output"].toMap()["state"].toString(),QString("unavailable"));
        QCOMPARE(service.dataFor("display",{{"monitor","removed"}},"d")["state"].toString(),QString("unavailable"));
        QCOMPARE(service.dataFor("audio",{},"unknown")["state"].toString(),QString("disabled"));
        auto disabled=instance("a","audio");disabled["enabled"]=false;service.configure({disabled});
        QVERIFY(!service.active());QVERIFY(!service.busy());
        QCOMPARE(service.snapshot()["audio"].toMap()["state"].toString(),QString("disabled"));
    }
    void validationAndCommandsUseConfirmedTargetsAndReadBack(){
        QList<QVariantMap> commands;double volume=40;
        NativeControlsService service([&](const QVariantMap&r){if(r["op"]=="command"){commands.append(r);if(r["action"]=="volume")volume=r["value"].toDouble();return QVariantMap{{"success",true}};}return reading(volume);});
        service.configure({instance("a","audio"),instance("d","display"),instance("p","power")});QTRY_VERIFY(!service.busy());
        QVERIFY(!service.setVolume("a",false,-1));QVERIFY(!service.setVolume("a",false,101));
        QVERIFY(!service.setVolume("a",false,std::numeric_limits<double>::quiet_NaN()));
        QVERIFY(!service.setVolume("missing",false,50));QVERIFY(!service.setVolume("d",false,50));
        QVERIFY(!service.setSessionVolume("a","stale-session",50));QVERIFY(!service.activateScheme("p","{11111111-1111-1111-1111-111111111111}"));
        QVERIFY(!service.setBrightness("d",std::numeric_limits<double>::infinity()));QCOMPARE(commands.size(),0);
        QSignalSpy finished(&service,&NativeControlsService::commandFinished);
        QVERIFY(service.setVolume("a",false,70));
        // The visible snapshot stays unchanged until the backend read-back.
        QCOMPARE(service.dataFor("audio",{},"a")["output"].toMap()["volume"].toInt(),40);
        QTRY_COMPARE(service.dataFor("audio",{},"a")["output"].toMap()["volume"].toInt(),70);
        QTRY_VERIFY(!service.busy());QCOMPARE(finished.count(),1);QVERIFY(finished.first()[1].toBool());
        QCOMPARE(commands.first()["endpoint"].toString(),QString("speakers"));
        QVERIFY(service.setSessionMuted("a","test-session",true));QTRY_COMPARE(finished.count(),2);QTRY_VERIFY(!service.busy());
        QCOMPARE(commands.last()["session"].toString(),QString("test-session"));
    }
    void disableCancelsPendingTransportAndNotificationsNeverPoll(){
        int calls=0;NativeControlsService service([&](const QVariantMap &){++calls;return reading();});
        service.configure({instance("a","audio")});QVERIFY(service.busy());service.configure({});
        QTest::qWait(20);QCOMPARE(calls,0);QVERIFY(!service.active());QVERIFY(!service.busy());
        QCOMPARE(service.dataFor("audio")["state"].toString(),QString("disabled"));
        service.configure({instance("n","notifications")});QTest::qWait(20);QCOMPARE(calls,0);QVERIFY(!service.busy());
        const auto data=service.dataFor("notifications",{},"n");QCOMPARE(data["state"].toString(),QString("unavailable"));
        QVERIFY(!data.contains("count"));QVERIFY(!data.contains("notifications"));
        QVERIFY(!service.setMuted("n",false,true));
    }
    void changingConfigurationDropsAStaleCommand(){
        int calls=0;NativeControlsService service([&](const QVariantMap&r){++calls;return r["op"]=="read"?reading():QVariantMap{{"success",true}};});
        service.configure({instance("a","audio")});QTRY_VERIFY(!service.busy());QCOMPARE(calls,1);
        QVERIFY(service.setMuted("a",false,true));service.configure({instance("d","display")});
        QTRY_VERIFY(!service.busy());QCOMPARE(calls,2); // Only new display read; old audio command was never executed.
        QCOMPARE(service.snapshot()["audio"].toMap()["state"].toString(),QString("disabled"));
        QVERIFY(!service.setMuted("a",false,false));
    }
    void geometryAndMetadataChangesKeepSnapshotAndPendingCommand(){
        int reads=0,commands=0;
        NativeControlsService service([&](const QVariantMap&r){if(r["op"]=="command"){++commands;return QVariantMap{{"success",true}};}++reads;return reading();});
        auto row=instance("a","audio");row["width"]=320;row["height"]=240;row["desktop"]=QVariantMap{{"x",20},{"y",30}};row["name"]="First title";row["order"]=1;row["zone"]="bottom.left";
        service.configure({row});QTRY_VERIFY(!service.busy());QCOMPARE(reads,1);
        const auto confirmed=service.snapshot();QSignalSpy changes(&service,&NativeControlsService::changed);
        row["width"]=480;row["height"]=360;row["desktop"]=QVariantMap{{"x",200},{"y",300}};row["name"]="Localized title";row["order"]=7;row["zone"]="desktop";
        service.configure({row});QCOMPARE(service.snapshot(),confirmed);QCOMPARE(changes.count(),0);QVERIFY(!service.busy());
        QTest::qWait(20);QCOMPARE(reads,1);QCOMPARE(commands,0);
        QSignalSpy finished(&service,&NativeControlsService::commandFinished);
        QVERIFY(service.setMuted("a",false,true));QVERIFY(service.busy());const auto pending=service.snapshot();
        row["width"]=482;row["desktop"]=QVariantMap{{"x",208},{"y",304}};row["order"]=8;
        service.configure({row});QVERIFY(service.busy());QCOMPARE(service.snapshot(),pending);
        QTRY_COMPARE(commands,1);QTRY_COMPARE(finished.count(),1);QVERIFY(finished.first()[1].toBool());QTRY_VERIFY(!service.busy());
        QCOMPARE(reads,2); // Initial read plus the one required command read-back.
    }
    void hourlyRefreshStillPerformsItsInitialRead(){
        int reads=0;NativeControlsService service([&](const QVariantMap &){++reads;return reading();});
        auto row=instance("p","power");row["refreshMs"]=3600000;service.configure({row});
        QTRY_COMPARE(reads,1);QTRY_VERIFY(!service.busy());QCOMPARE(service.dataFor("power",{},"p")["state"].toString(),QString("ready"));
    }
    void helperFailsClosedWithoutParentAndExitsWithItsOwnTestParent(){
        const auto helper=QDir(QCoreApplication::applicationDirPath()).filePath("FluxBarNativeControlsHost.exe");
        QVERIFY2(QFileInfo::exists(helper),"Native controls helper must be built beside the test executable");
        QProcess invalid;invalid.start(helper,{});QVERIFY(invalid.waitForStarted(2000));QVERIFY(invalid.waitForFinished(2000));
        QCOMPARE(invalid.exitStatus(),QProcess::NormalExit);QCOMPARE(invalid.exitCode(),7);
        // Both children are our helper, blocked on their own empty stdin pipes.
        // No audio, display, power or user-application action is requested.
        QProcess parent;parent.start(helper,{"--parent-pid",QString::number(QCoreApplication::applicationPid())});
        QVERIFY(parent.waitForStarted(2000));
        QProcess child;child.start(helper,{"--parent-pid",QString::number(parent.processId())});QVERIFY(child.waitForStarted(2000));
        QTest::qWait(100);QCOMPARE(parent.state(),QProcess::Running);QCOMPARE(child.state(),QProcess::Running);
        parent.kill();QVERIFY(parent.waitForFinished(2000));QVERIFY(child.waitForFinished(2000));
        QCOMPARE(child.state(),QProcess::NotRunning);
    }
};
QTEST_GUILESS_MAIN(NativeControlsTests)
#include "tst_native_controls.moc"

#include <QtTest>
#include <QFile>
#include <QTemporaryDir>
#include <QSignalSpy>
#include <QDateTime>
#include <QCoreApplication>
#include "services/ResourceMonitorService.h"
#include "platform/windows/ResourceMonitorSystem.h"

namespace {
QVariantMap instance(const QString &id,const QString &type,const QVariantMap &options={},int interval=1000){
    return {{"instanceId",id},{"typeId",type},{"enabled",true},{"refreshMs",interval},{"settings",options}};
}
QByteArray csv(){return "Application,ProcessID,SwapChainAddress,TimeInMs,MsBetweenPresents\n"
    "\"test, app.exe\",42,0x1,1000,10\n\"test, app.exe\",42,0x1,1010,10\n"
    "test.exe,42,0x2,1000,20\ntest.exe,42,0x2,1020,20\n"
    "other.exe,99,0x3,1000,40\nother.exe,99,0x3,1040,40\n";}
bool write(const QString &path,const QByteArray &value){QFile file(path);return file.open(QIODevice::WriteOnly)&&file.write(value)==value.size();}
}
class ResourceMonitorTests:public QObject {
    Q_OBJECT
private slots:
    void processDeltaRejectsWarmupReuseAndInvalidClocks(){
        QCOMPARE(ResourceMonitorSystem::processPercent(10,100,10,10100,1,1),100.0);
        QCOMPARE(ResourceMonitorSystem::processPercent(10,100,10,10100,1,4),25.0);
        QCOMPARE(ResourceMonitorSystem::processPercent(10,100,11,10100,1,4),-1.0);
        QCOMPARE(ResourceMonitorSystem::processPercent(10,100,10,99,1,4),-1.0);
        QCOMPARE(ResourceMonitorSystem::processPercent(10,100,10,10100,0,4),-1.0);
        QCOMPARE(ResourceMonitorSystem::processPercent(10,100,10,10100,1,0),-1.0);
    }
    void csvPartitionsProcessAndSwapChainWithoutMixingIntervals(){
        const auto result=ResourceMonitorSystem::parsePresentMon(csv());QCOMPARE(result["state"].toString(),QString("ready"));
        QCOMPARE(result["streams"].toList().size(),3);QVERIFY(result["capture"].toBool());
        for(const auto &value:result["streams"].toList()){
            const auto row=value.toMap();const auto swap=row["swapChain"].toString();
            QCOMPARE(row["frames"].toInt(),2);QCOMPARE(row["metric"].toString(),QString("presented"));
            QCOMPARE(row["fps"].toDouble(),swap=="0x1"?100.0:swap=="0x2"?50.0:25.0);
        }
    }
    void csvStrictProfilesAndInvalidFramesAreNotFabricated(){
        const auto v1=ResourceMonitorSystem::parsePresentMon("Application,ProcessID,SwapChainAddress,TimeInSeconds,msBetweenPresents\nx.exe,42,0x1,1,20\nx.exe,42,0x1,1.02,20\n");
        QCOMPARE(v1["state"].toString(),QString("ready"));
        const auto v2=ResourceMonitorSystem::parsePresentMon("Application,ProcessID,SwapChainAddress,CPUStartTime,FrameTime\nx.exe,42,0x1,1000,25\nx.exe,42,0x1,1025,25\n");
        QCOMPARE(v2["streams"].toList().first().toMap()["fps"].toDouble(),40.0);
        for(const auto &invalid:QList<QByteArray>{"FPS,Hz\n60,144\n",QByteArray(2*1024*1024+1,'x'),
            "Application,ProcessID,SwapChainAddress,TimeInMs,MsBetweenPresents\nx.exe,42,0x1,0,NA\nx.exe,42,0x1,1,-1\n"})
            QCOMPARE(ResourceMonitorSystem::parsePresentMon(invalid)["state"].toString(),QString("unavailable"));
        const auto partial=ResourceMonitorSystem::parsePresentMon("Application,ProcessID,SwapChainAddress,TimeInMs,MsBetweenPresents\nx.exe,42,0x1,100,10\nx.exe,42,0x1,110,10");
        QCOMPARE(partial["state"].toString(),QString("unavailable"));
    }
    void thermalUsesSharedGpuAndIndependentThresholdsWithoutAcpiCpu(){
        ResourceMonitorService service;service.configure({instance("hot","thermal"),instance("cool","thermal")});
        service.setGpuData({{"state","ready"},{"name","Test sensor fixture"},{"temperature",80.0}});
        const auto low=service.dataFor("thermal",{{"gpuWarning",70}},"hot"),high=service.dataFor("thermal",{{"gpuWarning",90}},"cool");
        QVERIFY(low["warning"].toBool());QVERIFY(!high["warning"].toBool());QCOMPARE(low["cpuState"].toString(),QString("unavailable"));QCOMPARE(low["cpuTemperature"].toDouble(),-1.0);
        QCOMPARE(low["history"].toMap()["gpu"].toList().size(),1);
        service.setGpuData({{"state","ready"},{"temperature",900.0}});QCOMPARE(service.dataFor("thermal")["state"].toString(),QString("unavailable"));
        service.configure({});QVERIFY(!service.active());QCOMPARE(service.dataFor("thermal")["state"].toString(),QString("disabled"));
    }
    void selectedCaptureAndPidAreRequiredAndStaleCaptureIsExplicit(){
        QTemporaryDir directory;const auto path=directory.filePath("capture.csv");QVERIFY(write(path,csv()));
        ResourceMonitorService service;
        service.configure({instance("capture","fps",{{"provider",path},{"processId",42}})});
        QTRY_COMPARE_WITH_TIMEOUT(service.dataFor("fps",{{"provider",path},{"processId",42}},"capture")["state"].toString(),QString("ready"),5000);
        const auto data=service.dataFor("fps",{{"provider",path},{"processId",42}},"capture");
        QCOMPARE(data["pid"].toInt(),42);QCOMPARE(data["streams"].toList().size(),2);QVERIFY(data["capture"].toBool());
        QCOMPARE(service.dataFor("fps",{{"provider",path}})["state"].toString(),QString("unconfigured"));
        QCOMPARE(service.dataFor("fps",{{"provider","C:/not-a-provider.exe"},{"processId",42}})["state"].toString(),QString("loading"));
        service.configure({});QCOMPARE(service.dataFor("fps")["state"].toString(),QString("disabled"));
        QFile file(path);QVERIFY(file.open(QIODevice::ReadWrite));QVERIFY(file.setFileTime(QDateTime::currentDateTime().addSecs(-120),QFileDevice::FileModificationTime));file.close();
        ResourceMonitorSystem sampler;const auto cancel=std::make_shared<std::atomic_bool>(false);
        const auto stale=sampler.sample({{"fpsFiles",QStringList{path}}},cancel)["fps"].toMap()["files"].toMap()[path].toMap();
        QCOMPARE(stale["state"].toString(),QString("stale"));
    }
    void disableDropsInFlightResultsAndDoesNotCollectForUnknownWidgets(){
        QTemporaryDir directory;const auto path=directory.filePath("capture.csv");QVERIFY(write(path,csv()));
        ResourceMonitorService service;QSignalSpy changes(&service,&ResourceMonitorService::changed);
        service.configure({instance("capture","fps",{{"provider",path},{"processId",42}})});service.configure({});
        QTRY_VERIFY_WITH_TIMEOUT(changes.count()>=2,3000);QTest::qWait(100);
        QVERIFY(!service.active());QCOMPARE(service.snapshot()["fps"].toMap()["state"].toString(),QString("disabled"));
        service.configure({instance("not-resource","notes")});QVERIFY(!service.active());
        const auto cancel=std::make_shared<std::atomic_bool>(true);ResourceMonitorSystem sampler;
        QVERIFY(sampler.sample({{"processEnabled",true},{"process",true}},cancel).isEmpty());
    }
    void realReadOnlySmokeChecksOnlyOwnProcessAndSystemVolume(){
        ResourceMonitorSystem sampler;const auto cancel=std::make_shared<std::atomic_bool>(false);
        const QVariantMap request{{"storageEnabled",true},{"storageDue",true},{"drives",QStringList{QString{}}},{"processEnabled",true},{"process",true}};
        auto data=sampler.sample(request,cancel);const auto storage=data["storage"].toMap();
        bool volume=false;for(const auto &row:storage["drives"].toList())if(row.toMap()["state"]=="ready"){
            const auto drive=row.toMap();volume=true;QVERIFY(drive["totalBytes"].toDouble()>0);QVERIFY(drive["availableBytes"].toDouble()>=0);QCOMPARE(drive["temperature"].toDouble(),-1.0);}
        QVERIFY(volume);
        const auto metadata=data["process"].toMap();
        const auto ownName=QFileInfo(QCoreApplication::applicationFilePath()).fileName();
        QVERIFY(metadata["metadataComplete"].toBool());
        QVERIFY(metadata["runningNames"].toStringList().contains(ownName,Qt::CaseInsensitive));
        bool ownPath=false;for(const auto &path:metadata["runningPaths"].toStringList())if(QFileInfo(path).fileName().compare(ownName,Qt::CaseInsensitive)==0){ownPath=true;break;}
        QVERIFY(ownPath);
        bool own=false;for(const auto &value:data["process"].toMap()["rows"].toList()){const auto row=value.toMap();if(row["pid"].toULongLong()==quint64(QCoreApplication::applicationPid())){
            own=true;QVERIFY(row["ramBytes"].toDouble()>0);QCOMPARE(row["cpu"].toDouble(),-1.0);}}
        QVERIFY(own);QTest::qWait(30);data=sampler.sample(request,cancel);own=false;
        for(const auto &value:data["process"].toMap()["rows"].toList()){const auto row=value.toMap();if(row["pid"].toULongLong()==quint64(QCoreApplication::applicationPid())){own=true;QVERIFY(row["cpu"].toDouble()>=0);QVERIFY(row["cpu"].toDouble()<=100);}}
        QVERIFY(own);
    }
};
QTEST_GUILESS_MAIN(ResourceMonitorTests)
#include "tst_resource_monitor.moc"

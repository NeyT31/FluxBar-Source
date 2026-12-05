#include <QtTest>
#include "core/IslandEventRouter.h"

class IslandEventsTest:public QObject {
    Q_OBJECT
private slots:
    void temperatureEpisodes();
    void diskValidationAndDisable();
    void notificationsBaselineAndPrivacy();
    void disableFromEventSlot();
};
static QVariantMap entry(QString type,QVariantMap options={}) {
    return {{"instanceId",type},{"typeId",type},{"enabled",true},{"settings",options}};
}
void IslandEventsTest::temperatureEpisodes() {
    IslandEventRouter router;QSignalSpy events(&router,&IslandEventRouter::eventReady);
    router.configure({entry("thermal")},"ru");
    router.observe("thermal",{{"gpuState","ready"},{"gpuTemperature",86}});
    QCOMPARE(events.size(),1);QCOMPARE(events[0][0].toMap()["kind"],"thermal-high");
    router.observe("thermal",{{"gpuState","ready"},{"gpuTemperature",91}});
    router.observe("thermal",{{"gpuState","unavailable"},{"gpuTemperature",-1}});
    router.observe("thermal",{{"gpuState","ready"},{"gpuTemperature",90}});
    QCOMPARE(events.size(),1);
    router.observe("thermal",{{"gpuState","ready"},{"gpuTemperature",70}});
    router.observe("thermal",{{"gpuState","ready"},{"gpuTemperature",90}});
    QCOMPARE(events.size(),2);QVERIFY(events[0][0].toMap()["id"]!=events[1][0].toMap()["id"]);
    router.configure({entry("thermal")},"en");
    router.observe("thermal",{{"gpuState","ready"},{"gpuTemperature",90}});QCOMPARE(events.size(),2);
}
void IslandEventsTest::diskValidationAndDisable() {
    IslandEventRouter router;QSignalSpy events(&router,&IslandEventRouter::eventReady);
    router.configure({entry("storage")},"en");
    router.observe("storage",{{"state","ready"},{"id","C:"}});QCOMPARE(events.size(),0);
    router.observe("storage",{{"state","stale"},{"id","C:"},{"usedPercent",99}});QCOMPARE(events.size(),0);
    router.observe("storage",{{"state","ready"},{"id","C:"},{"usedPercent",95}});QCOMPARE(events.size(),1);
    router.configure({},"en");router.observe("storage",{{"state","ready"},{"id","D:"},{"usedPercent",95}});QCOMPARE(events.size(),1);
}
void IslandEventsTest::notificationsBaselineAndPrivacy() {
    IslandEventRouter router;QSignalSpy events(&router,&IslandEventRouter::eventReady);
    const auto enabled=entry("github",{{"includeNotifications",true}});
    router.configure({enabled},"en");
    auto reading=[](QString id,QString state="ready"){return QVariantMap{{"notificationState",state},{"notifications",QVariantList{QVariantMap{{"id",id},{"title","Review requested"},{"unread",true}}}}};};
    router.observe("github",reading("old"));QCOMPARE(events.size(),0);
    router.observe("github",reading("new","stale"));QCOMPARE(events.size(),0);
    router.observe("github",reading("new"));QCOMPARE(events.size(),1);
    router.observe("github",reading("new"));QCOMPARE(events.size(),1);
    router.configure({entry("github",{{"includeNotifications",false}})},"en");
    router.observe("github",reading("private"));QCOMPARE(events.size(),1);
    router.configure({enabled},"en");router.observe("github",reading("private"));QCOMPARE(events.size(),1);
}
void IslandEventsTest::disableFromEventSlot() {
    IslandEventRouter router;QSignalSpy events(&router,&IslandEventRouter::eventReady);
    router.configure({entry("thermal")},"en");
    connect(&router,&IslandEventRouter::eventReady,&router,[&]{router.configure({},"en");});
    router.observe("thermal",{{"cpuState","ready"},{"cpuTemperature",95},{"gpuState","ready"},{"gpuTemperature",95}});
    QCOMPARE(events.size(),1);
}
QTEST_GUILESS_MAIN(IslandEventsTest)
#include "tst_island_events.moc"

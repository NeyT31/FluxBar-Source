#include <QtTest>
#include <QRegularExpression>
#include <QMutex>
#include <QSemaphore>
#include <QScopeGuard>
#include <atomic>
#include <memory>
#include <stdexcept>
#include <limits>
#include <cmath>
#include "platform/windows/SystemSampler.h"
#include "services/SystemWidgets.h"
#include "services/ClockService.h"
#include "services/MediaService.h"

class SourceViewsTests : public QObject {
    Q_OBJECT
private slots:
    void ratesRejectResetsAndInvalidElapsedTime() {
        QCOMPARE(SystemSampler::bytesPerSecond(100,300,0.5),400.0);
        QCOMPARE(SystemSampler::bytesPerSecond(300,100,1),-1.0);
        QCOMPARE(SystemSampler::bytesPerSecond(100,100,1),0.0);
        QCOMPARE(SystemSampler::bytesPerSecond(0,100,0),-1.0);
        QCOMPARE(SystemSampler::bytesPerSecond(0,100,-1),-1.0);
        QCOMPARE(SystemSampler::bytesPerSecond(0,100,std::numeric_limits<double>::infinity()),-1.0);
        QCOMPARE(SystemSampler::bytesPerSecond(0,100,std::numeric_limits<double>::quiet_NaN()),-1.0);
    }

    void oneNetworkSampleContainsAllActiveViews() {
        SystemSampler sampler;
        auto network=sampler.sample(SystemSampler::Network).value("network").toMap();
        QVERIFY(network.contains("state"));
        QVERIFY(network.contains("interfaces"));
        QVERIFY(network.contains("byInterface"));
        QVERIFY(network.contains("automaticId"));
        if(network.value("state")=="unavailable") QSKIP("Network table unavailable on this host");
        const auto adapters=network.value("interfaces").toList();
        const auto views=network.value("byInterface").toMap();
        QCOMPARE(views.size(),adapters.size());
        if(adapters.isEmpty()) {
            QCOMPARE(network.value("state").toString(),QString("offline"));
            return;
        }
        for(const auto &adapter:adapters) {
            const auto item=adapter.toMap();
            const auto view=views.value(item.value("id").toString()).toMap();
            QCOMPARE(view.value("id"),item.value("id"));
            QCOMPARE(view.value("name"),item.value("name"));
            QCOMPARE(view.value("state").toString(),QString("loading"));
            QCOMPARE(view.value("receivedBps").toDouble(),-1.0);
            QCOMPARE(view.value("sentBps").toDouble(),-1.0);
        }

        // A missing selected adapter must not discard the other adapters' baselines.
        QTest::qWait(30);
        network=sampler.sample(SystemSampler::Network,"fluxbar-test-missing-interface").value("network").toMap();
        if(network.value("state")=="unavailable") QSKIP("Network table became unavailable");
        QCOMPARE(network.value("state").toString(),QString("offline"));
        const auto refreshed=network.value("byInterface").toMap();
        QVERIFY(refreshed.contains(network.value("automaticId").toString()) || refreshed.isEmpty());
        bool retained=false;
        for(auto it=views.cbegin();it!=views.cend();++it) {
            if(!refreshed.contains(it.key())) continue; // Real adapter may disconnect during test.
            const auto view=refreshed.value(it.key()).toMap();
            QCOMPARE(view.value("state").toString(),QString("ready"));
            QVERIFY(std::isfinite(view.value("receivedBps").toDouble()));
            QVERIFY(view.value("receivedBps").toDouble()>=0);
            QVERIFY(view.value("sentBps").toDouble()>=0);
            retained=true;
        }
        if(!retained) QSKIP("All initial adapters disconnected during sample");

        // Disabling network collection clears all previous adapter baselines.
        QVERIFY(!sampler.sample(0).contains("network"));
        network=sampler.sample(SystemSampler::Network).value("network").toMap();
        for(const auto &value:network.value("byInterface").toMap()) {
            const auto view=value.toMap();
            QCOMPARE(view.value("state").toString(),QString("loading"));
            QCOMPARE(view.value("receivedBps").toDouble(),-1.0);
        }
    }

    void independentNetworkViewsAndDisableInFlight() {
        SystemWidgets source;
        QCOMPARE(source.networkFor({}),source.network());
        QCOMPARE(source.networkFor("missing").value("state").toString(),QString("disabled"));
        source.setPollInterval(100);
        source.configure(SystemSampler::Network,"fluxbar-test-missing-interface");
        QTRY_VERIFY_WITH_TIMEOUT(source.network().contains("byInterface"),5000);
        const auto views=source.network().value("byInterface").toMap();
        for(auto it=views.cbegin();it!=views.cend();++it) {
            const auto view=source.networkFor(it.key());
            QCOMPARE(view.value("id").toString(),it.key());
            QCOMPARE(view.value("name"),it.value().toMap().value("name"));
            QCOMPARE(view.value("receivedBps"),it.value().toMap().value("receivedBps"));
        }
        if(source.network().value("state")!="unavailable") {
            QCOMPARE(source.network().value("state").toString(),QString("offline"));
            const auto automatic=source.networkFor({});
            if(!views.isEmpty()) {
                const auto automaticId=source.network().value("automaticId").toString();
                QVERIFY(!automaticId.isEmpty());
                QCOMPARE(automatic.value("id").toString(),automaticId);
                QCOMPARE(automatic.value("receivedBps"),views.value(automaticId).toMap().value("receivedBps"));
                QCOMPARE(automatic.value("sentBps"),views.value(automaticId).toMap().value("sentBps"));
                QCOMPARE(automatic.value("interfaces"),source.network().value("interfaces"));
                QVERIFY((QStringList{"loading","ready"}.contains(automatic.value("state").toString())));
            } else QCOMPARE(automatic.value("state").toString(),QString("offline"));
        }
        source.refresh();
        source.configure(0);
        QVERIFY(!source.active());
        QCOMPARE(source.networkFor("missing").value("state").toString(),QString("disabled"));
        QTest::qWait(300);
        QCOMPARE(source.network().value("state").toString(),QString("disabled"));
        QVERIFY(!source.network().contains("byInterface"));
        QVERIFY(source.histories().value("download").toList().isEmpty());
        QVERIFY(source.histories().value("upload").toList().isEmpty());
        QVERIFY(source.histories().value("interfaces").toMap().isEmpty());
    }

    void networkHistoriesUseEachActualInterfaceAndStayBounded() {
        SystemWidgets source;
        source.setPollInterval(60000);
        source.configure(SystemSampler::Network,"fluxbar-test-missing-interface");
        QTRY_VERIFY_WITH_TIMEOUT(source.network().contains("byInterface"),5000);
        const auto initial=source.network().value("byInterface").toMap();
        if(initial.isEmpty()) QSKIP("No active network adapters available for real history sampling");
        const auto id=source.network().value("automaticId").toString();
        QVERIFY(initial.contains(id));
        QCOMPARE(source.network().value("state").toString(),QString("offline"));
        QCOMPARE(source.histories().value("interfaces").toMap().value(id).toMap().value("download").toList().size(),1);

        for(int sample=0;sample<92;++sample) {
            QSignalSpy changed(&source,&SystemWidgets::changed);
            source.refresh();
            QTRY_VERIFY_WITH_TIMEOUT(changed.count()>0,3000);
            const auto views=source.network().value("byInterface").toMap();
            if(!views.contains(id)) QSKIP("Selected real adapter disconnected during history sampling");
            const auto graphs=source.histories().value("interfaces").toMap();
            QCOMPARE(graphs.keys(),views.keys());
            for(auto it=graphs.cbegin();it!=graphs.cend();++it) {
                const auto graph=it.value().toMap();
                const auto download=graph.value("download").toList(),upload=graph.value("upload").toList();
                QVERIFY(!download.isEmpty());QVERIFY(download.size()<=90);
                QCOMPARE(download.size(),upload.size());
                QCOMPARE(download.last(),views.value(it.key()).toMap().value("receivedBps"));
                QCOMPARE(upload.last(),views.value(it.key()).toMap().value("sentBps"));
            }
            const auto view=views.value(id).toMap();
            QCOMPARE(view.value("state").toString(),QString("ready"));
            QVERIFY(view.value("receivedBps").toDouble()>=0);
            QVERIFY(view.value("sentBps").toDouble()>=0);
        }
        const auto graph=source.histories().value("interfaces").toMap().value(id).toMap();
        QCOMPARE(graph.value("download").toList().size(),90);
        QCOMPARE(graph.value("upload").toList().size(),90);
        // The global legacy view remains offline while these real adapter graphs update.
        QCOMPARE(source.histories().value("download").toList().last().toDouble(),-1.0);
        const auto beforeSelection=source.histories().value("interfaces");
        source.configure(SystemSampler::Network,"fluxbar-test-other-missing-interface");
        QCOMPARE(source.histories().value("interfaces"),beforeSelection);
        QTRY_VERIFY_WITH_TIMEOUT(source.network().contains("byInterface"),3000);
        if(source.network().value("byInterface").toMap().contains(id))
            QCOMPARE(source.histories().value("interfaces").toMap().value(id).toMap().value("download").toList().size(),90);
        source.configure(0);
        QVERIFY(source.histories().value("interfaces").toMap().isEmpty());
        QTest::qWait(100);
        QVERIFY(source.histories().value("interfaces").toMap().isEmpty());
    }

    void secondsClockSharesLifecycleAndNotifications() {
        ClockService clock;
        const QRegularExpression hoursMinutesSeconds("^\\d{2}:\\d{2}:\\d{2}$");
        QVERIFY(hoursMinutesSeconds.match(clock.secondsTime()).hasMatch());
        QSignalSpy changes(&clock,&ClockService::changed);
        clock.configure(true,"en");
        QVERIFY(clock.active());
        const auto start=changes.count();
        QTRY_VERIFY_WITH_TIMEOUT(changes.count()>start,1600);
        clock.configure(false,"en");
        QVERIFY(!clock.active());
        const auto stopped=changes.count();
        QTest::qWait(1100);
        QCOMPARE(changes.count(),stopped);
        QVERIFY(hoursMinutesSeconds.match(clock.secondsTime()).hasMatch());
    }

    void mediaBatchDeduplicatesRequestedPlayers() {
        struct Reads {QMutex mutex;QStringList ids;};
        auto reads=std::make_shared<Reads>();
        MediaService media([reads](const QString &id,const QString &,const QString &) {
            {QMutexLocker lock(&reads->mutex);reads->ids.append(id);}
            const auto actual=id.isEmpty()?QString("player-A"):id;
            return QVariantMap{{"state","ready"},{"sessionId",actual},{"trackKey",actual+"/track"},{"title",actual}};
        });
        media.setPollInterval(60000);
        media.configureSessions({"player-A","player-B","player-A",QString{}});
        media.configure(true);
        QTRY_COMPARE_WITH_TIMEOUT(media.sessionData("player-B").value("state").toString(),QString("ready"),3000);
        QCOMPARE(media.sessionData("player-A").value("title").toString(),QString("player-A"));
        QCOMPARE(media.sessionData("player-B").value("title").toString(),QString("player-B"));
        QCOMPARE(media.sessionData({}).value("sessionId").toString(),QString("player-A"));
        {QMutexLocker lock(&reads->mutex);auto ids=reads->ids;ids.sort();QCOMPARE(ids,(QStringList{QString{},"player-A","player-B"}));}
        media.setSelectedSession("player-B");
        QTRY_COMPARE_WITH_TIMEOUT(media.data().value("sessionId").toString(),QString("player-B"),3000);
        QCOMPARE(media.sessionData({}).value("sessionId").toString(),QString("player-A"));
    }

    void mediaExplicitReadCannotAdoptAnotherPlayer() {
        auto commands=std::make_shared<std::atomic<int>>(0);
        MediaService media([commands](const QString &,const QString &,const QString &command) {
            if(!command.isEmpty())++(*commands);
            return QVariantMap{{"state","ready"},{"sessionId","player-B"},{"trackKey","B/track"}};
        });
        media.setPollInterval(60000);
        media.configureSessions({"player-A","player-B",QString{}});
        media.configure(true);
        QTRY_COMPARE_WITH_TIMEOUT(media.sessionData("player-A").value("state").toString(),QString("idle"),3000);
        QCOMPARE(media.sessionData("player-B").value("sessionId").toString(),QString("player-B"));
        media.commandForSession("player-A","toggle");
        QTest::qWait(50);
        QCOMPARE(commands->load(),0);
    }

    void mediaAutomaticCommandIgnoresLegacySelection() {
        struct State {QMutex mutex;QStringList targets;};
        auto state=std::make_shared<State>();
        MediaService media([state](const QString &id,const QString &,const QString &command) {
            if(!command.isEmpty()) {QMutexLocker lock(&state->mutex);state->targets.append(id);}
            const auto actual=id.isEmpty()?QString("player-A"):id;
            return QVariantMap{{"state","ready"},{"sessionId",actual},{"trackKey",actual+"/track"}};
        });
        media.setPollInterval(60000);
        media.configureSessions({QString{},"player-A","player-B"});
        media.setSelectedSession("player-B");
        media.configure(true);
        QTRY_COMPARE_WITH_TIMEOUT(media.data().value("sessionId").toString(),QString("player-B"),3000);
        QCOMPARE(media.sessionData({}).value("sessionId").toString(),QString("player-A"));
        media.commandForSession({},"next");
        media.command("previous");
        auto count=[&]{QMutexLocker lock(&state->mutex);return state->targets.size();};
        QTRY_COMPARE_WITH_TIMEOUT(count(),2,3000);
        {QMutexLocker lock(&state->mutex);QCOMPARE(state->targets,(QStringList{"player-A","player-B"}));}
    }

    void mediaQueuedCommandsKeepClosedTarget() {
        struct State {
            QMutex mutex;QStringList targets;
            QSemaphore entered,release;
            std::atomic_bool closed{false};
            std::atomic<int> commandCount{0};
        };
        auto state=std::make_shared<State>();
        MediaService media([state](const QString &id,const QString &,const QString &command) {
            if(!command.isEmpty()) {
                {QMutexLocker lock(&state->mutex);state->targets.append(id);}
                if(++state->commandCount==1) {state->entered.release();state->release.acquire();}
            }
            if(id=="player-A" && state->closed.load())
                return QVariantMap{{"state","idle"},{"artwork",""},{"commandAccepted",false}};
            const auto actual=id.isEmpty()?(state->closed.load()?QString("player-B"):QString("player-A")):id;
            return QVariantMap{{"state","ready"},{"sessionId",actual},{"trackKey",actual+"/track"}};
        });
        const auto unblock=qScopeGuard([&]{state->release.release();});
        media.setPollInterval(60000);
        media.configureSessions({"player-A",QString{}});
        media.configure(true);
        QTRY_COMPARE_WITH_TIMEOUT(media.sessionData("player-A").value("state").toString(),QString("ready"),3000);
        media.commandForSession("player-A","next");
        media.commandForSession("player-A","next");
        QTRY_VERIFY_WITH_TIMEOUT(state->entered.available()>0,3000);
        state->closed.store(true);state->release.release();
        QTRY_COMPARE_WITH_TIMEOUT(state->commandCount.load(),2,3000);
        QTRY_COMPARE_WITH_TIMEOUT(media.sessionData("player-A").value("state").toString(),QString("idle"),3000);
        QTRY_COMPARE_WITH_TIMEOUT(media.sessionData({}).value("sessionId").toString(),QString("player-B"),3000);
        {QMutexLocker lock(&state->mutex);QCOMPARE(state->targets,(QStringList{"player-A","player-A"}));}
    }

    void mediaDisableCancelsRemainingBatchAndDropsReply() {
        struct State {QSemaphore entered,release;std::atomic<int> reads{0};};
        auto state=std::make_shared<State>();
        MediaService media([state](const QString &id,const QString &,const QString &) {
            if(++state->reads==1) {state->entered.release();state->release.acquire();}
            return QVariantMap{{"state","ready"},{"sessionId",id.isEmpty()?"player-A":id}};
        });
        const auto unblock=qScopeGuard([&]{state->release.release();});
        media.setPollInterval(60000);
        media.configureSessions({"player-A","player-B",QString{}});
        media.configure(true);
        QTRY_VERIFY_WITH_TIMEOUT(state->entered.available()>0,3000);
        media.configure(false);
        state->release.release();
        QTest::qWait(150);
        QCOMPARE(media.data().value("state").toString(),QString("disabled"));
        QCOMPARE(media.sessionData("player-A").value("state").toString(),QString("disabled"));
        QCOMPARE(state->reads.load(),1);
        QVERIFY(!media.active());
    }

    void mediaFailuresAndSessionLimitArePerView() {
        auto reads=std::make_shared<std::atomic<int>>(0);
        MediaService media([reads](const QString &id,const QString &,const QString &) -> QVariantMap {
            ++(*reads);
            if(id=="player-0")throw std::runtime_error("test failure");
            return {{"state","ready"},{"sessionId",id.isEmpty()?"automatic":id}};
        });
        media.setPollInterval(60000);
        QStringList sessions{QString{}};
        for(int i=0;i<12;++i)sessions.append(QString("player-%1").arg(i));
        media.configureSessions(sessions);media.configure(true);
        QTRY_COMPARE_WITH_TIMEOUT(media.sessionData("player-11").value("state").toString(),QString("limited"),3000);
        QCOMPARE(media.sessionData("player-0").value("state").toString(),QString("unavailable"));
        QCOMPARE(media.sessionData("player-1").value("state").toString(),QString("ready"));
        QCOMPARE(media.sessionData({}).value("state").toString(),QString("ready"));
        QCOMPARE(reads->load(),9); // One automatic view and at most eight explicit players.
    }
};

QTEST_GUILESS_MAIN(SourceViewsTests)
#include "tst_source_views.moc"

#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include "services/OnlineWidgetService.h"

class OnlineTests:public QObject {
    Q_OBJECT
    static QVariantMap ecb(){
        return OnlineWidgetService::parseEcb(R"(<Envelope><Cube><Cube time="2026-12-03"><Cube currency="USD" rate="1.2"/><Cube currency="GBP" rate="0.8"/></Cube><Cube time="2026-12-02"><Cube currency="USD" rate="1.1"/><Cube currency="GBP" rate="0.75"/></Cube></Cube></Envelope>)");
    }
private slots:
    void referenceRatesPreserveFixingAndCrossRateHistory(){
        const auto data=ecb();QCOMPARE(data["source"].toString(),QString("ECB"));QCOMPARE(data["records"].toList().size(),2);
        const auto view=OnlineWidgetService::currencyView(data,"USD",{"EUR","GBP"});
        const auto items=view["items"].toList();QCOMPARE(items.size(),2);
        QVERIFY(qAbs(items[0].toMap()["value"].toDouble()-1.0/1.2)<1e-10);
        QVERIFY(qAbs(items[1].toMap()["value"].toDouble()-0.8/1.2)<1e-10);
        QCOMPARE(view["asOf"].toString(),QString("2026-12-03"));QVERIFY(view["reference"].toBool());
        QCOMPARE(items[0].toMap()["history"].toList().first().toMap()["date"].toString(),QString("2026-12-02"));
        QVERIFY(items[0].toMap().contains("changePercent"));
        QCOMPARE(OnlineWidgetService::currencyView(data,"RUB",{"USD"})["state"].toString(),QString("unavailable"));
    }
    void cbrNominalAndEncodingAreAppliedBeforeCrossRates(){
        auto bytes=QByteArray(R"(<?xml version="1.0" encoding="windows-1251"?><ValCurs Date="03.12.2026"><Valute><CharCode>JPY</CharCode><Nominal>100</Nominal><Name>)");
        bytes+=QByteArray::fromHex("d2e5f1f2");bytes+=R"(</Name><Value>50,00</Value></Valute><Valute><CharCode>USD</CharCode><Nominal>1</Nominal><Value>100,00</Value></Valute></ValCurs>)";
        const auto data=OnlineWidgetService::parseCbr(bytes);QVERIFY(!data.isEmpty());
        const auto view=OnlineWidgetService::currencyView(data,"USD",{"RUB","JPY"});
        QCOMPARE(view["items"].toList()[0].toMap()["value"].toDouble(),100.0);
        QCOMPARE(view["items"].toList()[1].toMap()["value"].toDouble(),200.0);
        QVERIFY(!view["items"].toList()[0].toMap().contains("changePercent")); // no invented previous fixing
    }
    void hostileAndUnsupportedXmlDoesNotBecomeAQuote(){
        QVERIFY(OnlineWidgetService::parseEcb("<!DOCTYPE x [<!ENTITY x SYSTEM 'file:///private'>]><x>&x;</x>").isEmpty());
        QVERIFY(OnlineWidgetService::parseEcb("<Cube time='bad'><Cube currency='USD' rate='1'/></Cube>").isEmpty());
        QVERIFY(OnlineWidgetService::parseEcb("<Cube time='2026-12-03'><Cube currency='USD' rate='NaN'/></Cube>").isEmpty());
        QVERIFY(OnlineWidgetService::parseCbr("<ValCurs Date='03.12.2026'><Valute><CharCode>USD</CharCode><Nominal>0</Nominal><Value>100</Value></Valute></ValCurs>").isEmpty());
        QVERIFY(OnlineWidgetService::parseEcb(QByteArray(2*1024*1024+1,'x')).isEmpty());
    }
    void staleCacheRetainsObservationTimeAndCannotMasqueradeAsFresh(){
        auto data=ecb();data["state"]="stale";const auto fetched=data["fetchedAt"];
        const auto view=OnlineWidgetService::currencyView(data,"EUR",{"USD"});
        QCOMPARE(view["state"].toString(),QString("stale"));QCOMPARE(view["fetchedAt"],fetched);
        QTemporaryDir directory;QFile file(directory.filePath("currency-v1.json"));QVERIFY(file.open(QIODevice::WriteOnly));
        file.write(QJsonDocument(QJsonObject{{"version",1},{"ECB",QJsonObject::fromVariantMap(data)}}).toJson());file.close();
        OnlineWidgetService service(directory.path(),false);
        service.m_entries={QVariantMap{{"typeId","currency"},{"instanceId","a"},{"enabled",true}}};
        const auto cached=service.dataFor("currency",{{"base","EUR"},{"currencies",QStringList{"USD"}}});
        QCOMPARE(cached["state"].toString(),QString("stale"));QCOMPARE(cached["fetchedAt"],fetched);
        service.configure({});QVERIFY(!service.active());QCOMPARE(service.dataFor("currency")["state"].toString(),QString("disabled"));
        QVERIFY(!service.setGitHubToken("test-not-a-user-secret")); // test fixture never opens Credential Manager
    }
    void independentViewsDoNotReceiveOptedOutPersonalNotifications(){
        QTemporaryDir directory;OnlineWidgetService service(directory.path(),false);
        service.m_entries={QVariantMap{{"typeId","github"},{"enabled",true}}};
        service.m_github["notifications"]={{"state","ready"},{"notifications",QVariantList{QVariantMap{{"title","private test fixture"}}}},{"fetchedAt","2026-12-03T10:00:00Z"}};
        const auto optedOut=service.dataFor("github",{{"includeNotifications",false}});
        QVERIFY(optedOut["notifications"].toList().isEmpty());QCOMPARE(optedOut["notificationState"].toString(),QString("disabled"));QVERIFY(optedOut["observedAt"].toString().isEmpty());
        const auto optedIn=service.dataFor("github",{{"includeNotifications",true}});
        QCOMPARE(optedIn["notifications"].toList().size(),1);
        service.m_notificationAfter=9999999999;service.m_pollSeconds=86400;service.m_rateRemaining=0;
        service.resetCredentialPolicy();QCOMPARE(service.m_notificationAfter,0);QCOMPARE(service.m_pollSeconds,60);QCOMPARE(service.m_rateRemaining,-1);
    }
    void githubListsAreBoundedAndDoNotCountPullRequestsAsIssues(){
        const auto rows=OnlineWidgetService::githubItems("[{\"id\":1,\"number\":2,\"title\":\"<img src=x>\",\"html_url\":\"https://github.com/a/b/issues/2\"},{\"id\":3,\"title\":\"PR\",\"pull_request\":{}},{\"id\":4,\"title\":\"unsafe\",\"html_url\":\"file:///x\"}]","issues");
        QCOMPARE(rows.size(),2);QCOMPARE(rows[0].toMap()["title"].toString(),QString("<img src=x>"));QVERIFY(rows[1].toMap()["url"].toString().isEmpty());
        QVERIFY(OnlineWidgetService::validRepository("qt/qtbase"));QVERIFY(!OnlineWidgetService::validRepository("../private"));QVERIFY(!OnlineWidgetService::validRepository("owner/a/b"));
        QTemporaryDir directory;OnlineWidgetService service(directory.path(),false);
        QVERIFY(!service.openLink("http://github.com/a/b"));QVERIFY(!service.openLink("https://github.com.evil/a"));QVERIFY(!service.openLink("javascript:alert(1)"));
    }
    void livePublicSourcesWhenExplicitlyRequested(){
        if(qEnvironmentVariable("FLUXBAR_LIVE_ONLINE_TEST")!="1")QSKIP("Public network verification is an explicit separate check");
        QTemporaryDir directory;OnlineWidgetService service(directory.path(),false);
        service.configure({QVariantMap{{"enabled",true},{"typeId","currency"},{"instanceId","currency"},{"settings",QVariantMap{{"base","EUR"},{"currencies",QStringList{"USD"}}}},{"refreshMs",3600000}},
            QVariantMap{{"enabled",true},{"typeId","github"},{"instanceId","github"},{"settings",QVariantMap{{"repositories",QStringList{"qt/qtbase"}}}},{"refreshMs",60000}},
            QVariantMap{{"enabled",true},{"typeId","currency"},{"instanceId","rub"},{"settings",QVariantMap{{"base","USD"},{"currencies",QStringList{"RUB"}}}},{"refreshMs",3600000}}});
        QTRY_VERIFY_WITH_TIMEOUT(service.dataFor("currency",{{"base","EUR"},{"currencies",QStringList{"USD"}}})["state"]!="loading",20000);
        const auto rates=service.dataFor("currency",{{"base","EUR"},{"currencies",QStringList{"USD"}}});
        QVERIFY2(rates["state"]=="ready"||rates["state"]=="stale","No usable official ECB response");
        QTRY_VERIFY_WITH_TIMEOUT(service.dataFor("github",{{"repositories",QStringList{"qt/qtbase"}}})["state"]=="ready",25000);
        const QVariantMap rubOptions{{"base","USD"},{"currencies",QStringList{"RUB"}}};
        QTRY_VERIFY_WITH_TIMEOUT(service.dataFor("currency",rubOptions)["state"]=="ready"||service.dataFor("currency",rubOptions)["state"]=="stale",20000);
        const auto rub=service.dataFor("currency",rubOptions);
        qInfo()<<"PUBLIC_SOURCE_CHECK"<<rates["source"]<<rates["asOf"]<<rub["source"]<<rub["asOf"]<<"github=public-no-token";
        service.configure({});QVERIFY(!service.active());
    }
    void unrelatedSourcesDoNotBlockEachOtherAndDisableCancelsBoth(){
        QTemporaryDir directory;OnlineWidgetService service(directory.path(),false);
        // Unsupported schemes produce local queued replies, without network I/O.
        service.enqueue({"repo","info",QUrl("fixture-only://github"),true});
        service.enqueue({"ECB","currency",QUrl("fixture-only://rates"),false});
        service.pump();QVERIFY(service.m_reply);QVERIFY(service.m_currencyReply);
        service.cancel();QVERIFY(!service.m_reply);QVERIFY(!service.m_currencyReply);QVERIFY(service.m_jobs.isEmpty());
    }
};
QTEST_GUILESS_MAIN(OnlineTests)
#include "tst_online.moc"

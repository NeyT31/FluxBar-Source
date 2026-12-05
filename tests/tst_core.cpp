#include <QtTest>
#include <QTemporaryDir>
#include <QFile>
#include "storage/SettingsManager.h"
#include "widgets/WidgetManager.h"
#include "services/HardwareMonitor.h"
#include "services/LauncherService.h"
class CoreTests:public QObject {
    Q_OBJECT
private slots:
    void islandChoicesPersistWithoutPersonalDefaults() {
        QTemporaryDir dir;const auto path=dir.filePath("ambient.json");SettingsManager settings(path);QVERIFY(settings.weatherPlace().isEmpty());QVERIFY(!settings.weatherOnboardingDone());
        settings.setIslandWidget("weather",false);settings.setIslandWidget("fake",true);QCOMPARE(settings.islandWidgets().size(),5);
        settings.setWeatherPlace({{"name","Test city"},{"latitude",51.5},{"longitude",-0.1}});settings.setWeatherOnboardingDone(true);
        settings.setWeatherPlace({{"name","Invalid"},{"latitude",999},{"longitude",0}});
        SettingsManager restored(path);QVERIFY(!restored.islandWidgets()["weather"].toBool());QCOMPARE(restored.weatherPlace()["name"].toString(),QString("Test city"));QVERIFY(restored.weatherOnboardingDone());
        WidgetManager widgets(&restored);restored.setIslandClock(false);restored.setIslandCalendar(false);restored.setIslandMusic(false);
        for(const auto &id:restored.islandWidgets().keys())restored.setIslandWidget(id,false);
        QVERIFY(!widgets.clockRequested());restored.setIslandWidget("happ",true);QVERIFY(widgets.clockRequested());
    }
    void settingsRoundtrip() {
        QTemporaryDir d; const QString p=d.filePath("nested/settings.json");
        {SettingsManager s(p); s.setTheme("minimal"); s.setLanguage("en"); s.setPanelHeight(64); s.setOpacity(0.65); s.setRadius(14); QVERIFY(s.error().isEmpty());}
        SettingsManager s(p); QCOMPARE(s.theme(),"minimal"); QCOMPARE(s.language(),"en"); QCOMPARE(s.panelHeight(),64); QCOMPARE(s.opacity(),0.65); QCOMPARE(s.radius(),14);
    }
    void validation() {
        QTemporaryDir d; SettingsManager s(d.filePath("settings.json"));
        s.setTheme("invalid"); QCOMPARE(s.theme(),"glass"); s.setLanguage("bad"); QCOMPARE(s.language(),"ru");
        s.setPanelHeight(-1); QCOMPARE(s.panelHeight(),44); s.setOpacity(8); QCOMPARE(s.opacity(),1.0); s.setRadius(999); QCOMPARE(s.radius(),36);
    }
    void replacementStartupIsExplicitAndPersisted() {
        QTemporaryDir d;const auto path=d.filePath("settings.json");
        SettingsManager settings(path);QVERIFY(!settings.replaceOnLaunch());
        settings.setReplaceOnLaunch(true);
        SettingsManager reloaded(path);QVERIFY(reloaded.replaceOnLaunch());
        reloaded.applyProfile("Minimal");QVERIFY(reloaded.replaceOnLaunch());
        reloaded.setReplaceOnLaunch(false);
        SettingsManager independent(path);QVERIFY(!independent.replaceOnLaunch());
    }
    void corruptSettings() {
        QTemporaryDir d; auto path=d.filePath("settings.json"); QFile f(path); QVERIFY(f.open(QIODevice::WriteOnly)); f.write("{broken"); f.close();
        SettingsManager s(path); QVERIFY(!s.error().isEmpty()); QCOMPARE(s.theme(),"glass");
        s.setTheme("fluent"); QVERIFY(QFile::exists(path+".backup")); QVERIFY(s.error().isEmpty());
        SettingsManager reloaded(path); QCOMPARE(reloaded.theme(),"fluent");
    }
    void widgetsAndReset() {
        QTemporaryDir d; SettingsManager s(d.filePath("settings.json")); WidgetManager w(&s);
        QCOMPARE(w.widgets().size(),10);QCOMPARE(w.leftWidgets().size(),3);QCOMPARE(w.rightWidgets().size(),4);QVERIFY(w.centerWidgets().isEmpty());
        w.setEnabled("cpu",false);QVERIFY(!w.enabled("cpu"));QCOMPARE(w.rightWidgets().size(),3);
        w.setRegion("ram","left");QCOMPARE(w.rightWidgets().size(),2);QCOMPARE(w.leftWidgets().size(),4);
        auto index=[&](const QString &id){auto list=w.widgets();for(int i=0;i<list.size();++i) if(list[i].toMap()["id"]==id) return i;return -1;};
        const int clockIndex=index("clock");w.move("clock",-1);QCOMPARE(index("clock"),clockIndex-1);
        w.setEnabled("fake",true);QVERIFY(!w.enabled("fake"));
        s.reset();QVERIFY(w.enabled("cpu"));QCOMPARE(w.rightWidgets().size(),4);
        QVERIFY(w.clockRequested());QVERIFY(w.musicRequested());s.setIslandMusic(false);QVERIFY(!w.musicRequested());
        s.setIslandEnabled(false);s.setIslandReturnWidgets(false);QVERIFY(!w.clockRequested());QVERIFY(!w.musicRequested());
        s.setIslandReturnWidgets(true);w.setEnabled("music",true);QVERIFY(w.clockRequested());QVERIFY(w.musicRequested());
        QCOMPARE(w.rightWidgets().size(),6);

    }
    void cpuArithmetic() {
        using namespace SystemMetrics;
        auto p=cpuPercent({100,200,100},{140,260,140}); QVERIFY(p); QCOMPARE(*p,60.0);
        QVERIFY(!cpuPercent({100,200,100},{100,200,100}));
        QVERIFY(!cpuPercent({100,200,100},{90,260,140}));
        QVERIFY(!cpuPercent({0,0,0},{500,10,10}));
    }
    void realMetricsAndDisable() {
        HardwareMonitor h; h.configure(true,true); QVERIFY(h.active());
#ifdef Q_OS_WIN
        QCOMPARE(h.ramState(),"ready"); QVERIFY(h.ramTotalGb()>0); QVERIFY(h.ramUsedGb()<=h.ramTotalGb());
        QTRY_COMPARE_WITH_TIMEOUT(h.cpuState(),QString("ready"),5000); QVERIFY(h.cpu()>=0 && h.cpu()<=100);
        QVERIFY(!h.cpuHistory().isEmpty()); QVERIFY(!h.ramHistory().isEmpty());
#endif
        h.configure(false,false); QVERIFY(!h.active()); QCOMPARE(h.cpuState(),"disabled"); QCOMPARE(h.ramState(),"disabled");
        QVERIFY(h.cpuHistory().isEmpty()); QVERIFY(h.ramHistory().isEmpty());
        h.configure(false,true); QVERIFY(h.active()); QCOMPARE(h.cpuState(),"disabled");
    }
    void launcherRejectsInvalidPath() {
        QTemporaryDir d; SettingsManager s(d.filePath("settings.json")); LauncherService launcher(&s);
        QVERIFY(!launcher.launch("https://example.com")); QVERIFY(!launcher.launch("cmd.exe /c echo hello"));
        QVERIFY(!launcher.error().isEmpty());
        launcher.refresh(); QTRY_VERIFY_WITH_TIMEOUT(!launcher.loading(),10000);
    }
    void pinsPersistIncludingEmptyList() {
        QTemporaryDir d; const QString config=d.filePath("settings.json");
        const QString path=d.filePath("sample.exe"); QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly)); file.close();
        {
            SettingsManager s(config); s.setPins({}); LauncherService launcher(&s);
            QVERIFY(launcher.pinned().isEmpty());
            launcher.togglePin(path,"Sample"); QVERIFY(launcher.isPinned(path));
            QCOMPARE(launcher.pinned().size(),1);
        }
        {
            SettingsManager s(config); LauncherService launcher(&s);
            QVERIFY(launcher.isPinned(path)); launcher.togglePin(path,"Sample");
            QVERIFY(launcher.pinned().isEmpty());
        }
        SettingsManager s(config); LauncherService launcher(&s);
        QVERIFY(launcher.pinned().isEmpty());
    }
};
QTEST_GUILESS_MAIN(CoreTests)
#include "tst_core.moc"



#include <QtTest>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>

#include "storage/SettingsManager.h"
#include "widgets/WidgetCatalog.h"
#include "widgets/WidgetEngine.h"
#include "widgets/WidgetManager.h"

namespace {
bool writeBytes(const QString &path, const QByteArray &bytes) {
    QFile file(path);
    return file.open(QIODevice::WriteOnly) && file.write(bytes) == bytes.size();
}

QByteArray readBytes(const QString &path) {
    QFile file(path);
    return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray{};
}

QJsonObject widget(const QString &id = "cpu-one", const QString &type = "cpu",
                   const QString &zone = "desktop") {
    return {{"instanceId", id}, {"typeId", type}, {"zone", zone},
            {"order", 0}, {"enabled", true}, {"format", "expanded"},
            {"width", 320}, {"height", 240}, {"refreshMs", 2000},
            {"settings", QJsonObject{}},
            {"desktop", QJsonObject{{"screen", ""}, {"x", 24}, {"y", 96},
                                     {"locked", true}, {"snap", true}}}};
}

QJsonObject configuration(const QJsonArray &rows = {}) {
    return {{"version", 1}, {"instances", rows}};
}

QVariantMap demand(const WidgetEngine &engine, const QString &source) {
    for (const auto &value : engine.demands()) {
        const auto item = value.toMap();
        if (item.value("source").toString() == source) return item;
    }
    return {};
}
}

class WidgetEngineTests : public QObject {
    Q_OBJECT
private slots:
    void visualSettingsPreserveCachedCatalogAndInstanceModels() {
        QTemporaryDir directory;SettingsManager settings(directory.filePath("precise-models.json"));WidgetManager manager(&settings);
        auto engine=manager.engine();const auto catalog=engine->catalog(),instances=engine->instances(),demands=engine->demands();
        QSignalSpy catalogChanged(engine,&WidgetEngine::catalogChanged),instancesChanged(engine,&WidgetEngine::instancesChanged),
            demandsChanged(engine,&WidgetEngine::demandsChanged),policyChanged(engine,&WidgetEngine::policyChanged),
            backendChanged(engine,&WidgetEngine::changed),facadeChanged(&manager,&WidgetManager::changed);
        settings.setOpacity(0.7);settings.setVisual("panelOpacity",0.85);settings.setVisual("spacing",4);settings.setTheme("minimal");
        QCOMPARE(backendChanged.count(),4);QCOMPARE(catalogChanged.count(),0);QCOMPARE(instancesChanged.count(),0);
        QCOMPARE(demandsChanged.count(),0);QCOMPARE(policyChanged.count(),0);QCOMPARE(facadeChanged.count(),0);
        const auto catalogAgain=engine->catalog(),instancesAgain=engine->instances(),demandsAgain=engine->demands();
        QCOMPARE(catalogAgain,catalog);QCOMPARE(instancesAgain,instances);QCOMPARE(demandsAgain,demands);
        QCOMPARE(static_cast<const void *>(catalogAgain.constData()),static_cast<const void *>(catalog.constData()));
        QCOMPARE(static_cast<const void *>(instancesAgain.constData()),static_cast<const void *>(instances.constData()));
        QCOMPARE(static_cast<const void *>(demandsAgain.constData()),static_cast<const void *>(demands.constData()));
        for(int i=0;i<20;++i){QCOMPARE(engine->instance("legacy:cpu")["typeId"].toString(),QString("cpu"));QVERIFY(engine->requested("cpu"));QCOMPARE(engine->catalog(),catalog);}
        QCOMPARE(catalogChanged.count(),0);QCOMPARE(instancesChanged.count(),0);QCOMPARE(demandsChanged.count(),0);
    }

    void modelSignalsFollowLanguageDimensionsAndEffectiveDemand() {
        QTemporaryDir directory;SettingsManager settings(directory.filePath("precise-signals.json"));WidgetManager manager(&settings);auto engine=manager.engine();
        const auto originalInstances=engine->instances(),originalDemands=engine->demands();
        QSignalSpy catalogChanged(engine,&WidgetEngine::catalogChanged),instancesChanged(engine,&WidgetEngine::instancesChanged),
            demandsChanged(engine,&WidgetEngine::demandsChanged),policyChanged(engine,&WidgetEngine::policyChanged),facadeChanged(&manager,&WidgetManager::changed);
        settings.setLanguage("en");
        QCOMPARE(catalogChanged.count(),1);QCOMPARE(instancesChanged.count(),1);QCOMPARE(demandsChanged.count(),0);QCOMPARE(policyChanged.count(),0);QCOMPARE(facadeChanged.count(),1);
        QVERIFY(engine->instances()!=originalInstances);QCOMPARE(engine->instance("legacy:cpu")["name"].toString(),QString("Processor"));QCOMPARE(engine->demands(),originalDemands);
        const auto translatedCatalog=engine->catalog();
        catalogChanged.clear();instancesChanged.clear();demandsChanged.clear();facadeChanged.clear();
        QVERIFY(engine->updateInstance("legacy:cpu",{{"width",108}}));
        QCOMPARE(instancesChanged.count(),1);QCOMPARE(catalogChanged.count(),0);QCOMPARE(demandsChanged.count(),0);QCOMPARE(policyChanged.count(),0);QCOMPARE(facadeChanged.count(),1);
        const auto sameCatalog=engine->catalog(),sameDemands=engine->demands();
        QCOMPARE(static_cast<const void *>(sameCatalog.constData()),static_cast<const void *>(translatedCatalog.constData()));
        QCOMPARE(static_cast<const void *>(sameDemands.constData()),static_cast<const void *>(originalDemands.constData()));
        instancesChanged.clear();facadeChanged.clear();
        QVERIFY(engine->updateInstance("legacy:cpu",{{"refreshMs",1000}}));
        QCOMPARE(instancesChanged.count(),1);QCOMPARE(demandsChanged.count(),1);QCOMPARE(catalogChanged.count(),0);
        instancesChanged.clear();demandsChanged.clear();facadeChanged.clear();
        engine->setSurfaceActive("bottom.left",false);
        QCOMPARE(policyChanged.count(),1);QCOMPARE(instancesChanged.count(),0);QCOMPARE(demandsChanged.count(),1);QCOMPARE(facadeChanged.count(),1);
        const auto before=engine->configuration();
        QVERIFY(!engine->updateInstance("legacy:cpu",{{"width","invalid"}}));
        QCOMPARE(engine->configuration(),before);QCOMPARE(instancesChanged.count(),0);QCOMPARE(demandsChanged.count(),1);QCOMPARE(facadeChanged.count(),1);
    }

    void ambientPolicyNotifiesEvenWhenDemandMapIsEmpty() {
        QTemporaryDir directory;SettingsManager settings(directory.filePath("ambient-policy.json"));WidgetManager manager(&settings);auto engine=manager.engine();
        QVERIFY(engine->applyConfiguration(configuration(),false));QVERIFY(engine->demands().isEmpty());QVERIFY(manager.clockRequested());
        QSignalSpy policyChanged(engine,&WidgetEngine::policyChanged),demandsChanged(engine,&WidgetEngine::demandsChanged),instancesChanged(engine,&WidgetEngine::instancesChanged),facadeChanged(&manager,&WidgetManager::changed);
        settings.setIslandCalendar(false);
        QCOMPARE(policyChanged.count(),1);QCOMPARE(demandsChanged.count(),0);QCOMPARE(instancesChanged.count(),0);QCOMPARE(facadeChanged.count(),1);QVERIFY(!manager.clockRequested());
    }

    void migrationPreservesLegacyDocumentAndBackup() {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath("settings.json");
        const QJsonObject legacy{
            {"schema", 1}, {"layoutVersion", 4}, {"theme", "fluent"},
            {"language", "en"}, {"bottomMargin", 7}, {"replaceOnLaunch", false},
            {"pins", QJsonArray{QJsonObject{{"path", "C:/Example/App.exe"}, {"name", "Example"}}}},
            {"applicationOrder", QJsonArray{"example-a", "example-b"}},
            {"visual", QJsonObject{{"motion", 1}, {"accent", "#A2E8CE"}}},
            {"weatherPlace", QJsonObject{{"name", "Fixture city"}, {"latitude", 10.0}, {"longitude", 20.0}}},
            {"islandWidgets", QJsonObject{{"weather", false}, {"screen", true}}},
            {"widgets", QJsonObject{
                {"cpu", QJsonObject{{"enabled", false}, {"region", "left"}, {"width", 91}, {"order", 3}}},
                {"ram", QJsonObject{{"enabled", true}, {"region", "right"}, {"width", 87}, {"order", 2}}}}},
            {"futureSetting", QJsonObject{{"preserveMe", true}}}
        };
        const auto original = QJsonDocument(legacy).toJson();
        QVERIFY(writeBytes(path, original));

        QJsonObject migrated;
        {
            SettingsManager settings(path);
            WidgetEngine engine(&settings);
            QVERIFY2(engine.error().isEmpty(), qPrintable(engine.error()));
            const auto document = settings.document();
            for (auto item = legacy.begin(); item != legacy.end(); ++item)
                QCOMPARE(document.value(item.key()), item.value());
            QVERIFY(WidgetEngine::validate(engine.configuration()));
            QCOMPARE(engine.instance("legacy:cpu").value("zone").toString(), QString("bottom.left"));
            QCOMPARE(engine.instance("legacy:cpu").value("width").toInt(), 91);
            QVERIFY(!engine.instance("legacy:cpu").value("enabled").toBool());
            QCOMPARE(engine.instance("legacy:ram").value("order").toInt(), 2);
            QVERIFY(!engine.instance("island:weather").value("enabled").toBool());
            QCOMPARE(readBytes(path + ".v006.backup"), original);
            migrated = engine.configuration();
            QVERIFY(!engine.canUndo());
            QVERIFY(!engine.canRedo());
            settings.setBottomMargin(9);
        }

        SettingsManager reloaded(path);
        WidgetEngine second(&reloaded);
        QCOMPARE(second.configuration(), migrated);
        QCOMPARE(reloaded.bottomMargin(), 9);
        QCOMPARE(readBytes(path + ".v006.backup"), original);
        QVERIFY(!second.canUndo());
        QVERIFY(!second.canRedo());
    }

    void duplicateInstancesHaveIndependentSettingsAndStableIds() {
        QTemporaryDir directory;
        const auto path = directory.filePath("settings.json");
        SettingsManager settings(path);
        WidgetEngine engine(&settings);
        QVERIFY(engine.applyConfiguration(configuration(), false));
        const auto first = engine.add("clock", "desktop");
        QVERIFY(!first.isEmpty());
        const QVariantMap firstOptions{{"seconds", false}, {"date", true}};
        QVERIFY(engine.updateInstance(first, {{"settings", firstOptions}, {"width", 220}}));
        const auto second = engine.duplicate(first);
        QVERIFY(!second.isEmpty());
        QVERIFY(second != first);
        QCOMPARE(engine.instance(second).value("settings").toMap(), firstOptions);
        const QVariantMap secondOptions{{"seconds", true}, {"date", false}};
        QVERIFY(engine.updateInstance(second, {{"settings", secondOptions}, {"width", 360}}));
        QCOMPARE(engine.instance(first).value("settings").toMap(), firstOptions);
        QCOMPARE(engine.instance(first).value("width").toInt(), 220);
        QCOMPARE(engine.instance(second).value("settings").toMap(), secondOptions);
        QCOMPARE(engine.instance(second).value("width").toInt(), 360);

        SettingsManager restoredSettings(path);
        WidgetEngine restored(&restoredSettings);
        QCOMPARE(restored.instances().size(), 2);
        QCOMPARE(restored.instance(first).value("settings").toMap(), firstOptions);
        QCOMPARE(restored.instance(second).value("settings").toMap(), secondOptions);
        QVERIFY(restored.remove(first));
        QVERIFY(restored.instance(first).isEmpty());
        QCOMPARE(restored.instance(second).value("instanceId").toString(), second);
    }

    void migrationNormalizesInvalidLegacyGeometryWithoutLosingOriginalFields() {
        QTemporaryDir directory;
        const auto path = directory.filePath("settings.json");
        const QJsonObject legacyWidgets{
            {"network", QJsonObject{{"region", "unknown"}, {"width", 9000}, {"order", 99999}}},
            {"cpu", QJsonObject{{"region", "desktop"}, {"width", 9000}, {"order", -40}, {"enabled", false}}},
            {"ram", QJsonObject{{"region", "right"}, {"width", 1}}},
            {"launcher", QJsonObject{{"region", "left"}, {"width", 9000}, {"enabled", false}}}
        };
        const QJsonObject legacy{{"schema", 1}, {"layoutVersion", 4}, {"widgets", legacyWidgets}};
        const auto bytes = QJsonDocument(legacy).toJson();
        QVERIFY(writeBytes(path, bytes));
        SettingsManager settings(path);
        WidgetEngine engine(&settings);
        QVERIFY2(engine.error().isEmpty(), qPrintable(engine.error()));
        QVERIFY(WidgetEngine::validate(engine.configuration()));
        QCOMPARE(settings.document().value("widgets").toObject(), legacyWidgets);
        QCOMPARE(readBytes(path + ".v006.backup"), bytes);
        QCOMPARE(engine.instance("legacy:network").value("zone").toString(), QString("bottom.left"));
        QCOMPARE(engine.instance("legacy:network").value("width").toInt(), 240);
        QCOMPARE(engine.instance("legacy:network").value("order").toInt(), 10000);
        QCOMPARE(engine.instance("legacy:cpu").value("zone").toString(), QString("bottom.right"));
        QCOMPARE(engine.instance("legacy:cpu").value("order").toInt(), 0);
        QVERIFY(!engine.instance("legacy:cpu").value("enabled").toBool());
        QCOMPARE(engine.instance("legacy:ram").value("width").toInt(), 38);
        QCOMPARE(engine.instance("legacy:launcher").value("zone").toString(), QString("bottom.center"));
        QCOMPARE(engine.instance("legacy:launcher").value("width").toInt(), 60);
        QVERIFY(engine.instance("legacy:launcher").value("enabled").toBool());
    }

    void migrationRefusesDirectoryInPlaceOfBackup() {
        QTemporaryDir directory;
        const auto path = directory.filePath("settings.json");
        const auto backup = path + ".v006.backup";
        const QJsonObject legacy{{"schema", 1}, {"layoutVersion", 4}, {"theme", "fluent"}};
        const auto bytes = QJsonDocument(legacy).toJson();
        QVERIFY(writeBytes(path, bytes));
        QVERIFY(QDir().mkdir(backup));
        {
            SettingsManager settings(path);
            QSignalSpy changed(&settings, &SettingsManager::changed);
            WidgetEngine engine(&settings);
            QVERIFY(!engine.error().isEmpty());
            QCOMPARE(settings.document(), legacy);
            QVERIFY(!settings.document().contains("widgetEngine"));
            QCOMPARE(readBytes(path), bytes);
            QCOMPARE(changed.count(), 0);
            QVERIFY(!engine.canUndo());
        }
        QVERIFY(QDir().rmdir(backup));
        SettingsManager settings(path);
        WidgetEngine engine(&settings);
        QVERIFY2(engine.error().isEmpty(), qPrintable(engine.error()));
        QVERIFY(WidgetEngine::validate(engine.configuration()));
        QCOMPARE(readBytes(backup), bytes);
    }

    void sourcesAreSharedAndStopAfterLastEligibleConsumer() {
        QTemporaryDir directory;
        SettingsManager settings(directory.filePath("settings.json"));
        WidgetEngine engine(&settings);
        QVERIFY(engine.applyConfiguration(configuration(), false));
        const auto cpu = engine.add("cpu", "desktop");
        const auto ram = engine.add("ram", "bottom.right");
        const auto anotherCpu = engine.duplicate(cpu);
        QVERIFY(!cpu.isEmpty() && !ram.isEmpty() && !anotherCpu.isEmpty());
        QVERIFY(engine.updateInstance(anotherCpu, {{"refreshMs", 5000}}));
        QCOMPARE(engine.demands().size(), 1);
        auto shared = demand(engine, "hardware");
        QCOMPARE(shared.value("references").toInt(), 3);
        QCOMPARE(shared.value("intervalMs").toInt(), 2000);
        auto channels = shared.value("channels").toStringList();
        channels.sort();
        QCOMPARE(channels, (QStringList{"cpu", "ram"}));
        QVERIFY(engine.requested("cpu"));

        QSignalSpy changed(&engine, &WidgetEngine::changed);
        engine.setSurfaceActive("desktop", false);
        QCOMPARE(changed.count(), 1);
        QVERIFY(!engine.requested("cpu"));
        QVERIFY(engine.requested("ram"));
        QCOMPARE(demand(engine, "hardware").value("references").toInt(), 1);
        engine.setSurfaceActive("desktop", false);
        QCOMPARE(changed.count(), 1);
        engine.setSurfaceActive("desktop", true);
        QCOMPARE(demand(engine, "hardware").value("references").toInt(), 3);
        QVERIFY(engine.remove(cpu));
        QCOMPARE(engine.interval("cpu"), 5000);
        QVERIFY(engine.updateInstance(anotherCpu, {{"enabled", false}}));
        QVERIFY(!engine.requested("cpu"));
        QCOMPARE(demand(engine, "hardware").value("references").toInt(), 1);
        QVERIFY(engine.remove(ram));
        QVERIFY(engine.demands().isEmpty());
        QVERIFY(!engine.requested("ram"));
    }

    void islandLifecycleRespectsExistingFeatureSwitches() {
        QTemporaryDir directory;
        SettingsManager settings(directory.filePath("settings.json"));
        WidgetEngine engine(&settings);
        QVERIFY(engine.applyConfiguration(configuration(), false));
        const auto weather = engine.add("weather", "island.hover");
        const auto calendar = engine.add("calendar", "island.expanded");
        QVERIFY(!weather.isEmpty() && !calendar.isEmpty());
        QVERIFY(engine.requested("weather"));
        QVERIFY(engine.requested("calendar"));
        settings.setIslandCalendar(false);
        QVERIFY(!engine.requested("calendar"));
        settings.setIslandEnabled(false);
        QVERIFY(!engine.requested("weather"));
        QVERIFY(engine.demands().isEmpty());
        settings.setIslandEnabled(true);
        QVERIFY(engine.requested("weather"));
        QVERIFY(!engine.requested("calendar"));
    }

    void sharedSourcesKeepIndependentChannelIntervals() {
        QTemporaryDir directory;
        SettingsManager settings(directory.filePath("settings.json"));
        WidgetEngine engine(&settings);
        QVERIFY(engine.applyConfiguration(configuration(), false));
        const auto cpu = engine.add("cpu", "desktop");
        const auto ram = engine.add("ram", "desktop");
        QVERIFY(!cpu.isEmpty() && !ram.isEmpty());
        QVERIFY(engine.updateInstance(cpu, {{"refreshMs", 5000}}));
        auto shared = demand(engine, "hardware");
        auto intervals = shared.value("channelIntervals").toMap();
        QCOMPARE(shared.value("intervalMs").toInt(), 2000);
        QCOMPARE(intervals.value("cpu").toInt(), 5000);
        QCOMPARE(intervals.value("ram").toInt(), 2000);
        const auto quickCpu = engine.duplicate(cpu);
        QVERIFY(!quickCpu.isEmpty());
        QVERIFY(engine.updateInstance(quickCpu, {{"refreshMs", 1000}}));
        shared = demand(engine, "hardware");
        intervals = shared.value("channelIntervals").toMap();
        QCOMPARE(shared.value("references").toInt(), 3);
        QCOMPARE(shared.value("intervalMs").toInt(), 1000);
        QCOMPARE(intervals.value("cpu").toInt(), 1000);
        QCOMPARE(intervals.value("ram").toInt(), 2000);
        QVERIFY(engine.remove(quickCpu));
        QVERIFY(engine.updateInstance(ram, {{"enabled", false}}));
        shared = demand(engine, "hardware");
        intervals = shared.value("channelIntervals").toMap();
        QCOMPARE(shared.value("references").toInt(), 1);
        QCOMPARE(shared.value("intervalMs").toInt(), 5000);
        QCOMPARE(intervals.value("cpu").toInt(), 5000);
        QVERIFY(!intervals.contains("ram"));
    }

    void movingLargeDesktopWidgetNormalizesSizeBeforeBottomPlacement() {
        QTemporaryDir directory;
        SettingsManager settings(directory.filePath("settings.json"));
        WidgetEngine engine(&settings);
        QVERIFY(engine.applyConfiguration(configuration(), false));
        const auto cpu = engine.add("cpu", "desktop");
        const auto ram = engine.add("ram", "bottom.right");
        QVERIFY(!cpu.isEmpty() && !ram.isEmpty());
        QVERIFY(engine.updateInstance(cpu, {{"format", "custom"}, {"width", 720}, {"height", 720}}));
        QCOMPARE(engine.instance(cpu).value("width").toInt(), 720);
        QCOMPARE(engine.instance(cpu).value("height").toInt(), 720);
        QVERIFY(engine.move(cpu, "bottom.right", ram));
        const auto compact = engine.instance(cpu);
        QCOMPARE(compact.value("format").toString(), QString("compact"));
        QVERIFY(compact.value("width").toInt() <= 240);
        QVERIFY(compact.value("height").toInt() <= 80);
        QVERIFY(WidgetEngine::validate(engine.configuration()));
        const auto right = engine.zoneInstances("bottom.right");
        QCOMPARE(right.size(), 2);
        QCOMPARE(right.first().toMap().value("instanceId").toString(), cpu);
        QCOMPARE(right.last().toMap().value("instanceId").toString(), ram);
        QVERIFY(engine.move(cpu, "island.expanded"));
        const auto expanded = engine.instance(cpu);
        QCOMPARE(expanded.value("format").toString(), QString("expanded"));
        QVERIFY(expanded.value("width").toInt() >= 160);
        QVERIFY(expanded.value("height").toInt() >= 100);
        QVERIFY(WidgetEngine::validate(engine.configuration()));
    }

    void invalidConfiguration_data() {
        QTest::addColumn<QJsonObject>("candidate");
        auto row = widget();
        auto add = [](const char *name, const QJsonObject &value) {
            QTest::newRow(name) << configuration(QJsonArray{value});
        };
        auto value = row; value["instanceId"] = ""; add("empty-instance-id", value);
        value = row; value["instanceId"] = QString(97, QLatin1Char('a')); add("long-instance-id", value);
        value = row; value["typeId"] = ""; add("empty-type-id", value);
        value = row; value["zone"] = "unsupported"; add("invalid-zone", value);
        value = row; value["format"] = "gigantic"; add("invalid-format", value);
        value = row; value["enabled"] = "true"; add("enabled-wrong-type", value);
        value = row; value["settings"] = QJsonArray{}; add("settings-wrong-type", value);
        value = row; value["settings"] = QJsonObject{{"unknownOption", true}}; add("unknown-individual-setting", value);
        value = widget("clock-one", "clock"); value["settings"] = QJsonObject{{"seconds", "yes"}}; add("individual-setting-wrong-type", value);
        value = widget("focus-one", "focus"); value["settings"] = QJsonObject{{"workMinutes", 999}}; add("individual-setting-outside-bounds", value);
        value = row; value["desktop"] = "position"; add("desktop-wrong-type", value);
        value = row; value["refreshMs"] = -1; add("negative-interval", value);
        value = row; value["refreshMs"] = 999; add("interval-below-source-minimum", value);
        value = row; value["refreshMs"] = 3600001; add("interval-too-large", value);
        value = row; value["refreshMs"] = "2000"; add("interval-wrong-type", value);
        value = row; value["width"] = 1601; add("width-too-large", value);
        value = row; value["height"] = 23; add("height-too-small", value);
        value = row; value["width"] = QJsonValue(); add("width-null", value);
        value = row; value["desktop"] = QJsonObject{{"x", 100001}, {"y", 0}}; add("desktop-outside-safe-range", value);
        value = row; value["typeId"] = "future-widget"; add("enabled-unknown-type", value);
        value = widget("start", "launcher", "bottom.left"); value["format"] = "compact"; value["width"] = 38; value["height"] = 40; value["refreshMs"] = 0;
        add("start-outside-center", value);
        value["zone"] = "bottom.center";
        auto expandedStart = value; expandedStart["format"] = "expanded";
        add("unsupported-start-format", expandedStart);
        auto another = value; another["instanceId"] = "other-start";
        QTest::newRow("duplicate-start") << configuration(QJsonArray{value, another});
        QTest::newRow("duplicate-instance-id") << configuration(QJsonArray{row, row});
        auto wrongVersion = configuration(QJsonArray{row}); wrongVersion["version"] = 2;
        QTest::newRow("unsupported-version") << wrongVersion;
        QTest::newRow("missing-instance-array") << QJsonObject{{"version", 1}};
        QJsonArray excessive;
        for (int i = 0; i < 129; ++i) { value = row; value["instanceId"] = QString::number(i); excessive.append(value); }
        QTest::newRow("too-many-instances") << configuration(excessive);
        value = row; value["settings"] = QJsonObject{{"payload", QString(513 * 1024, QLatin1Char('x'))}};
        add("oversized-document", value);
    }

    void invalidConfiguration() {
        QFETCH(QJsonObject, candidate);
        QTemporaryDir directory;
        SettingsManager settings(directory.filePath("settings.json"));
        WidgetEngine engine(&settings);
        const auto before = engine.configuration();
        QSignalSpy changed(&engine, &WidgetEngine::changed);
        QSignalSpy history(&engine, &WidgetEngine::historyChanged);
        QString error;
        QVERIFY(!WidgetEngine::validate(candidate, &error));
        QVERIFY(!error.isEmpty());
        QVERIFY(!engine.applyConfiguration(candidate));
        QCOMPARE(engine.configuration(), before);
        QCOMPARE(changed.count(), 0);
        QCOMPARE(history.count(), 0);
        QVERIFY(!engine.canUndo());
        QVERIFY(!engine.error().isEmpty());
    }

    void disabledUnknownTypeSurvivesRoundTripWithoutCollection() {
        QTemporaryDir directory;
        const auto path = directory.filePath("settings.json");
        auto unknown = widget("future:one", "org.example.future");
        unknown["enabled"] = false;
        unknown["settings"] = QJsonObject{{"unrecognized", QJsonArray{1, 2, 3}}};
        const auto expected = configuration(QJsonArray{unknown});
        {
            SettingsManager settings(path);
            WidgetEngine engine(&settings);
            QVERIFY(engine.applyConfiguration(expected));
            QCOMPARE(engine.configuration(), expected);
            QCOMPARE(engine.instances().size(), 1);
            QCOMPARE(engine.instance("future:one").value("state").toString(), QString("unavailable"));
            QVERIFY(!engine.requested("org.example.future"));
            QVERIFY(engine.demands().isEmpty());
        }
        SettingsManager settings(path);
        WidgetEngine engine(&settings);
        QCOMPARE(engine.configuration(), expected);
        QVERIFY(!engine.updateInstance("future:one", {{"enabled", true}}));
        QCOMPARE(engine.configuration(), expected);
    }

    void invalidPersistedInstanceIsQuarantinedWithoutRewritingTheFile() {
        QTemporaryDir directory;
        const auto path = directory.filePath("settings.json");
        auto brokenCpu = widget("bad-cpu");
        brokenCpu["refreshMs"] = -1;
        const auto workingRam = widget("good-ram", "ram");
        const QJsonObject document{{"schema", 1}, {"layoutVersion", 4},
                                   {"widgetEngine", configuration(QJsonArray{brokenCpu, workingRam})}};
        const auto bytes = QJsonDocument(document).toJson();
        QVERIFY(writeBytes(path, bytes));
        SettingsManager settings(path);
        WidgetEngine engine(&settings);
        QVERIFY(!engine.error().isEmpty());
        QCOMPARE(settings.document(), document);
        QCOMPARE(readBytes(path), bytes);
        QVERIFY(!engine.instance("bad-cpu").value("enabled").toBool());
        QCOMPARE(engine.instance("bad-cpu").value("state").toString(), QString("error"));
        QVERIFY(!engine.requested("cpu"));
        QVERIFY(engine.requested("ram"));
        QCOMPARE(demand(engine, "hardware").value("references").toInt(), 1);
        QVERIFY(!engine.canUndo());
        QVERIFY(!engine.canRedo());
    }

    void unsupportedPersistedVersionDisablesCollectionWithoutDowngrade() {
        QTemporaryDir directory;
        const auto path = directory.filePath("settings.json");
        auto future = configuration(QJsonArray{widget("cpu-future")});
        future["version"] = 2;
        const QJsonObject document{{"schema", 1}, {"layoutVersion", 4}, {"widgetEngine", future}};
        const auto bytes = QJsonDocument(document).toJson();
        QVERIFY(writeBytes(path, bytes));
        SettingsManager settings(path);
        WidgetEngine engine(&settings);
        QVERIFY(!engine.error().isEmpty());
        QCOMPARE(settings.document(), document);
        QCOMPARE(engine.configuration(), future);
        QCOMPARE(readBytes(path), bytes);
        QCOMPARE(engine.instances().size(), 1);
        QVERIFY(!engine.instance("cpu-future").value("enabled").toBool());
        QVERIFY(!engine.requested("cpu"));
        QVERIFY(engine.demands().isEmpty());
        QVERIFY(!QFile::exists(path + ".v006.backup"));
    }

    void duplicatePersistedInstanceIdsDoNotDuplicateCollection() {
        QTemporaryDir directory;
        const auto path = directory.filePath("settings.json");
        const auto cpu = widget("duplicate-cpu");
        const QJsonObject document{{"schema", 1}, {"layoutVersion", 4},
                                   {"widgetEngine", configuration(QJsonArray{cpu, cpu})}};
        const auto bytes = QJsonDocument(document).toJson();
        QVERIFY(writeBytes(path, bytes));
        SettingsManager settings(path);
        WidgetEngine engine(&settings);
        QVERIFY(!engine.error().isEmpty());
        const auto instances = engine.instances();
        QCOMPARE(instances.size(), 2);
        QVERIFY(instances.first().toMap().value("enabled").toBool());
        QVERIFY(!instances.last().toMap().value("enabled").toBool());
        QCOMPARE(instances.last().toMap().value("state").toString(), QString("error"));
        QCOMPARE(demand(engine, "hardware").value("references").toInt(), 1);
        QCOMPARE(readBytes(path), bytes);
    }

    void duplicatePersistedStartButtonsAreQuarantined() {
        QTemporaryDir directory;
        const auto path = directory.filePath("settings.json");
        auto first = widget("first-start", "launcher", "bottom.center");
        first["format"] = "compact"; first["width"] = 38; first["height"] = 40; first["refreshMs"] = 0;
        auto second = first;
        second["instanceId"] = "second-start";
        second["order"] = 1;
        const QJsonObject document{{"schema", 1}, {"layoutVersion", 4},
                                   {"widgetEngine", configuration(QJsonArray{first, second})}};
        const auto bytes = QJsonDocument(document).toJson();
        QVERIFY(writeBytes(path, bytes));
        SettingsManager settings(path);
        WidgetEngine engine(&settings);
        QVERIFY(!engine.error().isEmpty());
        QVERIFY(engine.instance("first-start").value("enabled").toBool());
        QVERIFY(!engine.instance("second-start").value("enabled").toBool());
        QCOMPARE(engine.instance("second-start").value("state").toString(), QString("error"));
        QCOMPARE(engine.zoneInstances("bottom.center").size(), 1);
        QCOMPARE(demand(engine, "launcher").value("references").toInt(), 1);
        QCOMPARE(readBytes(path), bytes);
    }

    void undoRedoCheckpointRollbackAndBranching() {
        QTemporaryDir directory;
        SettingsManager settings(directory.filePath("settings.json"));
        WidgetEngine engine(&settings);
        const auto empty = configuration();
        QVERIFY(engine.applyConfiguration(empty, false));
        engine.checkpoint();
        const auto cpu = engine.add("cpu", "desktop");
        QVERIFY(!cpu.isEmpty());
        const auto one = engine.configuration();
        const auto second = engine.duplicate(cpu);
        QVERIFY(!second.isEmpty());
        const auto two = engine.configuration();
        QVERIFY(engine.canUndo());
        QVERIFY(!engine.canRedo());
        QVERIFY(engine.undo());
        QCOMPARE(engine.configuration(), one);
        QVERIFY(engine.canRedo());
        QVERIFY(engine.redo());
        QCOMPARE(engine.configuration(), two);
        QVERIFY(engine.rollback());
        QCOMPARE(engine.configuration(), empty);
        QVERIFY(engine.undo());
        QCOMPARE(engine.configuration(), two);
        QVERIFY(engine.undo());
        QCOMPARE(engine.configuration(), one);
        QVERIFY(engine.canRedo());
        QVERIFY(engine.updateInstance(cpu, {{"enabled", false}}));
        QVERIFY(!engine.canRedo());
        QVERIFY(!engine.redo());
        QVERIFY(engine.undo());
        QCOMPARE(engine.configuration(), one);
        const auto before = engine.configuration();
        QVERIFY(!engine.updateInstance(cpu, {{"instanceId", "replacement"}}));
        QCOMPARE(engine.configuration(), before);
    }

    void interactivePreviewOnlyChangesLiveViewsUntilOneCommit() {
        QTemporaryDir directory;const auto path=directory.filePath("preview.json");
        SettingsManager settings(path);WidgetEngine engine(&settings);
        const auto base=configuration(QJsonArray{widget()});
        QVERIFY(engine.applyConfiguration(base,false));
        const auto bytes=readBytes(path);QVERIFY(!bytes.isEmpty());
        QVERIFY(!engine.beginInteractiveChange("cpu-one"));
        QVERIFY(!engine.interactiveChange());QVERIFY(!engine.canUndo());
        engine.setEditMode(true);
        QSignalSpy settingsChanged(&settings,&SettingsManager::changed);
        QSignalSpy viewsChanged(&engine,&WidgetEngine::changed);
        QSignalSpy historyChanged(&engine,&WidgetEngine::historyChanged);
        QVERIFY(engine.beginInteractiveChange("cpu-one"));
        QVERIFY(engine.interactiveChange());QCOMPARE(engine.interactiveInstanceId(),QString("cpu-one"));
        for(int width=330;width<=500;width+=10) {
            QVERIFY(engine.previewInstance("cpu-one",{{"width",width},{"height",260}}));
            QCOMPARE(engine.instance("cpu-one")["width"].toInt(),width);
            QCOMPARE(engine.configuration(),base);QCOMPARE(readBytes(path),bytes);
        }
        QVERIFY(viewsChanged.count()>=18);QCOMPARE(settingsChanged.count(),0);QCOMPARE(historyChanged.count(),0);
        QVERIFY(!engine.canUndo());QVERIFY(!engine.canRedo());
        QVERIFY(engine.previewInstance("cpu-one",{{"enabled",false}}));
        QVERIFY(!engine.requested("cpu"));QVERIFY(demand(engine,"hardware").isEmpty());
        QVERIFY(engine.previewInstance("cpu-one",{{"enabled",true},{"refreshMs",1000}}));
        QVERIFY(engine.requested("cpu"));QCOMPARE(demand(engine,"hardware")["intervalMs"].toInt(),1000);
        QCOMPARE(settingsChanged.count(),0);QCOMPARE(readBytes(path),bytes);
        const auto finalRows=engine.instances();QCOMPARE(finalRows.size(),1);
        QVERIFY(engine.commitInteractiveChange());
        QVERIFY(!engine.interactiveChange());QVERIFY(engine.interactiveInstanceId().isEmpty());
        QCOMPARE(settingsChanged.count(),1);QCOMPARE(historyChanged.count(),1);
        QCOMPARE(engine.instance("cpu-one")["width"].toInt(),500);
        QVERIFY(readBytes(path)!=bytes);QVERIFY(engine.canUndo());
        QVERIFY(engine.undo());QCOMPARE(engine.configuration(),base);QVERIFY(!engine.canUndo());
        QVERIFY(!engine.undo());QVERIFY(engine.redo());
        QCOMPARE(engine.instance("cpu-one")["width"].toInt(),500);
    }

    void interactivePreviewClampsAndRejectsBadPatchesWithoutWriting() {
        QTemporaryDir directory;const auto path=directory.filePath("bounded-preview.json");
        SettingsManager settings(path);WidgetEngine engine(&settings);
        const auto base=configuration(QJsonArray{widget()});QVERIFY(engine.applyConfiguration(base,false));
        const auto bytes=readBytes(path);engine.setEditMode(true);
        QVERIFY(engine.beginInteractiveChange("cpu-one"));
        QVERIFY(engine.previewInstance("cpu-one",{{"width",1.0e100},{"height",-1000}}));
        QCOMPARE(engine.instance("cpu-one")["width"].toInt(),720);
        QCOMPARE(engine.instance("cpu-one")["height"].toInt(),100);
        QVERIFY(engine.previewInstance("cpu-one",{{"width",465.6}}));
        QCOMPARE(engine.instance("cpu-one")["width"].toInt(),466);
        const auto view=engine.instance("cpu-one");
        QVERIFY(!engine.previewInstance("cpu-one",{{"width","not a number"}}));
        QVERIFY(!engine.previewInstance("cpu-one",{{"instanceId","different"}}));
        QVERIFY(!engine.previewInstance("cpu-one",{{"zone","invalid"}}));
        QVERIFY(!engine.previewInstance("different",{{"width",500}}));
        QCOMPARE(engine.instance("cpu-one"),view);QCOMPARE(engine.configuration(),base);
        QCOMPARE(readBytes(path),bytes);QVERIFY(engine.interactiveChange());
        QVERIFY(engine.cancelInteractiveChange());
        QCOMPARE(engine.instance("cpu-one")["width"].toInt(),320);
        QVERIFY(!engine.interactiveChange());QVERIFY(!engine.cancelInteractiveChange());
        QVERIFY(!engine.canUndo());QCOMPARE(readBytes(path),bytes);
        QVERIFY(engine.beginInteractiveChange("cpu-one"));
        QVERIFY(engine.previewInstance("cpu-one",{{"width",500}}));
        engine.setEditMode(false);
        QVERIFY(!engine.interactiveChange());QCOMPARE(engine.configuration(),base);
        QCOMPARE(engine.instance("cpu-one")["width"].toInt(),320);QCOMPARE(readBytes(path),bytes);
        QVERIFY(!engine.previewInstance("cpu-one",{{"width",450}}));
        QVERIFY(!engine.beginInteractiveChange("cpu-one"));
    }

    void explicitEditorPreviewDoesNotEnableSurfaceDragging() {
        QTemporaryDir directory;const auto path=directory.filePath("editor-preview.json");
        SettingsManager settings(path);WidgetEngine engine(&settings);
        const auto base=configuration(QJsonArray{widget()});QVERIFY(engine.applyConfiguration(base,false));
        const auto bytes=readBytes(path);
        QSignalSpy editModeChanged(&engine,&WidgetEngine::editModeChanged);
        QSignalSpy settingsChanged(&settings,&SettingsManager::changed);
        QVERIFY(!engine.editMode());QVERIFY(engine.beginEditorChange("cpu-one"));
        QVERIFY(engine.interactiveChange());QVERIFY(!engine.editMode());
        QVERIFY(engine.previewInstance("cpu-one",{{"width",410}}));
        QCOMPARE(engine.instance("cpu-one")["width"].toInt(),410);QCOMPARE(readBytes(path),bytes);
        QVERIFY(!engine.beginInteractiveChange("cpu-one")); // Explicit editor access is not a global permission.
        QVERIFY(engine.interactiveChange());QVERIFY(!engine.editMode());
        QVERIFY(engine.commitInteractiveChange());QCOMPARE(settingsChanged.count(),1);
        QCOMPARE(editModeChanged.count(),0);QVERIFY(!engine.editMode());
        QVERIFY(engine.undo());QCOMPARE(engine.configuration(),base);
        QVERIFY(engine.beginEditorChange("cpu-one"));
        settingsChanged.clear();
        QVERIFY(engine.previewInstance("cpu-one",{{"width",320}}));
        QVERIFY(engine.commitInteractiveChange()); // No-op gestures do not write or create an undo step.
        QCOMPARE(settingsChanged.count(),0);QVERIFY(!engine.canUndo());
    }

    void successfulNoOpClearsValidationErrorWithoutWritingOrHistory() {
        QTemporaryDir directory;const auto path=directory.filePath("noop-preview.json");
        SettingsManager settings(path);WidgetEngine engine(&settings);
        const auto base=configuration(QJsonArray{widget()});QVERIFY(engine.applyConfiguration(base,false));
        const auto bytes=readBytes(path);
        QSignalSpy settingsChanged(&settings,&SettingsManager::changed);
        QSignalSpy historyChanged(&engine,&WidgetEngine::historyChanged);
        QVERIFY(engine.beginEditorChange("cpu-one"));
        QVERIFY(!engine.previewInstance("cpu-one",{{"width","invalid"}}));
        QVERIFY(!engine.error().isEmpty());
        QVERIFY(engine.previewInstance("cpu-one",{{"width",320}}));
        QVERIFY(engine.error().isEmpty());
        QVERIFY(!engine.previewInstance("cpu-one",{{"height","invalid"}}));
        QVERIFY(!engine.error().isEmpty());
        QVERIFY(engine.commitInteractiveChange());
        QVERIFY(engine.error().isEmpty());QVERIFY(!engine.interactiveChange());
        QVERIFY(!engine.updateInstance("cpu-one",{{"width","invalid"}}));
        QVERIFY(!engine.error().isEmpty());
        QVERIFY(engine.updateInstance("cpu-one",{{"width",320}}));
        QVERIFY(engine.error().isEmpty());
        QCOMPARE(settingsChanged.count(),0);QCOMPARE(historyChanged.count(),0);
        QCOMPARE(readBytes(path),bytes);QCOMPARE(engine.configuration(),base);
        QVERIFY(!engine.canUndo());QVERIFY(!engine.canRedo());
    }

    void deactivatingTheEditedSurfaceCancelsOnlyItsPreview() {
        QTemporaryDir directory;const auto path=directory.filePath("hidden-preview.json");
        SettingsManager settings(path);WidgetEngine engine(&settings);
        const auto base=configuration(QJsonArray{widget()});QVERIFY(engine.applyConfiguration(base,false));
        const auto bytes=readBytes(path);QSignalSpy settingsChanged(&settings,&SettingsManager::changed);
        QVERIFY(engine.beginEditorChange("cpu-one"));QVERIFY(engine.previewInstance("cpu-one",{{"width",500}}));
        engine.setSurfaceActive("bottom.left",false);
        QVERIFY(engine.interactiveChange());QCOMPARE(engine.instance("cpu-one")["width"].toInt(),500);
        QSignalSpy viewsChanged(&engine,&WidgetEngine::changed);
        engine.setSurfaceActive("desktop",false);
        QCOMPARE(viewsChanged.count(),1);QVERIFY(!engine.interactiveChange());
        QCOMPARE(engine.instance("cpu-one")["width"].toInt(),320);
        QVERIFY(!engine.requested("cpu"));QVERIFY(engine.demands().isEmpty());
        QVERIFY(!engine.commitInteractiveChange());
        QCOMPARE(settingsChanged.count(),0);QCOMPARE(readBytes(path),bytes);
        QVERIFY(!engine.canUndo());QVERIFY(!engine.canRedo());
        engine.setSurfaceActive("desktop",true);QVERIFY(engine.requested("cpu"));
        QCOMPARE(engine.configuration(),base);
    }

    void externalSettingsChangesCancelInteractivePreview() {
        QTemporaryDir directory;const auto path=directory.filePath("external-preview.json");
        SettingsManager settings(path);WidgetEngine engine(&settings);
        const auto base=configuration(QJsonArray{widget()});QVERIFY(engine.applyConfiguration(base,false));
        QVERIFY(engine.beginEditorChange("cpu-one"));
        QVERIFY(engine.previewInstance("cpu-one",{{"width",500}}));
        settings.setTheme("minimal");
        QVERIFY(!engine.interactiveChange());QCOMPARE(engine.configuration(),base);
        QCOMPARE(engine.instance("cpu-one")["width"].toInt(),320);QCOMPARE(settings.theme(),QString("minimal"));
        QVERIFY(!engine.canUndo());
        QVERIFY(engine.beginEditorChange("cpu-one"));
        QVERIFY(engine.previewInstance("cpu-one",{{"width",510}}));
        auto external=base;auto rows=external["instances"].toArray();auto row=rows[0].toObject();row["width"]=390;rows[0]=row;external["instances"]=rows;
        QVERIFY(settings.setSection("widgetEngine",external));
        const auto externalBytes=readBytes(path);
        QVERIFY(!engine.interactiveChange());QCOMPARE(engine.configuration(),external);
        QCOMPARE(engine.instance("cpu-one")["width"].toInt(),390);
        QVERIFY(!engine.commitInteractiveChange());QCOMPARE(readBytes(path),externalBytes);
        QVERIFY(!engine.canUndo());
    }

    void closingPreviewCannotOverwriteReentrantExternalEdit() {
        QTemporaryDir directory;SettingsManager settings(directory.filePath("reentrant-preview.json"));WidgetEngine engine(&settings);
        const auto base=configuration(QJsonArray{widget()});QVERIFY(engine.applyConfiguration(base,false));
        QVERIFY(engine.beginEditorChange("cpu-one"));QVERIFY(engine.previewInstance("cpu-one",{{"width",500}}));
        auto external=base;auto rows=external["instances"].toArray();auto row=rows[0].toObject();row["width"]=380;rows[0]=row;external["instances"]=rows;
        bool editOnClose=true;
        connect(&engine,&WidgetEngine::interactiveChangeChanged,&settings,[&]{
            if(editOnClose&&!engine.interactiveChange()){editOnClose=false;settings.setSection("widgetEngine",external);}
        });
        QVERIFY(!engine.commitInteractiveChange());
        QCOMPARE(engine.configuration(),external);QCOMPARE(engine.instance("cpu-one")["width"].toInt(),380);
        QVERIFY(!engine.canUndo());QVERIFY(!engine.interactiveChange());
    }

    void otherEditorOperationsCancelPreview_data() {
        QTest::addColumn<QString>("operation");
        for(const auto &name:QStringList{"add","duplicate","remove","update","move","apply","undo","redo","reset","checkpoint","rollback","invalid-update"})
            QTest::newRow(qPrintable(name))<<name;
    }
    void otherEditorOperationsCancelPreview() {
        QFETCH(QString,operation);
        QTemporaryDir directory;SettingsManager settings(directory.filePath("other-editor.json"));WidgetEngine engine(&settings);
        const auto base=configuration(QJsonArray{widget()});QVERIFY(engine.applyConfiguration(base,false));engine.checkpoint();
        if(operation=="undo"||operation=="redo"){
            QVERIFY(engine.updateInstance("cpu-one",{{"width",340}}));
            if(operation=="redo")QVERIFY(engine.undo());
        }
        QVERIFY(engine.beginEditorChange("cpu-one"));QVERIFY(engine.previewInstance("cpu-one",{{"width",500}}));
        if(operation=="add")QVERIFY(!engine.add("ram","desktop").isEmpty());
        else if(operation=="duplicate")QVERIFY(!engine.duplicate("cpu-one").isEmpty());
        else if(operation=="remove")QVERIFY(engine.remove("cpu-one"));
        else if(operation=="update")QVERIFY(engine.updateInstance("cpu-one",{{"width",360}}));
        else if(operation=="move")QVERIFY(engine.move("cpu-one","bottom.right"));
        else if(operation=="apply")QVERIFY(engine.applyConfiguration(base));
        else if(operation=="undo")QVERIFY(engine.undo());
        else if(operation=="redo")QVERIFY(engine.redo());
        else if(operation=="reset")QVERIFY(engine.resetLayout());
        else if(operation=="checkpoint")engine.checkpoint();
        else if(operation=="rollback")QVERIFY(engine.rollback());
        else if(operation=="invalid-update")QVERIFY(!engine.updateInstance("cpu-one",{{"width","invalid"}}));
        QVERIFY(!engine.interactiveChange());QVERIFY(engine.interactiveInstanceId().isEmpty());
        const auto current=engine.instance("cpu-one");
        QVERIFY(current.isEmpty()||current["width"].toInt()!=500);
    }

    void failedInteractiveCommitRollsBackViewAndPreservesHistory() {
        QTemporaryDir directory;const auto path=directory.filePath("failed-preview.json");
        SettingsManager settings(path);WidgetEngine engine(&settings);
        const auto base=configuration(QJsonArray{widget()});QVERIFY(engine.applyConfiguration(base,false));
        QVERIFY(engine.updateInstance("cpu-one",{{"width",340}}));
        const auto copy=engine.duplicate("cpu-one");QVERIFY(!copy.isEmpty());
        const auto withDuplicate=engine.configuration();QVERIFY(engine.undo());
        QVERIFY(engine.canUndo()&&engine.canRedo());
        const auto document=settings.document(),committed=engine.configuration();const auto bytes=readBytes(path);
        QVERIFY(engine.beginEditorChange("cpu-one"));QVERIFY(engine.previewInstance("cpu-one",{{"width",500}}));
        const auto parked=path+".parked";QVERIFY(QFile::rename(path,parked));QVERIFY(QDir().mkdir(path));
        QSignalSpy settingsChanged(&settings,&SettingsManager::changed);
        QSignalSpy historyChanged(&engine,&WidgetEngine::historyChanged);
        QSignalSpy viewsChanged(&engine,&WidgetEngine::changed);
        QVERIFY(!engine.commitInteractiveChange());
        QVERIFY(!engine.interactiveChange());QVERIFY(engine.interactiveInstanceId().isEmpty());
        QCOMPARE(settings.document(),document);QCOMPARE(engine.configuration(),committed);
        QCOMPARE(engine.instance("cpu-one")["width"].toInt(),340);
        QCOMPARE(settingsChanged.count(),0);QCOMPARE(historyChanged.count(),0);QCOMPARE(viewsChanged.count(),1);
        QVERIFY(engine.canUndo()&&engine.canRedo());QVERIFY(!engine.error().isEmpty());QCOMPARE(readBytes(parked),bytes);
        QVERIFY(QDir().rmdir(path));QVERIFY(QFile::rename(parked,path));
        QVERIFY(engine.redo());QCOMPARE(engine.configuration(),withDuplicate);
        QVERIFY(engine.error().isEmpty());QVERIFY(settings.error().isEmpty());
    }

    void failedAtomicWriteDoesNotChangeDocumentOrHistory() {
        QTemporaryDir directory;
        const auto path = directory.filePath("settings.json");
        SettingsManager settings(path);
        WidgetEngine engine(&settings);
        QVERIFY(engine.applyConfiguration(configuration(), false));
        const auto cpu = engine.add("cpu", "desktop");
        const auto copy = engine.duplicate(cpu);
        QVERIFY(!copy.isEmpty());
        const auto withDuplicate = engine.configuration();
        QVERIFY(engine.undo());
        QVERIFY(engine.canUndo() && engine.canRedo());
        const auto document = settings.document();
        const auto bytes = readBytes(path);
        QVERIFY(!bytes.isEmpty());
        const auto parkedPath = path + ".parked";
        QVERIFY(QFile::rename(path, parkedPath));
        QVERIFY(QDir().mkdir(path)); // Deterministic failure, even under an administrator test account.
        QSignalSpy settingsChanged(&settings, &SettingsManager::changed);
        QSignalSpy engineChanged(&engine, &WidgetEngine::changed);
        QSignalSpy historyChanged(&engine, &WidgetEngine::historyChanged);

        QVERIFY(!engine.updateInstance(cpu, {{"enabled", false}}));
        QCOMPARE(settings.document(), document);
        QCOMPARE(engine.configuration(), document.value("widgetEngine").toObject());
        QCOMPARE(settingsChanged.count(), 0);
        QCOMPARE(engineChanged.count(), 0);
        QCOMPARE(historyChanged.count(), 0);
        QVERIFY(engine.canUndo() && engine.canRedo());
        QVERIFY(!engine.error().isEmpty());
        QCOMPARE(readBytes(parkedPath), bytes);

        QVERIFY(QDir().rmdir(path));
        QVERIFY(QFile::rename(parkedPath, path));
        QVERIFY(engine.redo()); // The failed edit did not clear or corrupt the redo stack.
        QCOMPARE(engine.configuration(), withDuplicate);
        QVERIFY(engine.error().isEmpty());
        QVERIFY(settings.error().isEmpty());
        QCOMPARE(settingsChanged.count(), 1);
        QCOMPARE(engineChanged.count(), 1);
    }

    void failedParentDirectoryCreationPreservesSettings() {
        QTemporaryDir directory;
        const auto folder = directory.filePath("config");
        const auto moved = directory.filePath("saved-config");
        const auto path = folder + "/settings.json";
        SettingsManager settings(path);
        settings.setTheme("fluent");
        QVERIFY(settings.error().isEmpty());
        const auto original = settings.document();
        const auto bytes = readBytes(path);
        QVERIFY(QDir().rename(folder, moved));
        QVERIFY(writeBytes(folder, "obstruction"));
        QSignalSpy changed(&settings, &SettingsManager::changed);
        auto candidate = original;
        candidate["theme"] = "minimal";
        QVERIFY(!settings.commitDocument(candidate));
        QCOMPARE(settings.document(), original);
        QCOMPARE(settings.theme(), QString("fluent"));
        QCOMPARE(changed.count(), 0);
        QCOMPARE(readBytes(moved + "/settings.json"), bytes);
        QVERIFY(!settings.error().isEmpty());
        QVERIFY(QFile::remove(folder));
        QVERIFY(QDir().rename(moved, folder));
        QVERIFY(settings.commitDocument(candidate));
        QCOMPARE(settings.theme(), QString("minimal"));
        QCOMPARE(changed.count(), 1);
        QVERIFY(settings.error().isEmpty());
    }
};

QTEST_GUILESS_MAIN(WidgetEngineTests)
#include "tst_widget_engine.moc"

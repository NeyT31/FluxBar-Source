#include <QtTest>
#include <QDir>
#include <QFile>
#include <QJsonDocument>
#include <QSignalSpy>
#include <QTemporaryDir>
#include "core/ConfigurationHistory.h"
#include "widgets/WidgetManager.h"

namespace {
QByteArray bytes(const QString &path){QFile file(path);return file.open(QIODevice::ReadOnly)?file.readAll():QByteArray{};}
struct Fixture {
    QTemporaryDir directory;
    QString path=directory.filePath("settings.json");
    SettingsManager settings{path};
    WidgetManager widgets{&settings};
    ConfigurationHistory history{&settings};
};
}
class ConfigurationHistoryTests:public QObject {
    Q_OBJECT
private slots:
    void capturesAllEditorsAndRestoresPrivateConfigurationExactly(){
        Fixture f;f.settings.setPins({QVariantMap{{"path","C:/Fixture/example.exe"},{"name","Fixture"}}});
        f.settings.setReplaceOnLaunch(true);f.settings.setWeatherPlace({{"name","Fixture city"},{"latitude",10.0},{"longitude",20.0}});
        f.settings.setCodexPath("C:/Fixture/codex.exe");f.history.checkpoint();
        const auto initial=f.settings.document();
        f.settings.setTheme("minimal");const auto appearance=f.settings.document();
        const auto added=f.widgets.engine()->add("cpu","desktop");QVERIFY(!added.isEmpty());
        const auto withWidget=f.settings.document();
        f.settings.setIslandWidget("weather",false);const auto island=f.settings.document();
        QVERIFY(f.history.dirty());QVERIFY(f.history.canUndo());
        QVERIFY(f.history.undo());QCOMPARE(f.settings.document(),withWidget);
        QVERIFY(f.history.undo());QCOMPARE(f.settings.document(),appearance);
        QVERIFY(f.history.undo());QCOMPARE(f.settings.document(),initial);QVERIFY(!f.history.dirty());
        QVERIFY(f.settings.replaceOnLaunch());QCOMPARE(f.settings.pins().size(),1);
        QCOMPARE(f.settings.weatherPlace()["name"].toString(),QString("Fixture city"));
        QCOMPARE(f.settings.codexPath(),QString("C:/Fixture/codex.exe"));
        QVERIFY(f.history.redo());QCOMPARE(f.settings.document(),appearance);
        QVERIFY(f.history.redo());QCOMPARE(f.settings.document(),withWidget);
        QVERIFY(f.history.redo());QCOMPARE(f.settings.document(),island);QVERIFY(!f.history.canRedo());
        SettingsManager restored(f.path);QCOMPARE(restored.document(),island);
    }
    void groupIsOneUndoAndCancelPreservesTheRedoBranch(){
        Fixture f;const auto initial=f.settings.document();
        QVERIFY(f.history.beginGroup());QVERIFY(f.history.beginGroup());
        f.settings.setOpacity(0.7);f.settings.setOpacity(0.8);f.settings.setRadius(22);
        const auto changed=f.settings.document();QCOMPARE(f.history.undoCount(),0);QVERIFY(f.history.canUndo());
        QVERIFY(f.history.endGroup());QCOMPARE(f.history.undoCount(),1);
        QVERIFY(f.history.undo());QCOMPARE(f.settings.document(),initial);QVERIFY(f.history.canRedo());
        QVERIFY(f.history.beginGroup());f.settings.setTheme("fluent");QVERIFY(!f.history.canRedo());
        QVERIFY(f.history.cancelGroup());QCOMPARE(f.settings.document(),initial);QVERIFY(f.history.canRedo());
        QVERIFY(f.history.redo());QCOMPARE(f.settings.document(),changed);
        QVERIFY(f.history.undo());f.settings.setPanelHeight(60);QVERIFY(!f.history.canRedo());
    }
    void undoFinishesAnOpenGestureBeforeUndoingIt(){
        Fixture f;f.settings.setTheme("fluent");const auto before=f.settings.document();
        QVERIFY(f.history.beginGroup());f.settings.setRadius(26);f.settings.setOpacity(0.55);
        const auto gesture=f.settings.document();QVERIFY(f.history.undo());
        QVERIFY(!f.history.groupActive());QCOMPARE(f.settings.document(),before);
        QVERIFY(f.history.redo());QCOMPARE(f.settings.document(),gesture);
    }
    void checkpointRollbackAndNoopDoNotInventActions(){
        Fixture f;QSignalSpy changed(&f.history,&ConfigurationHistory::changed);
        const auto initial=f.settings.document();const auto file=bytes(f.path);
        f.history.checkpoint();QVERIFY(f.history.rollback());QVERIFY(f.history.endGroup());QVERIFY(f.history.cancelGroup());
        QCOMPARE(changed.count(),0);QCOMPARE(bytes(f.path),file);QCOMPARE(f.history.undoCount(),0);
        f.settings.setTheme("minimal");f.history.checkpoint();const auto baseline=f.settings.document();
        f.settings.setPanelHeight(72);f.settings.setIslandTopMargin(14);const auto edited=f.settings.document();
        QVERIFY(f.history.dirty());QVERIFY(f.history.rollback());QCOMPARE(f.settings.document(),baseline);QVERIFY(!f.history.dirty());
        QVERIFY(f.history.undo());QCOMPARE(f.settings.document(),edited);
        QVERIFY(f.history.redo());QCOMPARE(f.settings.document(),baseline);
        QVERIFY(initial!=baseline);
    }
    void failedUndoDoesNotChangeDocumentStacksOrCheckpoint(){
        Fixture f;f.settings.setTheme("minimal");const auto edited=f.settings.document();
        const auto originalBytes=bytes(f.path);const auto parked=f.path+".parked";
        const auto undo=f.history.undoCount(),redo=f.history.redoCount();const bool dirty=f.history.dirty();
        QVERIFY(QFile::rename(f.path,parked));QVERIFY(QDir().mkdir(f.path));
        QSignalSpy storeChanged(&f.settings,&SettingsManager::changed),historyChanged(&f.history,&ConfigurationHistory::changed);
        QVERIFY(!f.history.undo());QCOMPARE(f.settings.document(),edited);QCOMPARE(f.history.undoCount(),undo);QCOMPARE(f.history.redoCount(),redo);
        QCOMPARE(f.history.dirty(),dirty);QCOMPARE(storeChanged.count(),0);QCOMPARE(historyChanged.count(),0);QVERIFY(!f.history.error().isEmpty());
        QCOMPARE(bytes(parked),originalBytes);QVERIFY(QDir().rmdir(f.path));QVERIFY(QFile::rename(parked,f.path));
        QVERIFY(f.history.undo());QVERIFY(f.history.error().isEmpty());QVERIFY(f.history.canRedo());
    }
    void failedGroupedCancelKeepsTheGestureAndCanBeRetried(){
        Fixture f;const auto baseline=f.settings.document();QVERIFY(f.history.beginGroup());f.settings.setRadius(28);
        const auto edited=f.settings.document();const auto parked=f.path+".parked";
        QVERIFY(QFile::rename(f.path,parked));QVERIFY(QDir().mkdir(f.path));
        QSignalSpy changed(&f.history,&ConfigurationHistory::changed);
        QVERIFY(!f.history.cancelGroup());QVERIFY(f.history.groupActive());QCOMPARE(f.settings.document(),edited);QCOMPARE(f.history.undoCount(),0);QCOMPARE(changed.count(),0);
        QVERIFY(QDir().rmdir(f.path));QVERIFY(QFile::rename(parked,f.path));
        QVERIFY(f.history.cancelGroup());QVERIFY(!f.history.groupActive());QCOMPARE(f.settings.document(),baseline);QCOMPARE(f.history.undoCount(),0);
    }
    void failedRedoPreservesBothBranchesAndCanBeRetried(){
        Fixture f;f.settings.setTheme("minimal");const auto edited=f.settings.document();
        QVERIFY(f.history.undo());const auto baseline=f.settings.document();
        const auto undo=f.history.undoCount(),redo=f.history.redoCount();const auto retained=f.history.retainedBytes();
        const auto originalBytes=bytes(f.path);const auto parked=f.path+".parked";
        QVERIFY(QFile::rename(f.path,parked));QVERIFY(QDir().mkdir(f.path));
        QSignalSpy changed(&f.history,&ConfigurationHistory::changed);
        QVERIFY(!f.history.redo());QCOMPARE(f.settings.document(),baseline);QCOMPARE(f.history.undoCount(),undo);QCOMPARE(f.history.redoCount(),redo);
        QCOMPARE(f.history.retainedBytes(),retained);QVERIFY(f.history.canRedo());QCOMPARE(changed.count(),0);QCOMPARE(bytes(parked),originalBytes);
        QVERIFY(QDir().rmdir(f.path));QVERIFY(QFile::rename(parked,f.path));
        QVERIFY(f.history.redo());QCOMPARE(f.settings.document(),edited);QVERIFY(f.history.error().isEmpty());
    }
    void failedActionDuringGroupDoesNotFinalizeIt_data(){QTest::addColumn<QString>("action");QTest::newRow("undo")<<QString("undo");QTest::newRow("rollback")<<QString("rollback");}
    void failedActionDuringGroupDoesNotFinalizeIt(){
        QFETCH(QString,action);Fixture f;const auto initial=f.settings.document();
        f.settings.setTheme("minimal");const auto groupBase=f.settings.document();QVERIFY(f.history.beginGroup());f.settings.setOpacity(0.61);
        const auto edited=f.settings.document();const auto undo=f.history.undoCount(),redo=f.history.redoCount();const auto retained=f.history.retainedBytes();
        const auto parked=f.path+".parked";QVERIFY(QFile::rename(f.path,parked));QVERIFY(QDir().mkdir(f.path));
        QSignalSpy changed(&f.history,&ConfigurationHistory::changed);
        QVERIFY(!(action=="undo"?f.history.undo():f.history.rollback()));
        QCOMPARE(f.settings.document(),edited);QVERIFY(f.history.groupActive());QCOMPARE(f.history.undoCount(),undo);QCOMPARE(f.history.redoCount(),redo);QCOMPARE(f.history.retainedBytes(),retained);QCOMPARE(changed.count(),0);
        QVERIFY(QDir().rmdir(f.path));QVERIFY(QFile::rename(parked,f.path));
        QVERIFY(action=="undo"?f.history.undo():f.history.rollback());QVERIFY(!f.history.groupActive());QCOMPARE(f.settings.document(),action=="undo"?groupBase:initial);
    }
    void synchronousExternalEditorWinsWithoutBeingOverwritten(){
        Fixture f;f.settings.setTheme("minimal");const auto before=f.settings.document();
        bool intervene=true;auto connection=connect(&f.settings,&SettingsManager::changed,&f.settings,[&]{if(intervene){intervene=false;f.settings.setPanelHeight(70);}});
        QVERIFY(!f.history.undo());QVERIFY(!intervene);QCOMPARE(f.settings.panelHeight(),70);QVERIFY(!f.history.errorDetails().isEmpty());
        disconnect(connection);QVERIFY(f.history.undo());QCOMPARE(f.settings.document(),before);
    }
    void synchronousExternalEditorCanRecoverAFailedWrite(){
        Fixture f;f.settings.setTheme("minimal");const auto before=f.settings.document();
        const auto parked=f.path+".parked";QVERIFY(QFile::rename(f.path,parked));QVERIFY(QDir().mkdir(f.path));
        bool intervened=false,restored=false;
        const auto connection=connect(&f.settings,&SettingsManager::errorChanged,&f.settings,[&]{
            if(intervened)return;intervened=true;
            restored=QDir().rmdir(f.path)&&QFile::rename(parked,f.path);
            if(restored)f.settings.setPanelHeight(71);
        });
        QVERIFY(!f.history.undo());QVERIFY(intervened);QVERIFY(restored);QCOMPARE(f.settings.panelHeight(),71);
        QCOMPARE(QJsonDocument::fromJson(bytes(f.path)).object(),f.settings.document());
        QCOMPARE(f.history.error(),QStringLiteral("Конфигурация изменена в другом редакторе. Его изменения сохранены."));
        disconnect(connection);QVERIFY(f.history.undo());QCOMPARE(f.settings.document(),before);
    }
    void operationErrorsUseTheActiveLanguage_data(){
        QTest::addColumn<QString>("language");QTest::addColumn<QString>("expected");
        QTest::newRow("ru")<<QString("ru")<<QStringLiteral("Конфигурация изменена в другом редакторе. Его изменения сохранены.");
        QTest::newRow("en")<<QString("en")<<QString("Configuration changed in another editor. Its changes were preserved.");
    }
    void operationErrorsUseTheActiveLanguage(){
        QFETCH(QString,language);QFETCH(QString,expected);Fixture f;f.settings.setLanguage(language);f.settings.setTheme("minimal");
        bool intervene=true;const auto connection=connect(&f.settings,&SettingsManager::changed,&f.settings,[&]{
            if(intervene){intervene=false;f.settings.setPanelHeight(71);}
        });
        QVERIFY(!f.history.undo());QCOMPARE(f.history.error(),expected);disconnect(connection);
        QVERIFY(f.history.undo());QVERIFY(f.history.error().isEmpty());
    }
    void historyIsBoundedByActionsAndSnapshotBudget(){
        Fixture f;
        for(int i=0;i<80;++i)f.settings.setRadius(i%37);
        QVERIFY(f.history.undoCount()<=ConfigurationHistory::MaximumActions);
        QVERIFY(f.history.retainedBytes()<=ConfigurationHistory::MaximumSnapshotBytes);
        for(int i=0;i<35;++i){auto candidate=f.settings.document();candidate["fixturePayload"]=QString(220000,QChar(char('a'+i%26)));candidate["fixtureSequence"]=i;QVERIFY(f.settings.commitDocument(candidate));}
        QVERIFY(f.history.retainedBytes()<=ConfigurationHistory::MaximumSnapshotBytes);QVERIFY(f.history.undoCount()<ConfigurationHistory::MaximumActions);
        QVERIFY(f.history.canUndo());QVERIFY(f.history.undo());QVERIFY(f.history.canRedo());
        QVERIFY(f.history.retainedBytes()<=ConfigurationHistory::MaximumSnapshotBytes);
    }
    void unavailableStoreIsReportedWithoutCrashing(){
        ConfigurationHistory history(nullptr);QVERIFY(!history.canUndo());QVERIFY(!history.canRedo());
        QVERIFY(!history.beginGroup());QVERIFY(!history.error().isEmpty());QVERIFY(!history.rollback());
    }
};
QTEST_GUILESS_MAIN(ConfigurationHistoryTests)
#include "tst_configuration_history.moc"

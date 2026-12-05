#include <QtTest>
#include <QApplication>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QJSValue>
#include <QJsonDocument>
#include <QFile>
#include <QDir>
#include <QSignalSpy>
#include <memory>
#include "core/SmartProfileManager.h"
#include "core/ConfigurationHistory.h"
#include "core/ThemeManager.h"
#include "storage/SettingsManager.h"
#include "widgets/WidgetManager.h"

namespace {
QQuickItem *visual(QQuickItem *item,const QString &name){if(item->objectName()==name)return item;for(auto child:item->childItems())if(auto found=visual(child,name))return found;return nullptr;}
QVariantMap asMap(const QVariant &v){return v.metaType()==QMetaType::fromType<QJSValue>()?v.value<QJSValue>().toVariant().toMap():v.toMap();}
struct Fixture {
    QTemporaryDir directory;
    SettingsManager settings{directory.filePath("profiles.json")};
    WidgetManager widgets{&settings};
    SmartProfileManager profiles{&settings,widgets.engine()};
    ConfigurationHistory history{&settings};
    ThemeManager theme{&settings};
    QQuickWindow window;
    QList<QQmlError> warnings;
    QQmlEngine qml;
    std::unique_ptr<QObject> object;
    QString error;
    Fixture(){
        settings.setVisual("motion",0);settings.setVisual("quality",2);
        qml.rootContext()->setContextProperty("settings",&settings);qml.rootContext()->setContextProperty("theme",&theme);
        qml.rootContext()->setContextProperty("widgetManager",&widgets);qml.rootContext()->setContextProperty("profileManager",&profiles);
        QObject::connect(&qml,&QQmlEngine::warnings,&qml,[this](const auto &list){warnings+=list;});
    }
    bool create(){
        QQmlComponent component(&qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/studio/ProfileEditor.qml")));
        if(!component.isReady()){error=component.errorString();return false;}object.reset(component.create());
        auto item=qobject_cast<QQuickItem *>(object.get());if(!item){error=component.errorString();return false;}
        window.resize(980,800);item->setParentItem(window.contentItem());item->setPosition({16,16});item->setSize({948,768});window.show();return true;
    }
    QObject *find(const QString &name){if(auto item=visual(window.contentItem(),name))return item;return object?object->findChild<QObject *>(name):nullptr;}
    bool activate(const QString &name){auto item=find(name);return item&&item->property("enabled").toBool()&&QMetaObject::invokeMethod(item,"clicked");}
    QString selected()const{return object->property("selectedProfileId").toString();}
    QString warningText()const{return warnings.isEmpty()?QString{}:warnings.first().toString();}
};
}
class ProfileUiTests final:public QObject {
    Q_OBJECT
private slots:
    void initTestCase(){QQuickStyle::setStyle("Basic");QQuickWindow::setDefaultAlphaBuffer(true);}
    void captureRenameDuplicateDeleteAndSelectionStaySeparateFromActive(){
        Fixture f;QVERIFY2(f.create(),qPrintable(f.error));QVERIFY(QTest::qWaitForWindowExposed(&f.window));
        QCOMPARE(f.profiles.profiles().size(),5);QTRY_VERIFY(!f.selected().isEmpty());
        const auto active=f.profiles.activeProfileId();const int before=f.profiles.profiles().size();
        auto create=qobject_cast<QQuickItem *>(f.find("profileCreateButton"));QVERIFY(create);
        QTest::mouseClick(&f.window,Qt::LeftButton,Qt::NoModifier,create->mapToScene({create->width()/2,create->height()/2}).toPoint());
        QTRY_VERIFY(f.find("profileNewName"));QVERIFY(f.find("profileNewName")->setProperty("text","UI capture"));
        QVERIFY(f.activate("profileCreateConfirm"));QTRY_COMPARE(f.profiles.profiles().size(),before+1);
        const auto captured=f.selected();QVERIFY(!captured.isEmpty());QCOMPARE(f.profiles.activeProfileId(),active);
        auto rename=f.find("profileRenameField");QVERIFY(rename);QVERIFY(rename->setProperty("text","<b>Plain profile</b>"));
        QVERIFY(f.activate("profileRenameButton"));
        QTRY_COMPARE(asMap(f.object->property("selectedProfile"))["name"].toString(),QString("<b>Plain profile</b>"));
        QVERIFY(f.activate("profileDuplicateButton"));QTRY_COMPARE(f.profiles.profiles().size(),before+2);QVERIFY(f.selected()!=captured);
        const auto copy=f.selected();QCOMPARE(f.profiles.activeProfileId(),active);
        QVERIFY(f.activate("profileDeleteButton"));QTRY_COMPARE(f.profiles.profiles().size(),before+1);QVERIFY(f.selected()!=copy);QVERIFY(!f.selected().isEmpty());
        QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }
    void saveApplyAndManualPauseBindingsUseTheActualBackend(){
        Fixture f;QVERIFY2(f.create(),qPrintable(f.error));QVERIFY(QTest::qWaitForWindowExposed(&f.window));
        const auto id=f.profiles.createProfile("UI layout");QVERIFY(!id.isEmpty());QVERIFY(f.object->setProperty("selectedProfileId",id));
        f.settings.setTheme("fluent");QVERIFY(f.widgets.engine()->updateInstance("legacy:cpu",{{"width",112}}));
        QVERIFY(f.activate("profileSaveButton"));f.settings.setTheme("minimal");QVERIFY(f.widgets.engine()->updateInstance("legacy:cpu",{{"width",88}}));
        const auto shell=f.settings.replaceOnLaunch();QVERIFY(f.activate("profileApplyButton"));
        QTRY_COMPARE(f.profiles.activeProfileId(),id);QCOMPARE(f.settings.theme(),QString("fluent"));QCOMPARE(f.widgets.engine()->instance("legacy:cpu")["width"].toInt(),112);
        QVERIFY(f.profiles.manualOverride());QCOMPARE(f.settings.replaceOnLaunch(),shell);
        auto automatic=f.find("profileAutomaticSwitch");QVERIFY(automatic);QVERIFY(automatic->setProperty("checked",true));QVERIFY(QMetaObject::invokeMethod(automatic,"clicked"));
        QVERIFY(f.profiles.automaticEnabled());
        QTRY_COMPARE(f.find("profileAutomationStatus")->property("text").toString(),f.object->property("automationStatus").toString());
        QVERIFY(f.activate("profilePauseButton"));QVERIFY(f.profiles.automationPaused());QVERIFY(f.profiles.pausedUntil()>0);
        QVERIFY(f.activate("profileResumeButton"));QVERIFY(!f.profiles.automationPaused());QVERIFY(!f.profiles.manualOverride());
        QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }
    void rulesEditorPersistsAndConditionsWithoutExecutingApplications(){
        Fixture f;QVERIFY2(f.create(),qPrintable(f.error));QVERIFY(QTest::qWaitForWindowExposed(&f.window));
        QVERIFY(f.object->setProperty("page","rules"));QVERIFY(f.activate("profileAddRuleButton"));
        QTRY_VERIFY(f.find("profileRuleName"));QVERIFY(f.find("profileRuleName")->setProperty("text","Editor and fullscreen"));
        QVERIFY(f.find("profileRulePriority")->setProperty("text","321"));QVERIFY(f.find("profileRuleRunningApp")->setProperty("text","code.exe"));
        QVERIFY(f.find("profileRuleFullscreen")->setProperty("currentIndex",1));
        QVERIFY(f.activate("profileSaveRuleButton"));QTRY_COMPARE(f.profiles.rules().size(),1);
        const auto rule=f.profiles.rules().first().toMap(),conditions=rule["conditions"].toMap();
        QCOMPARE(rule["priority"].toInt(),321);QCOMPARE(conditions["runningApp"].toString(),QString("code.exe"));QVERIFY(conditions["fullscreen"].toBool());
        QCOMPARE(rule["profileId"].toString(),f.selected());
        QVERIFY(!conditions.contains("power"));QVERIFY(!conditions.contains("timeStart"));
        QVERIFY(f.activate("profileEditRule_"+rule["id"].toString()));
        QTRY_COMPARE(f.find("profileRulePriority")->property("text").toString(),QString("321"));
        // Empty AND rules are rejected atomically; the dialog keeps the draft.
        QVERIFY(f.find("profileRuleRunningApp")->setProperty("text",""));QVERIFY(f.find("profileRuleFullscreen")->setProperty("currentIndex",0));
        const auto before=f.settings.document();QVERIFY(f.activate("profileSaveRuleButton"));QCOMPARE(f.settings.document(),before);QVERIFY(!f.profiles.error().isEmpty());
        auto dialog=f.find("profileRuleDialog");QVERIFY(dialog);QVERIFY(QMetaObject::invokeMethod(dialog,"close"));
        QVERIFY(f.activate("profileDeleteRule_"+rule["id"].toString()));QTRY_COMPARE(f.profiles.rules().size(),0);
        QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }
    void fileTransferSelectsImportedProfileWithoutApplyingAndThemesRemainBound(){
        Fixture f;QVERIFY2(f.create(),qPrintable(f.error));QVERIFY(QTest::qWaitForWindowExposed(&f.window));
        const auto selected=f.selected();QVERIFY(!selected.isEmpty());const auto active=f.profiles.activeProfileId();
        const auto path=QUrl::fromLocalFile(f.directory.filePath("profile-export.json"));
        QVariant exported;QVERIFY(QMetaObject::invokeMethod(f.object.get(),"exportTo",Q_RETURN_ARG(QVariant,exported),Q_ARG(QVariant,QVariant::fromValue(path))));QVERIFY(exported.toBool());
        QFile file(path.toLocalFile());QVERIFY(file.open(QIODevice::ReadOnly));QVERIFY(QJsonDocument::fromJson(file.readAll()).isObject());file.close();
        QVariant imported;QVERIFY(QMetaObject::invokeMethod(f.object.get(),"importFrom",Q_RETURN_ARG(QVariant,imported),Q_ARG(QVariant,QVariant::fromValue(path))));
        const auto id=imported.toString();QVERIFY(!id.isEmpty());QVERIFY(id!=selected);QTRY_COMPARE(f.selected(),id);QCOMPARE(f.profiles.activeProfileId(),active);
        const auto before=f.settings.document();QFile bad(f.directory.filePath("invalid.json"));QVERIFY(bad.open(QIODevice::WriteOnly));bad.write("{}");bad.close();
        QVariant rejected;QVERIFY(QMetaObject::invokeMethod(f.object.get(),"importFrom",Q_RETURN_ARG(QVariant,rejected),Q_ARG(QVariant,QVariant::fromValue(QUrl::fromLocalFile(bad.fileName())))));QVERIFY(rejected.toString().isEmpty());QCOMPARE(f.settings.document(),before);QCOMPARE(f.selected(),id);
        for(const auto &language:QStringList{"ru","en"})for(const auto &theme:QStringList{"glass","minimal","fluent"}){
            f.settings.setLanguage(language);f.settings.setTheme(theme);
            auto item=qobject_cast<QQuickItem *>(f.object.get());const int width=theme=="minimal"?600:948;item->setWidth(width);f.window.resize(width+32,800);
            QTRY_COMPARE(f.object->property("ru").toBool(),language=="ru");QVERIFY(item->width()<=f.window.width());QVERIFY(f.find("profileCreateButton"));
        }
        QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }
};
QTEST_MAIN(ProfileUiTests)
#include "tst_profiles_ui.moc"

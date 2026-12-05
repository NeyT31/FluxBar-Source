#include <QtTest>
#include <QApplication>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QJSValue>
#include <QFile>
#include <QDir>
#include <QPointer>
#include <QSignalSpy>
#include <memory>
#include <cmath>
#include "core/ConfigurationHistory.h"
#include "core/SettingsWindowController.h"
#include "core/PanelLayout.h"
#include "core/ThemeManager.h"
#include "storage/SettingsManager.h"
#include "widgets/WidgetManager.h"
#include "services/HardwareMonitor.h"
#include "services/ClockService.h"
#include "services/AmbientService.h"
#include "services/LauncherService.h"
#include "services/SystemWidgets.h"
#include "services/MediaService.h"
#include "integrations/CodexAdapter.h"
#include "platform/windows/PanelController.h"
#include "platform/windows/IconProviders.h"

// Test-only empty shell state keeps screenshots and these editor tests free of
// unrelated user-window titles. Native shell integration has its own test suite.
class StudioTestWindowState final : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList applications READ applications CONSTANT)
    Q_PROPERTY(bool fullscreen READ fullscreen CONSTANT)
    Q_PROPERTY(bool desktop READ desktop CONSTANT)
    Q_PROPERTY(bool maximized READ maximized CONSTANT)
    Q_PROPERTY(bool startMenuOpen READ startMenuOpen CONSTANT)
    Q_PROPERTY(QString error READ error CONSTANT)
public:
    QVariantList applications() const { return {}; }
    bool fullscreen() const { return false; }
    bool desktop() const { return true; }
    bool maximized() const { return false; }
    bool startMenuOpen() const { return false; }
    QString error() const { return {}; }
    Q_INVOKABLE void openStartMenu() { emit startMenuRequested(); }
    Q_INVOKABLE void showDesktop() { emit showDesktopRequested(); }
signals:
    void startMenuRequested();
    void showDesktopRequested();
};

namespace {
QVariantMap asMap(const QVariant &value) {
    return value.metaType()==QMetaType::fromType<QJSValue>()
        ? value.value<QJSValue>().toVariant().toMap() : value.toMap();
}
QVariantList asList(const QVariant &value) {
    return value.metaType()==QMetaType::fromType<QJSValue>()
        ? value.value<QJSValue>().toVariant().toList() : value.toList();
}
QQuickItem *visual(QQuickItem *item,const QString &name) {
    if(item->objectName()==name)return item;
    for(auto child:item->childItems())if(auto found=visual(child,name))return found;
    return nullptr;
}
QVariantMap sourceDemand(WidgetEngine *engine,const QString &source) {
    for(const auto &value:engine->demands())if(value.toMap()["source"]==source)return value.toMap();
    return {};
}
struct StudioContext {
    QTemporaryDir directory;
    SettingsManager settings{directory.filePath("settings.json")};
    WidgetManager widgets{&settings};
    ConfigurationHistory history{&settings};
    ThemeManager theme{&settings};
    HardwareMonitor hardware;
    ClockService clock;
    AmbientService ambient;
    LauncherService launcher{&settings};
    SystemWidgets system;
    MediaService media;
    CodexAdapter codex;
    StudioTestWindowState windows;
    PanelController panel{&settings};
    PanelLayout layout;
    SettingsWindowController studioWindows;
    SettingsWindowController settingsWindows;
    QList<QQmlError> warnings;
    QQmlEngine qml;
    StudioContext() {
        settings.setIslandEnabled(false);
        settings.setIslandReturnWidgets(false);
        settings.setVisual("motion",0);
        settings.setVisual("quality",2);
        settings.setPins({});
        panel.setSafeMode(true);
        qml.addImageProvider("appicon",new AppIcons);
        qml.addImageProvider("windowicon",new WindowIcons);
        for(const auto &entry:QList<QPair<QString,QObject *>>{
            {"settings",&settings},{"widgetManager",&widgets},{"widgetEngine",widgets.engine()},
            {"configurationHistory",&history},{"theme",&theme},{"hardware",&hardware},
            {"clockService",&clock},{"ambientService",&ambient},{"launcher",&launcher},
            {"systemWidgets",&system},{"mediaService",&media},{"codex",&codex},
            {"windowManager",&windows},{"panelController",&panel},{"panelLayout",&layout},
            {"studioWindowController",&studioWindows},{"settingsWindowController",&settingsWindows}})
            qml.rootContext()->setContextProperty(entry.first,entry.second);
        QObject::connect(&qml,&QQmlEngine::warnings,&qml,[this](const auto &errors){warnings+=errors;});
        history.checkpoint();
    }
    QByteArray savedBytes() const {
        QFile file(settings.configPath());return file.open(QIODevice::ReadOnly)?file.readAll():QByteArray{};
    }
    bool collectorsInactive() const {
        return !hardware.active()&&!clock.active()&&!ambient.screenActive()&&!system.active()
            &&!media.active()&&codex.state()=="disabled";
    }
    QString warningText() const {return warnings.isEmpty()?QString{}:warnings.first().toString();}
};
}

class StudioTests final : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {
        QQuickStyle::setStyle("Basic");QQuickWindow::setDefaultAlphaBuffer(true);
    }
    void controllerReusesStudioAcrossHideMinimizeAndClose() {
        StudioContext f;
        QQmlComponent component(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/studio/StudioWindow.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));
        std::unique_ptr<QObject> object;
        QSignalSpy creates(&f.studioWindows,&SettingsWindowController::createRequested);
        QObject::connect(&f.studioWindows,&SettingsWindowController::createRequested,&f.qml,[&]{
            object.reset(component.create());f.studioWindows.attach(object.get());
        });
        f.studioWindows.open();
        auto window=qobject_cast<QQuickWindow *>(object.get());QVERIFY2(window,qPrintable(component.errorString()));
        QVERIFY(QTest::qWaitForWindowExposed(window));QCOMPARE(creates.count(),1);
        QCOMPARE(window->objectName(),QString("studioWindow"));
        QVERIFY(!(window->flags()&Qt::WindowStaysOnTopHint));
        QPointer<QObject> first=object.get();
        window->hide();f.studioWindows.open();QTRY_VERIFY(window->isVisible());
        window->showMinimized();QTRY_COMPARE(window->windowState(),Qt::WindowMinimized);
        f.studioWindows.open();QTRY_COMPARE(window->windowState(),Qt::WindowNoState);
        window->showMaximized();QTRY_COMPARE(window->windowState(),Qt::WindowMaximized);
        window->showMinimized();QTRY_COMPARE(window->windowState(),Qt::WindowMinimized);
        f.studioWindows.open();QTRY_COMPARE(window->windowState(),Qt::WindowMaximized);
        window->showNormal();QTRY_COMPARE(window->windowState(),Qt::WindowNoState);
        window->close();QTRY_VERIFY(!window->isVisible());QVERIFY(first);
        f.studioWindows.open();QTRY_VERIFY(window->isVisible());
        QCOMPARE(f.studioWindows.window(),first.data());QCOMPARE(creates.count(),1);
        int copies=0;for(auto item:QGuiApplication::topLevelWindows())if(item->objectName()=="studioWindow")++copies;
        QCOMPARE(copies,1);QVERIFY(f.collectorsInactive());
        QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }

    void catalogAddsAnIndependentInstanceIntoPreviewAndInspector() {
        StudioContext f;
        QQmlComponent component(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/studio/StudioWindow.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));
        std::unique_ptr<QObject> object(component.create());
        auto window=qobject_cast<QQuickWindow *>(object.get());QVERIFY2(window,qPrintable(component.errorString()));
        window->show();QVERIFY(QTest::qWaitForWindowExposed(window));
        QVERIFY(window->setProperty("section","catalog"));
        QTRY_VERIFY(window->findChild<QObject *>("widgetCatalog"));
        auto catalog=window->findChild<QObject *>("widgetCatalog");
        const auto beforeDocument=f.settings.document();const auto beforeBytes=f.savedBytes();
        const int beforeCount=f.widgets.engine()->instances().size();
        const int beforeRefs=sourceDemand(f.widgets.engine(),"hardware")["references"].toInt();
        QVERIFY(catalog->setProperty("targetZone","bottom.left"));
        QVERIFY(catalog->setProperty("query","cpu"));
        QTRY_VERIFY(visual(window->contentItem(),"widgetCatalogAdd_cpu"));
        auto add=visual(window->contentItem(),"widgetCatalogAdd_cpu");QVERIFY(add->isEnabled());
        QSignalSpy added(catalog,SIGNAL(added(QString)));QVERIFY(added.isValid());
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,add->mapToScene({add->width()/2,add->height()/2}).toPoint());
        QTRY_COMPARE(added.count(),1);
        const auto id=added.first().first().toString();QVERIFY(!id.isEmpty());QVERIFY(id!="legacy:cpu");
        QTRY_COMPARE(f.widgets.engine()->instances().size(),beforeCount+1);
        QCOMPARE(f.widgets.engine()->instance(id)["zone"].toString(),QString("bottom.left"));
        QTRY_COMPARE(window->property("selectedInstanceId").toString(),id);
        QTRY_VERIFY(window->findChild<QQuickItem *>("instanceWidthSlider"));
        QCOMPARE(sourceDemand(f.widgets.engine(),"hardware")["references"].toInt(),beforeRefs+1);
        int hardwareSources=0;for(const auto &value:f.widgets.engine()->demands())if(value.toMap()["source"]=="hardware")++hardwareSources;
        QCOMPARE(hardwareSources,1);
        QVERIFY(f.settings.document()!=beforeDocument);QVERIFY(f.savedBytes()!=beforeBytes);
        QVERIFY(window->setProperty("section","bottom"));
        const QString tileName="studioPreviewWidget_"+id;
        QTRY_VERIFY(visual(window->contentItem(),tileName));
        auto tile=visual(window->contentItem(),tileName);
        QCOMPARE(tile->property("instanceId").toString(),id);
        QVERIFY(window->setProperty("selectedInstanceId","legacy:ram"));
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,tile->mapToScene({tile->width()/2,tile->height()/2}).toPoint());
        QTRY_COMPARE(window->property("selectedInstanceId").toString(),id);
        // On smaller screens the shared inspector occupies the editor page.
        QVERIFY(window->setProperty("inspectorPage",true));
        QTRY_VERIFY(window->findChild<QObject *>("instanceZoneSelector"));
        auto selector=window->findChild<QObject *>("instanceZoneSelector");QVERIFY(selector);
        const auto zones=asList(selector->property("model"));int index=-1;
        for(int i=0;i<zones.size();++i)if(zones[i].toMap()["value"]=="bottom.right")index=i;
        QVERIFY(index>=0);QVERIFY(selector->setProperty("currentIndex",index));
        QVERIFY(QMetaObject::invokeMethod(selector,"activated",Q_ARG(int,index)));
        QTRY_COMPARE(f.widgets.engine()->instance(id)["zone"].toString(),QString("bottom.right"));
        QTRY_COMPARE(asMap(window->property("selectedEntry"))["zone"].toString(),QString("bottom.right"));
        QCOMPARE(f.widgets.engine()->instance("legacy:cpu")["zone"].toString(),QString("bottom.right"));
        QVERIFY(f.collectorsInactive());
        // The same reducer used by the app has one monitor for both types and
        // every copy. The last disabled consumer must stop its real timer.
        const auto configureHardware=[&]{f.hardware.configure(f.widgets.engine()->requested("cpu"),f.widgets.engine()->requested("ram"));};
        QObject::connect(f.widgets.engine(),&WidgetEngine::demandsChanged,&f.hardware,configureHardware);
        configureHardware();QVERIFY(f.hardware.active());
        QVERIFY(f.widgets.engine()->updateInstance(id,{{"enabled",false}}));QVERIFY(f.hardware.active());
        QVERIFY(f.widgets.engine()->updateInstance("legacy:cpu",{{"enabled",false}}));QVERIFY(f.hardware.active());
        QVERIFY(f.widgets.engine()->updateInstance("legacy:ram",{{"enabled",false}}));
        QTRY_VERIFY(!f.hardware.active());QCOMPARE(f.hardware.cpuState(),QString("disabled"));QCOMPARE(f.hardware.ramState(),QString("disabled"));
        QVERIFY(sourceDemand(f.widgets.engine(),"hardware").isEmpty());
        QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }

    void wholeConfigurationUndoRedoAndRollbackUpdateTheStudio() {
        StudioContext f;f.settings.setLanguage("en");
        QQmlComponent component(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/studio/StudioWindow.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));
        std::unique_ptr<QObject> object(component.create());
        auto window=qobject_cast<QQuickWindow *>(object.get());QVERIFY2(window,qPrintable(component.errorString()));
        window->show();QVERIFY(QTest::qWaitForWindowExposed(window));
        QVERIFY(window->setProperty("section","bottom"));
        QVERIFY(window->setProperty("selectedInstanceId","legacy:cpu"));
        QVERIFY(window->setProperty("inspectorPage",true));
        QTRY_VERIFY(window->findChild<QQuickItem *>("instanceWidthSlider"));
        f.history.checkpoint();const auto baseline=f.settings.document();
        const int originalWidth=f.widgets.engine()->instance("legacy:cpu")["width"].toInt();
        // Navigating away must discard a RAM-only gesture, without touching
        // the committed configuration or leaking a preview into another page.
        const auto baselineBytes=f.savedBytes();
        QVERIFY(f.widgets.engine()->beginEditorChange("legacy:cpu"));
        QVERIFY(f.widgets.engine()->previewInstance("legacy:cpu",{{"width",qMin(240,originalWidth+30)}}));
        QVERIFY(f.widgets.engine()->interactiveChange());
        QVERIFY(window->setProperty("section","island"));
        QTRY_VERIFY(!f.widgets.engine()->interactiveChange());
        QCOMPARE(f.settings.document(),baseline);QCOMPARE(f.savedBytes(),baselineBytes);
        QCOMPARE(f.widgets.engine()->instance("legacy:cpu")["width"].toInt(),originalWidth);
        QVERIFY(window->setProperty("section","bottom"));
        QVERIFY(f.history.beginGroup());
        QVERIFY(f.widgets.engine()->updateInstance("legacy:cpu",{{"width",qMin(240,originalWidth+30)}}));
        f.settings.setTheme("minimal");
        QVERIFY(f.history.endGroup());
        const auto edited=f.settings.document();QVERIFY(edited!=baseline);QVERIFY(f.history.dirty());
        auto undo=visual(window->contentItem(),"studioUndoButton"),redo=visual(window->contentItem(),"studioRedoButton");
        QVERIFY(undo&&redo);QTRY_VERIFY(undo->isEnabled());
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,undo->mapToScene({undo->width()/2,undo->height()/2}).toPoint());
        QTRY_COMPARE(f.settings.document(),baseline);QTRY_VERIFY(!f.history.dirty());
        QTRY_COMPARE(asMap(window->property("selectedEntry"))["width"].toInt(),originalWidth);
        QTRY_VERIFY(redo->isEnabled());
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,redo->mapToScene({redo->width()/2,redo->height()/2}).toPoint());
        QTRY_COMPARE(f.settings.document(),edited);QTRY_VERIFY(f.history.dirty());
        auto rollback=visual(window->contentItem(),"studioRollbackButton");QVERIFY(rollback);
        QTRY_VERIFY(rollback->isEnabled());
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,rollback->mapToScene({rollback->width()/2,rollback->height()/2}).toPoint());
        QTRY_COMPARE(f.settings.document(),baseline);QTRY_VERIFY(!f.history.dirty());
        QCOMPARE(f.widgets.engine()->instance("legacy:cpu")["width"].toInt(),originalWidth);
        QVERIFY(f.collectorsInactive());QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }

    void browsingZonesIsReadOnlyAndThemesStayResponsive() {
        StudioContext f;
        QQmlComponent component(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/studio/StudioWindow.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));
        std::unique_ptr<QObject> object(component.create());
        auto window=qobject_cast<QQuickWindow *>(object.get());QVERIFY2(window,qPrintable(component.errorString()));
        window->show();QVERIFY(QTest::qWaitForWindowExposed(window));
        const auto before=f.settings.document();const auto bytes=f.savedBytes();
        for(const auto &section:QStringList{"bottom","island","desktop","profiles","plugins","catalog"}) {
            QVERIFY(window->setProperty("section",section));QTest::qWait(35);
            QVERIFY(window->isVisible());QVERIFY(window->width()<=f.panel.availableWidth());
            QVERIFY(window->height()<=f.panel.availableHeight());
        }
        QCOMPARE(f.settings.document(),before);QCOMPARE(f.savedBytes(),bytes);QVERIFY(f.collectorsInactive());
        QVERIFY(window->setProperty("section","bottom"));
        QTRY_VERIFY(visual(window->contentItem(),"studioPreviewStart"));
        auto start=visual(window->contentItem(),"studioPreviewStart");
        QVERIFY(start->isVisible());
        QSignalSpy startRequests(&f.windows,&StudioTestWindowState::startMenuRequested);
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,start->mapToScene({start->width()/2,start->height()/2}).toPoint());
        QTRY_COMPARE(window->property("selectedInstanceId").toString(),QString("legacy:launcher"));
        QCOMPARE(startRequests.count(),0); // Preview clicks select, never open the shell.
        QVERIFY(f.widgets.engine()->updateInstance("legacy:launcher",{{"enabled",false}}));
        // At narrow widths selection switches the page to the inspector.
        QVERIFY(window->setProperty("inspectorPage",false));
        QTRY_VERIFY(visual(window->contentItem(),"studioPreviewStart"));
        QTRY_VERIFY(!visual(window->contentItem(),"studioPreviewStart")->isVisible());
        QVERIFY(f.history.undo());QCOMPARE(f.settings.document(),before);
        const auto screenshotDirectory=QDir(QCoreApplication::applicationDirPath()+"/../studio-checks");
        QVERIFY(QDir().mkpath(screenshotDirectory.absolutePath()));
        int captured=0;
        for(const auto &language:QStringList{"ru","en"})for(const auto &theme:QStringList{"glass","minimal","fluent"}) {
            f.settings.setLanguage(language);f.settings.setTheme(theme);
            const int desiredWidth=theme=="minimal"?900:1200;
            window->resize(qMin(desiredWidth,f.panel.availableWidth()-16),qMin(740,f.panel.availableHeight()-16));
            QVERIFY(window->setProperty("section","bottom"));QTest::qWait(45);
            QVERIFY(!(window->flags()&Qt::WindowStaysOnTopHint));
            QVERIFY(window->width()<=f.panel.availableWidth());QVERIFY(window->height()<=f.panel.availableHeight());
            const auto children=window->contentItem()->childItems();
            for(auto item:children)if(item->isVisible()&&item->width()>0) {
                const auto rect=item->mapRectToScene(QRectF(0,0,item->width(),item->height()));
                QVERIFY2(std::isfinite(rect.x())&&std::isfinite(rect.y())&&std::isfinite(rect.width())&&std::isfinite(rect.height()),"Non-finite Studio geometry");
            }
            if((language=="ru"&&theme=="glass")||(language=="en"&&theme=="fluent")) {
                const auto shot=window->grabWindow();QVERIFY(!shot.isNull());
                QVERIFY(shot.save(screenshotDirectory.filePath("studio-"+theme+"-"+language+".png")));++captured;
            }
        }
        QCOMPARE(captured,2);QVERIFY(f.collectorsInactive());
        QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }
};

QTEST_MAIN(StudioTests)
#include "tst_studio.moc"

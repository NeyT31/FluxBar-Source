#include <QtTest>
#include <QApplication>
#include <QQuickWindow>
#include <QQuickItem>
#include <QQmlEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQuickStyle>
#include <QScreen>
#include <QProcess>
#include <QImage>
#include <QScopeGuard>
#include <QJSValue>
#include <QJsonArray>
#include <QFile>
#include <atomic>
#include <memory>
#include "core/SettingsWindowController.h"
#include "core/PanelLayout.h"
#include "platform/windows/DynamicIslandController.h"
#include "core/ThemeManager.h"
#include "widgets/WidgetManager.h"
#include "services/HardwareMonitor.h"
#include "services/ClockService.h"
#include "services/AmbientService.h"
#include "services/LauncherService.h"
#include "services/SystemWidgets.h"
#include "services/MediaService.h"
#include "integrations/CodexAdapter.h"
#include "platform/windows/PanelController.h"
#include "platform/windows/WindowManager.h"
#include "platform/windows/RecoveryManager.h"
#include "platform/windows/ShellIntegration.h"
#include "platform/windows/IconProviders.h"
namespace {
struct WidgetUiContext {
    QTemporaryDir directory;
    SettingsManager settings{directory.filePath("widgets.json")};
    ThemeManager theme{&settings};
    WidgetManager widgets{&settings};
    LauncherService launcher{&settings};
    HardwareMonitor hardware;
    ClockService clock;
    AmbientService ambient;
    SystemWidgets system;
    MediaService media;
    CodexAdapter codex;
    WindowManager windows{&launcher,&settings};
    RecoveryManager recovery{directory.filePath("unused-recovery.json")};
    ShellIntegration shell{&settings};
    PanelController panel{&settings};
    SettingsWindowController settingsWindows;
    PanelLayout layout;
    DynamicIslandController island{&settings};
    QList<QQmlError> warnings;
    QQmlEngine qml;
    WidgetUiContext() {
        settings.setIslandEnabled(false);
        settings.setIslandReturnWidgets(false);
        windows.setAllowShellInput(false);recovery.setSafeMode(true);
        panel.setSafeMode(true);island.setSafeMode(true);island.setExternalMouseMonitoring(false);
        qml.addImageProvider("appicon",new AppIcons);
        qml.addImageProvider("windowicon",new WindowIcons);
        for(const auto &item:QList<QPair<QString,QObject *>>{
                {"settings",&settings},{"theme",&theme},{"widgetManager",&widgets},
                {"launcher",&launcher},{"hardware",&hardware},{"clockService",&clock},
                {"ambientService",&ambient},{"systemWidgets",&system},{"mediaService",&media},
                {"codex",&codex},{"windowManager",&windows},{"recovery",&recovery},
                {"panelController",&panel},{"settingsWindowController",&settingsWindows},
                {"panelLayout",&layout},{"islandController",&island},{"shellIntegration",&shell}})
            qml.rootContext()->setContextProperty(item.first,item.second);
        QObject::connect(&qml,&QQmlEngine::warnings,&qml,[this](const auto &errors){warnings+=errors;});
    }
    QByteArray savedBytes() const {
        QFile file(settings.configPath());return file.open(QIODevice::ReadOnly)?file.readAll():QByteArray{};
    }
};
QQuickItem *visualItem(QQuickItem *root,const QString &name) {
    if(root->objectName()==name)return root;
    for(auto child:root->childItems())if(auto item=visualItem(child,name))return item;
    return nullptr;
}
QVariantMap variantMap(const QVariant &value) {
    return value.metaType()==QMetaType::fromType<QJSValue>()?value.value<QJSValue>().toVariant().toMap():value.toMap();
}
QVariantList variantList(const QVariant &value) {
    return value.metaType()==QMetaType::fromType<QJSValue>()?value.value<QJSValue>().toVariant().toList():value.toList();
}
}
class UiTests:public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {QQuickStyle::setStyle("Basic");QQuickWindow::setDefaultAlphaBuffer(true);}
    void attachedIslandMaskHasNoHorizontalHole() {
        QTemporaryDir dir;SettingsManager settings(dir.filePath("settings.json"));
        settings.setVisual("islandAttached",true);
        DynamicIslandController controller(&settings);controller.setSafeMode(true);controller.setExternalMouseMonitoring(false);
        QQuickWindow window;window.setFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowDoesNotAcceptFocus);
        window.resize(142,34);window.show();controller.attach(&window);
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        for(double scale:{0.8,1.0,1.5,2.0}) {
            for(const QSize size:{QSize(142,34),QSize(280,42),QSize(340,360)}) {
                controller.setExpanded(size.height()>100);
                window.resize(qRound(size.width()*scale),qRound(size.height()*scale));
                settings.setIslandTopMargin(8);settings.setIslandTopMargin(0);
                QCOMPARE(window.y(),window.screen()->geometry().y());
                const auto mask=window.mask();QVERIFY(!mask.isEmpty());
                // Every top-edge pixel must remain visible and interactive, including
                // the overlap of the rounded body and the square attachment strip.
                for(int y=0;y<qMin(22,window.height()/2);++y)
                    for(int x=0;x<window.width();++x) QVERIFY2(mask.contains(QPoint(x,y)),"Attached island mask has a hole");
                QVERIFY(!mask.contains(QPoint(0,window.height()-1)));
                settings.setIslandTopMargin(8);
                QVERIFY(!window.mask().contains(QPoint(0,0)));
                QVERIFY(window.mask().contains(QPoint(window.width()/2,1)));
            }
        }
    }
    void independentClockViewsKeepIdentityAndNormalModeCannotDrag() {
        QTemporaryDir dir;
        SettingsManager settings(dir.filePath("instances.json"));settings.setLanguage("en");
        ThemeManager theme(&settings);WidgetManager widgets(&settings);
        HardwareMonitor hardware;ClockService clock;AmbientService ambient;SystemWidgets system;MediaService media;CodexAdapter codex;
        clock.configure(true,settings.language());
        const auto copy=widgets.engine()->duplicate("legacy:clock");QVERIFY(!copy.isEmpty());
        QVERIFY(widgets.engine()->updateInstance("legacy:clock",{{"settings",QVariantMap{{"seconds",false},{"date",false}}}}));
        QVERIFY(widgets.engine()->updateInstance(copy,{{"settings",QVariantMap{{"seconds",true},{"date",true}}}}));
        QVERIFY(!widgets.engine()->editMode());
        QList<QQmlError> warnings;QQmlEngine engine;auto ctx=engine.rootContext();
        for(const auto &entry:QList<QPair<QString,QObject *>>{{"settings",&settings},{"theme",&theme},{"widgetManager",&widgets},{"hardware",&hardware},{"clockService",&clock},{"ambientService",&ambient},{"systemWidgets",&system},{"mediaService",&media},{"codex",&codex}})
            ctx->setContextProperty(entry.first,entry.second);
        connect(&engine,&QQmlEngine::warnings,&engine,[&](const auto &errors){warnings+=errors;});
        QQmlComponent presentation(&engine,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/components/WidgetPresentation.qml")));
        QVERIFY2(presentation.isReady(),qPrintable(presentation.errorString()));
        QScopedPointer<QObject> first(presentation.createWithInitialProperties({{"entry",widgets.engine()->instance("legacy:clock")},{"compact",true}}));
        QScopedPointer<QObject> second(presentation.createWithInitialProperties({{"entry",widgets.engine()->instance(copy)},{"compact",true}}));
        QVERIFY2(first&&second,qPrintable(presentation.errorString()));
        QCOMPARE(first->objectName(),QString("presentation_legacy:clock"));
        QCOMPARE(second->objectName(),"presentation_"+copy);
        QVERIFY(first->objectName()!=second->objectName());
        QTRY_COMPARE(first->property("primaryText").toString().size(),5);
        QTRY_COMPARE(second->property("primaryText").toString().size(),8);
        QVERIFY(first->property("secondaryText").toString().isEmpty());
        QVERIFY(!second->property("secondaryText").toString().isEmpty());
        const auto previous=second->property("primaryText").toString();
        QTRY_VERIFY_WITH_TIMEOUT(second->property("primaryText").toString()!=previous,2500);

        QQmlComponent button(&engine,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/components/BarWidget.qml")));
        QVERIFY2(button.isReady(),qPrintable(button.errorString()));
        QScopedPointer<QObject> firstButton(button.createWithInitialProperties({{"widgetId","clock"},{"instanceId","legacy:clock"}}));
        QScopedPointer<QObject> secondButton(button.createWithInitialProperties({{"widgetId","clock"},{"instanceId",copy}}));
        QVERIFY2(firstButton&&secondButton,qPrintable(button.errorString()));
        QCOMPARE(firstButton->objectName(),QString("widget_clock"));
        QCOMPARE(secondButton->objectName(),"widget_"+copy);
        QPointer<QObject> stableCopy=secondButton.data();
        auto findDrag=[](QObject *view)->QObject *{
            for(auto child:view->findChildren<QObject *>())
                if(QString::fromLatin1(child->metaObject()->className()).contains("DragHandler"))return child;
            return nullptr;
        };
        auto firstDrag=findDrag(firstButton.data()),secondDrag=findDrag(secondButton.data());
        QVERIFY(firstDrag&&secondDrag);
        QVERIFY(!firstDrag->property("enabled").toBool());QVERIFY(!secondDrag->property("enabled").toBool());
        widgets.engine()->setEditMode(true);
        QTRY_VERIFY(firstDrag->property("enabled").toBool());QTRY_VERIFY(secondDrag->property("enabled").toBool());
        widgets.engine()->setEditMode(false);
        QTRY_VERIFY(!firstDrag->property("enabled").toBool());QTRY_VERIFY(!secondDrag->property("enabled").toBool());
        QVERIFY(widgets.engine()->updateInstance(copy,{{"settings",QVariantMap{{"seconds",false},{"date",true}}}}));
        QTRY_COMPARE(secondButton->property("valueText").toString().size(),5);
        QCOMPARE(firstButton->property("valueText").toString().size(),5);
        QCOMPARE(stableCopy.data(),secondButton.data());
        QVERIFY2(warnings.isEmpty(),warnings.isEmpty()?"":qPrintable(warnings.first().toString()));
    }
    void sharedMediaPresentationRefreshesBothIndependentSessions() {
        QTemporaryDir dir;
        SettingsManager settings(dir.filePath("media-instances.json"));settings.setLanguage("en");
        ThemeManager theme(&settings);WidgetManager widgets(&settings);
        HardwareMonitor hardware;ClockService clock;AmbientService ambient;SystemWidgets system;CodexAdapter codex;
        // Explicit test-only injected media reader; no native media or user input.
        const auto revision=std::make_shared<std::atomic<int>>(1);
        MediaService media([revision](const QString &requested,const QString &,const QString &){
            const auto id=requested.isEmpty()?QString("qa-player-a"):requested;
            const int current=revision->load();const bool a=id=="qa-player-a";
            return QVariantMap{{"state","ready"},{"sessionId",id},
                {"trackKey",id+QString::number(current)},
                {"title",QString("Test-only %1 %2").arg(a?"A":"B").arg(current)},
                {"artist","Injected QA fixture"},{"playing",a?(current==1):(current!=1)},
                {"duration",180},{"position",current},{"canToggle",true},
                {"sessions",QVariantList{QVariantMap{{"id","qa-player-a"},{"name","QA A"}},QVariantMap{{"id","qa-player-b"},{"name","QA B"}}}}};
        });
        media.configureSessions({"qa-player-a","qa-player-b"});media.configure(true);
        QTRY_COMPARE_WITH_TIMEOUT(media.sessionData("qa-player-a")["title"].toString(),QString("Test-only A 1"),4000);
        const auto firstId=widgets.engine()->add("music","bottom.left");
        const auto secondId=widgets.engine()->duplicate(firstId);
        QVERIFY(!firstId.isEmpty()&&!secondId.isEmpty()&&firstId!=secondId);
        QVERIFY(widgets.engine()->updateInstance(firstId,{{"settings",QVariantMap{{"session","qa-player-a"}}}}));
        QVERIFY(widgets.engine()->updateInstance(secondId,{{"settings",QVariantMap{{"session","qa-player-b"}}}}));
        QList<QQmlError> warnings;QQmlEngine engine;auto ctx=engine.rootContext();
        for(const auto &entry:QList<QPair<QString,QObject *>>{{"settings",&settings},{"theme",&theme},{"widgetManager",&widgets},{"hardware",&hardware},{"clockService",&clock},{"ambientService",&ambient},{"systemWidgets",&system},{"mediaService",&media},{"codex",&codex}})
            ctx->setContextProperty(entry.first,entry.second);
        connect(&engine,&QQmlEngine::warnings,&engine,[&](const auto &errors){warnings+=errors;});
        QQmlComponent component(&engine,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/components/WidgetPresentation.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));
        QScopedPointer<QObject> first(component.createWithInitialProperties({{"entry",widgets.engine()->instance(firstId)},{"compact",true}}));
        QScopedPointer<QObject> second(component.createWithInitialProperties({{"entry",widgets.engine()->instance(secondId)},{"compact",true}}));
        QVERIFY2(first&&second,qPrintable(component.errorString()));
        auto source=[](QObject *view){
            const auto value=view->property("sourceData");
            return value.metaType()==QMetaType::fromType<QJSValue>()?value.value<QJSValue>().toVariant().toMap():value.toMap();
        };
        QTRY_COMPARE(source(first.data())["title"].toString(),QString("Test-only A 1"));
        QTRY_COMPARE(source(second.data())["title"].toString(),QString("Test-only B 1"));
        QCOMPARE(first->property("primaryText").toString(),QString("Playing"));
        QCOMPARE(second->property("primaryText").toString(),QString("Paused"));
        QPointer<QObject> stableFirst=first.data(),stableSecond=second.data();
        revision->store(2);media.refresh();
        QTRY_COMPARE_WITH_TIMEOUT(source(first.data())["title"].toString(),QString("Test-only A 2"),4000);
        QTRY_COMPARE_WITH_TIMEOUT(source(second.data())["title"].toString(),QString("Test-only B 2"),4000);
        QTRY_COMPARE(first->property("primaryText").toString(),QString("Paused"));
        QTRY_COMPARE(second->property("primaryText").toString(),QString("Playing"));
        QCOMPARE(source(first.data())["sessionId"].toString(),QString("qa-player-a"));
        QCOMPARE(source(second.data())["sessionId"].toString(),QString("qa-player-b"));
        QCOMPARE(stableFirst.data(),first.data());QCOMPARE(stableSecond.data(),second.data());
        media.configure(false);
        QTRY_COMPARE(first->property("dataState").toString(),QString("disabled"));
        QTRY_COMPARE(second->property("dataState").toString(),QString("disabled"));
        QCOMPARE(first->property("primaryText").toString(),QString::fromUtf8("—"));
        QVERIFY2(warnings.isEmpty(),warnings.isEmpty()?"":qPrintable(warnings.first().toString()));
    }
    void legacyIslandSettingsAndEngineObserveOneConfiguration() {
        QTemporaryDir dir;SettingsManager settings(dir.filePath("island-single-config.json"));
        settings.setIslandCalendar(false); // Master differs from the dashboard card.
        WidgetManager widgets(&settings);auto widgetEngine=widgets.engine();
        widgets.setEnabled("codex",false);
        QList<QQmlError> warnings;QQmlEngine engine;
        engine.rootContext()->setContextProperty("settings",&settings);
        engine.rootContext()->setContextProperty("widgetManager",&widgets);
        connect(&engine,&QQmlEngine::warnings,&engine,[&](const auto &errors){warnings+=errors;});
        QQmlComponent component(&engine);
        component.setData(R"qml(import QtQuick
QtObject {
    readonly property bool codexEnabled: settings.islandWidgets.codex
    readonly property bool musicEnabled: settings.islandMusic
    readonly property bool calendarMaster: settings.islandCalendar
    readonly property bool calendarCard: settings.islandWidgets.calendar
})qml",QUrl());
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));
        QScopedPointer<QObject> mirror(component.create());QVERIFY(mirror);
        QVERIFY(!mirror->property("calendarMaster").toBool());
        QVERIFY(mirror->property("calendarCard").toBool());
        QVERIFY(!widgetEngine->requested("calendar"));
        settings.setIslandWidget("codex",false);
        QTRY_VERIFY(!mirror->property("codexEnabled").toBool());
        QVERIFY(!widgetEngine->instance("island:codex")["enabled"].toBool());
        QVERIFY(!widgetEngine->requested("codex"));
        QVERIFY(widgetEngine->updateInstance("island:codex",{{"enabled",true}}));
        QTRY_VERIFY(mirror->property("codexEnabled").toBool());QVERIFY(widgetEngine->requested("codex"));
        QVERIFY(widgetEngine->undo());QTRY_VERIFY(!mirror->property("codexEnabled").toBool());
        settings.setIslandMusic(false);
        QTRY_VERIFY(!mirror->property("musicEnabled").toBool());
        QVERIFY(!widgetEngine->instance("island:music")["enabled"].toBool());
        QVERIFY(widgetEngine->updateInstance("island:music",{{"enabled",true}}));
        QTRY_VERIFY(mirror->property("musicEnabled").toBool());
        QVERIFY(widgetEngine->updateInstance("island:calendar",{{"enabled",false}}));
        QTRY_VERIFY(!mirror->property("calendarCard").toBool());
        QVERIFY(!mirror->property("calendarMaster").toBool());
        settings.setIslandCalendar(true);
        QTRY_VERIFY(mirror->property("calendarMaster").toBool());
        QVERIFY(!mirror->property("calendarCard").toBool());QVERIFY(!widgetEngine->requested("calendar"));
        settings.setIslandWidget("calendar",true);
        QTRY_VERIFY(mirror->property("calendarCard").toBool());QVERIFY(widgetEngine->requested("calendar"));
        settings.setIslandCalendar(false);
        QTRY_VERIFY(!mirror->property("calendarMaster").toBool());
        QVERIFY(mirror->property("calendarCard").toBool());QVERIFY(!widgetEngine->requested("calendar"));
        QVERIFY2(warnings.isEmpty(),warnings.isEmpty()?"":qPrintable(warnings.first().toString()));
    }
    void centerInstancesKeepStartCenteredAndPreviewIdentity() {
        WidgetUiContext f;
        auto backend=f.widgets.engine();
        for(const auto &value:f.widgets.widgets()) {
            const auto row=value.toMap();if(row["typeId"]!="launcher")f.widgets.setEnabled(row["instanceId"].toString(),false);
        }
        QStringList ids;
        for(const auto &type:QStringList{"cpu","ram","network","clock"}) {
            auto id=backend->add(type,"bottom.center");QVERIFY(!id.isEmpty());ids.append(id);
        }
        QQmlComponent component(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/Main.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));
        QScopedPointer<QObject> object(component.create());
        auto window=qobject_cast<QQuickWindow *>(object.data());QVERIFY(window);
        f.panel.attach(window);QVERIFY(QTest::qWaitForWindowExposed(window));QTest::qWait(100);
        auto start=visualItem(window->contentItem(),"startButton");
        auto dock=visualItem(window->contentItem(),"applicationDock");QVERIFY(start&&dock);
        auto checkGeometry=[&]{
            QVERIFY(window->property("layoutHealthy").toBool());
            QVERIFY(qAbs(start->mapToScene({start->width()/2,0}).x()-window->width()/2.0)<1);
            const auto plan=variantMap(window->property("layoutPlan"));
            const int count=plan["centerLeftWidgets"].toList().size()+plan["centerRightWidgets"].toList().size()+plan["centerOverflow"].toList().size();
            QCOMPARE(count,ids.size());
            const auto bounds=dock->mapRectToScene(QRectF(0,0,dock->width(),dock->height()));
            for(const auto &id:ids)if(auto widget=visualItem(window->contentItem(),"widget_"+id)) {
                const auto rect=widget->mapRectToScene(QRectF(0,0,widget->width(),widget->height()));
                QVERIFY2(bounds.adjusted(-0.5,-0.5,0.5,0.5).contains(rect),"A center widget escaped the dock bounds");
            }
        };
        for(int width:{1440,1024,640,480,320,1440}) {
            window->setWidth(width);QTest::qWait(100);checkGeometry();
        }
        const auto plan=variantMap(window->property("layoutPlan"));
        auto candidates=plan["centerLeftWidgets"].toList()+plan["centerRightWidgets"].toList();
        QVERIFY(!candidates.isEmpty());const auto id=candidates.first().toMap()["instanceId"].toString();
        auto item=visualItem(window->contentItem(),"widget_"+id);QVERIFY(item);
        QPointer<QQuickItem> stable=item;const auto before=f.savedBytes();
        const auto committed=backend->configuration();const int width=backend->instance(id)["width"].toInt();
        QVERIFY(!backend->beginInteractiveChange(id));
        backend->setEditMode(true);QVERIFY(backend->beginInteractiveChange(id));
        QVERIFY(backend->previewInstance(id,{{"width",qMin(240,width+12)}}));
        QTest::qWait(100);QVERIFY(stable);QCOMPARE(stable.data(),visualItem(window->contentItem(),"widget_"+id));
        QCOMPARE(f.savedBytes(),before);QCOMPARE(backend->configuration(),committed);checkGeometry();
        QVERIFY(backend->commitInteractiveChange());QVERIFY(f.savedBytes()!=before);
        QVERIFY(backend->undo());QCOMPARE(backend->instance(id)["width"].toInt(),width);
        backend->setEditMode(false);
        QVERIFY2(f.warnings.isEmpty(),f.warnings.isEmpty()?"":qPrintable(f.warnings.first().toString()));
    }
    void inspectorResizePreviewsUntilMouseReleaseInNormalMode() {
        WidgetUiContext f;auto backend=f.widgets.engine();
        const auto id=backend->add("cpu","desktop");QVERIFY(!id.isEmpty());
        QVERIFY(!backend->editMode());
        QQuickWindow window;window.setFlags(Qt::Tool|Qt::FramelessWindowHint);window.resize(440,740);window.show();
        QVERIFY(QTest::qWaitForWindowExposed(&window));
        QQmlComponent component(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/components/WidgetInspector.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));
        QScopedPointer<QObject> object(component.createWithInitialProperties({{"instanceId",id}}));
        auto inspector=qobject_cast<QQuickItem *>(object.data());QVERIFY(inspector);
        inspector->setParentItem(window.contentItem());inspector->setPosition({12,12});inspector->setSize({416,700});
        QTest::qWait(80);
        auto slider=inspector->findChild<QQuickItem *>("instanceWidthSlider");QVERIFY(slider&&slider->isVisible());
        auto thumb=qvariant_cast<QQuickItem *>(slider->property("handle"));QVERIFY(thumb);
        const auto from=thumb->mapToScene({thumb->width()/2,thumb->height()/2}).toPoint();
        const auto before=f.savedBytes();const auto committed=backend->configuration();
        const int original=backend->instance(id)["width"].toInt();
        QPointer<QQuickItem> stable=slider;
        QTest::mousePress(&window,Qt::LeftButton,Qt::NoModifier,from);
        QTRY_VERIFY(backend->interactiveChange());
        QTest::mouseMove(&window,from+QPoint(48,0),30);
        QTRY_VERIFY(backend->instance(id)["width"].toInt()!=original);
        const int preview=backend->instance(id)["width"].toInt();
        QVERIFY(!backend->editMode());QCOMPARE(f.savedBytes(),before);QCOMPARE(backend->configuration(),committed);
        QTest::mouseRelease(&window,Qt::LeftButton,Qt::NoModifier,from+QPoint(48,0));
        QTRY_VERIFY(!backend->interactiveChange());
        QCOMPARE(backend->instance(id)["width"].toInt(),preview);QVERIFY(f.savedBytes()!=before);
        QCOMPARE(stable.data(),inspector->findChild<QQuickItem *>("instanceWidthSlider"));
        QVERIFY(backend->undo());QCOMPARE(backend->instance(id)["width"].toInt(),original);
        QTRY_COMPARE(qRound(slider->property("value").toDouble()),original);
        auto zones=inspector->findChild<QObject *>("instanceZoneSelector");QVERIFY(zones);
        const auto model=variantList(zones->property("model"));
        int center=-1;for(int i=0;i<model.size();++i)if(model[i].toMap()["value"]=="bottom.center")center=i;
        QVERIFY(center>=0);QVERIFY(zones->setProperty("currentIndex",center));
        QVERIFY(QMetaObject::invokeMethod(zones,"activated",Q_ARG(int,center)));
        QTRY_COMPARE(backend->instance(id)["zone"].toString(),QString("bottom.center"));
        QVERIFY2(f.warnings.isEmpty(),f.warnings.isEmpty()?"":qPrintable(f.warnings.first().toString()));
    }
    void widgetEditMenuActionsMutateTheSelectedInstance() {
        WidgetUiContext f;auto backend=f.widgets.engine();
        QVERIFY(backend->applyConfiguration({{"version",1},{"instances",QJsonArray{}}},false));
        const auto id=backend->add("cpu","bottom.left");QVERIFY(!id.isEmpty());
        QQmlComponent component(&f.qml);
        component.setData(R"qml(import QtQuick
import QtQuick.Controls
import "components"
Item {
    id:root
    property string selected:""
    readonly property bool windowPopup: edit.popupType===Popup.Window
    WidgetEditMenu {
        id:edit;objectName:"qaEditMenu"
        entry:widgetManager.engine.instances.find(w=>w.instanceId===root.selected)||({})
    }
})qml",QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/WidgetMenuTest.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));
        QScopedPointer<QObject> object(component.createWithInitialProperties({{"selected",id}}));QVERIFY(object);
        auto menu=object->findChild<QObject *>("qaEditMenu");QVERIFY(menu);
        QVERIFY(object->property("windowPopup").toBool());
        auto trigger=[&](const QString &name){auto item=menu->findChild<QObject *>(name);QVERIFY2(item,qPrintable(name));QVERIFY2(item->property("enabled").toBool(),qPrintable(name));QVERIFY(QMetaObject::invokeMethod(item,"triggered"));};
        QSignalSpy settingsRequests(menu,SIGNAL(settingsRequested(QString)));QVERIFY(settingsRequests.isValid());
        trigger("widgetEditSettings");QCOMPARE(settingsRequests.count(),1);QCOMPARE(settingsRequests.first().first().toString(),id);
        trigger("widgetEditToggle");QTRY_VERIFY(backend->editMode());
        trigger("widgetEditDuplicate");QTRY_COMPARE(backend->instances().size(),2);
        trigger("widgetEditFormat_expanded");QTRY_COMPARE(backend->instance(id)["width"].toInt(),240);
        trigger("widgetEditFormat_compact");QTRY_COMPARE(backend->instance(id)["width"].toInt(),72);
        QString copy;for(const auto &value:backend->instances())if(value.toMap()["instanceId"]!=id)copy=value.toMap()["instanceId"].toString();QVERIFY(!copy.isEmpty());
        trigger("widgetEditZone_bottom.center");QTRY_COMPARE(backend->instance(id)["zone"].toString(),QString("bottom.center"));
        QCOMPARE(backend->instance(copy)["zone"].toString(),QString("bottom.left"));
        trigger("widgetEditZone_desktop");QTRY_COMPARE(backend->instance(id)["zone"].toString(),QString("desktop"));
        trigger("widgetEditFormat_compact");QTRY_COMPARE(backend->instance(id)["format"].toString(),QString("compact"));
        QCOMPARE(backend->instance(id)["height"].toInt(),40);
        trigger("widgetEditFormat_expanded");QTRY_COMPARE(backend->instance(id)["format"].toString(),QString("expanded"));
        QCOMPARE(backend->instance(id)["width"].toInt(),320);
        trigger("widgetEditEnabled");QTRY_VERIFY(!backend->instance(id)["enabled"].toBool());QVERIFY(backend->instance(copy)["enabled"].toBool());
        trigger("widgetEditRemove");QTRY_VERIFY(backend->instance(id).isEmpty());
        QVERIFY(object->setProperty("selected",copy));QTRY_COMPARE(menu->property("instanceId").toString(),copy);
        trigger("widgetEditRemove");QTRY_VERIFY(backend->instances().isEmpty());
        QVERIFY(!backend->requested("cpu"));
        QVERIFY2(f.warnings.isEmpty(),f.warnings.isEmpty()?"":qPrintable(f.warnings.first().toString()));
    }
    void inactiveEditorsAreLazyAndContextMenuIsReused() {
        WidgetUiContext f;
        const auto before=f.savedBytes();const auto document=f.settings.document();
        auto noCollectors=[&]{
            QVERIFY(!f.hardware.active());QVERIFY(!f.system.active());QVERIFY(!f.media.active());
            QVERIFY(!f.clock.active());QVERIFY(!f.ambient.screenActive());
            QCOMPARE(f.ambient.weather()["state"].toString(),QString("disabled"));
            QCOMPARE(f.codex.state(),QString("disabled"));
        };
        QQmlComponent catalogComponent(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/popups/WidgetCatalogWindow.qml")));
        QVERIFY2(catalogComponent.isReady(),qPrintable(catalogComponent.errorString()));
        QScopedPointer<QObject> catalogObject(catalogComponent.create());
        auto catalog=qobject_cast<QQuickWindow *>(catalogObject.data());QVERIFY(catalog);
        QVERIFY(!catalog->isVisible());QVERIFY(!catalog->findChild<QObject *>("widgetCatalog"));noCollectors();
        for(const auto &zone:QStringList{"bottom.left","bottom.right"}) {
            QVERIFY(QMetaObject::invokeMethod(catalog,"openFor",Q_ARG(QVariant,zone)));
            QTRY_VERIFY(catalog->isVisible());QTRY_VERIFY(catalog->findChild<QObject *>("widgetCatalog"));
            QTRY_VERIFY(catalog->opacity()>0.9);
            auto content=catalog->findChild<QObject *>("widgetCatalog");QVERIFY(content);
            QCOMPARE(content->property("targetZone").toString(),zone);
            QPointer<QObject> created=content;
            QCOMPARE(f.savedBytes(),before);QCOMPARE(f.settings.document(),document);noCollectors();
            QVERIFY(QMetaObject::invokeMethod(catalog,"dismiss"));
            QTRY_VERIFY(!catalog->isVisible());QTRY_VERIFY(created.isNull());
            QVERIFY(!catalog->findChild<QObject *>("widgetCatalog"));
        }

        QQuickWindow host;host.setFlags(Qt::Tool|Qt::FramelessWindowHint);host.resize(320,80);host.show();
        QVERIFY(QTest::qWaitForWindowExposed(&host));
        QQmlComponent buttonComponent(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/components/BarWidget.qml")));
        QVERIFY2(buttonComponent.isReady(),qPrintable(buttonComponent.errorString()));
        QScopedPointer<QObject> buttonObject(buttonComponent.createWithInitialProperties({{"widgetId","cpu"},{"instanceId","legacy:cpu"}}));
        auto button=qobject_cast<QQuickItem *>(buttonObject.data());QVERIFY(button);
        button->setParentItem(host.contentItem());button->setPosition({20,20});button->setSize({100,40});
        QVERIFY(!button->findChild<QObject *>("widgetEditMenu"));
        QObject *originalMenu=nullptr;
        for(int i=0;i<2;++i) {
            QVERIFY(QMetaObject::invokeMethod(button,"openContextMenu"));
            QTRY_VERIFY(button->findChild<QObject *>("widgetEditMenu"));
            auto menu=button->findChild<QObject *>("widgetEditMenu");QVERIFY(menu);
            if(originalMenu)QCOMPARE(menu,originalMenu);else originalMenu=menu;
            QTRY_VERIFY(menu->property("opened").toBool());
            auto content=qvariant_cast<QQuickItem *>(menu->property("contentItem"));QVERIFY(content);
            QTRY_VERIFY(content->window()&&content->window()->isVisible());
            QVERIFY2(content->window()!=&host,"Context menu must use its styled popup window instead of panel clipping");
            QVERIFY(QMetaObject::invokeMethod(menu,"close"));QTRY_VERIFY(!menu->property("visible").toBool());
        }
        QCOMPARE(button->findChildren<QObject *>("widgetEditMenu").size(),1);

        QQmlComponent settingsComponent(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/settings/SettingsWindow.qml")));
        QVERIFY2(settingsComponent.isReady(),qPrintable(settingsComponent.errorString()));
        QScopedPointer<QObject> settingsObject(settingsComponent.create());
        auto preferences=qobject_cast<QQuickWindow *>(settingsObject.data());QVERIFY(preferences);
        QVERIFY(!preferences->findChild<QObject *>("instanceWidthSlider"));
        QVERIFY(preferences->setProperty("selectedInstanceId","legacy:cpu"));
        preferences->show();QVERIFY(QTest::qWaitForWindowExposed(preferences));
        QVERIFY(preferences->setProperty("section",10));
        QTRY_VERIFY(preferences->findChild<QObject *>("instanceWidthSlider"));
        QPointer<QObject> inspectorControl=preferences->findChild<QObject *>("instanceWidthSlider");
        QVERIFY(preferences->setProperty("section",0));QTRY_VERIFY(inspectorControl.isNull());
        QVERIFY(!preferences->findChild<QObject *>("instanceWidthSlider"));preferences->hide();
        QCOMPARE(f.savedBytes(),before);QCOMPARE(f.settings.document(),document);noCollectors();
        QVERIFY2(f.warnings.isEmpty(),f.warnings.isEmpty()?"":qPrintable(f.warnings.first().toString()));
    }
    void actualSettingsButtonAndZones() {
        QElapsedTimer phaseTimer;phaseTimer.start();
        auto phase=[&](const char *name){qInfo()<<"UI_PHASE"<<name<<phaseTimer.elapsed();};
        QTemporaryDir dir;SettingsManager settings(dir.filePath("settings.json"));ThemeManager theme(&settings);WidgetManager widgets(&settings);
        LauncherService launcher(&settings);HardwareMonitor hardware;ClockService clock;AmbientService ambient;SystemWidgets system;MediaService media;CodexAdapter codex;
        WindowManager windows(&launcher,&settings);windows.setAllowShellInput(false);QSignalSpy startRequests(&windows,&WindowManager::startMenuRequested);RecoveryManager recovery(dir.filePath("recovery.json"));recovery.setSafeMode(true);
        ShellIntegration shellIntegration(&settings);QSignalSpy desktopRequests(&windows,&WindowManager::showDesktopRequested);
        PanelController panel(&settings);panel.setSafeMode(true);SettingsWindowController controller;PanelLayout layoutEngine;DynamicIslandController island(&settings);island.setSafeMode(true);island.setExternalMouseMonitoring(false);clock.configure(widgets.clockRequested(),settings.language());media.configure(widgets.musicRequested());
        QQmlEngine engine;engine.addImageProvider("appicon",new AppIcons);engine.addImageProvider("windowicon",new WindowIcons);auto ctx=engine.rootContext();
        for(auto entry:QList<QPair<QString,QObject *>>{{"settings",&settings},{"theme",&theme},{"widgetManager",&widgets},{"launcher",&launcher},{"hardware",&hardware},{"clockService",&clock},{"systemWidgets",&system},{"mediaService",&media},{"codex",&codex},{"windowManager",&windows},{"recovery",&recovery},{"panelController",&panel},{"settingsWindowController",&controller},{"panelLayout",&layoutEngine},{"islandController",&island}}) ctx->setContextProperty(entry.first,entry.second);
        ctx->setContextProperty("shellIntegration",&shellIntegration);
        ctx->setContextProperty("ambientService",&ambient);
        QList<QQmlError> warnings;connect(&engine,&QQmlEngine::warnings,this,[&](const auto &errors){warnings+=errors;});
        QQmlComponent component(&engine,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/Main.qml")));QVERIFY2(component.isReady(),qPrintable(component.errorString()));
        QScopedPointer<QObject> object(component.create());auto window=qobject_cast<QQuickWindow *>(object.data());QVERIFY(window);panel.attach(window);QVERIFY(QTest::qWaitForWindowExposed(window));QTest::qWait(200);
        auto gear=window->findChild<QQuickItem *>("settingsButton");QVERIFY(gear);
        auto click=[&]{const auto point=gear->mapToScene({gear->width()/2,gear->height()/2}).toPoint();QVERIFY(window->mask().contains(point));QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,point);};
        click();QTRY_VERIFY(controller.window());auto preferences=qobject_cast<QWindow *>(controller.window());QVERIFY(preferences->isVisible());QVERIFY(!(preferences->flags()&Qt::WindowStaysOnTopHint));
        preferences->hide();click();QTRY_VERIFY(preferences->isVisible());
        preferences->showMinimized();QTRY_COMPARE(preferences->windowState(),Qt::WindowMinimized);
        preferences->show();preferences->raise();preferences->requestActivate();QTest::qWait(100);qInfo()<<"LEGACY_SHOW_AFTER_MINIMIZE"<<preferences->windowState();
        preferences->showMinimized();QTRY_COMPARE(preferences->windowState(),Qt::WindowMinimized);click();QTRY_COMPARE(preferences->windowState(),Qt::WindowNoState);
        preferences->showMaximized();QTRY_COMPARE(preferences->windowState(),Qt::WindowMaximized);preferences->showMinimized();QTRY_COMPARE(preferences->windowState(),Qt::WindowMinimized);
        preferences->show();preferences->raise();preferences->requestActivate();QTest::qWait(100);qInfo()<<"LEGACY_SHOW_AFTER_MAXIMIZED_MINIMIZE"<<preferences->windowState();
        preferences->showMaximized();QTRY_COMPARE(preferences->windowState(),Qt::WindowMaximized);preferences->showMinimized();QTRY_COMPARE(preferences->windowState(),Qt::WindowMinimized);click();QTRY_COMPARE(preferences->windowState(),Qt::WindowMaximized);preferences->showNormal();
        auto details=window->findChild<QWindow *>("detailsWindow");QVERIFY(details);QVERIFY(QMetaObject::invokeMethod(window,"showDetails",Q_ARG(QVariant,QString("cpu"))));QTRY_VERIFY(details->isVisible());click();QTRY_VERIFY(!details->isVisible());
        for(int i=0;i<3;++i) {click();QCOMPARE(controller.window(),preferences);}
        int count=0;for(auto w:QGuiApplication::topLevelWindows()) if(w->objectName()=="settingsWindow") ++count;QCOMPARE(count,1);
        phase("settings");
        auto left=window->findChild<QQuickItem *>("leftGroup"),right=window->findChild<QQuickItem *>("rightGroup"),dock=window->findChild<QQuickItem *>("applicationDock"),start=window->findChild<QQuickItem *>("startButton");QVERIFY(left&&right&&dock&&start);
        auto desktopButton=window->findChild<QQuickItem *>("showDesktopButton");QVERIFY(desktopButton);QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,desktopButton->mapToScene({desktopButton->width()/2,desktopButton->height()/2}).toPoint());QCOMPARE(desktopRequests.count(),1);
        for(int mode:{0,1,2}){settings.setVisual("panelMode",mode);QTest::qWait(100);const auto shot=window->grabWindow();const auto alpha=shot.pixelColor(qRound(2*window->devicePixelRatio()),shot.height()/2).alpha();qInfo()<<"PANEL_ALPHA"<<mode<<alpha;QVERIFY(shot.save(QCoreApplication::applicationDirPath()+"/../panel-mode-"+QString::number(mode)+"-v006.png"));QVERIFY(mode==0?alpha==0:alpha>150);}settings.setVisual("panelMode",1);
        std::function<QQuickItem *(QQuickItem *,const QString &)> findVisual=[&](QQuickItem *item,const QString &name)->QQuickItem *{if(item->objectName()==name)return item;for(auto child:item->childItems())if(auto found=findVisual(child,name))return found;return nullptr;};
        QPointer<QObject> stableWidget=findVisual(window->contentItem(),"widget_cpu");QVERIFY(stableWidget);hardware.configure(true,true);QTest::qWait(2100);QVERIFY2(stableWidget,"Telemetry update recreated the widget instead of preserving interaction state");
        for(const auto &page:QList<QPair<int,QString>>{{1,"appearance"},{2,"widgets"},{3,"island"},{7,"motion"},{8,"performance"},{9,"privacy"}}){preferences->setProperty("section",page.first);QTest::qWait(360);QVERIFY(qobject_cast<QQuickWindow *>(preferences)->grabWindow().save(QCoreApplication::applicationDirPath()+"/../settings-"+page.second+"-v006.png"));}preferences->setProperty("section",0);
        phase("pages");
        auto check=[&]{QVERIFY(window->property("layoutHealthy").toBool());QVERIFY(qAbs(start->mapToScene({start->width()/2,0}).x()-window->width()/2.0)<1);};check();
        for(const auto &v:widgets.widgets()) widgets.setSize(v.toMap()["id"].toString(),240);
        QTest::qWait(100);window->setWidth(640);QTest::qWait(120);check();QVERIFY(window->property("overflowWidgetCount").toInt()>0);
        auto more=window->findChild<QQuickItem *>("leftOverflowButton");QVERIFY(more&&more->isVisible());QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,more->mapToScene({more->width()/2,more->height()/2}).toPoint());
        auto overflow=window->findChild<QWindow *>("overflowWindow");QVERIFY(overflow);QTRY_VERIFY(overflow->isVisible());overflow->hide();
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,start->mapToScene({start->width()/2,start->height()/2}).toPoint());
        QVERIFY(!window->findChild<QWindow *>("launcherWindow"));QTRY_COMPARE(startRequests.count(),1);
        auto islandWindow=window->findChild<QQuickWindow *>("dynamicIslandWindow");QVERIFY(islandWindow);QVERIFY(islandWindow->isVisible());
        const int compactHeight=islandWindow->height();island.setExpanded(true);QTRY_VERIFY_WITH_TIMEOUT(islandWindow->height()>compactHeight+100,1500);
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,start->mapToScene({start->width()/2,start->height()/2}).toPoint());QTRY_VERIFY(!island.expanded());QTRY_COMPARE(startRequests.count(),2);
        const auto artwork=dir.filePath("cover.png"),ready=dir.filePath("media-ready.txt");QImage cover(64,64,QImage::Format_RGB32);cover.fill(QColor("#608c7b"));QVERIFY(cover.save(artwork));
        QProcess fixture;fixture.start(QCoreApplication::applicationDirPath()+"/FluxBarMediaFixture.exe",{ready,QDir::toNativeSeparators(artwork),"90000"});QVERIFY(fixture.waitForStarted());
        const auto stopFixture=qScopeGuard([&]{fixture.kill();fixture.waitForFinished(3000);});QTRY_VERIFY_WITH_TIMEOUT(QFile::exists(ready),5000);
        QString session;auto findSession=[&]{for(const auto &entry:media.data()["sessions"].toList()) {auto id=entry.toMap()["id"].toString();if(id.contains("FluxBarMediaFixture",Qt::CaseInsensitive)) {session=id;return true;}}media.refresh();return false;};
        QTRY_VERIFY_WITH_TIMEOUT(findSession(),10000);media.configureSessions({session});media.setSelectedSession(session);
        // Per-instance media selection keeps every command on our own fixture.
        auto musicOptions=widgets.engine()->instance("island:music")["settings"].toMap();musicOptions["session"]=session;
        QVERIFY(widgets.engine()->updateInstance("island:music",{{"settings",musicOptions}}));
        QTRY_COMPARE_WITH_TIMEOUT(media.data()["title"].toString(),QString("FluxBar QA track"),6000);phase("media-ready");
        QTRY_VERIFY(islandWindow->property("hasMedia").toBool());island.setExpanded(true);QTest::qWait(350);
        auto mediaClick=[&](const char *name){auto control=islandWindow->findChild<QQuickItem *>(name);QVERIFY(control&&control->isEnabled());QTest::mouseClick(islandWindow,Qt::LeftButton,Qt::NoModifier,control->mapToScene({control->width()/2,control->height()/2}).toPoint());};
        mediaClick("islandNext");QTRY_COMPARE_WITH_TIMEOUT(media.data()["title"].toString(),QString("FluxBar QA next"),6000);
        mediaClick("islandPrevious");QTRY_COMPARE_WITH_TIMEOUT(media.data()["title"].toString(),QString("FluxBar QA previous"),6000);
        mediaClick("islandPlayPause");QTRY_VERIFY_WITH_TIMEOUT(!media.data()["playing"].toBool(),6000);QVERIFY(islandWindow->grabWindow().save(QCoreApplication::applicationDirPath()+"/../island-media-v006.png"));
        phase("media-commands");
        island.setExpanded(false);settings.setVisual("pauseIdle",1);QTRY_VERIFY_WITH_TIMEOUT(islandWindow->property("pausedIdle").toBool(),3000);
        auto time=islandWindow->findChild<QQuickItem *>("islandTime");QVERIFY(time);
        QTRY_VERIFY(qAbs(time->mapToScene({time->width()/2,0}).x()-islandWindow->width()/2.0)<1);
        mediaClick("islandResume");QTRY_VERIFY_WITH_TIMEOUT(media.data()["playing"].toBool(),6000);settings.setVisual("pauseIdle",60);island.setExpanded(true);QTest::qWait(350);
        mediaClick("musicClockButton");QTRY_VERIFY(islandWindow->property("dashboardOnly").toBool());QVERIFY(island.expanded());
        QTRY_COMPARE_WITH_TIMEOUT(islandWindow->property("islandState").toString(),QString("ExpandedDashboard"),3000);
        mediaClick("islandDateButton");QTRY_VERIFY(islandWindow->property("calendarOnly").toBool());
        island.setExpanded(false);QTRY_COMPARE_WITH_TIMEOUT(islandWindow->height(),42,3000);
        mediaClick("musicDateButton");QTRY_VERIFY(islandWindow->property("calendarOnly").toBool());QVERIFY(island.expanded());
        settings.setVisual("islandHover",false);settings.setIslandMusic(false);media.configure(widgets.musicRequested());QTRY_VERIFY(!island.expanded());QTRY_VERIFY(!islandWindow->property("hasMedia").toBool());QTRY_COMPARE_WITH_TIMEOUT(islandWindow->height(),58,2500);QCOMPARE(islandWindow->y(),islandWindow->screen()->geometry().y());QVERIFY(islandWindow->width()<=305);
        phase("clock");
        auto date=islandWindow->findChild<QQuickItem *>("islandDate");QVERIFY(date);
        QVERIFY(islandWindow->grabWindow().save(QCoreApplication::applicationDirPath()+"/../island-clock-v006.png"));
        QVERIFY(date->mapToScene({0,date->height()}).y()<=islandWindow->height()-4);
        for(const auto &language:{QString("ru"),QString("en")})for(int size:{80,100,130}) {
            settings.setLanguage(language);settings.setIslandSize(size);QTest::qWait(350);
            QVERIFY(date->mapToScene({0,date->height()}).y()<=islandWindow->height()-3);
            QVERIFY(time->mapToScene({time->width(),0}).x()<date->mapToScene({0,0}).x());
            QVERIFY(qAbs(time->mapToScene({time->width()/2,0}).x()-islandWindow->width()/2.0)<1);
            QVERIFY(date->mapToScene({date->width(),0}).x()<islandWindow->width());
        }
        settings.setLanguage("ru");settings.setIslandSize(100);
        settings.setIslandClock(false);QTRY_VERIFY(!time->isVisible());QTRY_VERIFY(!date->isVisible());settings.setIslandClock(true);
        settings.setVisual("islandHover",true);
        {
            // A preceding resize can leave the pointer inside the native window
            // without a new enter event. Establish an actual leave/enter pair.
            auto diagnostics=qScopeGuard([&]{qInfo()<<"ISLAND_HOVER_ENTRY_FAILURE"
                <<"cursor"<<QCursor::pos()<<"geometry"<<islandWindow->geometry()
                <<"pointerInside"<<island.pointerInside()<<"state"<<islandWindow->property("islandState")
                <<"hoverPreview"<<islandWindow->property("hoverPreview");});
            QCursor::setPos(window->mapToGlobal(QPoint(10,10)));QTest::mouseMove(window,QPoint(10,10));
            QTRY_VERIFY_WITH_TIMEOUT(!islandWindow->property("hoverPreview").toBool(),2000);
            QTRY_COMPARE_WITH_TIMEOUT(islandWindow->property("islandState").toString(),QString("Idle"),3000);
            QTest::qWait(350);
            QCursor::setPos(islandWindow->mapToGlobal(QPoint(islandWindow->width()/2,20)));
            QTest::mouseMove(islandWindow,QPoint(islandWindow->width()/2,20));
            QTRY_VERIFY_WITH_TIMEOUT(islandWindow->property("hoverPreview").toBool(),2000);
            diagnostics.dismiss();
        }
        QTRY_VERIFY_WITH_TIMEOUT(islandWindow->height()>120,2000);QTest::qWait(350);
        QVERIFY(islandWindow->grabWindow().save(QCoreApplication::applicationDirPath()+"/../island-hover-v4.png"));
        QCursor::setPos(window->mapToGlobal(QPoint(10,10)));QTest::mouseMove(window,QPoint(10,10));QTRY_VERIFY_WITH_TIMEOUT(!islandWindow->property("hoverPreview").toBool(),2000);
        QCursor::setPos(islandWindow->mapToGlobal(QPoint(islandWindow->width()/2,20)));QTest::mouseMove(islandWindow,QPoint(islandWindow->width()/2,20));QTRY_VERIFY_WITH_TIMEOUT(islandWindow->property("hoverPreview").toBool(),2000);
        auto clockButton=islandWindow->findChild<QQuickItem *>("islandClockButton");QVERIFY(clockButton);QTest::mouseClick(islandWindow,Qt::LeftButton,Qt::NoModifier,clockButton->mapToScene({clockButton->width()/2,clockButton->height()/2}).toPoint());
        QTRY_VERIFY(island.expanded());QVERIFY(!islandWindow->property("calendarOnly").toBool());QTest::qWait(700);
        auto dashboard=islandWindow->findChild<QQuickItem *>("islandDashboard");QVERIFY(dashboard&&dashboard->isVisible());
        mediaClick("islandDateButton");QTRY_VERIFY(islandWindow->property("calendarOnly").toBool());
        mediaClick("islandClockButton");QTRY_VERIFY(!islandWindow->property("calendarOnly").toBool());QVERIFY(island.expanded());
        QVERIFY(islandWindow->grabWindow().save(QCoreApplication::applicationDirPath()+"/../island-dashboard-v4.png"));
        QTRY_VERIFY(visualItem(islandWindow->contentItem(),"islandWidget_island:codex"));
        settings.setIslandWidget("codex",false);QTRY_VERIFY(!visualItem(islandWindow->contentItem(),"islandWidget_island:codex"));
        settings.setIslandWidget("codex",true);QTRY_VERIFY(visualItem(islandWindow->contentItem(),"islandWidget_island:codex"));
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,start->mapToScene({start->width()/2,0}).toPoint());QTRY_VERIFY(!island.expanded());
        settings.setIslandEnabled(false);QTRY_VERIFY(!islandWindow->isVisible());
        settings.setIslandReturnWidgets(true);widgets.setEnabled("clock",true);widgets.setEnabled("music",true);QVERIFY(widgets.rightWidgets().size()>=6);
        preferences->hide();QVERIFY2(warnings.isEmpty(),warnings.isEmpty()?"":qPrintable(warnings.first().toString()));
        phase("done");
    }
    void tooltipOutsidePanelAndNoFocus() {
        QTemporaryDir dir;SettingsManager settings(dir.filePath("settings.json"));ThemeManager theme(&settings);PanelController panel(&settings);
        QQuickWindow window;window.setFlags(Qt::Tool|Qt::FramelessWindowHint);window.show();panel.attach(&window);QVERIFY(QTest::qWaitForWindowExposed(&window));
        auto anchor=new QQuickItem(window.contentItem());anchor->setPosition({window.width()-45.0,0});anchor->setSize({38,38});
        QQmlEngine engine;engine.rootContext()->setContextProperty("theme",&theme);engine.rootContext()->setContextProperty("panelController",&panel);
        QQmlComponent component(&engine,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/components/FluxTooltip.qml")));QVERIFY2(component.isReady(),qPrintable(component.errorString()));
        QScopedPointer<QObject> object(component.createWithInitialProperties({{"anchorItem",QVariant::fromValue(anchor)},{"wanted",true},{"text","Tooltip information"},{"heading","FluxBar"}}));
        auto tip=qobject_cast<QWindow *>(object.data());QVERIFY(tip);QVERIFY(!tip->isVisible());QTest::qWait(300);QVERIFY(!tip->isVisible());auto focused=QGuiApplication::focusWindow();QTRY_VERIFY_WITH_TIMEOUT(tip->isVisible(),800);
        QVERIFY(tip->flags()&Qt::WindowTransparentForInput);QVERIFY(tip->flags()&Qt::WindowDoesNotAcceptFocus);QCOMPARE(QGuiApplication::focusWindow(),focused);
        QVERIFY(window.screen()->geometry().contains(tip->geometry()));QVERIFY(tip->y()+tip->height()<=window.y());
        QTest::qWait(180);const auto image=qobject_cast<QQuickWindow *>(tip)->grabWindow();QVERIFY(!image.isNull());
        auto body=tip->findChild<QQuickItem *>("tooltipBody");QVERIFY(body);QCOMPARE(body->property("lineCount").toInt(),1);
        const auto surface=image.pixelColor(image.width()/2,image.height()-qRound(10*tip->devicePixelRatio()));QVERIFY(surface.alpha()>0);QVERIFY(surface.red()<100&&surface.green()<100&&surface.blue()<100);
        QVERIFY(image.save(QCoreApplication::applicationDirPath()+"/../tooltip-v0031.png"));
        tip->setProperty("wanted",false);QTest::qWait(50);QVERIFY(tip->isVisible());QTRY_VERIFY_WITH_TIMEOUT(!tip->isVisible(),400);
    }
};
QTEST_MAIN(UiTests)
#include "tst_ui.moc"

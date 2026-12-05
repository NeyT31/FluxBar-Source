#include <QtTest>
#include <QApplication>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QJSValue>
#include <QSignalSpy>
#include <QPointer>
#include <QSet>
#include <QDir>
#include <QFile>
#include <memory>
#include <cmath>
#include "storage/SettingsManager.h"
#include "widgets/WidgetManager.h"
#include "core/ThemeManager.h"
#include "core/SettingsWindowController.h"
#include "services/ProductivityService.h"
#include "services/ResourceMonitorService.h"
#include "services/NativeControlsService.h"
#include "services/OnlineWidgetService.h"
#include "services/HardwareMonitor.h"
#include "services/ClockService.h"
#include "services/AmbientService.h"
#include "services/SystemWidgets.h"
#include "services/MediaService.h"
#include "integrations/CodexAdapter.h"
#include "platform/windows/PanelController.h"
#include "platform/windows/DynamicIslandController.h"

namespace {
QQuickItem *visual(QQuickItem *item,const QString &name){if(item->objectName()==name)return item;for(auto child:item->childItems())if(auto found=visual(child,name))return found;return nullptr;}
QVariantMap asMap(const QVariant &v){return v.metaType()==QMetaType::fromType<QJSValue>()?v.value<QJSValue>().toVariant().toMap():v.toMap();}
QVariantList asList(const QVariant &v){return v.metaType()==QMetaType::fromType<QJSValue>()?v.value<QJSValue>().toVariant().toList():v.toList();}
struct Fixture {
    QTemporaryDir directory;
    SettingsManager settings{directory.filePath("settings.json")};
    WidgetManager widgets{&settings};
    ThemeManager theme{&settings};
    HardwareMonitor hardware;
    ClockService clock;
    AmbientService ambient;
    SystemWidgets system;
    MediaService media;
    CodexAdapter codex;
    PanelController panel{&settings};
    DynamicIslandController island{&settings};
    SettingsWindowController settingsWindows;
    ProductivityService productivity{directory.filePath("private.json"),nullptr,false};
    ResourceMonitorService resources;
    NativeControlsService controls{NativeControlsService::Transport([](const QVariantMap &){return QVariantMap{};})};
    OnlineWidgetService online{directory.filePath("online"),false};
    QList<QQmlError> warnings;
    QQmlEngine qml;
    Fixture(){
        settings.setVisual("motion",0);settings.setVisual("quality",2);settings.setVisual("islandHover",false);
        panel.setSafeMode(true);island.setSafeMode(true);island.setExternalMouseMonitoring(false);
        for(const auto &pair:QList<QPair<QString,QObject *>>{{"settings",&settings},{"widgetManager",&widgets},{"theme",&theme},{"hardware",&hardware},{"clockService",&clock},{"ambientService",&ambient},{"systemWidgets",&system},{"mediaService",&media},{"codex",&codex},{"panelController",&panel},{"islandController",&island},{"settingsWindowController",&settingsWindows},{"productivityService",&productivity},{"resourceMonitorService",&resources},{"nativeControlsService",&controls},{"onlineWidgetService",&online}})
            qml.rootContext()->setContextProperty(pair.first,pair.second);
        QObject::connect(&qml,&QQmlEngine::warnings,&qml,[this](const auto &list){warnings+=list;});
    }
    bool inactive()const{return !hardware.active()&&!clock.active()&&!ambient.screenActive()&&!system.active()&&!media.active()&&!productivity.active()&&!resources.active()&&!controls.active()&&!online.active();}
    QString warningText()const{return warnings.isEmpty()?QString{}:warnings.first().toString();}
    QByteArray saved()const{QFile file(settings.configPath());return file.open(QIODevice::ReadOnly)?file.readAll():QByteArray{};}
    bool clearIsland(){for(const auto &value:widgets.engine()->instances()){const auto row=value.toMap();if(row["zone"].toString().startsWith("island.")&&!widgets.engine()->remove(row["instanceId"].toString()))return false;}return true;}
};
}
class IslandUiTests final:public QObject {
    Q_OBJECT
private slots:
    void initTestCase(){QQuickStyle::setStyle("Basic");QQuickWindow::setDefaultAlphaBuffer(true);}
    void eventControlsPersistPoliciesAndDriveRealPriorityFiltering(){
        Fixture f;QQmlComponent component(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/components/IslandEventSettings.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));std::unique_ptr<QObject> object(component.create());
        auto item=qobject_cast<QQuickItem *>(object.get());QVERIFY2(item,qPrintable(component.errorString()));
        QQuickWindow window;window.resize(600,800);item->setParentItem(window.contentItem());item->setWidth(580);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
        QVERIFY(object->setProperty("expanded",true));
        QTRY_VERIFY(visual(window.contentItem(),"islandEventEnabled_codex-low"));
        auto toggle=visual(window.contentItem(),"islandEventEnabled_codex-low");QVERIFY(toggle->setProperty("checked",false));QVERIFY(QMetaObject::invokeMethod(toggle,"clicked"));
        QVERIFY(!f.settings.islandEventPolicy("codex-low")["enabled"].toBool());
        f.island.presentEvent({{"id","test-disabled"},{"kind","codex-low"},{"title","Test-only disabled event"}});QVERIFY(f.island.event().isEmpty());
        QVERIFY(toggle->setProperty("checked",true));QVERIFY(QMetaObject::invokeMethod(toggle,"clicked"));
        auto low=visual(window.contentItem(),"islandEventPriority_codex-low"),high=visual(window.contentItem(),"islandEventPriority_github-notification");QVERIFY(low&&high);
        QVERIFY(low->setProperty("currentIndex",1));QVERIFY(QMetaObject::invokeMethod(low,"activated",Q_ARG(int,1)));
        QVERIFY(high->setProperty("currentIndex",9));QVERIFY(QMetaObject::invokeMethod(high,"activated",Q_ARG(int,9)));
        f.island.presentEvent({{"id","test-low"},{"kind","codex-low"},{"title","Test-only low priority"}});
        QCOMPARE(f.island.event()["title"].toString(),QString("Test-only low priority"));
        f.island.presentEvent({{"id","test-high"},{"kind","github-notification"},{"title","Test-only high priority"}});
        QCOMPARE(f.island.event()["title"].toString(),QString("Test-only high priority"));QCOMPARE(f.island.event()["priority"].toInt(),9);
        auto master=visual(window.contentItem(),"islandEventsMaster");QVERIFY(master);QVERIFY(master->setProperty("checked",false));QVERIFY(QMetaObject::invokeMethod(master,"clicked"));
        QVERIFY(!f.settings.visual()["islandContext"].toBool());QVERIFY(f.island.event().isEmpty());
        SettingsManager restored(f.settings.configPath());QCOMPARE(restored.islandEventPolicy("github-notification")["priority"].toInt(),9);
        QVERIFY(!restored.visual()["islandContext"].toBool());QVERIFY(f.inactive());QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }
    void policyLabelsFollowLanguageThemesAndDoNotResetStableRows(){
        Fixture f;QQmlComponent component(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/components/IslandEventSettings.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));std::unique_ptr<QObject> object(component.create());auto item=qobject_cast<QQuickItem *>(object.get());QVERIFY(item);
        QQuickWindow window;window.resize(600,800);item->setParentItem(window.contentItem());item->setWidth(580);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));QVERIFY(object->setProperty("expanded",true));
        QTRY_VERIFY(visual(window.contentItem(),"islandEventRow_happ-client-started"));
        QPointer<QQuickItem> identity=visual(window.contentItem(),"islandEventRow_happ-client-started");
        const auto preferences=f.settings.islandEventPolicies();
        for(const auto &language:QStringList{"ru","en"})for(const auto &style:QStringList{"glass","minimal","fluent"}){
            f.settings.setLanguage(language);f.settings.setTheme(style);item->setWidth(style=="minimal"?340:580);
            QTRY_COMPARE(object->property("ru").toBool(),language=="ru");
            QCOMPARE(visual(window.contentItem(),"islandEventRow_happ-client-started"),identity.data());
            auto label=visual(window.contentItem(),"islandEventName_happ-client-started");QVERIFY(label);QVERIFY(!label->property("text").toString().isEmpty());
            QCOMPARE(label->property("textFormat").toInt(),int(Qt::PlainText));
            QVERIFY(std::isfinite(item->implicitHeight()));QCOMPARE(f.settings.islandEventPolicies(),preferences);
        }
        QVERIFY(f.inactive());QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }
    void everyEligibleCatalogTypeUsesTheSharedRendererWithoutCollectors(){
        Fixture f;QVERIFY(f.clearIsland());QCOMPARE(f.widgets.engine()->catalog().size(),27);
        QQmlComponent component(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/components/IslandWidgetZone.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));std::unique_ptr<QObject> object(component.create());
        auto zone=qobject_cast<QQuickItem *>(object.get());QVERIFY2(zone,qPrintable(component.errorString()));
        QQuickWindow window;window.resize(600,680);zone->setParentItem(window.contentItem());zone->setPosition({16,16});zone->setSize({560,620});window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
        int rendered=0;
        for(const auto &value:f.widgets.engine()->catalog()){
            const auto definition=value.toMap();const auto type=definition["typeId"].toString();
            if(!definition["allowedZones"].toStringList().contains("island.expanded")){QCOMPARE(type,QString("launcher"));continue;}
            const auto id=f.widgets.engine()->add(type,"island.expanded");QVERIFY2(!id.isEmpty(),qPrintable(type));
            QVERIFY(zone->setProperty("entries",QVariantList{f.widgets.engine()->instance(id)}));
            const auto tileName="islandWidget_"+id;
            QTRY_VERIFY(visual(window.contentItem(),tileName));QTRY_VERIFY(visual(window.contentItem(),"presentation_"+id));
            auto tile=visual(window.contentItem(),tileName);QVERIFY(tile->isVisible());QVERIFY(tile->width()>0&&tile->width()<=zone->width());QVERIFY(std::isfinite(tile->height()));
            QCOMPARE(asMap(visual(window.contentItem(),"presentation_"+id)->property("entry"))["typeId"].toString(),type);
            QVERIFY(f.inactive());QVERIFY2(f.warnings.isEmpty(),qPrintable(type+": "+f.warningText()));
            QVERIFY(zone->setProperty("active",false));QTRY_VERIFY(!visual(window.contentItem(),tileName));
            QVERIFY(f.widgets.engine()->remove(id));QVERIFY(zone->setProperty("entries",QVariantList{}));QVERIFY(zone->setProperty("active",true));++rendered;
        }
        QCOMPARE(rendered,26);QVERIFY(f.widgets.engine()->add("launcher","island.expanded").isEmpty());
        QVERIFY(f.inactive());QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }
    void overflowPreservesEveryInstanceAndHiddenZonesUnloadTheirViews(){
        Fixture f;QVERIFY(f.clearIsland());QVariantList rows;QStringList ids;
        for(int i=0;i<5;++i){const auto id=f.widgets.engine()->add("clock","island.compact");QVERIFY(!id.isEmpty());ids.append(id);QVERIFY(f.widgets.engine()->updateInstance(id,{{"width",100}}));rows.append(f.widgets.engine()->instance(id));}
        QQmlComponent component(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/components/IslandWidgetZone.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));std::unique_ptr<QObject> object(component.createWithInitialProperties({{"zone","island.compact"},{"compactLane",true},{"entries",rows}}));
        auto zone=qobject_cast<QQuickItem *>(object.get());QVERIFY2(zone,qPrintable(component.errorString()));QQuickWindow window;window.resize(600,180);zone->setParentItem(window.contentItem());zone->setPosition({16,16});zone->setSize({180,80});window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_VERIFY(!asList(asMap(zone->property("plan"))["overflow"]).isEmpty());
        const auto plan=asMap(zone->property("plan"));const auto shown=asList(plan["items"]),overflow=asList(plan["overflow"]);
        QCOMPARE(shown.size()+overflow.size(),rows.size());QVERIFY(shown.size()>0);
        QSet<QString> accounted;for(const auto &row:shown)accounted.insert(row.toMap()["instanceId"].toString());for(const auto &row:overflow)accounted.insert(row.toMap()["instanceId"].toString());QCOMPARE(accounted.size(),ids.size());
        auto more=visual(window.contentItem(),"islandOverflow_island.compact");QVERIFY(more&&more->isVisible());QVERIFY(more->x()+more->width()<=zone->width());
        for(const auto &row:shown){const auto m=row.toMap();QVERIFY(m["x"].toDouble()+m["width"].toDouble()<=zone->width()-32);}
        const auto before=f.settings.document();const auto bytes=f.saved();QVERIFY(zone->setProperty("active",false));
        for(const auto &id:ids)QTRY_VERIFY(!visual(window.contentItem(),"islandWidget_"+id));
        QVERIFY(!more->isVisible());QCOMPARE(f.settings.document(),before);QCOMPARE(f.saved(),bytes);
        zone->setWidth(580);QVERIFY(zone->setProperty("active",true));QTRY_COMPARE(asList(asMap(zone->property("plan"))["overflow"]).size(),0);
        for(const auto &id:ids)QTRY_VERIFY(visual(window.contentItem(),"islandWidget_"+id));
        QCOMPARE(f.settings.document(),before);QVERIFY(f.inactive());QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }
    void resizeIsOneAtomicEditAndHidingItsZoneCancelsPreview(){
        Fixture f;QVERIFY(f.clearIsland());const auto id=f.widgets.engine()->add("cpu","island.expanded");QVERIFY(!id.isEmpty());
        QQmlComponent component(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/components/IslandWidgetZone.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));std::unique_ptr<QObject> object(component.createWithInitialProperties({{"entries",f.widgets.engine()->zoneInstances("island.expanded")}}));
        auto zone=qobject_cast<QQuickItem *>(object.get());QVERIFY2(zone,qPrintable(component.errorString()));
        QObject::connect(f.widgets.engine(),&WidgetEngine::instancesChanged,zone,[&f,zone]{zone->setProperty("entries",f.widgets.engine()->zoneInstances("island.expanded"));});
        QQuickWindow window;window.resize(700,500);zone->setParentItem(window.contentItem());zone->setPosition({16,16});zone->setSize({650,450});window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
        f.widgets.engine()->setEditMode(true);QTRY_VERIFY(visual(window.contentItem(),"islandResize_"+id));
        auto grip=visual(window.contentItem(),"islandResize_"+id);QVERIFY(grip->isVisible());QPointer<QQuickItem> identity=visual(window.contentItem(),"islandWidget_"+id);
        const auto baseline=f.settings.document();const auto bytes=f.saved();const int width=f.widgets.engine()->instance(id)["width"].toInt();QSignalSpy writes(&f.settings,&SettingsManager::changed);
        auto point=grip->mapToScene({8,8}).toPoint();QTest::mousePress(&window,Qt::LeftButton,Qt::NoModifier,point);QTRY_VERIFY(f.widgets.engine()->interactiveChange());
        QTest::mouseMove(&window,point+QPoint(32,24),20);QTRY_VERIFY(f.widgets.engine()->instance(id)["width"].toInt()>width);
        QVERIFY(f.widgets.engine()->interactiveChange());QCOMPARE(writes.count(),0);QCOMPARE(f.settings.document(),baseline);QCOMPARE(f.saved(),bytes);QCOMPARE(visual(window.contentItem(),"islandWidget_"+id),identity.data());
        point=grip->mapToScene({8,8}).toPoint();QTest::mouseRelease(&window,Qt::LeftButton,Qt::NoModifier,point);QTRY_VERIFY(!f.widgets.engine()->interactiveChange());QCOMPARE(writes.count(),1);
        QVERIFY(f.widgets.engine()->undo());QCOMPARE(f.settings.document(),baseline);
        writes.clear();grip=visual(window.contentItem(),"islandResize_"+id);point=grip->mapToScene({8,8}).toPoint();QTest::mousePress(&window,Qt::LeftButton,Qt::NoModifier,point);QTest::mouseMove(&window,point+QPoint(24,16),20);QTRY_VERIFY(f.widgets.engine()->interactiveChange());
        QVERIFY(zone->setProperty("active",false));QTRY_VERIFY(!f.widgets.engine()->interactiveChange());QTest::mouseRelease(&window,Qt::LeftButton,Qt::NoModifier,point);
        QCOMPARE(writes.count(),0);QCOMPARE(f.settings.document(),baseline);QCOMPARE(f.saved(),bytes);QVERIFY(f.inactive());QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }
    void draggingInEditModeReordersWholeInstancesOnce(){
        Fixture f;QVERIFY(f.clearIsland());QStringList ids;
        for(int i=0;i<3;++i){const auto id=f.widgets.engine()->add("clock","island.expanded");QVERIFY(!id.isEmpty());ids.append(id);QVERIFY(f.widgets.engine()->updateInstance(id,{{"format","compact"},{"width",100},{"height",40}}));}
        QQmlComponent component(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/components/IslandWidgetZone.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));std::unique_ptr<QObject> object(component.createWithInitialProperties({{"entries",f.widgets.engine()->zoneInstances("island.expanded")}}));
        auto zone=qobject_cast<QQuickItem *>(object.get());QVERIFY2(zone,qPrintable(component.errorString()));
        QObject::connect(f.widgets.engine(),&WidgetEngine::instancesChanged,zone,[&f,zone]{zone->setProperty("entries",f.widgets.engine()->zoneInstances("island.expanded"));});
        QQuickWindow window;window.resize(600,180);zone->setParentItem(window.contentItem());zone->setPosition({16,16});zone->setSize({560,120});window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
        QTRY_VERIFY(visual(window.contentItem(),"islandWidget_"+ids.last()));
        auto source=visual(window.contentItem(),"islandWidget_"+ids.last()),target=visual(window.contentItem(),"islandWidget_"+ids.first());QVERIFY(source&&target);
        auto handler=[](QObject *tile)->QObject *{for(auto child:tile->findChildren<QObject *>())if(QString::fromLatin1(child->metaObject()->className()).contains("DragHandler"))return child;return nullptr;};
        auto drag=handler(source);QVERIFY(drag);QVERIFY(!drag->property("enabled").toBool());f.widgets.engine()->setEditMode(true);QTRY_VERIFY(drag->property("enabled").toBool());
        QPointer<QQuickItem> identity=source;const auto before=f.settings.document();QSignalSpy writes(&f.settings,&SettingsManager::changed);
        const auto start=source->mapToScene({source->width()/2,source->height()/2}).toPoint(),finish=target->mapToScene({target->width()/2,target->height()/2}).toPoint();
        QTest::mousePress(&window,Qt::LeftButton,Qt::NoModifier,start);QTest::mouseMove(&window,start+QPoint(20,0),20);QTRY_VERIFY(drag->property("active").toBool());
        QTest::mouseMove(&window,finish,20);QCOMPARE(writes.count(),0);QCOMPARE(f.settings.document(),before);
        QTest::mouseRelease(&window,Qt::LeftButton,Qt::NoModifier,finish);
        QTRY_COMPARE(f.widgets.engine()->zoneInstances("island.expanded").first().toMap()["instanceId"].toString(),ids.last());QCOMPARE(writes.count(),1);
        QCOMPARE(visual(window.contentItem(),"islandWidget_"+ids.last()),identity.data());QVERIFY(f.widgets.engine()->undo());QCOMPARE(f.settings.document(),before);
        QVERIFY(f.inactive());QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }
    void dynamicIslandPublishesVisibilityDemandWithoutDuplicatingCpuSource(){
        Fixture f;QVERIFY(f.clearIsland());f.settings.setIslandCalendar(false);f.settings.setVisual("islandContext",false);
        QVERIFY(f.widgets.engine()->updateInstance("legacy:cpu",{{"enabled",false}}));QVERIFY(f.widgets.engine()->updateInstance("legacy:ram",{{"enabled",false}}));
        const auto id=f.widgets.engine()->add("cpu","island.expanded");QVERIFY(!id.isEmpty());
        auto configure=[&]{f.hardware.configure(f.widgets.engine()->requested("cpu"),f.widgets.engine()->requested("ram"));};
        QObject::connect(f.widgets.engine(),&WidgetEngine::changed,&f.hardware,configure);configure();
        QQmlComponent component(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/DynamicIsland.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));std::unique_ptr<QObject> object(component.create());auto window=qobject_cast<QQuickWindow *>(object.get());QVERIFY2(window,qPrintable(component.errorString()));
        QVERIFY(QTest::qWaitForWindowExposed(window));QTRY_VERIFY(!f.hardware.active());
        f.island.setExpanded(true);QTRY_VERIFY(f.island.expanded());QTRY_VERIFY(f.hardware.active());QTRY_VERIFY(visual(window->contentItem(),"islandWidget_"+id));
        int sources=0;for(const auto &value:f.widgets.engine()->demands())if(value.toMap()["source"]=="hardware")++sources;QCOMPARE(sources,1);
        f.island.setExpanded(false);QTRY_VERIFY(!f.hardware.active());QCOMPARE(f.hardware.cpuState(),QString("disabled"));
        f.settings.setIslandEnabled(false);QTRY_VERIFY(!window->isVisible());QVERIFY(!f.hardware.active());QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }
    void defaultHoverContainsBothRealViewsWithoutSavingOnOpen(){
        Fixture f;const auto before=f.settings.document();const auto bytes=f.saved();
        QQmlComponent component(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/DynamicIsland.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));std::unique_ptr<QObject> object(component.create());auto window=qobject_cast<QQuickWindow *>(object.get());QVERIFY2(window,qPrintable(component.errorString()));
        QVERIFY(QTest::qWaitForWindowExposed(window));QVERIFY(window->setProperty("hoverPreview",true));
        QTRY_VERIFY(visual(window->contentItem(),"presentation_island:hover-weather"));
        QTRY_VERIFY(visual(window->contentItem(),"presentation_island:hover-screen"));
        auto weather=visual(window->contentItem(),"islandWidget_island:hover-weather"),screen=visual(window->contentItem(),"islandWidget_island:hover-screen");QVERIFY(weather&&screen);QVERIFY(weather->isVisible());QVERIFY(screen->isVisible());
        auto zone=visual(window->contentItem(),"islandZone_island.hover");QVERIFY(zone);QVERIFY(asList(asMap(zone->property("plan"))["overflow"]).isEmpty());
        QCOMPARE(asMap(visual(window->contentItem(),"presentation_island:hover-weather")->property("entry"))["typeId"].toString(),QString("weather"));
        QCOMPARE(asMap(visual(window->contentItem(),"presentation_island:hover-screen")->property("entry"))["typeId"].toString(),QString("screen"));
        QCOMPARE(f.settings.document(),before);QCOMPARE(f.saved(),bytes);QVERIFY(window->setProperty("hoverPreview",false));
        QTRY_VERIFY(!visual(window->contentItem(),"islandWidget_island:hover-weather"));
        QVERIFY(f.inactive());QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }
    void compactAmbientEventTitleIsVisibleInsideItsWindow(){
        Fixture f;QQmlComponent component(&f.qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/DynamicIsland.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));std::unique_ptr<QObject> object(component.create());auto window=qobject_cast<QQuickWindow *>(object.get());QVERIFY2(window,qPrintable(component.errorString()));
        QVERIFY(QTest::qWaitForWindowExposed(window));QTRY_COMPARE(window->property("islandState").toString(),QString("Idle"));
        const int idleHeight=window->height();const auto baseline=f.settings.document();const auto bytes=f.saved();QSignalSpy writes(&f.settings,&SettingsManager::changed);
        const QString title="<b>Test-only timer finished</b>";
        f.island.presentEvent({{"id","test-ambient-title"},{"kind","timer-finished"},{"title",title},{"ttl",6000}});
        QTRY_COMPARE(window->property("islandState").toString(),QString("Notification"));QTRY_VERIFY(window->height()>idleHeight);
        QTRY_VERIFY(visual(window->contentItem(),"islandEventTitle"));auto label=visual(window->contentItem(),"islandEventTitle");QTRY_VERIFY(label->isVisible());
        QCOMPARE(label->property("text").toString(),title);QCOMPARE(label->property("textFormat").toInt(),int(Qt::PlainText));
        auto globalRect=[&]{return label->mapRectToScene(QRectF(0,0,label->width(),label->height())).translated(window->position());};
        auto geometry=[&]{qInfo()<<"AMBIENT_EVENT_GEOMETRY"<<"window"<<window->geometry()<<"label"<<globalRect()<<"animatedHeight"<<window->property("animatedHeight")<<"bodyVisible"<<window->property("bodyVisible");};
        // Visibility can precede Qt Quick's width/implicit-height polish. Wait
        // for the actual native geometry rather than inspecting that first frame.
        geometry();
        QTRY_VERIFY_WITH_TIMEOUT(globalRect().width()>0&&globalRect().height()>0&&QRectF(window->geometry()).contains(globalRect()),1500);
        geometry();QVERIFY2(QRectF(window->geometry()).contains(globalRect()),"Ambient notification title is clipped outside its native window");
        QCOMPARE(writes.count(),0);QCOMPARE(f.settings.document(),baseline);QCOMPARE(f.saved(),bytes);QVERIFY(!f.island.expanded());
        QVERIFY(f.settings.setIslandEventPolicy("timer-finished",{{"enabled",false}}));const auto disabled=f.settings.document();const auto disabledBytes=f.saved();QCOMPARE(writes.count(),1);
        QTRY_VERIFY(f.island.event().isEmpty());QTRY_COMPARE(window->height(),idleHeight);QTRY_VERIFY(!label->isVisible());
        QTRY_COMPARE(window->property("islandState").toString(),QString("Idle"));QCOMPARE(writes.count(),1);QCOMPARE(f.settings.document(),disabled);QCOMPARE(f.saved(),disabledBytes);
        QVERIFY(f.inactive());QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }
};
QTEST_MAIN(IslandUiTests)
#include "tst_island_ui.moc"

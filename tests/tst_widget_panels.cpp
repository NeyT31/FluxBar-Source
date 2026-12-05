#include <QtTest>
#include <QApplication>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QQuickItem>
#include <QQuickStyle>
#include <QDir>
#include <cmath>
#include <memory>
#include "storage/SettingsManager.h"
#include "widgets/WidgetManager.h"
#include "core/ThemeManager.h"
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

class WidgetPanelTests:public QObject {
    Q_OBJECT
private slots:
    void initTestCase(){QQuickStyle::setStyle("Basic");QQuickWindow::setDefaultAlphaBuffer(true);}
    void everyNewPanelRendersWithoutStartingItsSources(){
        QTemporaryDir directory;SettingsManager settings(directory.filePath("settings.json"));
        WidgetManager widgets(&settings);ThemeManager theme(&settings);HardwareMonitor hardware;ClockService clock;
        AmbientService ambient;SystemWidgets system;MediaService media;CodexAdapter codex;PanelController panel(&settings);panel.setSafeMode(true);
        ProductivityService productivity(directory.filePath("personal.json"),nullptr,false);
        ResourceMonitorService resources;
        NativeControlsService controls(NativeControlsService::Transport([](const QVariantMap &){return QVariantMap{{"state","disabled"}};}));
        OnlineWidgetService online(directory.filePath("online"),false);
        QQmlEngine engine;QList<QQmlError> warnings;
        QObject::connect(&engine,&QQmlEngine::warnings,&engine,[&](const auto &errors){warnings+=errors;});
        for(const auto &pair:QList<QPair<QString,QObject *>>{{"settings",&settings},{"widgetManager",&widgets},{"theme",&theme},{"hardware",&hardware},{"clockService",&clock},{"ambientService",&ambient},{"systemWidgets",&system},{"mediaService",&media},{"codex",&codex},{"panelController",&panel},{"productivityService",&productivity},{"resourceMonitorService",&resources},{"nativeControlsService",&controls},{"onlineWidgetService",&online}})
            engine.rootContext()->setContextProperty(pair.first,pair.second);
        QQmlComponent component(&engine,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/components/WidgetPresentation.qml")));
        QVERIFY2(component.isReady(),qPrintable(component.errorString()));
        QQuickWindow window;window.setFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowDoesNotAcceptFocus);window.setGeometry(80,80,400,620);window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));
        const QStringList types{"clipboard","thermal","storage","focus","notes","planner","audio","display","notifications","power","github","currency","process","fps"};
        for(const auto &language:QStringList{"ru","en"})for(const auto &style:QStringList{"glass","minimal","fluent"}){
            settings.setLanguage(language);settings.setTheme(style);
            for(const auto &type:types){
                const auto id=widgets.engine()->add(type,"desktop");QVERIFY2(!id.isEmpty(),qPrintable(type));
                std::unique_ptr<QObject> object(component.createWithInitialProperties({{"entry",widgets.engine()->instance(id)},{"compact",false},{"interactive",false}}));
                auto item=qobject_cast<QQuickItem *>(object.get());QVERIFY2(item,qPrintable(component.errorString()));
                item->setParentItem(window.contentItem());item->setWidth(400);item->setHeight(620);QTest::qWait(5);
                QVERIFY(std::isfinite(item->implicitHeight()));QVERIFY(item->implicitHeight()>0);
                QVERIFY2(warnings.isEmpty(),warnings.isEmpty()?"":qPrintable(warnings.first().toString()));
                QVERIFY(!productivity.active());QVERIFY(!resources.active());QVERIFY(!controls.active());QVERIFY(!online.active());
                if(language=="ru"&&style=="glass"&&(type=="focus"||type=="notifications")){
                    const QDir output(QCoreApplication::applicationDirPath()+"/../widget-checks");QVERIFY(QDir().mkpath(output.path()));
                    QTest::qWait(20);const auto image=window.grabWindow();QVERIFY(!image.isNull());QVERIFY(image.save(output.filePath(type+"-disabled.png")));
                }
                object.reset();QVERIFY(widgets.engine()->remove(id));
            }
        }
        QVERIFY(!hardware.active());QVERIFY(!system.active());QVERIFY(!media.active());
    }
};
int main(int argc,char **argv){QApplication app(argc,argv);WidgetPanelTests tests;return QTest::qExec(&tests,argc,argv);}
#include "tst_widget_panels.moc"

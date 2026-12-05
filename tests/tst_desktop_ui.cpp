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
#include <QScreen>
#include <memory>
#include "core/ConfigurationHistory.h"
#include "core/ThemeManager.h"
#include "storage/SettingsManager.h"
#include "widgets/WidgetManager.h"
#include "services/HardwareMonitor.h"
#include "services/ClockService.h"
#include "services/AmbientService.h"
#include "services/SystemWidgets.h"
#include "services/MediaService.h"
#include "integrations/CodexAdapter.h"
#include "platform/windows/PanelController.h"
#include "platform/windows/DesktopWidgetController.h"

namespace {
QQuickItem *visual(QQuickItem *item,const QString &name) {
    if(item->objectName()==name)return item;
    for(auto child:item->childItems())if(auto found=visual(child,name))return found;
    return nullptr;
}
QVariantMap asMap(const QVariant &value) {
    return value.metaType()==QMetaType::fromType<QJSValue>()?value.value<QJSValue>().toVariant().toMap():value.toMap();
}
QObject *asObject(const QVariant &value) {
    return value.metaType()==QMetaType::fromType<QJSValue>()?value.value<QJSValue>().toQObject():value.value<QObject *>();
}
QPoint middle(QQuickItem *item) {return item->mapToScene({item->width()/2,item->height()/2}).toPoint();}

struct DesktopContext {
    QTemporaryDir directory;
    SettingsManager settings{directory.filePath("settings.json")};
    WidgetManager widgets{&settings};
    ConfigurationHistory history{&settings};
    ThemeManager theme{&settings};
    HardwareMonitor hardware;
    ClockService clock;
    AmbientService ambient;
    SystemWidgets system;
    MediaService media;
    CodexAdapter codex;
    PanelController panel{&settings};
    DesktopWidgetController desktop{&settings,widgets.engine()};
    QList<QQmlError> warnings;
    QQmlEngine qml;
    DesktopContext() {
        panel.setSafeMode(true);
        desktop.setSafeMode(true); // No rearrangement of unrelated user windows.
        settings.setIslandEnabled(false);
        settings.setIslandReturnWidgets(false);
        settings.setVisual("motion",0);
        settings.setVisual("quality",2);
        for(const auto &pair:QList<QPair<QString,QObject *>>{
            {"settings",&settings},{"widgetManager",&widgets},{"theme",&theme},
            {"hardware",&hardware},{"clockService",&clock},{"ambientService",&ambient},
            {"systemWidgets",&system},{"mediaService",&media},{"codex",&codex},
            {"panelController",&panel}})
            qml.rootContext()->setContextProperty(pair.first,pair.second);
        QObject::connect(&qml,&QQmlEngine::warnings,&qml,[this](const auto &errors){warnings+=errors;});
        desktop.sync(); // The real factory also explicitly starts after wiring.
    }
    QString add(const QString &type="cpu",bool locked=false) {
        const auto id=widgets.engine()->add(type,"desktop");
        if(id.isEmpty())return {};
        auto placement=widgets.engine()->instance(id)["desktop"].toMap();
        placement["x"]=100;placement["y"]=100;placement["locked"]=locked;placement["snap"]=false;
        if(!widgets.engine()->updateInstance(id,{{"desktop",placement}}))return {};
        return id;
    }
    QByteArray savedBytes() const {QFile file(settings.configPath());return file.open(QIODevice::ReadOnly)?file.readAll():QByteArray{};}
    bool collectorsInactive() const {return !hardware.active()&&!clock.active()&&!ambient.screenActive()&&!system.active()&&!media.active()&&codex.state()=="disabled";}
    QString warningText() const {return warnings.isEmpty()?QString{}:warnings.first().toString();}
    std::unique_ptr<QObject> create(const QString &id,QString *error) {
        QQmlComponent component(&qml,QUrl::fromLocalFile(QDir(FLUXBAR_SOURCE_DIR).filePath("qml/desktop/DesktopWidgetWindow.qml")));
        if(!component.isReady()){*error=component.errorString();return {};}
        auto object=std::unique_ptr<QObject>(component.createWithInitialProperties({{"instanceId",id},{"controller",QVariant::fromValue(static_cast<QObject *>(&desktop))}}));
        *error=component.errorString();
        return object;
    }
};
}

class DesktopUiTests final : public QObject {
    Q_OBJECT
private slots:
    void initTestCase() {QQuickStyle::setStyle("Basic");QQuickWindow::setDefaultAlphaBuffer(true);}

    void windowUsesSharedPresentationAndNeverRequestsTopmostOrFocus() {
        DesktopContext f;const auto id=f.add("clock");QVERIFY(!id.isEmpty());
        QString error;auto object=f.create(id,&error);auto window=qobject_cast<QQuickWindow *>(object.get());QVERIFY2(window,qPrintable(error));
        QVERIFY(!window->isVisible());QVERIFY(!window->transientParent());
        QVERIFY(window->flags()&Qt::Tool);QVERIFY(window->flags()&Qt::FramelessWindowHint);
        QVERIFY(window->flags()&Qt::WindowDoesNotAcceptFocus);QVERIFY(!(window->flags()&Qt::WindowStaysOnTopHint));
        QVERIFY(f.desktop.attach(id,window));QVERIFY(QTest::qWaitForWindowExposed(window));
        QTRY_VERIFY(visual(window->contentItem(),"presentation_"+id));
        auto presentation=visual(window->contentItem(),"presentation_"+id);QPointer<QQuickItem> identity=presentation;
        QCOMPARE(asMap(presentation->property("entry"))["instanceId"].toString(),id);
        QVERIFY(!visual(window->contentItem(),"desktopHeader")->isVisible());
        QVERIFY(!visual(window->contentItem(),"desktopResizeHandle")->isVisible());
        const auto current=f.widgets.engine()->instance(id)["desktop"].toMap();
        QVERIFY(f.widgets.engine()->updateInstance(id,{{"settings",QVariantMap{{"seconds",true},{"date",false}}}}));
        QTRY_COMPARE(presentation->property("primaryText").toString().size(),8);
        QCOMPARE(visual(window->contentItem(),"presentation_"+id),identity.data());
        QCOMPARE(f.widgets.engine()->instance(id)["desktop"].toMap(),current);
        QSignalSpy settingsRequests(window,SIGNAL(settingsRequested(QString)));QVERIFY(settingsRequests.isValid());
        f.widgets.engine()->setEditMode(true);
        auto settingsButton=visual(window->contentItem(),"desktopSettingsButton");QVERIFY(settingsButton);QTRY_VERIFY(settingsButton->isVisible());
        QTest::mouseClick(window,Qt::LeftButton,Qt::NoModifier,middle(settingsButton));
        QTRY_COMPARE(settingsRequests.count(),1);QCOMPARE(settingsRequests.first().first().toString(),id);
        QVERIFY(!window->transientParent());QVERIFY(!f.panel.appBarActive());
        QVERIFY(f.collectorsInactive());QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }

    void pointerMoveAndResizePreviewThenCommitOnce() {
        DesktopContext f;const auto id=f.add();QVERIFY(!id.isEmpty());
        QString error;auto object=f.create(id,&error);auto window=qobject_cast<QQuickWindow *>(object.get());QVERIFY2(window,qPrintable(error));
        QVERIFY(f.desktop.attach(id,window));QVERIFY(QTest::qWaitForWindowExposed(window));
        f.widgets.engine()->setEditMode(true);
        auto drag=visual(window->contentItem(),"desktopDragHandle");QVERIFY(drag);QTRY_VERIFY(drag->property("enabled").toBool());
        const auto baseline=f.settings.document();const auto bytes=f.savedBytes();const int undoBefore=f.history.undoCount();
        QSignalSpy writes(&f.settings,&SettingsManager::changed);
        QPointer<QQuickWindow> identity=window;
        const auto from=middle(drag);
        QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,from);
        QTRY_VERIFY(f.desktop.gestureActive());
        QTest::mouseMove(window,from+QPoint(36,24));
        QTRY_VERIFY(f.widgets.engine()->instance(id)["desktop"].toMap()["x"].toInt()!=100);
        QCOMPARE(f.settings.document(),baseline);QCOMPARE(f.savedBytes(),bytes);QCOMPARE(writes.count(),0);
        QCOMPARE(identity.data(),window);
        QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,from);
        QTRY_VERIFY(!f.desktop.gestureActive());QCOMPARE(writes.count(),1);QCOMPARE(f.history.undoCount(),undoBefore+1);
        QVERIFY(f.settings.document()!=baseline);
        auto resize=visual(window->contentItem(),"desktopResizeHandle");QVERIFY(resize);QTRY_VERIFY(resize->isVisible());
        const auto moved=f.settings.document();const auto movedBytes=f.savedBytes();const int widthBefore=window->width(),heightBefore=window->height();
        writes.clear();const auto corner=middle(resize);
        QTest::mousePress(window,Qt::LeftButton,Qt::NoModifier,corner);QTRY_VERIFY(f.desktop.gestureActive());
        // Keep synthetic Qt events inside their target window. Its resize
        // handle follows the changing edge, so release at its current position.
        QTest::mouseMove(window,corner-QPoint(32,24));
        QTRY_VERIFY(window->width()<widthBefore&&window->height()<heightBefore);
        QVERIFY(f.desktop.gestureActive());
        QCOMPARE(f.settings.document(),moved);QCOMPARE(f.savedBytes(),movedBytes);QCOMPARE(writes.count(),0);
        QTest::mouseRelease(window,Qt::LeftButton,Qt::NoModifier,middle(resize));
        QTRY_VERIFY(!f.desktop.gestureActive());QCOMPARE(writes.count(),1);QCOMPARE(f.history.undoCount(),undoBefore+2);
        QVERIFY(f.history.undo());QCOMPARE(f.settings.document(),moved);
        QVERIFY(f.history.undo());QCOMPARE(f.settings.document(),baseline);
        QCOMPARE(identity.data(),window);QVERIFY(f.collectorsInactive());QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }

    void lockCancelAndDisableDiscardUncommittedChanges() {
        DesktopContext f;const auto id=f.add("cpu",true);QVERIFY(!id.isEmpty());
        QString error;auto object=f.create(id,&error);auto window=qobject_cast<QQuickWindow *>(object.get());QVERIFY2(window,qPrintable(error));
        QVERIFY(f.desktop.attach(id,window));QVERIFY(QTest::qWaitForWindowExposed(window));f.widgets.engine()->setEditMode(true);
        QVERIFY(f.widgets.engine()->instance(id)["desktop"].toMap()["locked"].toBool());
        QTRY_VERIFY(window->property("locked").toBool());QTRY_VERIFY(!window->property("editable").toBool());
        // MouseArea redeclares enabled; QQuickItem::isEnabled() reads the base
        // property instead of whether this MouseArea accepts pointer events.
        auto drag=visual(window->contentItem(),"desktopDragHandle");QVERIFY(drag);QTRY_VERIFY(!drag->property("enabled").toBool());
        QVERIFY(!f.desktop.beginMove(id,QPointF(120,120)));QVERIFY(!f.desktop.gestureActive());
        // The shared context menu also exposes unlock without opening Studio.
        QVERIFY(QMetaObject::invokeMethod(window,"openContextMenu"));
        auto menu=asObject(window->property("contextMenu"));QVERIFY(menu);
        auto lock=menu->findChild<QObject *>("widgetEditDesktopLock");QVERIFY(lock);QVERIFY(lock->property("checked").toBool());
        QVERIFY(lock->setProperty("checked",false));
        QVERIFY(QMetaObject::invokeMethod(lock,"triggered"));
        QTRY_VERIFY(!f.widgets.engine()->instance(id)["desktop"].toMap()["locked"].toBool());
        QMetaObject::invokeMethod(menu,"close");QTRY_VERIFY(drag->property("enabled").toBool());
        const auto baseline=f.settings.document();const auto bytes=f.savedBytes();
        QSignalSpy writes(&f.settings,&SettingsManager::changed);
        QVERIFY(f.desktop.beginMove(id,QPointF(120,120)));QVERIFY(f.desktop.updateGesture(QPointF(180,160)));
        QTRY_VERIFY(f.desktop.gestureActive());
        window->hide();QTRY_VERIFY(!f.desktop.gestureActive());
        QCOMPARE(f.settings.document(),baseline);QCOMPARE(f.savedBytes(),bytes);QCOMPARE(writes.count(),0);
        window->show();QVERIFY(QTest::qWaitForWindowExposed(window));
        QVERIFY(f.desktop.beginMove(id,QPointF(120,120)));QVERIFY(f.desktop.updateGesture(QPointF(190,170)));
        f.widgets.engine()->setEditMode(false);QTRY_VERIFY(!f.desktop.gestureActive());
        QCOMPARE(f.settings.document(),baseline);QCOMPARE(writes.count(),0);
        QSignalSpy removed(&f.desktop,&DesktopWidgetController::removeRequested);
        QVERIFY(f.widgets.engine()->updateInstance(id,{{"enabled",false}}));
        QTRY_VERIFY(!window->isVisible());QTRY_COMPARE(removed.count(),1);QCOMPARE(removed.first().first().toString(),id);
        QVERIFY(!f.desktop.gestureActive());
        QVERIFY(f.collectorsInactive());QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }

    void languageThemesAndCompactFormatKeepOneWindow() {
        DesktopContext f;const auto id=f.add("clock");QVERIFY(!id.isEmpty());
        QString error;auto object=f.create(id,&error);auto window=qobject_cast<QQuickWindow *>(object.get());QVERIFY2(window,qPrintable(error));
        QVERIFY(f.desktop.attach(id,window));QVERIFY(QTest::qWaitForWindowExposed(window));QPointer<QQuickWindow> identity=window;
        const auto workArea=window->screen()->availableGeometry();
        for(const auto &language:QStringList{"ru","en"})for(const auto &theme:QStringList{"glass","minimal","fluent"}) {
            f.settings.setLanguage(language);f.settings.setTheme(theme);
            QTRY_COMPARE(window->property("ru").toBool(),language=="ru");
            QTRY_VERIFY(visual(window->contentItem(),"presentation_"+id));
            QCOMPARE(identity.data(),window);QVERIFY(!window->transientParent());
            QVERIFY(window->flags()&Qt::WindowDoesNotAcceptFocus);QVERIFY(!(window->flags()&Qt::WindowStaysOnTopHint));
            QVERIFY(workArea.contains(window->geometry()));
        }
        QVERIFY(f.widgets.engine()->updateInstance(id,{{"format","compact"},{"width",120},{"height",40}}));
        QTRY_VERIFY(window->property("compact").toBool());QTRY_COMPARE(window->height(),40);
        QTRY_VERIFY(visual(window->contentItem(),"presentation_"+id)->property("compact").toBool());
        QCOMPARE(identity.data(),window);QCOMPARE(window->screen()->availableGeometry(),workArea);QVERIFY(!f.panel.appBarActive());
        QVERIFY(f.collectorsInactive());QVERIFY2(f.warnings.isEmpty(),qPrintable(f.warningText()));
    }
};

QTEST_MAIN(DesktopUiTests)
#include "tst_desktop_ui.moc"

#include <QtTest>
#include <QFile>
#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QProcess>
#include <QQmlEngine>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQuickWindow>
#include <QQuickItem>
#include <QQuickStyle>
#include <memory>
#include "plugins/PluginManager.h"
#include "core/SmartProfileManager.h"
#include "core/ThemeManager.h"
namespace {
QJsonObject manifest(){QFile file(":/qt/qml/FluxBar/plugins/demo-clock/manifest.json");if(!file.open(QIODevice::ReadOnly))return {};return QJsonDocument::fromJson(file.readAll()).object();}
QQuickItem *visual(QQuickItem *item,const QString &name){if(item->objectName()==name)return item;for(auto child:item->childItems())if(auto found=visual(child,name))return found;return nullptr;}
struct Fixture{QTemporaryDir directory;SettingsManager settings{directory.filePath("settings.json")};PluginManager plugins{&settings,directory.filePath("plugins")};WidgetEngine engine{&settings};Fixture(){plugins.attachEngine(&engine);QObject::connect(&engine,&WidgetEngine::changed,&plugins,[this]{QVariantList active;for(const auto &v:engine.instances())if(engine.instanceRequested(v.toMap()["instanceId"].toString()))active.append(v);plugins.configure(active);});}};
}
class PluginTests:public QObject {
    Q_OBJECT
private slots:
    void initTestCase(){QQuickStyle::setStyle("Basic");}
    void strictManifestsAndBoundedFrames(){
        const auto good=manifest();QVERIFY(!PluginProtocol::normalizeManifest(good).isEmpty());
        for(const auto &key:QStringList{"entrypoint","qml","dll","url","command"}){auto bad=good;bad[key]="arbitrary";QVERIFY(PluginProtocol::normalizeManifest(bad).isEmpty());}
        auto bad=good;bad["apiVersion"]=2;QVERIFY(PluginProtocol::normalizeManifest(bad).isEmpty());bad=good;bad["id"]="../../escape";QVERIFY(PluginProtocol::normalizeManifest(bad).isEmpty());bad=good;bad["permissions"]=QJsonArray{"network"};QVERIFY(PluginProtocol::normalizeManifest(bad).isEmpty());
        PluginProtocol::FrameDecoder decoder;const auto frame=PluginProtocol::encodeFrame({{"protocol",1},{"id",1},{"op","sample"}});
        QVERIFY(decoder.feed(frame.left(5)).isEmpty());QCOMPARE(decoder.feed(frame.mid(5)+frame).size(),2);QVERIFY(decoder.finish());
        decoder.reset();QVERIFY(decoder.feed(QByteArray(65537,'x')).isEmpty());QVERIFY(decoder.failed());decoder.reset();QVERIFY(decoder.feed("[]\n").isEmpty());QVERIFY(decoder.failed());decoder.reset();decoder.feed("{");QVERIFY(!decoder.finish());
    }
    void realHostHandshakeSampleAndPipeEof(){
        QProcess host;host.start(QCoreApplication::applicationDirPath()+"/FluxBarPluginHost.exe",QStringList{});QVERIFY(host.waitForStarted(3000));
        PluginProcessLimits limits;QVERIFY2(limits.attach(host.processId()),qPrintable(limits.errorDetails()));
        host.write(PluginProtocol::encodeFrame({{"protocol",1},{"id",1},{"op","initialize"},{"manifest",PluginProtocol::normalizeManifest(manifest())},{"grants",QJsonArray{"clock.read"}}}));
        QVERIFY(host.waitForReadyRead(3000));PluginProtocol::FrameDecoder decoder;auto frames=decoder.feed(host.readAllStandardOutput());QCOMPARE(frames.size(),1);QVERIFY(PluginProtocol::validateReply(frames.first()));QVERIFY(frames.first()["data"].toObject()["ready"].toBool());
        host.write(PluginProtocol::encodeFrame({{"protocol",1},{"id",2},{"op","sample"}}));QVERIFY(host.waitForReadyRead(3000));frames=decoder.feed(host.readAllStandardOutput());QCOMPARE(frames.size(),1);const auto data=frames.first()["data"].toObject();QCOMPARE(data["state"].toString(),QString("ready"));QVERIFY(qAbs(qint64(data["unixMs"].toDouble())-QDateTime::currentMSecsSinceEpoch())<5000);
        host.closeWriteChannel();QVERIFY(host.waitForFinished(3000));QCOMPARE(host.exitCode(),0);
    }
    void sharedHostGrantsDisableCrashAndProfileSafeRemoval(){
        Fixture f;QVERIFY(f.plugins.installDemo());QCOMPARE(f.plugins.plugins().size(),1);const auto row=f.plugins.plugins().first().toMap();const auto id=row["id"].toString(),type=row["widgetTypes"].toStringList().first();
        QVERIFY(!f.plugins.setEnabled(id,true,{}));QVERIFY(!f.plugins.plugins().first().toMap()["enabled"].toBool());
        const auto a=f.engine.add(type,"bottom.left"),b=f.engine.add(type,"island.expanded");QVERIFY(!a.isEmpty()&&!b.isEmpty());
        QCOMPARE(f.plugins.snapshot()[id].toMap()["state"].toString(),QString("disabled"));QVERIFY(f.plugins.setEnabled(id,true,{"clock.read"}));
        QTRY_COMPARE_WITH_TIMEOUT(f.plugins.dataFor(type,{},a)["state"].toString(),QString("ready"),6000);
        const auto sessions=f.plugins.findChildren<PluginSession *>();QCOMPARE(sessions.size(),1);const auto pid=sessions.first()->processId();QVERIFY(pid>0);QVERIFY(!f.plugins.dataFor(type,{},b)["value"].toString().isEmpty());
        PluginProcessLimits crash;QVERIFY(crash.attach(pid));crash.close();
        QTRY_VERIFY_WITH_TIMEOUT(sessions.first()->processId()>0&&sessions.first()->processId()!=pid,6000);QTRY_COMPARE_WITH_TIMEOUT(f.plugins.dataFor(type,{},a)["state"].toString(),QString("ready"),6000);
        QVERIFY(f.engine.updateInstance(a,{{"enabled",false}}));QVERIFY(sessions.first()->processId()>0);QVERIFY(f.engine.updateInstance(b,{{"enabled",false}}));QTRY_COMPARE(sessions.first()->processId(),qint64(0));QTest::qWait(700);QCOMPARE(sessions.first()->processId(),qint64(0));
        QVERIFY(f.engine.updateInstance(a,{{"enabled",true}}));SmartProfileManager profiles(&f.settings,&f.engine);QVERIFY2(profiles.errorDetails().isEmpty(),qPrintable(profiles.errorDetails()));
        QVERIFY(f.plugins.uninstall(id));QVERIFY(f.plugins.plugins().isEmpty());QVERIFY(f.engine.instance(a).isEmpty());QVERIFY(profiles.applyProfile("default:everyday"));QVERIFY(f.engine.instance(a).isEmpty());
    }
    void invalidImportAndAtomicSettingsFailureDoNotEnableAnything(){
        Fixture f;const auto before=f.settings.document();const auto bad=f.directory.filePath("bad.json");QFile input(bad);QVERIFY(input.open(QIODevice::WriteOnly));input.write("{\"entrypoint\":\"arbitrary.exe\"}");input.close();QVERIFY(!f.plugins.installFile(QUrl::fromLocalFile(bad)));QCOMPARE(f.settings.document(),before);
        const auto config=f.settings.configPath(),parked=config+".parked";QVERIFY(QFile::rename(config,parked));QVERIFY(QDir().mkdir(config));QVERIFY(!f.plugins.installDemo());QCOMPARE(f.settings.document(),before);QVERIFY(f.plugins.plugins().isEmpty());QVERIFY(QDir().rmdir(config));QVERIFY(QFile::rename(parked,config));
    }
    void studioManagementUsesExplicitPermissionsAndAllThemes(){
        Fixture f;ThemeManager theme(&f.settings);QQmlEngine qml;qml.rootContext()->setContextProperty("settings",&f.settings);qml.rootContext()->setContextProperty("theme",&theme);qml.rootContext()->setContextProperty("pluginManager",&f.plugins);
        QQmlComponent component(&qml,QUrl::fromLocalFile(QString(FLUXBAR_SOURCE_DIR)+"/qml/studio/PluginEditor.qml"));QVERIFY2(component.isReady(),qPrintable(component.errorString()));std::unique_ptr<QObject> object(component.create());QVERIFY2(object,qPrintable(component.errorString()));object->setProperty("backend",QVariant::fromValue(static_cast<QObject *>(&f.plugins)));
        QQuickWindow window;window.resize(760,780);auto item=qobject_cast<QQuickItem *>(object.get());QVERIFY(item);item->setParentItem(window.contentItem());item->setSize({740,760});window.show();QVERIFY(QTest::qWaitForWindowExposed(&window));auto install=visual(window.contentItem(),"pluginInstallDemo");QVERIFY(install);QVERIFY(QMetaObject::invokeMethod(install,"clicked"));QCOMPARE(f.plugins.plugins().size(),1);
        const auto id=f.plugins.plugins().first().toMap()["id"].toString();QTRY_VERIFY(visual(window.contentItem(),"pluginEnable_"+id));auto enable=visual(window.contentItem(),"pluginEnable_"+id);QVERIFY(!enable->property("enabled").toBool());auto grant=visual(window.contentItem(),"pluginGrant_"+id);QVERIFY(grant);grant->setProperty("checked",true);QVERIFY(QMetaObject::invokeMethod(grant,"clicked"));QTRY_VERIFY(enable->property("enabled").toBool());QVERIFY(QMetaObject::invokeMethod(enable,"clicked"));QVERIFY(f.plugins.plugins().first().toMap()["enabled"].toBool());
        for(const auto &language:QStringList{"ru","en"})for(const auto &style:QStringList{"glass","minimal","fluent"}){f.settings.setLanguage(language);f.settings.setTheme(style);QCoreApplication::processEvents();QVERIFY(visual(window.contentItem(),"pluginCard_"+id));QCOMPARE(f.plugins.snapshot()[id].toMap()["state"].toString(),QString("disabled"));}
        QVERIFY(QMetaObject::invokeMethod(visual(window.contentItem(),"pluginRemove_"+id),"clicked"));QVERIFY(f.plugins.plugins().isEmpty());
    }
};
QTEST_MAIN(PluginTests)
#include "tst_plugins.moc"

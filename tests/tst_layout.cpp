#include <QtTest>
#include <QScreen>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QFile>
#include <QSet>
#include <cmath>
#include <limits>
#include "core/PanelLayout.h"
#include "storage/SettingsManager.h"
#include "widgets/WidgetManager.h"
#include "services/LauncherService.h"
#include "platform/windows/DynamicIslandController.h"
#include "core/ThemeManager.h"
namespace {
qreal centerRowExtent(const QVariantList &items,int spacing,bool more=false) {
    qreal value=more?32:0;
    const int count=items.size()+int(more);
    value+=qMax(0,count-1)*spacing;
    for(const auto &item:items)value+=item.toMap().value("allocatedWidth").toDouble();
    return value;
}
QVariantList layoutItems(int count,const QString &prefix) {
    QVariantList result;
    for(int i=0;i<count;++i)result.append(QVariantMap{
        {"instanceId",prefix+QString::number(i)},{"id","cpu"},{"typeId","cpu"},{"order",i},
        {"normalWidth",i%4==0?720:i%4==1?240:i%4==2?72:38},
        {"compactWidth",i%3==0?76:i%3==1?48:38}});
    return result;
}
}
class LayoutTests:public QObject {
    Q_OBJECT
private slots:
    void designSettingsAndNotifications() {
        QTemporaryDir dir;SettingsManager settings(dir.filePath("settings.json"));ThemeManager theme(&settings);
        QCOMPARE(settings.visual()["panelMode"].toInt(),1);QCOMPARE(settings.islandTopMargin(),0);
        settings.setVisual("desktopWidth",999);QCOMPARE(settings.visual()["desktopWidth"].toInt(),28);
        settings.setVisual("panelMode",2);settings.applyProfile("Obsidian");QCOMPARE(settings.visual()["panelMode"].toInt(),2);
        settings.setVisual("motion",0);QVERIFY(!theme.animations());QCOMPARE(theme.duration(300),0);
        settings.setVisual("zoom",9);QCOMPARE(settings.visual()["zoom"].toDouble(),1.35);
        const auto accent=settings.visual()["accent"];settings.setVisual("accent","invalid");QCOMPARE(settings.visual()["accent"],accent);
        settings.applyProfile("Performance");QVERIFY(theme.lowPower());QCOMPARE(theme.quality(),2);
        settings.applyProfile("Liquid Motion");SettingsManager reload(dir.filePath("settings.json"));QCOMPARE(reload.visual()["profile"].toString(),QString("Liquid Motion"));
        DynamicIslandController island(&settings);island.setSafeMode(true);island.setExternalMouseMonitoring(false);
        island.presentEvent({{"id","one"},{"kind","music-track"},{"title","QA one"},{"ttl",1500},{"priority",0}});QCOMPARE(island.event()["id"].toString(),QString("one"));
        island.presentEvent({{"id","two"},{"kind","battery-low"},{"title","QA two"},{"ttl",1500},{"priority",3}});QCOMPARE(island.event()["id"].toString(),QString("two"));
        island.presentEvent({{"id","two"},{"kind","battery-low"},{"title","Duplicate"},{"priority",3}});QCOMPARE(island.event()["title"].toString(),QString("QA two"));
        QTRY_COMPARE_WITH_TIMEOUT(island.event()["id"].toString(),QString("one"),2500);settings.setIslandEnabled(false);QVERIFY(island.event().isEmpty());
    }
    void budgetsNeverClipWholeItems() {
        PanelLayout engine;int checked=0;
        for(int actions:{0,36}) for(int width:{232,312,472,632,792,1016,1432,1912,2872}) for(int count=0;count<=12;++count) for(int apps=0;apps<=32;++apps) {
            QVariantList left,right;
            for(int i=0;i<count;++i) {QVariantMap item{{"id",QString::number(i)},{"normalWidth",72+(i%4)*56},{"compactWidth",48+(i%3)*12}};if(i%2) left.append(item);else right.append(item);}
            const auto p=engine.plan(width,left,right,apps,2,actions),l=p["left"].toMap(),r=p["right"].toMap();
            QCOMPARE(l["visible"].toList().size()+l["overflow"].toList().size(),left.size());QCOMPARE(r["visible"].toList().size()+r["overflow"].toList().size(),right.size());
            const double centerX=(width-p["centerWidth"].toDouble())/2;QVERIFY2(l["width"].toDouble()+8<=centerX,"Left widgets overlap centered Start");QVERIFY2(r["width"].toDouble()+8<=centerX,"Right widgets overlap centered Start");
            QCOMPARE(p["shownApps"].toInt()+p["hiddenApps"].toInt(),apps);QCOMPARE(p["leftApps"].toInt()+p["rightApps"].toInt(),p["shownApps"].toInt());
            for(const auto &side:{l,r}) for(const auto &v:side["visible"].toList()) {const auto item=v.toMap();QCOMPARE(item["allocatedWidth"].toDouble(),item[item["compact"].toBool()?"compactWidth":"normalWidth"].toDouble());}
            ++checked;
        }
        qInfo()<<"LAYOUT_COMBINATIONS"<<checked;
    }
    void centerEmptyKeepsEveryLegacyResultField() {
        PanelLayout layout;
        for(int width:{180,232,472,1016,1912})for(int count:{0,3,12})for(int apps:{0,1,7,32})for(int spacing:{0,2,6})for(int actions:{0,36}) {
            const auto left=layoutItems(count,"left"),right=layoutItems(count,"right");
            const auto legacy=layout.plan(width,left,right,apps,spacing,actions);
            const auto empty=layout.planWithCenter(width,left,{},right,apps,spacing,actions);
            for(auto item=legacy.begin();item!=legacy.end();++item)QCOMPARE(empty.value(item.key()),item.value());
            QCOMPARE(empty["centerAppWidth"],legacy["centerWidth"]);QCOMPARE(empty["centerWidgetReserve"].toDouble(),0.0);
            QVERIFY(empty["centerLeftWidgets"].toList().isEmpty());QVERIFY(empty["centerRightWidgets"].toList().isEmpty());QVERIFY(empty["centerOverflow"].toList().isEmpty());
            QVERIFY(!empty["centerWidgetMore"].toBool());QVERIFY(!empty["mergedCenterWidgets"].toBool());
            const QVariantList nativeStart{QVariantMap{{"id","launcher"},{"instanceId","native-start"},{"typeId","launcher"}}};
            QCOMPARE(layout.planWithCenter(width,left,nativeStart,right,apps,spacing,actions),empty);
        }
    }
    void centerWidgetsNeverOverlapEdgesAppsOrStart() {
        PanelLayout layout;int checked=0;
        for(int width:{180,232,312,472,632,1016,1912,2872})for(int count=0;count<=12;++count)for(int edgeCount:{0,3,12})for(int apps:{0,1,7,32})for(int spacing:{0,2,6})for(int actions:{0,36}) {
            const auto left=layoutItems(edgeCount,"left"),center=layoutItems(count,"center"),right=layoutItems(edgeCount+1,"right");
            const auto p=layout.planWithCenter(width,left,center,right,apps,spacing,actions);
            const auto l=p["left"].toMap(),r=p["right"].toMap();
            const auto centerLeft=p["centerLeftWidgets"].toList(),centerRight=p["centerRightWidgets"].toList(),overflow=p["centerOverflow"].toList();
            const qreal total=p["centerWidth"].toDouble(),reserve=p["centerWidgetReserve"].toDouble(),appWidth=total-2*reserve;
            const qreal available=qMax(60.0,width-2*qMax(l["width"].toDouble(),r["width"].toDouble())-24);
            constexpr qreal tolerance=0.00001;
            QVERIFY(std::isfinite(total));QVERIFY(std::isfinite(reserve));
            QVERIFY(total<=available+tolerance);QVERIFY(appWidth>=60-tolerance);
            QCOMPARE(p["centerAppWidth"].toDouble(),appWidth);
            const auto centerX=(width-total)/2;
            QVERIFY(l["width"].toDouble()+8<=centerX+tolerance);
            QVERIFY(r["width"].toDouble()+8<=centerX+tolerance);
            QCOMPARE(centerX+total/2,qreal(width)/2);
            QCOMPARE(centerLeft.size()+centerRight.size()+overflow.size(),center.size());
            QSet<QString> seen;
            for(const auto &list:{centerLeft,centerRight,overflow}) {
                int lastOrder=-1;
                for(const auto &value:list){const auto item=value.toMap();const auto key=item["instanceId"].toString();QVERIFY(!seen.contains(key));seen.insert(key);QVERIFY(item["order"].toInt()>lastOrder);lastOrder=item["order"].toInt();}
            }
            QCOMPARE(seen.size(),count);
            for(const auto &list:{centerLeft,centerRight})for(const auto &value:list){const auto item=value.toMap();const auto expected=item[item["compact"].toBool()?"compactWidth":"normalWidth"].toDouble();QCOMPARE(item["allocatedWidth"].toDouble(),expected);}
            const bool more=p["centerWidgetMore"].toBool();
            QVERIFY(!more||!overflow.isEmpty());
            QCOMPARE(p["mergedCenterWidgets"].toBool(),!overflow.isEmpty()&&!more);
            if(reserve>0) {
                QVERIFY(centerRowExtent(centerLeft,4)<=reserve-10+tolerance);
                QVERIFY(centerRowExtent(centerRight,4,more)<=reserve-10+tolerance);
            } else {QVERIFY(centerLeft.isEmpty());QVERIFY(centerRight.isEmpty());QVERIFY(!more);}
            const int leftApps=p["leftApps"].toInt(),rightApps=p["rightApps"].toInt();
            QCOMPARE(leftApps+rightApps,p["shownApps"].toInt());
            QCOMPARE(p["shownApps"].toInt()+p["hiddenApps"].toInt(),apps);
            if(leftApps>0)QVERIFY(28+leftApps*40+qMax(0,leftApps-1)*spacing<=appWidth/2+tolerance);
            const bool appMore=p["appMore"].toBool(),smallMore=p["smallAppMore"].toBool();
            const int rightCount=rightApps+int(appMore||smallMore);
            if(rightCount>0)QVERIFY(28+rightApps*40+(appMore?40:smallMore?28:0)+qMax(0,rightCount-1)*spacing<=appWidth/2+tolerance);
            ++checked;
        }
        qInfo()<<"CENTER_LAYOUT_COMBINATIONS"<<checked;
    }
    void centerOverflowIsReachableAndNativeStartIsNotDuplicated() {
        PanelLayout layout;
        auto center=layoutItems(16,"center");
        center.prepend(QVariantMap{{"typeId","launcher"},{"id","launcher"},{"instanceId","native-start"}});
        const auto narrow=layout.planWithCenter(180,{},center,{},32,2,36);
        QCOMPARE(narrow["centerLeftWidgets"].toList().size()+narrow["centerRightWidgets"].toList().size()+narrow["centerOverflow"].toList().size(),16);
        QVERIFY(!narrow["centerWidgetMore"].toBool());QVERIFY(narrow["mergedCenterWidgets"].toBool());
        for(const auto &value:narrow["centerOverflow"].toList())QVERIFY(value.toMap()["typeId"]!="launcher");
        const auto medium=layout.planWithCenter(632,{},center,{},32,2,0);
        QVERIFY(!medium["centerOverflow"].toList().isEmpty());
        QVERIFY(medium["centerWidgetMore"].toBool());QVERIFY(!medium["mergedCenterWidgets"].toBool());
        const auto wide=layout.planWithCenter(12000,{},layoutItems(2,"center"),{},0,2,0);
        QCOMPARE(wide["centerLeftWidgets"].toList().size(),1);QCOMPARE(wide["centerRightWidgets"].toList().size(),1);
        QVERIFY(!wide["centerLeftWidgets"].toList().first().toMap()["compact"].toBool());
        QVERIFY(wide["centerOverflow"].toList().isEmpty());
    }
    void centerBudgetsUseLogicalPixelsAtFractionalDpi() {
        PanelLayout layout;
        for(qreal scale:{1.0,1.25,1.5,1.75,2.0,2.25,3.0,4.5})for(qreal physicalWidth:{1920.0,2880.0,3840.0}) {
            const qreal width=physicalWidth/scale;
            auto center=layoutItems(7,"center");
            // Text measurement belongs to the caller; fractional intrinsic sizes
            // must remain whole allocations, rather than integer truncations.
            auto first=center.first().toMap();first["normalWidth"]=173.75;first["compactWidth"]=68.25;center[0]=first;
            const auto p=layout.planWithCenter(width,layoutItems(3,"left"),center,layoutItems(4,"right"),17,2,36);
            const auto l=p["left"].toMap(),r=p["right"].toMap();
            const qreal total=p["centerWidth"].toDouble();
            QVERIFY(l["width"].toDouble()+8<=(width-total)/2+0.00001);
            QVERIFY(r["width"].toDouble()+8<=(width-total)/2+0.00001);
            QVERIFY(qAbs(((width-total)/2+total/2)*scale-physicalWidth/2)<0.00001);
            QCOMPARE(p["centerLeftWidgets"].toList().size()+p["centerRightWidgets"].toList().size()+p["centerOverflow"].toList().size(),center.size());
        }
    }
    void malformedIntrinsicWidthsNeverProduceInvalidGeometry() {
        PanelLayout layout;
        const auto nan=std::numeric_limits<qreal>::quiet_NaN(),infinity=std::numeric_limits<qreal>::infinity();
        const QVariantList badItems{
            QVariantMap{{"instanceId","nan"},{"normalWidth",nan},{"compactWidth",infinity}},
            QVariantMap{{"instanceId","negative"},{"normalWidth",-400},{"compactWidth",-infinity}},
            QVariantMap{{"instanceId","string"},{"normalWidth","not a number"},{"compactWidth",QString{}}},
            QVariantMap{{"instanceId","huge"},{"normalWidth",1e100},{"compactWidth",1e100}}
        };
        for(qreal input:{nan,infinity,-infinity,-10.0,0.0,180.0,500.0,1e100})for(int actions:{-1,36,std::numeric_limits<int>::max()}) {
            const qreal effective=std::isfinite(input)?qBound(180.0,input,65536.0):180.0;
            const auto p=layout.planWithCenter(input,badItems,badItems,badItems,std::numeric_limits<int>::max(),6,actions);
            const auto l=p["left"].toMap(),r=p["right"].toMap();
            const qreal center=p["centerWidth"].toDouble(),reserve=p["centerWidgetReserve"].toDouble();
            QVERIFY(std::isfinite(center)&&center>=60);QVERIFY(std::isfinite(reserve)&&reserve>=0);
            QVERIFY(l["width"].toDouble()+8<=(effective-center)/2+0.00001);
            QVERIFY(r["width"].toDouble()+8<=(effective-center)/2+0.00001);
            QCOMPARE(p["centerLeftWidgets"].toList().size()+p["centerRightWidgets"].toList().size()+p["centerOverflow"].toList().size(),badItems.size());
            for(const auto &list:{l["visible"].toList(),r["visible"].toList(),p["centerLeftWidgets"].toList(),p["centerRightWidgets"].toList()})for(const auto &item:list){const auto allocated=item.toMap()["allocatedWidth"].toDouble();QVERIFY(std::isfinite(allocated)&&allocated>=38&&allocated<=1600);}
        }
    }
    void migratesOnlyLayoutAndPreservesPins() {
        QTemporaryDir dir;const auto path=dir.filePath("settings.json");
        {SettingsManager old(path);old.setWidget("cpu",{{"enabled",false},{"width",210},{"region","center"}});old.setPins({QVariantMap{{"path","C:/Windows/system32/calc.exe"},{"name","User calculator"}}});}
        SettingsManager settings(path);WidgetManager widgets(&settings);QVERIFY(QFile::exists(path+".v0031.backup"));QCOMPARE(settings.widget("cpu")["width"].toInt(),210);QVERIFY(!widgets.enabled("cpu"));QCOMPARE(settings.widget("cpu")["region"].toString(),QString("right"));QCOMPARE(settings.pins().size(),1);
        LauncherService launcher(&settings);QCOMPARE(launcher.pinned().size(),1);
        QTemporaryDir fresh;SettingsManager defaults(fresh.filePath("defaults.json"));LauncherService defaultLauncher(&defaults);QCOMPARE(defaultLauncher.pinned().size(),2);
        for(const auto &pin:defaultLauncher.pinned()) QVERIFY(!pin.toMap()["path"].toString().contains("calc",Qt::CaseInsensitive));
    }
    void independentIslandReservationAndFullscreen() {
        QTemporaryDir dir;SettingsManager settings(dir.filePath("settings.json"));DynamicIslandController controller(&settings);
        auto screen=QGuiApplication::primaryScreen();const auto before=screen->availableGeometry();
        QQuickWindow window;window.setFlags(Qt::Tool|Qt::FramelessWindowHint|Qt::WindowDoesNotAcceptFocus);window.resize(180,56);window.show();controller.attach(&window);
        QVERIFY(!controller.reservationActive());QCOMPARE(screen->availableGeometry(),before);QCOMPARE(window.x()+window.width()/2,screen->geometry().x()+screen->geometry().width()/2);
        settings.setIslandReserve(true);QTRY_VERIFY(controller.reservationActive());QTRY_VERIFY_WITH_TIMEOUT(screen->availableGeometry().top()>before.top(),4000);
        const auto reserved=screen->availableGeometry();controller.setExpanded(true);window.resize(500,500);QTest::qWait(100);QCOMPARE(screen->availableGeometry(),reserved);
        QCOMPARE(window.y(),screen->geometry().y());QCOMPARE(window.x()+window.width()/2,screen->geometry().x()+screen->geometry().width()/2);
        settings.setVisual("islandBehavior",1);controller.setDesktop(false);QVERIFY(controller.suppressed());QVERIFY(!controller.expanded());controller.setDesktop(true);QVERIFY(!controller.suppressed());settings.setVisual("islandBehavior",0);
        controller.setFullscreen(true);QVERIFY(controller.suppressed());QTRY_VERIFY(!controller.reservationActive());QTRY_COMPARE_WITH_TIMEOUT(screen->availableGeometry(),before,4000);
        settings.setIslandHideFullscreen(false);QVERIFY(!controller.suppressed());QTRY_VERIFY(controller.reservationActive());
        settings.setIslandEnabled(false);QVERIFY(!controller.expanded());QTRY_VERIFY(!controller.reservationActive());QTRY_COMPARE_WITH_TIMEOUT(screen->availableGeometry(),before,4000);
    }
};
QTEST_MAIN(LayoutTests)
#include "tst_layout.moc"

#include "PanelLayout.h"
#include <QGuiApplication>
#include <QFontMetricsF>
#include <cmath>
namespace {
qreal panelWidth(qreal value) {
    return std::isfinite(value)?qBound(180.0,value,65536.0):180.0;
}
qreal intrinsic(const QVariantMap &w,bool compact) {
    bool valid=false;
    const auto value=w.value(compact?"compactWidth":"normalWidth",w.value("width",96)).toDouble(&valid);
    return valid&&std::isfinite(value)?qBound(38.0,value,1600.0):38.0;
}
qreal extent(const QVariantList &items,bool compact,bool settings,bool more) {
    int count=items.size()+int(settings)+int(more);if(!count) return 0;
    qreal sum=8+qMax(0,count-1)*4+(settings?36:0)+(more?32:0);
    for(const auto &v:items) sum+=intrinsic(v.toMap(),compact);return sum;
}
QVariantMap side(qreal budget,const QVariantList &items,bool settings) {
    bool compact=extent(items,false,settings,false)>budget;
    QVariantList visible,overflow;
    bool more=false;
    if(extent(items,compact,settings,false)<=budget) visible=items;
    else {
        more=budget>=extent({},true,settings,true);
        for(const auto &v:items) {auto proposed=visible;proposed.append(v);if(extent(proposed,true,settings,more)<=budget) visible=proposed;else overflow.append(v);}
    }
    for(auto &v:visible) {auto w=v.toMap();w["compact"]=compact;w["allocatedWidth"]=intrinsic(w,compact);v=w;}
    return {{"visible",visible},{"overflow",overflow},{"more",more&&!overflow.isEmpty()},{"merged",!more&&!overflow.isEmpty()},
        {"width",extent(visible,compact,settings,more&&!overflow.isEmpty())}};
}
QVariantMap applications(qreal available,int apps,int spacing) {
    apps=qMax(0,apps);
    const qreal pairPitch=2*(40+qBound(0,spacing,6));
    const int halfSlots=qMax(0,int(std::floor((available-68)/pairPitch)));
    const int capacity=2*halfSlots;
    const bool hidden=apps>capacity;
    const int shown=hidden?qMax(0,capacity-1):apps;
    const int leftCount=(shown+1)/2,rightCount=shown-leftCount;
    const bool smallMore=apps>0&&capacity==0&&available>=128;
    const int used=qMax(leftCount,rightCount+int(hidden&&capacity>0));
    const qreal center=used?68+pairPitch*used:smallMore?128:60;
    return {{"centerWidth",center},{"leftApps",leftCount},{"rightApps",rightCount},
        {"shownApps",shown},{"hiddenApps",apps-shown},{"appMore",hidden&&capacity>0},{"smallAppMore",smallMore},
        {"mergedApps",hidden&&capacity==0&&!smallMore}};
}
qreal centerExtent(const QVariantList &items,bool compact,int spacing,bool more=false) {
    const int count=items.size()+int(more);
    qreal value=count>0?qMax(0,count-1)*spacing:0;
    for(const auto &item:items)value+=intrinsic(item.toMap(),compact);
    return value+(more?32:0);
}
QVariantList allocated(const QVariantList &items,bool compact) {
    QVariantList result;
    for(const auto &item:items){auto value=item.toMap();value["compact"]=compact;value["allocatedWidth"]=intrinsic(value,compact);result.append(value);}
    return result;
}
}
qreal PanelLayout::textWidth(const QString &text) const {auto font=QGuiApplication::font();font.setPixelSize(12);font.setWeight(QFont::DemiBold);return std::ceil(QFontMetricsF(font).horizontalAdvance(text));}
QVariantMap PanelLayout::plan(qreal width,const QVariantList &left,const QVariantList &right,int apps,int spacing,int actionsWidth) const {
    width=panelWidth(width);apps=qMax(0,apps);
    const auto centerDesired=qMin(460.0,width*0.42);
    const auto sideBudget=qMax(44.0,(width-centerDesired-24)/2);
    const bool actions=sideBudget>=80&&actionsWidth>0&&actionsWidth<=sideBudget-44;
    const auto l=side(sideBudget,left,false);auto r=side(sideBudget-(actions?actionsWidth:0),right,true);
    r["width"]=r["width"].toDouble()+(actions?actionsWidth:0);r["actionsVisible"]=actions;
    const qreal available=qMax(60.0,width-2*qMax(l["width"].toDouble(),r["width"].toDouble())-24);
    auto result=applications(available,apps,spacing);result["left"]=l;result["right"]=r;return result;
}

QVariantMap PanelLayout::planWithCenter(qreal width,const QVariantList &left,const QVariantList &center,const QVariantList &right,int apps,int spacing,int actionsWidth) const {
    auto result=plan(width,left,right,apps,spacing,actionsWidth);
    result["centerAppWidth"]=result["centerWidth"];
    result["centerLeftWidgets"]=QVariantList{};result["centerRightWidgets"]=QVariantList{};result["centerOverflow"]=QVariantList{};
    result["centerWidgetMore"]=false;result["mergedCenterWidgets"]=false;result["centerWidgetReserve"]=0.0;
    QVariantList widgets;
    for(const auto &item:center){const auto value=item.toMap();if(value["typeId"]!="launcher"&&value["id"]!="launcher")widgets.append(item);}
    // Preserve every legacy field for the default/native-Start-only layout.
    if(widgets.isEmpty())return result;
    width=panelWidth(width);spacing=qBound(0,spacing,6);
    const auto leftEdge=result["left"].toMap(),rightEdge=result["right"].toMap();
    const qreal available=qMax(60.0,width-2*qMax(leftEdge["width"].toDouble(),rightEdge["width"].toDouble())-24);
    // Every visible extra row has a 6-DIP gap from the old app dock plus 4-DIP
    // outer padding. Mirroring the larger reserve keeps Start exactly centered.
    constexpr qreal reservePadding=10;
    constexpr int widgetSpacing=4;
    const qreal rowBudget=qMax(0.0,(available-60)/2-reservePadding);
    const int split=(widgets.size()+1)/2;
    const auto leftItems=widgets.mid(0,split),rightItems=widgets.mid(split);
    const bool compact=qMax(centerExtent(leftItems,false,widgetSpacing),centerExtent(rightItems,false,widgetSpacing))>rowBudget;
    QVariantList visibleLeft,visibleRight,overflow;
    bool more=false;
    if(qMax(centerExtent(leftItems,compact,widgetSpacing),centerExtent(rightItems,compact,widgetSpacing))<=rowBudget){visibleLeft=leftItems;visibleRight=rightItems;}
    else {
        more=rowBudget>=32;
        for(const auto &item:leftItems){auto proposed=visibleLeft;proposed.append(item);if(centerExtent(proposed,true,widgetSpacing)<=rowBudget)visibleLeft=proposed;else overflow.append(item);}
        for(const auto &item:rightItems){auto proposed=visibleRight;proposed.append(item);if(centerExtent(proposed,true,widgetSpacing,more)<=rowBudget)visibleRight=proposed;else overflow.append(item);}
    }
    more=more&&!overflow.isEmpty();
    const qreal extras=qMax(centerExtent(visibleLeft,compact,widgetSpacing),centerExtent(visibleRight,compact,widgetSpacing,more));
    const qreal reserve=extras>0?extras+reservePadding:0;
    const auto appPlan=applications(available-2*reserve,apps,spacing);
    for(auto item=appPlan.begin();item!=appPlan.end();++item)result[item.key()]=item.value();
    result["centerAppWidth"]=appPlan["centerWidth"];
    result["centerWidth"]=appPlan["centerWidth"].toDouble()+2*reserve;
    result["centerLeftWidgets"]=allocated(visibleLeft,compact);
    result["centerRightWidgets"]=allocated(visibleRight,compact);
    result["centerOverflow"]=overflow;
    result["centerWidgetMore"]=more;
    result["mergedCenterWidgets"]=!overflow.isEmpty()&&!more;
    result["centerWidgetReserve"]=reserve;
    return result;
}

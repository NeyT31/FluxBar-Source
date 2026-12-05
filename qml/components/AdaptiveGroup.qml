import QtQuick
import QtQuick.Controls
FluxGlassSurface {
    id:group
    required property var plan
    property bool settingsButton:false
    property string zone:"left"
    signal triggered(string id,string instanceId)
    signal settingsRequested(string instanceId)
    signal overflowRequested(var entries)
    ListModel {id:visibleModel}
    function syncItems() {
        if(!visibleModel)return
        let items=plan.visible||[]
        for(let i=0;i<items.length;++i){let item=items[i],found=-1
            for(let j=i;j<visibleModel.count;++j)if(visibleModel.get(j).widgetKey===item.instanceId){found=j;break}
            if(found<0)visibleModel.insert(i,{widgetKey:item.instanceId,widgetType:item.id,allocatedWidth:Number(item.allocatedWidth),compactMode:!!item.compact})
            else {if(found!==i)visibleModel.move(found,i,1);let current=visibleModel.get(i);if(current.allocatedWidth!==item.allocatedWidth)visibleModel.setProperty(i,"allocatedWidth",item.allocatedWidth);if(current.compactMode!==!!item.compact)visibleModel.setProperty(i,"compactMode",!!item.compact)}
        }
        while(visibleModel.count>items.length)visibleModel.remove(visibleModel.count-1)
    }
    onPlanChanged:syncItems()
    Component.onCompleted:syncItems()
    width:plan.width||0;height:settings.panelHeight;visible:width>0
    radius:settings.radius;surfaceVisible:settings.visual.panelMode!==2;borderStrength:settings.visual.panelMode===0?1:0.25;shadowStrength:borderStrength;tint:settings.visual.panelMode===0?theme.surface:Qt.rgba(theme.surface.r,theme.surface.g,theme.surface.b,settings.visual.groupStrength)
    Row {anchors.centerIn:parent;spacing:4
        Repeater {model:visibleModel
            BarWidget {required property string widgetKey;required property string widgetType;required property real allocatedWidth;required property bool compactMode;instanceId:widgetKey;widgetId:widgetType;zone:group.zone;customWidth:allocatedWidth;compact:compactMode;onTriggered:(kind,key)=>group.triggered(kind,key);onSettingsRequested:key=>group.settingsRequested(key)}
        }
        IconButton {objectName:group.zone+"OverflowButton";visible:!!group.plan.more;implicitWidth:32;implicitHeight:settings.panelHeight-6;glyph:"more";Accessible.name:settings.language==="ru"?"Ещё виджеты":"More widgets";onClicked:group.overflowRequested(group.plan.overflow)}
        IconButton {objectName:"systemTrayButton";visible:group.settingsButton&&!!group.plan.actionsVisible;implicitWidth:32;implicitHeight:settings.panelHeight-6;glyph:"up";enabled:typeof shellIntegration!=="undefined"&&!shellIntegration.busy;Accessible.name:settings.language==="ru"?"Скрытые значки Windows":"Windows hidden icons";tooltipText:Accessible.name+(typeof shellIntegration!=="undefined"&&shellIntegration.status?"\n"+shellIntegration.status:"");onClicked:shellIntegration.openTray()}
        IconButton {visible:group.settingsButton;objectName:group.settingsButton?"settingsButton":"";implicitWidth:36;implicitHeight:settings.panelHeight-6;glyph:"settings";Accessible.name:settings.language==="ru"?"Настройки FluxBar":"FluxBar settings";onClicked:settingsWindowController.open()
            Rectangle {visible:!!group.plan.merged;width:5;height:5;radius:3;color:theme.accent;anchors.right:parent.right;anchors.top:parent.top}
            TapHandler {acceptedButtons:Qt.RightButton;onTapped:if(group.plan.overflow.length) group.overflowRequested(group.plan.overflow)}
        }
    }
}

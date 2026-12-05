import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Format.js" as Format
import "WidgetValues.js" as Values
AbstractButton {
    id: control
    objectName: "widget_" + (instanceId.startsWith("legacy:")?widgetId:instanceId)
    required property string widgetId
    property string instanceId:"legacy:"+widgetId
    property var instance:widgetManager.engine.instances.find(w=>w.instanceId===instanceId)||({})
    property var options:instance.settings||({})
    property string zone: "right"
    property int customWidth: 0
    property bool compact:false
    property var contextMenu:null
    function openContextMenu(){if(!contextMenu)contextMenu=menuFactory.createObject(control);if(contextMenu)contextMenu.open()}
    signal triggered(string kind,string instanceId)
    signal settingsRequested(string instanceId)
    property bool ru: settings.language === "ru"
    property var sourceData:Values.dataFor(widgetId,options,instanceId)
    property string stateValue:sourceData.state||"ready"
    property string valueText:Values.primary(widgetId,compact,ru,options,instanceId)
    property string secondaryText:compact?"":Values.secondary(widgetId,ru,options,instanceId)
    implicitHeight: settings.panelHeight - 6
    implicitWidth: customWidth>0 ? customWidth : widgetId === "launcher" ? 38 : widgetId === "clock" ? 100 : 96
    hoverEnabled: true; scale: down ? 0.94 : 1
    SpringBehavior on scale {enabled:theme.animations&&settings.visual.widgetMotion}
    onClicked: if(widgetManager.engine.editMode)settingsRequested(instanceId);else triggered(widgetId,instanceId)
    Accessible.name: (instance.name||widgetId)+" "+valueText
    background:FluxGlassSurface {radius:11;tint:theme.raised;opacity:control.down?1:control.hovered?0.8:0;emphasis:control.hovered?1:0;Behavior on opacity {NumberAnimation {duration:theme.motionDuration("Hover")}}}
    contentItem: RowLayout {
        spacing: 7
        Image { visible: control.widgetId !== "clock"&&control.widgetId!=="battery"; source: control.widgetId === "clock" ? "" : "qrc:/qt/qml/FluxBar/assets/icons/" + (control.instance.icon||"grid") + ".svg"; sourceSize.width: 17; sourceSize.height: 17; Layout.preferredWidth: 17; Layout.preferredHeight: 17; Layout.leftMargin: 8 }
        FluxBattery {visible:control.widgetId==="battery";value:typeof control.sourceData.percent==="number"?control.sourceData.percent:-1;charging:control.sourceData.charging===true;Layout.preferredWidth:17;Layout.preferredHeight:17;Layout.leftMargin:8}
        ColumnLayout {
            Layout.fillWidth: true; visible: control.widgetId !== "launcher"; spacing: 0
            Text { text: control.valueText; color: theme.foreground; font.pixelSize: 12; font.weight: Font.DemiBold; elide: Text.ElideRight; Layout.fillWidth: true }
            Text { visible:control.secondaryText.length>0;text:control.secondaryText; color: theme.muted; font.pixelSize: 9; Layout.fillWidth: true; elide: Text.ElideRight }
            Rectangle {visible:control.widgetId==="codex"&&codex.primaryRemaining>=0;Layout.fillWidth:true;implicitHeight:2;radius:1;color:theme.border
                Rectangle {width:parent.width*(typeof codex!=="undefined"?Math.max(0,codex.primaryRemaining)/100:0);height:2;radius:1;color:typeof codex!=="undefined"&&codex.primaryRemaining<15?theme.warning:theme.accent;Behavior on width {NumberAnimation {duration:theme.duration(240)}}}
            }
        }
    }
    Item { id: proxy; width: control.width; height: control.height; Drag.hotSpot.x: width/2; Drag.hotSpot.y: height/2; Drag.keys: ["fluxbar-widget"]; Drag.source: control
        Rectangle { anchors.fill: parent; visible: dragger.active; color: "#505b55"; radius: 9; border.color: theme.accent }
    }
    DragHandler { id: dragger; enabled:widgetManager.engine.editMode&&!resizeGrip.pressed; target: proxy; onActiveChanged: { if(active) proxy.Drag.active=true; else {proxy.Drag.drop(); proxy.Drag.active=false; proxy.x=0; proxy.y=0} } }
    DropArea {id:widgetDrop;anchors.fill: parent; enabled:widgetManager.engine.editMode; keys: ["fluxbar-widget"]; onEntered:drag=>{drag.accepted=!!drag.source&&drag.source!==control&&(drag.source.instance.allowedZones||[]).indexOf("bottom."+control.zone)>=0};onDropped: drop => { if(drop.source!==control) {let id=drop.source.instanceId,before=control.instanceId,zone=control.zone; Qt.callLater(()=>widgetManager.engine.move(id,"bottom."+zone,before));drop.acceptProposedAction()} }
        Rectangle {visible:widgetDrop.containsDrag;anchors.left:parent.left;anchors.top:parent.top;anchors.bottom:parent.bottom;width:3;radius:2;color:theme.accent}
    }
    Rectangle {anchors.fill:parent;visible:widgetManager.engine.editMode;color:"transparent";radius:10;border.width:1;border.color:Qt.rgba(theme.accent.r,theme.accent.g,theme.accent.b,0.35)}
    MouseArea {id:resizeGrip;objectName:"resizeGrip_"+control.instanceId;anchors.right:parent.right;anchors.top:parent.top;anchors.bottom:parent.bottom;width:7;visible:widgetManager.engine.editMode;hoverEnabled:true;cursorShape:Qt.SizeHorCursor;preventStealing:true
        property real initialX:0;property real initialWidth:0
        onPressed:mouse=>{initialX=mapToGlobal(mouse.x,mouse.y).x;initialWidth=control.instance.width;if(!widgetManager.engine.beginInteractiveChange(control.instanceId))mouse.accepted=false}
        onPositionChanged:mouse=>{if(pressed&&widgetManager.engine.interactiveInstanceId===control.instanceId)widgetManager.engine.previewInstance(control.instanceId,{width:initialWidth+mapToGlobal(mouse.x,mouse.y).x-initialX})}
        onReleased:if(widgetManager.engine.interactiveInstanceId===control.instanceId)widgetManager.engine.commitInteractiveChange()
        onCanceled:if(widgetManager.engine.interactiveInstanceId===control.instanceId)widgetManager.engine.cancelInteractiveChange()
        Rectangle {anchors.centerIn:parent;width:2;height:13;radius:1;color:theme.accent;opacity:resizeGrip.containsMouse||resizeGrip.pressed?1:0.35}
    }
    TapHandler { acceptedButtons: Qt.RightButton; onTapped:control.openContextMenu() }
    Component {id:menuFactory;WidgetEditMenu {entry:control.instance;onSettingsRequested:key=>control.settingsRequested(key)}}
    FluxTooltip {anchorItem:control;wanted:control.hovered&&!dragger.active&&!control.down;heading:control.instance.name||"";text:control.widgetId==="launcher"?(control.ru?"Поиск и приложения":"Search and applications"):widgetManager.engine.editMode?(control.ru?"Перетащите для перемещения":"Drag to move"):Format.status(control.stateValue,control.ru)}
}

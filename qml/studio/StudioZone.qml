import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

FluxGlassSurface {
    id: zone
    required property string targetZone
    property string heading:targetZone
    property string selectedInstanceId:""
    readonly property var entries:widgetManager.engine.instances.filter(w=>w.zone===targetZone)
    readonly property bool ru:settings.language==="ru"
    signal selected(string instanceId)
    signal addRequested(string targetZone)
    radius:19; inset:0; tint:theme.surface; borderStrength:drop.containsDrag?1:0.25; shadowStrength:0.2; interactive:false
    implicitHeight:content.implicitHeight+26
    objectName:"studioZone_"+targetZone
    function accepts(source){return source&&source.instance&&(source.instance.allowedZones||[]).indexOf(targetZone)>=0}
    DropArea {id:drop;anchors.fill:parent;keys:["fluxbar-widget"];onEntered:event=>{event.accepted=zone.accepts(event.source)};onDropped:event=>{if(zone.accepts(event.source)){let id=event.source.instanceId,target=zone.targetZone;Qt.callLater(()=>widgetManager.engine.move(id,target));event.acceptProposedAction()}else event.accepted=false}}
    ColumnLayout {
        id:content
        anchors.left:parent.left;anchors.right:parent.right;anchors.top:parent.top;anchors.margins:13
        spacing:10
        RowLayout {
            Label {text:zone.heading;color:theme.foreground;font.pixelSize:13;font.weight:Font.DemiBold;Layout.fillWidth:true}
            Label {text:zone.entries.length;color:theme.muted;font.pixelSize:11}
            IconButton {glyph:"grid";implicitWidth:28;implicitHeight:28;Accessible.name:zone.ru?"Добавить виджет":"Add widget";onClicked:zone.addRequested(zone.targetZone)}
        }
        Flow {
            Layout.fillWidth:true
            spacing:8
            Repeater {model:zone.entries
                StudioInstanceTile {required property var modelData;entry:modelData;width:Math.max(120,Math.min(180,content.width));height:76;selected:zone.selectedInstanceId===instanceId;onSelectedRequested:id=>zone.selected(id)}
            }
            Label {visible:zone.entries.length===0;text:zone.ru?"Перетащите сюда виджет или выберите его в каталоге":"Drop a widget here or add one from the catalog";font.pixelSize:11;color:theme.muted;wrapMode:Text.WordWrap;width:content.width}
        }
    }
}

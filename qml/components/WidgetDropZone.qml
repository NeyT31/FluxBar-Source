import QtQuick
Item {
    id:zone
    required property string targetZone
    property string label:""
    enabled:widgetManager.engine.editMode
    visible:enabled
    function accepts(source){return source&&source.instanceId&&(source.instance.allowedZones||[]).indexOf(targetZone)>=0}
    Rectangle {anchors.fill:parent;radius:12;color:Qt.rgba(theme.accent.r,theme.accent.g,theme.accent.b,drop.containsDrag?0.12:0.025);border.width:1;border.color:Qt.rgba(theme.accent.r,theme.accent.g,theme.accent.b,drop.containsDrag?0.8:0.15)
        Text {anchors.centerIn:parent;text:zone.label;font.pixelSize:10;color:theme.muted;opacity:0.65}
    }
    DropArea {id:drop;anchors.fill:parent;keys:["fluxbar-widget"];onEntered:drag=>{drag.accepted=zone.accepts(drag.source)};onDropped:event=>{if(zone.accepts(event.source)){let id=event.source.instanceId;Qt.callLater(()=>widgetManager.engine.move(id,zone.targetZone));event.acceptProposedAction()}}}
}

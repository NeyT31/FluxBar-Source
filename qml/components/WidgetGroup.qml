import QtQuick
import QtQuick.Controls
Rectangle {
    id: group
    required property var widgets
    required property string zone
    signal triggered(string kind)
    width: Math.max(28, content.implicitWidth + 10); height: settings.panelHeight
    color: theme.surface; radius: settings.radius; border.color: theme.border
    Row { id: content; anchors.centerIn: parent; spacing: 2
        Repeater { model: group.widgets; BarWidget { required property var modelData; widgetId: modelData.id; customWidth: modelData.width; zone: group.zone; onTriggered: kind => group.triggered(kind) } }
    }
    DropArea { z: -1; anchors.fill: parent; keys: ["fluxbar-widget"]; onDropped: drop => { let id=drop.source.widgetId, zone=group.zone; Qt.callLater(() => widgetManager.setRegion(id,zone)) } }
}



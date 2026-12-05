import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"
import "../components/WidgetValues.js" as Values
import "../components/Format.js" as Format

Item {
    id: tile
    objectName: "studioPreviewWidget_" + instanceId
    required property var entry
    property bool selected: false
    property bool minimal: false
    property bool full: false
    property bool draggable: true
    readonly property string instanceId: String(entry.instanceId || "")
    readonly property var instance: entry
    readonly property bool ru: settings.language === "ru"
    readonly property var sourceData: entry.enabled === false ? ({state:"disabled"}) : Values.dataFor(entry.typeId, entry.settings || {},instanceId)
    readonly property string primary: entry.enabled === false ? "—" : Values.primary(entry.typeId, minimal, ru, entry.settings || {},instanceId) || "—"
    property var contextMenu: null
    signal selectedRequested(string instanceId)

    implicitWidth: minimal ? Math.max(38, Number(entry.width) || 72) : 180
    implicitHeight: minimal ? 40 : 76
    opacity: entry.enabled === false ? 0.5 : 1
    function openMenu() { tile.selectedRequested(instanceId); if (!contextMenu) contextMenu = menuFactory.createObject(tile); if (contextMenu) contextMenu.open() }
    function accepts(source) { return source && source.instanceId !== instanceId && source.instance && (source.instance.allowedZones || []).indexOf(entry.zone) >= 0 }

    FluxGlassSurface {
        anchors.fill: parent
        radius: tile.minimal ? 10 : 15
        inset: 0
        tint: tile.selected ? Qt.tint(theme.raised, Qt.rgba(theme.accent.r,theme.accent.g,theme.accent.b,0.12)) : theme.raised
        borderStrength: tile.selected ? 1 : 0.3
        shadowStrength: 0.15
        interactive: false
    }
    Loader {
        anchors.fill: parent
        active: tile.full && !tile.minimal && tile.visible && tile.entry.enabled !== false
        visible: active
        sourceComponent: Component { WidgetPresentation { entry:tile.entry; compact:tile.entry.format==="compact"; interactive:false } }
    }
    RowLayout {
        anchors.fill: parent
        anchors.margins: tile.minimal ? 7 : 10
        spacing: 7
        visible: !tile.full || tile.minimal || tile.entry.enabled === false
        Image { source:"qrc:/qt/qml/FluxBar/assets/icons/"+(tile.entry.icon||"grid")+".svg"; sourceSize.width:18; sourceSize.height:18; Layout.preferredWidth:18; Layout.preferredHeight:18 }
        ColumnLayout {
            Layout.fillWidth: true
            spacing: 3
            Label { visible:!tile.minimal; text:tile.entry.name||tile.entry.typeId; textFormat:Text.PlainText; color:theme.muted; font.pixelSize:11; elide:Text.ElideRight; Layout.fillWidth:true }
            Label { text:tile.primary; textFormat:Text.PlainText; color:tile.selected?theme.accent:theme.foreground; font.pixelSize:tile.minimal?12:15; font.weight:Font.DemiBold; elide:Text.ElideRight; Layout.fillWidth:true }
        }
        Rectangle { visible:tile.selected; width:4; height:4; radius:2; color:theme.accent }
    }
    MouseArea { id:tileMouse; anchors.fill:parent; acceptedButtons:Qt.LeftButton; hoverEnabled:true; onClicked:tile.selectedRequested(tile.instanceId) }
    FluxTooltip { anchorItem:tile; wanted:tileMouse.containsMouse&&!tileMouse.pressed&&!dragger.active; heading:tile.entry.name||tile.entry.typeId; text:tile.entry.enabled===false?(tile.ru?"Виджет выключен":"Widget disabled"):Format.status(String(tile.sourceData.state||"unavailable"),tile.ru) }
    Item {
        id: ghost
        width:tile.width; height:tile.height; z:100
        Drag.source:tile; Drag.keys:["fluxbar-widget"]; Drag.hotSpot.x:width/2; Drag.hotSpot.y:height/2
        Rectangle { anchors.fill:parent; visible:dragger.active; radius:12; color:Qt.rgba(theme.accent.r,theme.accent.g,theme.accent.b,0.24); border.color:theme.accent
            Text { anchors.centerIn:parent; width:parent.width-12; text:tile.entry.name||tile.entry.typeId; textFormat:Text.PlainText; color:theme.foreground; elide:Text.ElideRight; horizontalAlignment:Text.AlignHCenter; font.pixelSize:11 }
        }
    }
    DragHandler { id:dragger; enabled:tile.draggable&&tile.entry.typeId!=="launcher"; target:ghost; onActiveChanged:{if(active)ghost.Drag.active=true;else{ghost.Drag.drop();ghost.Drag.active=false;ghost.x=0;ghost.y=0}} }
    DropArea {
        id: beforeDrop
        anchors.fill:parent
        keys:["fluxbar-widget"]
        onEntered:event=>{event.accepted=tile.accepts(event.source)}
        onDropped:event=>{if(tile.accepts(event.source)){let id=event.source.instanceId,zone=tile.entry.zone,before=tile.instanceId;Qt.callLater(()=>widgetManager.engine.move(id,zone,before));event.acceptProposedAction()}else event.accepted=false}
        Rectangle { visible:beforeDrop.containsDrag; width:3; anchors.left:parent.left; anchors.top:parent.top; anchors.bottom:parent.bottom; radius:2; color:theme.accent }
    }
    TapHandler { acceptedButtons:Qt.RightButton; onTapped:tile.openMenu() }
    Component { id:menuFactory; WidgetEditMenu { entry:tile.entry; onSettingsRequested:id=>tile.selectedRequested(id) } }
}

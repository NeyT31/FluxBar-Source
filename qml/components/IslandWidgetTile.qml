import QtQuick
import QtQuick.Window
import QtQuick.Controls

Item {
    id: tile
    required property string instanceId
    property var entry: ({})
    property real viewScale: 1
    readonly property var instance: entry
    readonly property var engine: widgetManager.engine
    readonly property bool editing: engine.editMode
    readonly property bool ownsGesture: engine.interactiveInstanceId === instanceId
    property var contextMenu: null
    signal detailsRequested(string typeId, string instanceId)
    signal settingsRequested(string instanceId)
    objectName: "islandWidget_" + instanceId
    function openMenu() {
        if (!contextMenu)
            contextMenu = menuFactory.createObject(tile);
        if (contextMenu)
            contextMenu.open();
    }
    function cancelGesture() {
        if (ownsGesture)
            engine.cancelInteractiveChange();
    }
    onVisibleChanged: if (!visible)
        cancelGesture()
    Component.onDestruction: cancelGesture()

    FluxGlassSurface {
        anchors.fill: parent
        visible: tile.entry.format === "compact"
        inset: 0
        radius: 12
        tint: theme.raised
        interactive: false
        borderStrength: 0.2
        shadowStrength: 0.1
    }
    WidgetPresentation {
        anchors.fill: parent
        entry: tile.entry
        compact: tile.entry.format === "compact"
        interactive: !tile.editing
        onOpenRequested: type => tile.detailsRequested(type, tile.instanceId)
        onSettingsRequested: id => tile.settingsRequested(id)
    }
    Rectangle {
        anchors.fill: parent
        visible: tile.editing
        radius: 12
        color: "transparent"
        border.width: 1
        border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.45)
    }
    Item {
        id: ghost
        width: tile.width
        height: tile.height
        z: 100
        Drag.source: tile
        Drag.keys: ["fluxbar-widget"]
        Drag.hotSpot.x: width / 2
        Drag.hotSpot.y: height / 2
        Rectangle {
            anchors.fill: parent
            visible: dragger.active
            radius: 12
            color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.3)
            border.color: theme.accent
        }
    }
    DragHandler {
        id: dragger
        enabled: tile.editing && !resizeGrip.pressed
        target: ghost
        onActiveChanged: {
            if (active)
                ghost.Drag.active = true;
            else {
                ghost.Drag.drop();
                ghost.Drag.active = false;
                ghost.x = 0;
                ghost.y = 0;
            }
        }
    }
    DropArea {
        id: drop
        anchors.fill: parent
        enabled: tile.editing
        keys: ["fluxbar-widget"]
        onEntered: drag => drag.accepted = !!drag.source && drag.source !== tile && drag.source.instance && (drag.source.instance.allowedZones || []).indexOf(tile.entry.zone) >= 0
        onDropped: event => {
            if (event.source && event.source !== tile && event.source.instance && (event.source.instance.allowedZones || []).indexOf(tile.entry.zone) >= 0) {
                const id = event.source.instanceId, zone = tile.entry.zone, before = tile.instanceId;
                Qt.callLater(() => tile.engine.move(id, zone, before));
                event.acceptProposedAction();
            }
        }
        Rectangle {
            visible: drop.containsDrag
            width: 3
            height: parent.height
            radius: 2
            color: theme.accent
        }
    }
    MouseArea {
        id: resizeGrip
        objectName: "islandResize_" + tile.instanceId
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        width: 16
        height: 16
        visible: tile.editing
        enabled: visible
        cursorShape: Qt.SizeFDiagCursor
        hoverEnabled: true
        preventStealing: true
        property point origin
        property real originalWidth
        property real originalHeight
        onPressed: mouse => {
            origin = mapToGlobal(mouse.x, mouse.y);
            originalWidth = tile.entry.width;
            originalHeight = tile.entry.height;
            if (!tile.engine.beginInteractiveChange(tile.instanceId))
                mouse.accepted = false;
        }
        onPositionChanged: mouse => {
            if (pressed && tile.ownsGesture) {
                const point = mapToGlobal(mouse.x, mouse.y);
                tile.engine.previewInstance(tile.instanceId, {
                    width: originalWidth + (point.x - origin.x) / tile.viewScale,
                    height: originalHeight + (point.y - origin.y) / tile.viewScale
                });
            }
        }
        onReleased: if (tile.ownsGesture)
            tile.engine.commitInteractiveChange()
        onCanceled: tile.cancelGesture()
        Rectangle {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 4
            width: 6
            height: 6
            radius: 2
            color: theme.accent
            opacity: resizeGrip.containsMouse ? 1 : 0.4
        }
    }
    TapHandler {
        acceptedButtons: Qt.RightButton
        onTapped: tile.openMenu()
    }
    Component {
        id: menuFactory
        WidgetEditMenu {
            entry: tile.entry
            property var registeredWindow: null
            onOpened: {
                registeredWindow = contentItem.Window.window;
                islandController.registerTransient(registeredWindow);
            }
            onClosed: {
                if (registeredWindow)
                    islandController.unregisterTransient(registeredWindow);
                registeredWindow = null;
            }
            onSettingsRequested: id => tile.settingsRequested(id)
        }
    }
}

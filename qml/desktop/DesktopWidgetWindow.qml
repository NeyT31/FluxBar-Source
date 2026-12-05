import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

// One small window per engine instance. Native placement, snapping and stacking
// belong to DesktopWidgetController; this view only forwards pointer gestures.
Window {
    id: desktop
    required property string instanceId
    required property var controller
    readonly property var engine: widgetManager.engine
    readonly property var entry: engine.instances.find(item => item.instanceId === instanceId) || ({})
    readonly property bool ru: settings.language === "ru"
    readonly property bool compact: entry.format === "compact"
    readonly property bool editing: engine.editMode
    readonly property bool locked: !!(entry.desktop || {}).locked
    readonly property bool editable: editing && !locked && entry.enabled === true && entry.zone === "desktop"
    readonly property bool ownsGesture: controller && controller.gestureActive && controller.gestureInstanceId === instanceId
    property var contextMenu: null
    signal settingsRequested(string instanceId)
    signal detailsRequested(string typeId,string instanceId)

    objectName: "desktopWidget_" + instanceId
    title: "FluxBar · " + String(entry.name || entry.typeId || "")
    color: "transparent"
    flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowDoesNotAcceptFocus
    transientParent: null
    visible: false

    function cancelGesture() { if (ownsGesture) controller.cancelGesture() }
    function openContextMenu() {
        if (!contextMenu) contextMenu = menuFactory.createObject(content)
        if (contextMenu) contextMenu.open()
    }
    function setLocked(value) {
        cancelGesture()
        const options = Object.assign({}, entry.desktop || {})
        options.locked = value
        engine.updateInstance(instanceId, {desktop: options})
    }
    onVisibleChanged: if (!visible) cancelGesture()
    onEditableChanged: if (!editable) cancelGesture()
    onClosing: event => { event.accepted = false; cancelGesture(); engine.updateInstance(instanceId, {enabled: false}) }
    Shortcut { sequences: ["Escape"]; enabled: desktop.ownsGesture; onActivated: desktop.cancelGesture() }

    Item {
        id: content
        anchors.fill: parent
        clip: true
        FluxGlassSurface {
            anchors.fill: parent
            visible: desktop.compact
            inset: 0
            radius: 12
            tint: theme.surface
            interactive: false
            borderStrength: 0.3
        }
        Loader {
            id: presentationLoader
            objectName: "desktopPresentationLoader"
            anchors.fill: parent
            anchors.topMargin: desktop.editing && !desktop.compact ? header.height : 0
            active: desktop.visible && desktop.entry.enabled === true && desktop.entry.zone === "desktop"
            sourceComponent: Component {
                WidgetPresentation {
                    entry: desktop.entry
                    compact: desktop.compact
                    interactive: !desktop.editing
                    onSettingsRequested: id => desktop.settingsRequested(id)
                    onOpenRequested: desktop.detailsRequested(desktop.entry.typeId,desktop.instanceId)
                }
            }
        }
        Rectangle {
            anchors.fill: parent
            visible: desktop.editing
            color: "transparent"
            radius: desktop.compact ? 12 : 20
            border.width: 1
            border.color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, desktop.locked ? 0.22 : 0.55)
        }
        Item {
            id: header
            objectName: "desktopHeader"
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: desktop.compact ? 12 : 28
            visible: desktop.editing
            Rectangle { anchors.fill: parent; radius: desktop.compact ? 8 : 13; color: theme.raised; opacity: dragArea.containsMouse || desktop.ownsGesture ? 0.9 : 0.65 }
            MouseArea {
                id: dragArea
                objectName: "desktopDragHandle"
                anchors.fill: parent
                anchors.rightMargin: desktop.compact ? 0 : 56
                enabled: desktop.editable
                hoverEnabled: true
                preventStealing: true
                cursorShape: desktop.ownsGesture ? Qt.ClosedHandCursor : Qt.OpenHandCursor
                onPressed: mouse => { if (!desktop.controller.beginMove(desktop.instanceId, mapToGlobal(mouse.x, mouse.y))) mouse.accepted = false }
                onPositionChanged: mouse => { if (pressed && desktop.ownsGesture) desktop.controller.updateGesture(mapToGlobal(mouse.x, mouse.y)) }
                onReleased: if (desktop.ownsGesture) desktop.controller.endGesture(true)
                onCanceled: desktop.cancelGesture()
            }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 8
                anchors.rightMargin: 4
                spacing: 6
                Image { source: "qrc:/qt/qml/FluxBar/assets/icons/grip.svg"; Layout.preferredWidth: desktop.compact ? 10 : 14; Layout.preferredHeight: Layout.preferredWidth; opacity: desktop.locked ? 0.35 : 0.65 }
                Label { visible: !desktop.compact; text: String(desktop.entry.name || desktop.entry.typeId || ""); textFormat: Text.PlainText; color: theme.muted; font.pixelSize: 10; elide: Text.ElideRight; Layout.fillWidth: true }
                Item { visible: desktop.compact; Layout.fillWidth: true }
                IconButton {
                    objectName: "desktopLockButton"
                    visible: !desktop.compact
                    glyph: "pin"
                    implicitWidth: 24
                    implicitHeight: 24
                    opacity: desktop.locked ? 1 : 0.5
                    Accessible.name: desktop.locked ? (desktop.ru ? "Разблокировать положение" : "Unlock position") : (desktop.ru ? "Зафиксировать положение" : "Lock position")
                    onClicked: desktop.setLocked(!desktop.locked)
                }
                IconButton {
                    objectName: "desktopSettingsButton"
                    visible: !desktop.compact
                    glyph: "settings"
                    implicitWidth: 24
                    implicitHeight: 24
                    Accessible.name: desktop.ru ? "Настройки виджета" : "Widget settings"
                    onClicked: desktop.settingsRequested(desktop.instanceId)
                }
            }
            FluxTooltip { anchorItem: header; wanted: dragArea.containsMouse && !dragArea.pressed; text: desktop.ru ? "Перетащите для перемещения" : "Drag to move" }
        }
        MouseArea {
            id: resizeArea
            objectName: "desktopResizeHandle"
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            width: 18
            height: 18
            visible: desktop.editable
            enabled: visible
            hoverEnabled: true
            preventStealing: true
            cursorShape: Qt.SizeFDiagCursor
            onPressed: mouse => { if (!desktop.controller.beginResize(desktop.instanceId, Qt.RightEdge | Qt.BottomEdge, mapToGlobal(mouse.x, mouse.y))) mouse.accepted = false }
            onPositionChanged: mouse => { if (pressed && desktop.ownsGesture) desktop.controller.updateGesture(mapToGlobal(mouse.x, mouse.y)) }
            onReleased: if (desktop.ownsGesture) desktop.controller.endGesture(true)
            onCanceled: desktop.cancelGesture()
            Rectangle { anchors.right: parent.right; anchors.bottom: parent.bottom; anchors.margins: 5; width: 7; height: 7; radius: 2; color: theme.accent; opacity: resizeArea.containsMouse || resizeArea.pressed ? 0.85 : 0.4 }
            FluxTooltip { anchorItem: resizeArea; wanted: resizeArea.containsMouse && !resizeArea.pressed; text: desktop.ru ? "Изменить размер" : "Resize" }
        }
        TapHandler { acceptedButtons: Qt.RightButton; onTapped: desktop.openContextMenu() }
    }
    Component { id: menuFactory; WidgetEditMenu { entry: desktop.entry; onSettingsRequested: id => desktop.settingsRequested(id) } }
}

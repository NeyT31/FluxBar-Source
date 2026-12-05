import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

FluxPopup {
    id: win
    objectName: "widgetCatalogWindow"
    property string targetZone:"bottom.left"
    property string selectedInstanceId:""
    property bool ru: settings.language === "ru"
    signal added(string instanceId)
    visible: false
    title: ru ? "FluxBar · Добавить виджет" : "FluxBar · Add widget"
    color: "transparent"
    flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    width: Math.min(540, Math.max(1, panelController.availableWidth - 16))
    height: Math.min(700, Math.max(1, panelController.availableHeight - 16))

    function place() {
        const point = panelController.popupPosition(width, height)
        x = point.x
        y = point.y
    }
    function openFor(zone) {
        if (zone)
            targetZone = zone
        place()
        show()
        raise()
        requestActivate()
    }
    onVisibleChanged: if (visible) place()
    onTargetZoneChanged:if(catalogLoader.item&&catalogLoader.item.targetZone!==targetZone)catalogLoader.item.targetZone=targetZone
    function dismissWhenInactive() {
        Qt.callLater(() => {if (win.visible && !win.active && !(catalogLoader.item&&catalogLoader.item.popupOpen)) win.dismiss()})
    }
    onActiveChanged: if (!active && visible) dismissWhenInactive()
    Connections {target: panelController; function onMonitorsChanged() {if (win.visible) win.place()}}
    Shortcut {sequence: "Escape"; enabled: win.visible; onActivated: win.dismiss()}

    FluxGlassSurface {
        anchors.fill: parent
        radius: 24
        inset: 0
        tint: theme.surface
        interactive: false
        borderStrength: 0.5
        ColumnLayout {
            anchors.fill: parent
            anchors.margins: 16
            spacing: 12
            RowLayout {
                Layout.fillWidth: true
                ColumnLayout {
                    Layout.fillWidth: true
                    spacing: 2
                    Label {text: win.ru ? "Добавить виджет" : "Add a widget"; color: theme.foreground; font.pixelSize: win.width < 300 ? 18 : 21; font.weight: Font.DemiBold; Layout.fillWidth: true; wrapMode: Text.WordWrap}
                    Label {text: win.ru ? "Выберите место. Остальное — по вашему ритму." : "Choose a place. Make it yours."; color: theme.muted; font.pixelSize: 11; Layout.fillWidth: true; wrapMode: Text.WordWrap}
                }
                IconButton {glyph: "close"; Accessible.name: win.ru ? "Закрыть каталог" : "Close catalog"; onClicked: win.dismiss()}
            }
            Loader {
                id: catalogLoader
                active:win.visible
                Layout.fillWidth: true
                Layout.fillHeight: true
                sourceComponent:Component {WidgetCatalog {
                    targetZone:win.targetZone
                    selectedInstanceId:win.selectedInstanceId
                    onAdded:instanceId=>{win.selectedInstanceId=instanceId;win.added(instanceId)}
                    onTargetZoneChanged:if(win.targetZone!==targetZone)win.targetZone=targetZone
                    onPopupOpenChanged:if(!popupOpen)win.dismissWhenInactive()
                }}
            }
        }
    }
    // Let nested selector popups return focus before handling an outside click.
}

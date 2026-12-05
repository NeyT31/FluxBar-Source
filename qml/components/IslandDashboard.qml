import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: dashboard
    objectName: "islandDashboard"
    property var entries: []
    property real viewScale: 1
    property bool active: true
    readonly property bool ru: settings.language === "ru"
    signal setupRequested
    signal detailsRequested(string typeId, string instanceId)
    signal settingsRequested(string instanceId)
    signal catalogRequested(string zone)
    spacing: 10
    IslandWidgetZone {
        zone: "island.expanded"
        entries: dashboard.entries
        viewScale: dashboard.viewScale
        active: dashboard.active
        Layout.fillWidth: true
        Layout.preferredHeight: implicitHeight
        onDetailsRequested: (type, id) => dashboard.detailsRequested(type, id)
        onSettingsRequested: id => dashboard.settingsRequested(id)
        onCatalogRequested: zone => dashboard.catalogRequested(zone)
    }
    Label {
        visible: !dashboard.entries.length && !widgetManager.engine.editMode
        text: dashboard.ru ? "Добавьте виджеты в раскрытый островок" : "Add widgets to the expanded Island"
        color: theme.muted
        Layout.fillWidth: true
        wrapMode: Text.WordWrap
    }
    Flow {
        Layout.fillWidth: true
        spacing: 6
        FluxButton {
            text: dashboard.ru ? "Добавить виджет" : "Add widget"
            onClicked: dashboard.catalogRequested("island.expanded")
        }
        FluxButton {
            text: dashboard.ru ? "Настроить островок" : "Customize Island"
            onClicked: dashboard.setupRequested()
        }
    }
}

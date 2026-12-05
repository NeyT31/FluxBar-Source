import QtQuick
import QtQuick.Window
import QtQuick.Controls
import QtQml.Models
import "IslandLayout.js" as Layout

Item {
    id: zoneView
    property string zone: "island.expanded"
    property var entries: []
    property bool compactLane: false
    property real maximumContentHeight: 0
    property real viewScale: 1
    property bool active: true
    readonly property var engine: widgetManager.engine
    readonly property var plan: Layout.arrange(entries, width, compactLane, maximumContentHeight, viewScale)
    readonly property bool editing: engine.editMode
    readonly property real contentHeight: plan.height + (!compactLane && plan.overflow.length ? 40 : 0)
    signal detailsRequested(string typeId, string instanceId)
    signal settingsRequested(string instanceId)
    signal catalogRequested(string zone)
    objectName: "islandZone_" + zone
    implicitHeight: Math.max(contentHeight, editing ? 40 : 0)
    ListModel {
        id: items
    }
    function sync() {
        const rows = active ? plan.items : [];
        for (let i = 0; i < rows.length; ++i) {
            const row = rows[i];
            let found = -1;
            for (let j = i; j < items.count; ++j)
                if (items.get(j).instanceKey === row.instanceId) {
                    found = j;
                    break;
                }
            if (found < 0)
                items.insert(i, {
                    instanceKey: row.instanceId,
                    positionX: row.x,
                    positionY: row.y,
                    allocatedWidth: row.width,
                    allocatedHeight: row.height
                });
            else {
                if (found !== i)
                    items.move(found, i, 1);
                items.setProperty(i, "positionX", row.x);
                items.setProperty(i, "positionY", row.y);
                items.setProperty(i, "allocatedWidth", row.width);
                items.setProperty(i, "allocatedHeight", row.height);
            }
        }
        while (items.count > rows.length)
            items.remove(items.count - 1);
    }
    onPlanChanged: sync()
    onActiveChanged: {
        sync();
        if (!active)
            overflowMenu.close();
    }
    Component.onCompleted: sync()
    WidgetDropZone {
        anchors.fill: parent
        targetZone: zoneView.zone
        label: zoneView.zone
        visible: zoneView.editing
        z: -1
    }
    Repeater {
        model: items
        IslandWidgetTile {
            required property string instanceKey
            required property real positionX
            required property real positionY
            required property real allocatedWidth
            required property real allocatedHeight
            instanceId: instanceKey
            entry: zoneView.entries.find(row => row.instanceId === instanceKey) || ({})
            viewScale: zoneView.viewScale
            x: positionX
            y: positionY
            width: allocatedWidth
            height: allocatedHeight
            visible: zoneView.active
            onDetailsRequested: (type, id) => zoneView.detailsRequested(type, id)
            onSettingsRequested: id => zoneView.settingsRequested(id)
        }
    }
    IconButton {
        objectName: "islandOverflow_" + zoneView.zone
        visible: zoneView.active && zoneView.plan.overflow.length > 0
        x: zoneView.compactLane ? zoneView.plan.moreX : 0
        y: zoneView.compactLane ? 0 : zoneView.plan.height + 4
        implicitWidth: 32
        implicitHeight: 32
        glyph: "down"
        Accessible.name: settings.language === "ru" ? "Другие виджеты" : "More widgets"
        onClicked: overflowMenu.open()
    }
    IconButton {
        objectName: "islandAdd_" + zoneView.zone
        visible: zoneView.editing && !zoneView.entries.length
        anchors.centerIn: parent
        glyph: "grid"
        Accessible.name: settings.language === "ru" ? "Добавить виджет" : "Add widget"
        onClicked: zoneView.catalogRequested(zoneView.zone)
    }
    Menu {
        id: overflowMenu
        popupType: Popup.Window
        width: 250
        property var registeredWindow: null
        palette.window: theme.surface
        palette.text: theme.foreground
        background: FluxGlassSurface {
            inset: 0
            radius: 14
            tint: theme.surface
            interactive: false
        }
        onOpened: {
            registeredWindow = contentItem.Window.window;
            islandController.registerTransient(registeredWindow);
        }
        onClosed: {
            if (registeredWindow)
                islandController.unregisterTransient(registeredWindow);
            registeredWindow = null;
        }
        Instantiator {
            model: zoneView.plan.overflow
            delegate: WidgetEditMenuItem {
                required property var modelData
                text: modelData.name || modelData.typeId
                onTriggered: zoneView.detailsRequested(modelData.typeId, modelData.instanceId)
            }
            onObjectAdded: (index, object) => overflowMenu.insertItem(index, object)
            onObjectRemoved: (index, object) => overflowMenu.removeItem(object)
        }
    }
}

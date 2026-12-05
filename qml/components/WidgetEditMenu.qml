import QtQuick
import QtQuick.Controls
import QtQml.Models

// Every surface edits the same engine instance. No data collection lives here.
Menu {
    id: root
    objectName: "widgetEditMenu"
    property var entry: ({})
    property var engine: typeof widgetManager !== "undefined" && widgetManager.engine ? widgetManager.engine : null
    property bool ru: typeof settings !== "undefined" && settings.language === "ru"
    readonly property string instanceId: String(entry.instanceId || "")
    readonly property string typeId: String(entry.typeId || entry.id || "")
    readonly property var metadata: engine ? engine.catalog.find(item => item.typeId === typeId) || entry : entry
    readonly property var allowedZones: metadata.allowedZones || []
    readonly property var formats: metadata.formats || []
    readonly property bool hasInstance: engine !== null && instanceId.length > 0
    readonly property bool canDuplicate: hasInstance && Number(metadata.maxInstances || 64) >
                                         engine.instances.filter(item => item.typeId === typeId).length
    signal settingsRequested(string instanceId)

    width: 264
    padding: 6
    margins: 6
    popupType: Popup.Window
    dim: false
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    palette.window: theme.surface
    palette.base: theme.surface
    palette.text: theme.foreground
    palette.buttonText: theme.foreground
    palette.highlight: theme.accent
    palette.highlightedText: theme.foreground
    delegate: WidgetEditMenuItem {}
    background: FluxGlassSurface { radius: 14; inset: 0; tint: theme.surface; interactive: false; borderStrength: 0.55 }
    enter: Transition { NumberAnimation { property: "opacity"; from: 0; to: 1; duration: theme.duration(130) } }
    exit: Transition { NumberAnimation { property: "opacity"; from: 1; to: 0; duration: theme.duration(120) } }

    component EditSubMenu: Menu {
        width: root.width
        padding: 6
        margins: 6
        popupType: Popup.Window
        dim: false
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        delegate: WidgetEditMenuItem {}
        palette.window: theme.surface
        palette.base: theme.surface
        palette.text: theme.foreground
        palette.buttonText: theme.foreground
        palette.highlight: theme.accent
        palette.highlightedText: theme.foreground
        background: FluxGlassSurface { radius: 14; inset: 0; tint: theme.surface; interactive: false; borderStrength: 0.55 }
    }

    component EditSeparator: MenuSeparator {
        topPadding: 5
        bottomPadding: 5
        contentItem: Rectangle {
            implicitWidth: 200
            implicitHeight: 1
            color: theme.border
            opacity: 0.4
        }
    }

    function zoneName(zone) {
        switch (zone) {
        case "bottom.left": return ru ? "Панель · слева" : "Bar · left"
        case "bottom.center": return ru ? "Панель · по центру" : "Bar · center"
        case "bottom.right": return ru ? "Панель · справа" : "Bar · right"
        case "island.compact": return ru ? "Островок · компактный" : "Island · compact"
        case "island.hover": return ru ? "Островок · при наведении" : "Island · hover"
        case "island.expanded": return ru ? "Островок · раскрытый" : "Island · expanded"
        case "desktop": return ru ? "Рабочий стол" : "Desktop"
        default: return zone
        }
    }

    function setFormat(format) {
        if (!hasInstance || formats.indexOf(format) < 0)
            return
        const backend = engine
        const id = instanceId
        const current = backend.instance(id)
        const definition = metadata
        const compact = String(current.zone || "").startsWith("bottom.") || format === "compact"
        const minimumWidth = Number(compact ? definition.minWidth || 38 : definition.minExpandedWidth || 160)
        const minimumHeight = Number(compact ? definition.minHeight || 32 : definition.minExpandedHeight || 100)
        const maximumWidth = Math.max(minimumWidth, Math.min(Number(definition.maxWidth || 720), compact ? 240 : 1600))
        const maximumHeight = Math.max(minimumHeight, Math.min(Number(definition.maxHeight || 720), compact ? 80 : 1200))
        const desiredWidth = format === "custom" ? current.width : format === "compact" ? definition.defaultWidth || 96 : definition.expandedWidth || 320
        const desiredHeight = format === "custom" ? current.height : compact ? definition.defaultHeight || 40 : definition.expandedHeight || 240
        const patch = {format: format,
                       width: Math.round(Math.max(minimumWidth, Math.min(maximumWidth, Number(desiredWidth) || minimumWidth))),
                       height: Math.round(Math.max(minimumHeight, Math.min(maximumHeight, Number(desiredHeight) || minimumHeight)))}
        root.close()
        Qt.callLater(() => backend.updateInstance(id, patch))
        if (format === "custom")
            settingsRequested(id)
    }

    function moveTo(zone) {
        if (!hasInstance || allowedZones.indexOf(zone) < 0 || entry.zone === zone)
            return
        const backend = engine
        const id = instanceId
        root.close()
        Qt.callLater(() => backend.move(id, zone))
    }

    WidgetEditMenuItem {
        objectName: "widgetEditHeading"
        enabled: false
        text: String(root.entry.name || root.typeId)
        font.weight: Font.DemiBold
    }
    EditSeparator {}
    WidgetEditMenuItem {
        objectName: "widgetEditToggle"
        text: root.engine && root.engine.editMode ? (root.ru ? "Завершить редактирование" : "Finish editing")
                                               : (root.ru ? "Редактировать расположение" : "Edit layout")
        enabled: root.engine !== null
        checkable: true
        checked: root.engine !== null && root.engine.editMode
        onTriggered: root.engine.editMode = !root.engine.editMode
    }
    WidgetEditMenuItem {
        objectName: "widgetEditSettings"
        text: root.ru ? "Настройки виджета" : "Widget settings"
        enabled: root.hasInstance
        onTriggered: root.settingsRequested(root.instanceId)
    }
    WidgetEditMenuItem {
        objectName: "widgetEditDesktopLock"
        visible: root.entry.zone === "desktop"
        enabled: root.hasInstance
        text: root.ru ? "Зафиксировать положение" : "Lock position"
        checkable: true
        checked: !!(root.entry.desktop || {}).locked
        onTriggered: {
            const backend = root.engine, id = root.instanceId
            const options = Object.assign({}, root.entry.desktop || {})
            options.locked = checked
            root.close()
            Qt.callLater(() => backend.updateInstance(id, {desktop: options}))
        }
    }
    WidgetEditMenuItem {
        objectName: "widgetEditDuplicate"
        text: root.ru ? "Дублировать" : "Duplicate"
        enabled: root.canDuplicate
        onTriggered: {
            const backend = root.engine, id = root.instanceId
            root.close()
            Qt.callLater(() => backend.duplicate(id))
        }
    }
    EditSubMenu {
        id: zonesMenu
        objectName: "widgetEditZones"
        title: root.ru ? "Переместить" : "Move to"
        enabled: root.hasInstance && root.allowedZones.length > 0
        Instantiator {
            model: root.allowedZones
            delegate: WidgetEditMenuItem {
                required property var modelData
                objectName: "widgetEditZone_" + modelData
                text: root.zoneName(modelData)
                checkable: true
                checked: root.entry.zone === modelData
                onTriggered: root.moveTo(modelData)
            }
            onObjectAdded: (index, object) => zonesMenu.insertItem(index, object)
            onObjectRemoved: (index, object) => zonesMenu.removeItem(object)
        }
    }
    EditSubMenu {
        id: formatsMenu
        objectName: "widgetEditFormats"
        title: root.ru ? "Размер" : "Size"
        enabled: root.hasInstance && root.formats.length > 0
        WidgetEditMenuItem {
            objectName: "widgetEditFormat_compact"
            text: root.ru ? "Компактный" : "Compact"
            enabled: root.formats.indexOf("compact") >= 0
            checkable: true
            checked: root.entry.format === "compact"
            onTriggered: root.setFormat("compact")
        }
        WidgetEditMenuItem {
            objectName: "widgetEditFormat_expanded"
            text: root.ru ? "Расширенный" : "Expanded"
            enabled: root.formats.indexOf("expanded") >= 0
            checkable: true
            checked: root.entry.format === "expanded"
            onTriggered: root.setFormat("expanded")
        }
        WidgetEditMenuItem {
            objectName: "widgetEditFormat_custom"
            text: root.ru ? "Свой размер…" : "Custom size…"
            enabled: root.formats.indexOf("custom") >= 0
            checkable: true
            checked: root.entry.format === "custom"
            onTriggered: root.setFormat("custom")
        }
    }
    EditSeparator {}
    WidgetEditMenuItem {
        objectName: "widgetEditEnabled"
        text: root.entry.enabled === false ? (root.ru ? "Включить" : "Enable") : (root.ru ? "Отключить" : "Disable")
        enabled: root.hasInstance
        onTriggered: {
            const backend = root.engine, id = root.instanceId, enabled = root.entry.enabled === false
            root.close()
            Qt.callLater(() => backend.updateInstance(id, {enabled: enabled}))
        }
    }
    WidgetEditMenuItem {
        objectName: "widgetEditRemove"
        text: root.ru ? "Удалить экземпляр" : "Remove instance"
        destructive: true
        enabled: root.hasInstance
        onTriggered: {
            const backend = root.engine, id = root.instanceId
            root.close()
            Qt.callLater(() => backend.remove(id))
        }
    }
}

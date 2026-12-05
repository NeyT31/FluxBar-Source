import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "WidgetValues.js" as Values
import "Format.js" as Format

// A read-only view of shared sources. Browsing never starts a collector.
Item {
    id: catalog
    objectName: "widgetCatalog"
    property string targetZone: "bottom.left"
    property string selectedInstanceId: ""
    property string query: ""
    property string category: "all"
    property bool ru: settings.language === "ru"
    property var engine: widgetManager.engine
    // The host can extend this when a source implementation is connected.
    property var implementedTypes: ["cpu","ram","gpu","network","battery","codex","happ","music","clock","calendar","launcher","weather","screen","clipboard","thermal","storage","focus","notes","planner","audio","display","notifications","power","github","currency","process","fps"]
    readonly property var zones: ["bottom.left", "bottom.center", "bottom.right", "island.compact", "island.hover", "island.expanded", "desktop"]
    readonly property var categories: ["all", "system", "connectivity", "media", "development", "personal", "productivity"]
    readonly property var sharedDemands: engine.demands
    readonly property bool popupOpen: categorySelector.popup.visible || zoneSelector.popup.visible
    readonly property var filtered: engine.catalog.filter(entry => {
        const search = (String(entry.name) + " " + String(entry.description) + " " + String(entry.typeId)).toLowerCase()
        return (entry.allowedZones || []).indexOf(targetZone) >= 0
                && (category === "all" || entry.category === category)
                && search.indexOf(query.trim().toLowerCase()) >= 0
    })
    signal added(string instanceId)

    implicitWidth: 480
    implicitHeight: 540

    function zoneName(zone) {
        return ({"bottom.left": ru ? "Панель · слева" : "Bar · left",
                 "bottom.center": ru ? "Панель · центр" : "Bar · center",
                 "bottom.right": ru ? "Панель · справа" : "Bar · right",
                 "island.compact": ru ? "Островок · компактно" : "Island · compact",
                 "island.hover": ru ? "Островок · наведение" : "Island · hover",
                 "island.expanded": ru ? "Островок · дашборд" : "Island · dashboard",
                 "desktop": ru ? "Рабочий стол" : "Desktop"})[zone] || zone
    }
    function categoryName(value) {
        return ({all: ru ? "Все категории" : "All categories",
                 system: ru ? "Система" : "System",
                 connectivity: ru ? "Подключения" : "Connectivity",
                 media: ru ? "Медиа" : "Media",
                 development: ru ? "Разработка" : "Development",
                 personal: ru ? "Личное" : "Personal",
                 productivity: ru ? "Продуктивность" : "Productivity"})[value] || value
    }
    function formatName(value) {
        return value === "compact" ? (ru ? "Компактный" : "Compact")
                : value === "expanded" ? (ru ? "Расширенный" : "Expanded")
                : (ru ? "Свой размер" : "Custom")
    }
    function addWidget(type) {
        const existing=engine.instances.find(item=>item.typeId===type&&item.enabled===false)
        if(existing&&Number((engine.catalog.find(item=>item.typeId===type)||{}).maxInstances)===1){const id=existing.instanceId;if(engine.updateInstance(id,{enabled:true})){selectedInstanceId=id;added(id)}return}
        const id = engine.add(type, targetZone)
        if (id) {
            selectedInstanceId = id
            added(id)
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 10
        FluxField {
            objectName: "widgetCatalogSearch"
            Layout.fillWidth: true
            placeholderText: catalog.ru ? "Найти виджет…" : "Find a widget…"
            text: catalog.query
            onTextChanged: catalog.query = text
            maximumLength: 160
        }
        GridLayout {
            Layout.fillWidth: true
            columns: catalog.width < 340 ? 1 : 2
            columnSpacing: 8
            rowSpacing: 8
            FluxCombo {
                id: categorySelector
                objectName: "widgetCatalogCategory"
                Layout.fillWidth: true
                Layout.minimumWidth: 96
                model: catalog.categories.map(value => ({value: value, name: catalog.categoryName(value)}))
                textRole: "name"
                currentIndex: model.findIndex(item => item.value === catalog.category)
                onActivated: catalog.category = model[currentIndex].value
            }
            FluxCombo {
                id: zoneSelector
                objectName: "widgetCatalogZone"
                Layout.fillWidth: true
                Layout.minimumWidth: 96
                model: catalog.zones.map(value => ({value: value, name: catalog.zoneName(value)}))
                textRole: "name"
                currentIndex: model.findIndex(item => item.value === catalog.targetZone)
                onActivated: catalog.targetZone = model[currentIndex].value
            }
        }
        Label {
            Layout.fillWidth: true
            text: catalog.ru ? "Предпросмотр использует уже включённые источники данных"
                             : "Previews use data sources that are already enabled"
            color: theme.muted
            font.pixelSize: 10
            wrapMode: Text.WordWrap
        }
        GridView {
            id: grid
            objectName: "widgetCatalogGrid"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            cellWidth: width >= 440 ? width / 2 : width
            cellHeight: 224
            cacheBuffer: 0
            model: catalog.filtered
            ScrollBar.vertical: ScrollBar {}
            delegate: Item {
                id: tile
                required property var modelData
                width: grid.cellWidth
                height: grid.cellHeight
                readonly property bool implemented: catalog.implementedTypes.indexOf(modelData.typeId) >= 0||String(modelData.typeId).indexOf("plugin:")===0
                readonly property bool sourceActive: catalog.sharedDemands.some(source => source.source === modelData.source)
                readonly property var reading: !implemented ? ({state: "unavailable"})
                                                           : catalog.visible && sourceActive ? Values.dataFor(modelData.typeId) : ({state: "disabled"})
                readonly property string sourceState: String(reading.state || "unavailable")
                readonly property string primary: !implemented ? "—" : modelData.typeId === "launcher"
                                                 ? (catalog.ru ? "Пуск Windows" : "Windows Start")
                                                 : !sourceActive || !catalog.visible ? "—" : (Values.primary(modelData.typeId, true, catalog.ru) || "—")
                readonly property int instanceCount: catalog.engine.instances.filter(item => item.typeId === modelData.typeId).length
                readonly property bool canAdd: instanceCount < Number(modelData.maxInstances || 64) || (Number(modelData.maxInstances)===1&&catalog.engine.instances.some(item=>item.typeId===modelData.typeId&&item.enabled===false))
                FluxGlassSurface {
                    id: surface
                    anchors.fill: parent
                    anchors.rightMargin: 8
                    anchors.bottomMargin: 8
                    radius: 18
                    tint: theme.raised
                    borderStrength: 0.35
                    interactive: false
                    HoverHandler {id: tileHover}
                    FluxTooltip {
                        anchorItem: surface
                        wanted: tileHover.hovered && !addButton.hovered
                        heading: tile.modelData.name
                        text: tile.modelData.description + (tile.modelData.capabilityNote ? "\n" + tile.modelData.capabilityNote : "")
                    }
                    ColumnLayout {
                        anchors.fill: parent
                        anchors.margins: 12
                        spacing: 6
                        RowLayout {
                            Layout.fillWidth: true
                            Image {
                                source: "qrc:/qt/qml/FluxBar/assets/icons/" + (tile.modelData.icon || "grid") + ".svg"
                                Layout.preferredWidth: 21
                                Layout.preferredHeight: 21
                                sourceSize.width: 21
                                sourceSize.height: 21
                            }
                            Label {
                                text: tile.modelData.name
                                color: theme.foreground
                                font.pixelSize: 13
                                font.weight: Font.DemiBold
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                        }
                        Label {
                            text: tile.modelData.description
                            color: theme.muted
                            font.pixelSize: 10
                            Layout.fillWidth: true
                            Layout.preferredHeight: 30
                            maximumLineCount: 2
                            wrapMode: Text.WordWrap
                            elide: Text.ElideRight
                        }
                        RowLayout {
                            Layout.fillWidth: true
                            Label {
                                text: tile.primary
                                color: tile.implemented && tile.sourceState === "ready" ? theme.accent : theme.foreground
                                font.pixelSize: 20
                                font.weight: Font.DemiBold
                                Layout.fillWidth: true
                                elide: Text.ElideRight
                            }
                            Rectangle {
                                Layout.preferredWidth: 5
                                Layout.preferredHeight: 5
                                radius: 3
                                color: tile.implemented && tile.sourceState === "ready" ? theme.accent : theme.muted
                            }
                        }
                        Label {
                            text: !tile.implemented ? (catalog.ru ? "Источник ещё не подключён" : "Source not connected yet")
                                                  : tile.modelData.typeId === "launcher" ? (catalog.ru ? "Системное меню" : "Native system menu")
                                                  : Format.status(tile.sourceState, catalog.ru)
                            color: theme.muted
                            font.pixelSize: 10
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Label {
                            text: (tile.modelData.formats || []).map(value => catalog.formatName(value)).join(" · ")
                            color: theme.muted
                            font.pixelSize: 9
                            Layout.fillWidth: true
                            elide: Text.ElideRight
                        }
                        Item {Layout.fillHeight: true}
                        FluxButton {
                            id: addButton
                            objectName: "widgetCatalogAdd_" + tile.modelData.typeId
                            Layout.fillWidth: true
                            implicitHeight: 30
                            enabled: tile.canAdd
                            accent: tile.canAdd
                            text: tile.canAdd ? (catalog.ru ? "Добавить" : "Add") : (catalog.ru ? "Уже добавлен" : "Already added")
                            onClicked: catalog.addWidget(tile.modelData.typeId)
                        }
                    }
                }
            }
            Label {
                anchors.centerIn: parent
                width: Math.max(100, parent.width - 24)
                visible: grid.count === 0
                text: catalog.ru ? "Здесь ничего не найдено. Измените поиск, категорию или зону."
                                 : "No matches. Change the search, category or placement zone."
                color: theme.muted
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
        }
        Label {
            visible: !!catalog.engine.error
            text: catalog.ru ? "Не удалось добавить виджет. Проверьте конфигурацию и доступ к файлу настроек."
                             : "The widget could not be added. Check its configuration and settings-file access."
            color: theme.warning
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            font.pixelSize: 11
        }
    }
}

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../popups"
import "../widgets"
import "WidgetValues.js" as Values
import "IslandValues.js" as AmbientValues
import "Format.js" as Format

// Presentation only. Every instance observes the application's shared services.
Item {
    id: root
    objectName: "presentation_" + instanceId
    property var entry: ({})
    property bool compact: false
    property bool interactive: true
    property bool ru: settings.language === "ru"
    readonly property string instanceId: String(entry.instanceId || "")
    readonly property string typeId: String(entry.typeId || entry.id || "")
    readonly property var options: entry.settings || ({})
    readonly property var sourceData: Values.dataFor(typeId, options, instanceId) || ({state: "unavailable"})
    readonly property string dataState: String(entry.state === "error" ? "unavailable" : sourceData.state || "unavailable")
    readonly property string primaryText: Values.primary(typeId, compact, ru, options, instanceId) || "—"
    readonly property string secondaryText: Values.secondary(typeId, ru, options, instanceId) || ""
    readonly property bool newType:["clipboard","thermal","storage","focus","notes","planner","audio","display","notifications","power","github","currency","process","fps"].indexOf(typeId)>=0
    readonly property bool pluginType:typeId.indexOf("plugin:")===0&&typeof pluginManager!=="undefined"
    readonly property var engine: typeof widgetManager !== "undefined" && widgetManager.engine ? widgetManager.engine : null
    readonly property bool supported: pluginType||newType||["cpu", "ram", "gpu", "network", "battery", "codex", "happ", "music", "clock", "calendar", "launcher", "weather", "screen"].indexOf(typeId) >= 0
    readonly property string heading: String(entry.name || typeId)
    readonly property string iconToken: /^[a-z0-9-]+$/.test(String(entry.icon || "")) ? entry.icon : ({calendar: "clock", weather: "ambient-cloud", screen: "clock", launcher: "grid"})[typeId] || (pluginType ? "clock" : supported ? typeId : "window")
    readonly property string statusText: typeId === "weather" && dataState === "unconfigured"
                                         ? (ru ? "Выберите город" : "Choose a city")
                                         : typeId === "launcher" ? (ru ? "Системное меню Windows" : "Windows system menu")
                                         : Format.status(dataState, ru)
    readonly property var networkHistory: (systemWidgets.histories.interfaces||{})[sourceData.id]||({download:[],upload:[]})
    readonly property bool networkHistoryMatches: true
    signal openRequested(string typeId)
    signal settingsRequested(string instanceId)

    implicitWidth: compact ? Math.max(38, Math.min(240, Number(entry.width) || 96))
                           : Math.max(160, Math.min(720, Number(entry.width) || 320))
    implicitHeight: compact ? 40 : Math.min(720, Math.max(Number(entry.height) || 240, expandedContent.implicitHeight + 28))

    function updateOption(key, value) {
        if (!engine || !instanceId) {
            settingsRequested(instanceId)
            return
        }
        let next = Object.assign({}, options)
        next[key] = value
        engine.updateInstance(instanceId, {settings: next})
    }

    function mediaCommand(command) {
        mediaService.commandForSession(options.session || "", command)
    }

    FluxGlassSurface {
        anchors.fill: parent
        visible: !root.compact
        radius: 20
        tint: theme.surface
        interactive: false
        borderStrength: 0.45
        shadowStrength: 0.55
    }

    AbstractButton {
        id: compactButton
        objectName: "compactWidgetButton"
        anchors.fill: parent
        visible: root.compact
        enabled: root.interactive
        hoverEnabled: true
        Accessible.name: root.heading + " · " + root.primaryText
        onClicked: root.openRequested(root.typeId)
        scale: down ? 0.95 : 1
        SpringBehavior on scale { enabled: theme.animations && settings.visual.widgetMotion }
        background: FluxGlassSurface {
            radius: 11
            tint: root.typeId === "launcher" ? theme.accent : theme.raised
            opacity: root.typeId === "launcher" ? 0.95 : compactButton.down ? 1 : compactButton.hovered ? 0.8 : 0
            emphasis: compactButton.hovered ? 0.6 : 0
            Behavior on opacity { NumberAnimation { duration: theme.motionDuration("Hover") } }
        }
        contentItem: RowLayout {
            spacing: 6
            Item {
                Layout.preferredWidth: root.typeId === "launcher" ? 22 : 17
                Layout.preferredHeight: Layout.preferredWidth
                Layout.leftMargin: root.typeId === "launcher" ? 0 : 7
                Layout.alignment: Qt.AlignVCenter | Qt.AlignHCenter
                Image {
                    anchors.fill: parent
                    visible: root.typeId !== "battery"
                    source: "qrc:/qt/qml/FluxBar/assets/icons/" + root.iconToken + ".svg"
                    sourceSize.width: 22
                    sourceSize.height: 22
                    fillMode: Image.PreserveAspectFit
                }
                FluxBattery {
                    anchors.fill: parent
                    visible: root.typeId === "battery"
                    value: typeof root.sourceData.percent === "number" ? root.sourceData.percent : -1
                    charging: root.sourceData.charging === true
                }
            }
            ColumnLayout {
                visible: root.typeId !== "launcher"
                spacing: 0
                Layout.fillWidth: true
                Layout.rightMargin: 7
                Text {
                    text: root.primaryText
                    color: theme.foreground
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                Text {
                    visible: text.length > 0 && compactButton.height >= 34
                    text: root.secondaryText.length ? root.secondaryText : root.dataState !== "ready" ? root.statusText : ""
                    color: theme.muted
                    font.pixelSize: 9
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
            }
        }
        FluxTooltip {
            anchorItem: compactButton
            wanted: compactButton.hovered && !compactButton.down
            heading: root.heading
            text: root.statusText + (root.secondaryText.length ? " · " + root.secondaryText : "")
        }
    }

    ScrollView {
        id: expandedScroll
        anchors.fill: parent
        anchors.margins: 14
        visible: !root.compact
        clip: true
        contentWidth: availableWidth
        contentHeight: expandedContent.implicitHeight
        ColumnLayout {
            id: expandedContent
            width: expandedScroll.availableWidth
            spacing: 10
            RowLayout {
                Layout.fillWidth: true
                spacing: 8
                Image {
                    source: "qrc:/qt/qml/FluxBar/assets/icons/" + root.iconToken + ".svg"
                    sourceSize.width: 19
                    sourceSize.height: 19
                    Layout.preferredWidth: 19
                    Layout.preferredHeight: 19
                }
                Label {
                    text: root.heading
                    color: theme.foreground
                    font.pixelSize: 15
                    font.weight: Font.DemiBold
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                }
                IconButton {
                    glyph: "settings"
                    visible: root.interactive && root.instanceId.length > 0
                    implicitWidth: 28
                    implicitHeight: 28
                    Accessible.name: root.ru ? "Настройки виджета" : "Widget settings"
                    onClicked: root.settingsRequested(root.instanceId)
                }
            }
            Label {
                visible: root.typeId !== "clock" && root.typeId !== "calendar" && root.typeId !== "screen"
                text: root.statusText
                color: root.dataState === "ready" ? theme.accent : theme.muted
                font.pixelSize: 10
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
            }
            Loader {
                id: expandedLoader
                objectName: "expandedWidgetContent"
                active: !root.compact && root.visible
                Layout.fillWidth: true
                Layout.preferredHeight: item ? item.implicitHeight : 0
                sourceComponent: root.typeId === "cpu" || root.typeId === "ram" ? hardwareContent
                                 : root.typeId === "gpu" ? gpuContent
                                 : root.typeId === "network" ? networkContent
                                 : root.typeId === "battery" ? batteryContent
                                 : root.typeId === "codex" ? codexContent
                                 : root.typeId === "happ" ? happContent
                                 : root.typeId === "music" ? musicContent
                                 : root.typeId === "clock" ? clockContent
                                 : root.typeId === "calendar" ? calendarContent
                                 : root.typeId === "weather" ? weatherContent
                                 : root.typeId === "screen" ? screenContent
                                 : root.typeId === "launcher" ? launcherContent
                                 : root.newType ? newWidgetContent
                                 : root.pluginType ? pluginContent
                                 : unavailableContent
            }
        }
    }

    Component {id:newWidgetContent;NewWidgetContent {entry:root.entry;interactive:root.interactive;onEditorRequested:root.openRequested(root.typeId)}}
    Component {id:pluginContent;ColumnLayout {spacing:10
        Label {text:root.primaryText;textFormat:Text.PlainText;color:theme.accent;font.pixelSize:30;Layout.fillWidth:true;horizontalAlignment:Text.AlignHCenter;elide:Text.ElideRight}
        Label {text:root.secondaryText;textFormat:Text.PlainText;color:theme.foreground;wrapMode:Text.WordWrap;Layout.fillWidth:true;horizontalAlignment:Text.AlignHCenter}
        Label {text:root.sourceData.reason||(root.ru?"Отдельный Plugin Host · локальные часы":"Separate Plugin Host · local clock");textFormat:Text.PlainText;color:theme.muted;wrapMode:Text.WordWrap;font.pixelSize:10;Layout.fillWidth:true}
    }}
    Component {
        id: hardwareContent
        ColumnLayout {
            spacing: 10
            readonly property bool cpu: root.typeId === "cpu"
            readonly property var samples: cpu ? hardware.cpuHistory : hardware.ramHistory
            Label {
                text: root.primaryText
                color: theme.foreground
                font.pixelSize: 32
                font.weight: Font.DemiBold
                Layout.fillWidth: true
                elide: Text.ElideRight
            }
            DataRow {
                visible: !parent.cpu
                Layout.fillWidth: true
                label: root.ru ? "Использовано / всего" : "Used / total"
                value: hardware.ramState === "ready" ? hardware.ramUsedGb.toFixed(1) + " / " + hardware.ramTotalGb.toFixed(1) + (root.ru ? " ГиБ" : " GiB") : "—"
            }
            HistoryChart { Layout.fillWidth: true; Layout.preferredHeight: 104; values: parent.samples }
            Label {
                text: root.ru ? "История нагрузки · 0–100%" : "Load history · 0–100%"
                color: theme.muted
                font.pixelSize: 10
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
            }
        }
    }

    Component {
        id: gpuContent
        ColumnLayout {
            spacing: 8
            Label { text: root.primaryText; color: theme.foreground; font.pixelSize: 32; font.weight: Font.DemiBold }
            FluxSparkline { Layout.fillWidth: true; Layout.preferredHeight: 70; values: systemWidgets.histories.gpu || [] }
            DataRow { Layout.fillWidth: true; label: root.ru ? "Адаптер" : "Adapter"; value: root.sourceData.name || "—" }
            DataRow { Layout.fillWidth: true; label: "VRAM"; value: Format.bytes(root.sourceData.dedicatedUsed, root.ru) + " / " + Format.bytes(root.sourceData.dedicatedTotal, root.ru) }
            DataRow { Layout.fillWidth: true; label: root.ru ? "Общая память" : "Shared memory"; value: Format.bytes(root.sourceData.sharedUsed, root.ru) }
            DataRow {
                Layout.fillWidth: true
                label: root.ru ? "Температура" : "Temperature"
                value: typeof root.sourceData.temperature === "number" && root.sourceData.temperature >= 0 ? Math.round(root.sourceData.temperature) + " °C" : (root.ru ? "Датчик недоступен" : "Sensor unavailable")
            }
        }
    }

    Component {
        id: networkContent
        ColumnLayout {
            spacing: 8
            DataRow { Layout.fillWidth: true; label: root.ru ? "Входящая скорость" : "Download"; value: Format.speed(root.sourceData.receivedBps, root.ru) }
            FluxSparkline { visible: root.networkHistoryMatches; Layout.fillWidth: true; Layout.preferredHeight: 52; values: root.networkHistory.download || [] }
            DataRow { Layout.fillWidth: true; label: root.ru ? "Исходящая скорость" : "Upload"; value: Format.speed(root.sourceData.sentBps, root.ru) }
            FluxSparkline { visible: root.networkHistoryMatches; Layout.fillWidth: true; Layout.preferredHeight: 52; values: root.networkHistory.upload || []; lineColor: theme.warning }
            Label { text: root.ru ? "Интерфейс этого экземпляра" : "This instance's interface"; color: theme.muted; font.pixelSize: 11; Layout.fillWidth: true; wrapMode: Text.WordWrap }
            FluxCombo {
                Layout.fillWidth: true
                model: root.sourceData.interfaces || []
                textRole: "name"
                enabled: root.interactive
                currentIndex: {
                    let list = root.sourceData.interfaces || []
                    return list.findIndex(item => item.id === root.sourceData.id)
                }
                onActivated: if (currentIndex >= 0 && model[currentIndex]) root.updateOption("interface", model[currentIndex].id)
            }
            FluxButton { Layout.fillWidth: true; enabled: root.interactive; text: root.ru ? "Выбирать автоматически" : "Select automatically"; onClicked: root.updateOption("interface", "") }
        }
    }

    Component {
        id: batteryContent
        ColumnLayout {
            spacing: 10
            FluxBattery { visible: !!root.sourceData.present; Layout.preferredWidth: 100; Layout.preferredHeight: 44; Layout.alignment: Qt.AlignHCenter; value: typeof root.sourceData.percent === "number" ? root.sourceData.percent : -1; charging: root.sourceData.charging === true }
            Label { text: root.primaryText; color: theme.foreground; font.pixelSize: 30; font.weight: Font.DemiBold; Layout.alignment: Qt.AlignHCenter }
            DataRow { Layout.fillWidth: true; label: root.ru ? "Питание" : "Power"; value: root.sourceData.ac === 1 ? (root.ru ? "Электросеть" : "AC") : root.sourceData.ac === 0 ? (root.ru ? "Батарея" : "Battery") : "—" }
            DataRow { Layout.fillWidth: true; label: root.ru ? "Зарядка" : "Charging"; value: typeof root.sourceData.charging !== "boolean" ? "—" : root.sourceData.charging ? (root.ru ? "Да" : "Yes") : (root.ru ? "Нет" : "No") }
            DataRow { Layout.fillWidth: true; label: root.ru ? "Осталось · Windows" : "Remaining · Windows"; value: root.sourceData.seconds >= 0 && root.sourceData.ac !== 1 ? AmbientValues.activity(root.sourceData.seconds, root.ru) : (root.ru ? "Неизвестно" : "Unknown") }
        }
    }

    Component {
        id: codexContent
        ColumnLayout {
            spacing: 9
            Label { text: root.primaryText; color: codex.primaryRemaining >= 0 && codex.primaryRemaining < 15 ? theme.warning : theme.accent; font.pixelSize: 32; font.weight: Font.DemiBold }
            Label { text: root.ru ? "Основное окно · осталось" : "Primary window · remaining"; color: theme.muted; font.pixelSize: 11; Layout.fillWidth: true; wrapMode: Text.WordWrap }
            FluxProgress { Layout.fillWidth: true; visible: codex.primaryRemaining >= 0; value: Math.max(0, codex.primaryRemaining) / 100 }
            DataRow { Layout.fillWidth: true; label: root.ru ? "Восстановление" : "Resets"; value: Format.reset(codex.primaryReset, root.ru) }
            DataRow { Layout.fillWidth: true; label: codex.secondaryMinutes === 10080 ? (root.ru ? "Неделя · осталось" : "Week · remaining") : (root.ru ? "Дополнительное окно" : "Secondary window"); value: Format.number(codex.secondaryRemaining, "%") }
            FluxProgress { Layout.fillWidth: true; visible: codex.secondaryRemaining >= 0; value: Math.max(0, codex.secondaryRemaining) / 100 }
            DataRow { Layout.fillWidth: true; label: root.ru ? "Восстановление" : "Resets"; value: Format.reset(codex.secondaryReset, root.ru) }
            FluxButton { Layout.fillWidth: true; enabled: root.interactive && codex.state !== "disabled" && codex.state !== "loading"; text: root.ru ? "Обновить лимиты" : "Refresh limits"; onClicked: codex.refresh() }
            Label {
                text: (root.ru ? "Обновлено: " : "Updated: ") + (codex.lastUpdated > 0 ? new Date(codex.lastUpdated * 1000).toLocaleTimeString(Qt.locale(root.ru ? "ru_RU" : "en_US"), "HH:mm") : "—")
                color: theme.muted
                font.pixelSize: 10
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
            }
        }
    }

    Component {
        id: happContent
        ColumnLayout {
            spacing: 9
            DataRow { Layout.fillWidth: true; label: root.ru ? "Клиент Happ" : "Happ client"; value: typeof root.sourceData.running !== "boolean" ? "—" : root.sourceData.running ? (root.ru ? "Запущен" : "Running") : (root.ru ? "Не запущен" : "Stopped") }
            DataRow { Layout.fillWidth: true; label: root.ru ? "TUN-интерфейс" : "TUN interface"; value: typeof root.sourceData.tunnelUp !== "boolean" ? "—" : root.sourceData.tunnelUp ? (root.ru ? "Поднят" : "Up") : (root.ru ? "Не обнаружен" : "Not detected") }
            Label { Layout.fillWidth: true; wrapMode: Text.WordWrap; font.pixelSize: 11; color: theme.muted; text: root.ru ? "Состояние клиента и TUN не подтверждает VPN-соединение. Сервер и подписка недоступны через подтверждённый API." : "Client and TUN status do not verify a VPN connection. Server and subscription are unavailable through a verified API." }
            FluxButton { Layout.fillWidth: true; enabled: root.interactive && root.dataState !== "notInstalled"; text: root.ru ? "Открыть Happ" : "Open Happ"; onClicked: systemWidgets.openHapp() }
        }
    }

    Component {
        id: musicContent
        ColumnLayout {
            spacing: 10
            RoundedArtwork { Layout.preferredWidth: 78; Layout.preferredHeight: 78; Layout.alignment: Qt.AlignHCenter; source: root.options.artwork === false ? "" : root.sourceData.artwork || ""; visible: root.options.artwork !== false }
            Label { Layout.fillWidth: true; text: root.sourceData.title || (root.dataState === "ready" ? (root.ru ? "Без названия" : "Untitled") : root.statusText); color: theme.foreground; font.pixelSize: 16; font.weight: Font.DemiBold; wrapMode: Text.WordWrap; maximumLineCount: 3; elide: Text.ElideRight; horizontalAlignment: Text.AlignHCenter }
            Label { Layout.fillWidth: true; text: root.sourceData.artist || ""; visible: text.length > 0; color: theme.muted; font.pixelSize: 12; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter }
            FluxProgress { Layout.fillWidth: true; visible: root.sourceData.duration > 0; value: root.sourceData.duration > 0 ? Math.max(0, Math.min(1, root.sourceData.position / root.sourceData.duration)) : 0 }
            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: 8
                IconButton { glyph: "previous"; enabled: root.interactive && !!root.sourceData.canPrevious; Accessible.name: root.ru ? "Предыдущий трек" : "Previous track"; onClicked: root.mediaCommand("previous") }
                IconButton { glyph: root.sourceData.playing ? "pause" : "play"; enabled: root.interactive && !!root.sourceData.canToggle; Accessible.name: root.ru ? "Воспроизведение / пауза" : "Play / pause"; onClicked: root.mediaCommand("toggle") }
                IconButton { glyph: "next"; enabled: root.interactive && !!root.sourceData.canNext; Accessible.name: root.ru ? "Следующий трек" : "Next track"; onClicked: root.mediaCommand("next") }
            }
            Label { visible: root.sourceData.commandAccepted === false; text: root.ru ? "Медиаприложение отклонило команду." : "The media application declined the command."; color: theme.warning; font.pixelSize: 11; Layout.fillWidth: true; wrapMode: Text.WordWrap }
        }
    }

    Component {
        id: clockContent
        ColumnLayout {
            spacing: 12
            Label { Layout.fillWidth: true; text: Values.primary("clock", false, root.ru, root.options); color: theme.foreground; font.pixelSize: Math.min(40, Math.max(26, root.width / 7)); font.weight: Font.DemiBold; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight }
            Label { Layout.fillWidth: true; visible: root.options.date !== false; text: clockService.fullDate; color: theme.muted; font.pixelSize: 12; wrapMode: Text.WordWrap; horizontalAlignment: Text.AlignHCenter }
            CalendarPanel { Layout.fillWidth: true; compact: true; ru: root.ru }
        }
    }

    Component {
        id: calendarContent
        CalendarPanel { compact: true; ru: root.ru;weekNumbers:!!root.options.weekNumbers }
    }

    Component {
        id: weatherContent
        ColumnLayout {
            spacing: 10
            Label { Layout.fillWidth: true; text: root.sourceData.place || (root.ru ? "Город не выбран" : "Choose a city"); color: theme.muted; font.pixelSize: 12; wrapMode: Text.WordWrap }
            Label { text: root.dataState === "ready" && typeof root.sourceData.temperature === "number" ? Math.round(root.sourceData.temperature) + "°" : "—"; color: theme.foreground; font.pixelSize: 38; font.weight: Font.DemiBold }
            Label { Layout.fillWidth: true; text: AmbientValues.weather(root.sourceData, root.ru); color: theme.muted; font.pixelSize: 12; wrapMode: Text.WordWrap }
            DataRow { Layout.fillWidth: true; label: root.ru ? "Ощущается как" : "Feels like"; value: root.dataState === "ready" && typeof root.sourceData.feelsLike === "number" ? Math.round(root.sourceData.feelsLike) + " °C" : "—" }
            Label { Layout.fillWidth: true; color: theme.muted; font.pixelSize: 10; wrapMode: Text.WordWrap; text: "Open-Meteo · " + (root.sourceData.updated ? (root.ru ? "обновлено " : "updated ") + new Date(root.sourceData.updated).toLocaleTimeString(Qt.locale(root.ru ? "ru_RU" : "en_US"), "HH:mm") : (root.ru ? "прогноз пока недоступен" : "forecast unavailable")) }
            FluxButton { Layout.fillWidth: true; enabled: root.interactive; text: root.ru ? "Выбрать город" : "Choose city"; onClicked: root.settingsRequested(root.instanceId) }
            FluxButton { Layout.fillWidth: true; enabled: root.interactive && root.dataState !== "disabled" && root.dataState !== "unconfigured" && root.dataState !== "loading"; text: root.ru ? "Обновить погоду" : "Refresh weather"; onClicked: ambientService.refreshWeather() }
        }
    }

    Component {
        id: screenContent
        ColumnLayout {
            spacing: 12
            Label { Layout.fillWidth: true; text: typeof ambientService !== "undefined" && ambientService.screenActive ? AmbientValues.activity(ambientService.screenSeconds, root.ru) : "—"; color: theme.accent; font.pixelSize: 32; font.weight: Font.DemiBold; wrapMode: Text.WordWrap }
            Label { Layout.fillWidth: true; text: root.ru ? "Активная работа за текущий запуск" : "Active use during this run"; color: theme.foreground; font.pixelSize: 13; wrapMode: Text.WordWrap }
            Label { Layout.fillWidth: true; text: root.ru ? "Простой дольше минуты и заблокированный рабочий стол не учитываются. История приложений и нажатий не записывается." : "Idle periods longer than a minute and a locked desktop are excluded. Application and keystroke history are not recorded."; color: theme.muted; font.pixelSize: 11; wrapMode: Text.WordWrap }
        }
    }

    Component {
        id: launcherContent
        ColumnLayout {
            spacing: 12
            Label { Layout.fillWidth: true; text: root.ru ? "Откройте системное меню «Пуск» для поиска и запуска приложений." : "Open the system Start menu to search and launch applications."; color: theme.muted; font.pixelSize: 12; wrapMode: Text.WordWrap }
            FluxButton { Layout.fillWidth: true; accent: true; enabled: root.interactive; text: root.ru ? "Открыть «Пуск»" : "Open Start"; onClicked: root.openRequested("launcher") }
        }
    }

    Component {
        id: unavailableContent
        Label { text: root.ru ? "Источник этого виджета пока недоступен." : "This widget's source is not available yet."; color: theme.muted; wrapMode: Text.WordWrap; font.pixelSize: 12 }
    }
}

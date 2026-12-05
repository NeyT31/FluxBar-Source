import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Effects
import "IslandValues.js" as Values

Item {
    id: ambient
    objectName: "ambientHeader"
    property real factor: 1
    property bool preview: false
    property bool expanded: false
    property bool showAtmosphere: true
    property bool clockVisible: settings.islandClock
    property var clockOptions: ({})
    property bool ru: settings.language === "ru"
    property var service: typeof ambientService !== "undefined" ? ambientService : null
    property var atmosphere: Values.atmosphere(clockService.hour)
    property var event: ({})
    signal toggleRequested
    signal calendarRequested
    property real headerHeight: 58 * factor
    Item {
        anchors.left: parent.left
        anchors.leftMargin: 14 * ambient.factor
        anchors.top: parent.top
        anchors.topMargin: 10 * ambient.factor
        width: 38 * ambient.factor
        height: 38 * ambient.factor
        Rectangle {
            visible: settings.visual.islandGlow && theme.quality < 2
            anchors.centerIn: parent
            width: 48 * ambient.factor
            height: width
            radius: width / 2
            color: ambient.atmosphere.color
            opacity: 0.25
            layer.enabled: visible
            layer.effect: MultiEffect {
                blurEnabled: true
                blur: 0.8
                blurMax: 20
                autoPaddingEnabled: true
            }
            Behavior on color {
                ColorAnimation {
                    duration: theme.duration(600)
                }
            }
        }
        Image {
            visible: ambient.showAtmosphere
            anchors.centerIn: parent
            width: 25 * ambient.factor
            height: width
            source: "qrc:/qt/qml/FluxBar/assets/icons/" + ambient.atmosphere.icon + ".svg"
        }
    }
    MouseArea {
        anchors.fill: parent
        onClicked: ambient.toggleRequested()
    }
    AbstractButton {
        objectName: "islandClockButton"
        visible: ambient.clockVisible
        anchors.horizontalCenter: parent.horizontalCenter
        y: 9 * ambient.factor
        width: (ambient.clockOptions.seconds ? 124 : 94) * ambient.factor
        height: 38 * ambient.factor
        Accessible.name: ambient.ru ? "Открыть панель островка" : "Open Island dashboard"
        onClicked: ambient.toggleRequested()
        contentItem: Label {
            objectName: "islandTime"
            text: ambient.clockOptions.seconds ? clockService.secondsTime : clockService.time
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            font.pixelSize: 26 * ambient.factor
            font.weight: Font.DemiBold
            font.letterSpacing: 0.2 * ambient.factor
            color: theme.foreground
        }
    }
    Column {
        visible: ambient.clockVisible && ambient.clockOptions.date !== false && ambient.width >= 280 * ambient.factor
        anchors.right: parent.right
        anchors.rightMargin: ambient.expanded ? 44 * ambient.factor : 14 * ambient.factor
        y: 11 * ambient.factor
        spacing: 1 * ambient.factor
        width: 62 * ambient.factor
        Label {
            text: clockService.weekday.toUpperCase()
            font.pixelSize: 9 * ambient.factor
            font.letterSpacing: 1 * ambient.factor
            color: theme.muted
            width: parent.width
            horizontalAlignment: Text.AlignRight
        }
        AbstractButton {
            objectName: "islandDateButton"
            width: parent.width
            implicitHeight: dateText.implicitHeight
            enabled: settings.islandCalendar
            Accessible.name: ambient.ru ? "Открыть календарь" : "Open calendar"
            onClicked: ambient.calendarRequested()
            contentItem: Label {
                id: dateText
                objectName: "islandDate"
                text: clockService.shortDate
                font.pixelSize: 11 * ambient.factor
                font.weight: Font.Medium
                color: theme.foreground
                horizontalAlignment: Text.AlignRight
                elide: Text.ElideRight
            }
        }
    }
    Label {
        visible: !ambient.clockVisible
        anchors.centerIn: parent
        text: "Flux Island"
        color: theme.foreground
        font.pixelSize: 15 * ambient.factor
        font.weight: Font.DemiBold
    }
    Row {
        visible: settings.visual.islandIndicators
        anchors.left: parent.left
        anchors.leftMargin: 22 * ambient.factor
        y: 49 * ambient.factor
        spacing: 4
        Repeater {
            model: [
                {
                    on: settings.islandWidgets.codex && codex.state === "loading",
                    color: theme.accent
                },
                {
                    on: settings.islandWidgets.codex && codex.state === "ready" && codex.primaryRemaining >= 0 && codex.primaryRemaining <= 10,
                    color: theme.warning
                },
                {
                    on: !!ambient.event.title,
                    color: theme.accent
                }
            ]
            Rectangle {
                required property var modelData
                visible: modelData.on
                width: 4
                height: 4
                radius: 2
                color: modelData.color
            }
        }
    }
    ColumnLayout {
        visible: ambient.preview && !ambient.expanded
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: 62 * ambient.factor
        anchors.leftMargin: 18
        anchors.rightMargin: 18
        spacing: 6
        Label {
            text: clockService.fullDate
            font.pixelSize: 12
            font.weight: Font.Medium
            color: theme.foreground
            Layout.fillWidth: true
            elide: Text.ElideRight
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 10
            Label {
                visible: settings.islandWidgets.weather
                text: ambient.service ? Values.weather(ambient.service.weather, ambient.ru) : (ambient.ru ? "Погода не настроена" : "Weather not configured")
                font.pixelSize: 11
                color: theme.muted
                Layout.fillWidth: true
                elide: Text.ElideRight
            }
            Label {
                visible: settings.islandWidgets.screen
                text: ambient.service ? Values.activity(ambient.service.screenSeconds, ambient.ru) : ""
                font.pixelSize: 11
                color: theme.accent
            }
        }
        Label {
            text: ambient.event.title || (ambient.ru ? ambient.atmosphere.ru : ambient.atmosphere.en)
            textFormat: Text.PlainText
            font.pixelSize: 10
            color: ambient.event.title ? theme.accent : theme.muted
            Layout.fillWidth: true
            elide: Text.ElideRight
        }
    }
}

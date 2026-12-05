import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

ApplicationWindow {
    id: win
    objectName:"launcherWindow"
    width: 500; height: 520; visible: false
    color: "#202227"; title:ru?"Пуск FluxBar":"FluxBar Start"
    flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint
    property bool ru: settings.language === "ru"
    property var pinnedPaths: launcher.pinned.map(pin => pin.path.toLowerCase())
    palette.text: theme.foreground; palette.windowText: theme.foreground
    palette.base: theme.raised; palette.button: theme.raised; palette.buttonText: theme.foreground
    palette.highlight: theme.accent
    onVisibleChanged: if (visible) { search.forceActiveFocus(); entrance.restart() }
    ParallelAnimation {id:entrance
        NumberAnimation {target:win;property:"opacity";from:0;to:1;duration:180;easing.type:Easing.OutCubic}
        NumberAnimation {target:body;property:"scale";from:0.98;to:1;duration:200;easing.type:Easing.OutCubic}
    }
    ColumnLayout {
        id:body
        anchors.fill: parent; anchors.margins: 24; spacing: 14
        RowLayout {
            Label { text: win.ru ? "Приложения" : "Applications"; color: theme.foreground; font.pixelSize: 23; Layout.fillWidth: true }
            IconButton { glyph: "close"; onClicked: win.hide() }
        }
        FluxField {
            id: search; Layout.fillWidth: true; implicitHeight: 42
            placeholderText: win.ru ? "Найти приложение…" : "Find an application…"
            Keys.onEscapePressed: win.hide()
        }
        Label { text: win.ru ? "ЗАКРЕПЛЕНО" : "PINNED"; color: theme.muted; font.pixelSize: 10; font.letterSpacing: 2 }
        Flow {
            Layout.fillWidth: true; spacing: 6
            Repeater {
                model: launcher.pinned
                FluxButton {
                    required property var modelData
                    visible: modelData.path.length > 0
                    text: modelData.name
                    onClicked: if (launcher.launch(modelData.path)) win.hide()
                    tooltipText:modelData.path
                }
            }
        }
        Label { text: launcher.loading ? (win.ru ? "Поиск ярлыков…" : "Indexing shortcuts…") : (win.ru ? "ВСЕ ПРИЛОЖЕНИЯ" : "ALL APPLICATIONS"); color: theme.muted; font.pixelSize: 10; font.letterSpacing: 2 }
        ListView {
            Layout.fillWidth: true; Layout.fillHeight: true; clip: true; spacing: 3
            model: launcher.applications.filter(app => app.name.toLowerCase().indexOf(search.text.toLowerCase()) >= 0)
            ScrollBar.vertical: ScrollBar {}
            delegate: ItemDelegate {
                id: entry
                required property var modelData
                width: ListView.view.width; height: 44
                onClicked: if (launcher.launch(modelData.path)) win.hide()
                contentItem: RowLayout {
                    Image { source: "image://appicon/" + encodeURIComponent(entry.modelData.path); sourceSize.width: 24; sourceSize.height: 24; Layout.preferredWidth: 24; Layout.preferredHeight: 24 }
                    Label { text: entry.modelData.name; color: theme.foreground; elide: Text.ElideRight; Layout.fillWidth: true }
                    IconButton { glyph:"pin"; opacity: win.pinnedPaths.indexOf(entry.modelData.path.toLowerCase()) >= 0 ? 1 : 0.4; onClicked: launcher.togglePin(entry.modelData.path, entry.modelData.name); Accessible.name: win.ru ? "Закрепить / открепить" : "Pin / unpin" }
                }
            }
            Label { anchors.centerIn: parent; visible: parent.count === 0 && !launcher.loading; text: win.ru ? "Приложения не найдены" : "No applications found"; color: theme.muted }
        }
        Label { text: launcher.error; visible: text.length > 0; color: "#ffad9f"; wrapMode: Text.WordWrap; Layout.fillWidth: true }
    }
}



import QtQuick
import QtQuick.Controls

MenuItem {
    id: control
    property bool destructive: false
    implicitHeight: 34
    implicitWidth: Math.max(220, contentItem.implicitWidth + leftPadding + rightPadding)
    leftPadding: 22
    rightPadding: 28
    topPadding: 6
    bottomPadding: 6
    hoverEnabled: true
    font.pixelSize: 13

    contentItem: Text {
        text: control.text
        textFormat: Text.PlainText
        font: control.font
        color: !control.enabled ? theme.muted : control.destructive ? theme.danger : theme.foreground
        opacity: control.enabled ? 1 : 0.65
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }
    indicator: Rectangle {
        visible: control.checkable && control.checked
        x: 8
        y: (control.height - height) / 2
        width: 3
        height: 14
        radius: 1.5
        color: theme.accent
    }
    arrow: Image {
        visible: control.subMenu !== null
        x: control.width - width - 9
        y: (control.height - height) / 2
        width: 14
        height: 14
        sourceSize.width: 14
        sourceSize.height: 14
        source: "qrc:/qt/qml/FluxBar/assets/icons/right.svg"
        opacity: control.enabled ? 0.8 : 0.35
    }
    background: Rectangle {
        radius: 8
        color: control.highlighted || control.down
               ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, control.down ? 0.24 : 0.14)
               : control.checked ? Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.07) : "transparent"
        Behavior on color { ColorAnimation { duration: theme.duration(120) } }
    }
}

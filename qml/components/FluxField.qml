import QtQuick
import QtQuick.Controls
TextField {
    id: control
    property string tooltipText: control.placeholderText
    FluxTooltip {anchorItem:control;wanted:control.hovered;text:control.tooltipText}
    implicitHeight: 40; leftPadding: 12; rightPadding: 12
    color: theme.foreground; placeholderTextColor: theme.muted; selectionColor: theme.accent; selectedTextColor:"#17251e"; font.pixelSize:13
    background: Rectangle {radius:10;color:"#252831";border.color:control.activeFocus?theme.accent:"#424750"}
}

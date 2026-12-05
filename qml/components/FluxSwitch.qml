import QtQuick
import QtQuick.Controls
Switch {
    id: control
    property string tooltipText: control.text || control.Accessible.name
    FluxTooltip {anchorItem:control;wanted:control.hovered;text:control.tooltipText}
    implicitHeight:Math.max(38,contentItem.implicitHeight+8); spacing: 12
    indicator: Rectangle { x: control.leftPadding; y: (control.height-height)/2; width: 40; height: 22; radius: 11; color: control.checked ? theme.accent : "#444952"; opacity: control.enabled ? 1 : 0.4; Behavior on color { ColorAnimation { duration: theme.duration(150) } }
        Rectangle { x: control.checked ? 21 : 3; y: 3; width: 16; height: 16; radius: 8; color: control.checked ? "#17291f" : "#e1e5ea"; Behavior on x { NumberAnimation { duration: theme.duration(150); easing.type: Easing.OutCubic } } }
    }
    contentItem: Text { text: control.text; font.pixelSize: theme.tokens.body; color: control.enabled ? theme.foreground : theme.muted; verticalAlignment: Text.AlignVCenter; leftPadding: 52; wrapMode: Text.WordWrap }
}

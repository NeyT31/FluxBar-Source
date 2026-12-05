import QtQuick
import QtQuick.Controls
Slider {
    id: control
    property string tooltipText: Math.round(control.value).toString()
    FluxTooltip {anchorItem:control;wanted:control.hovered;text:control.tooltipText}
    implicitHeight: 28
    background: Rectangle { x: control.leftPadding; y: (control.height-height)/2; implicitHeight: 4; width: control.availableWidth; height: 4; radius: 2; color: "#444952"
        Rectangle { width: control.visualPosition*parent.width; height: 4; radius: 2; color: theme.accent }
    }
    handle: Rectangle { x: control.leftPadding+control.visualPosition*(control.availableWidth-width); y: (control.height-height)/2; width: 16; height: 16; radius: 8; color: control.pressed ? "#b6f4d8" : theme.accent; border.width: 3; border.color: "#1c2027" }
}

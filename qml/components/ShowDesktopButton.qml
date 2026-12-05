import QtQuick
import QtQuick.Controls
AbstractButton {
    id:button;objectName:"showDesktopButton";hoverEnabled:true
    Accessible.name:settings.language==="ru"?"Показать рабочий стол":"Show desktop"
    onClicked:windowManager.showDesktop()
    background:Rectangle {color:Qt.rgba(theme.accent.r,theme.accent.g,theme.accent.b,button.hovered?0.13:0);Behavior on color {ColorAnimation {duration:theme.motionDuration("Hover")}}}
    contentItem:Item {Rectangle {anchors.centerIn:parent;width:button.hovered?3:2;height:parent.height*0.55;radius:2;color:button.hovered?theme.accent:theme.muted;opacity:button.hovered?1:0.35;scale:button.down?0.84:1;SpringBehavior on scale {}}}
    FluxTooltip {anchorItem:button;wanted:button.hovered&&!button.down;text:button.Accessible.name}
}

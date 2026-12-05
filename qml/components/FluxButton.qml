import QtQuick
import QtQuick.Controls
Button {
    id: control
    property string tooltipText: control.text
    FluxTooltip {anchorItem:control;wanted:control.hovered;text:control.tooltipText}
    property bool accent: false
    implicitHeight: 38; leftPadding: 14; rightPadding: 14
    font.pixelSize: theme.tokens.body
    hoverEnabled: true
    scale: down ? 0.98 : 1
    SpringBehavior on scale {}
    contentItem: Text { text: control.text; textFormat:Text.PlainText; color: !control.enabled ? "#72777f" : control.accent ? "#15251e" : theme.foreground; font: control.font; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
    background:FluxGlassSurface {radius:12;tint:control.accent?theme.accent:theme.raised;emphasis:control.hovered?1:0;opacity:control.enabled?1:0.5}
}

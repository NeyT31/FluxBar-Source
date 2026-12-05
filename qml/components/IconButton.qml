import QtQuick
import QtQuick.Controls
AbstractButton {
    id: button
    property string glyph: "settings"
    property string tooltipText: Accessible.name || ({close:settings.language==="ru"?"Закрыть":"Close",settings:settings.language==="ru"?"Настройки":"Settings",pin:settings.language==="ru"?"Закрепить":"Pin"})[glyph] || glyph
    FluxTooltip {anchorItem:button;wanted:button.hovered&&!button.down;text:button.tooltipText}
    implicitWidth: 34; implicitHeight: 34
    hoverEnabled: true
    scale: down ? 0.91 : 1
    SpringBehavior on scale {}
    background:FluxGlassSurface {radius:11;tint:theme.raised;opacity:button.down?1:button.hovered?0.8:0;emphasis:button.hovered?1:0;Behavior on opacity {NumberAnimation {duration:theme.motionDuration("Hover")}}}
    contentItem: Image { source: "qrc:/qt/qml/FluxBar/assets/icons/" + button.glyph + ".svg"; sourceSize.width: 18; sourceSize.height: 18; fillMode: Image.Pad }
}

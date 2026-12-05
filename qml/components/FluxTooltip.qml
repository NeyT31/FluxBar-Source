import QtQuick
Window {
    id:tip
    objectName:"fluxTooltip"
    property Item anchorItem
    property bool wanted:false
    property string text:""
    property string heading:""
    property Component extraContent:null
    property bool effectiveWanted:wanted&&anchorItem&&anchorItem.visible&&anchorItem.Window.window&&anchorItem.Window.window.visible&&(text.length>0||heading.length>0||extraContent!==null)
    property bool showing:false
    visible:false;color:"transparent"
    flags:Qt.ToolTip|Qt.FramelessWindowHint|Qt.WindowStaysOnTopHint|Qt.WindowDoesNotAcceptFocus|Qt.WindowTransparentForInput
    transientParent:anchorItem?anchorItem.Window.window:null
    TextMetrics {id:bodyMetrics;text:tip.text;font.pixelSize:12}
    TextMetrics {id:headerMetrics;text:tip.heading;font.pixelSize:12;font.weight:Font.DemiBold}
    width:Math.min(340,Math.max(90,Math.ceil(Math.max(bodyMetrics.advanceWidth,headerMetrics.advanceWidth))+24))
    height:Math.min(400,12+(header.visible?header.height+5:0)+body.height+(extra.active?extra.height+6:0)+12)
    function position() {if(typeof panelController!=="undefined"&&anchorItem) {let p=panelController.tooltipPosition(anchorItem,width,height);x=p.x;y=p.y}}
    function closeTip() {delay.stop();showing=false;closeDelay.restart()}
    onEffectiveWantedChanged:{if(effectiveWanted) {closeDelay.stop();delay.restart()} else closeTip()}
    onWidthChanged:if(visible) position()
    onHeightChanged:if(visible) position()
    Connections {target:tip.anchorItem?tip.anchorItem.Window.window:null;function onXChanged() {if(tip.visible) tip.position()} function onYChanged() {if(tip.visible) tip.position()}}
    Timer {id:delay;interval:400;onTriggered:if(tip.effectiveWanted) {tip.position();tip.visible=true;tip.showing=true}}
    Timer {id:closeDelay;interval:150;onTriggered:tip.visible=false}
    opacity:showing?1:0
    Behavior on opacity {NumberAnimation {duration:theme.duration(150);easing.type:Easing.OutCubic}}
    FluxGlassSurface {anchors.fill:parent;radius:10;tint:theme.surface
        Column {anchors.fill:parent;anchors.margins:12;spacing:5
            Text {id:header;visible:text.length>0;text:tip.heading;color:theme.accent;font.pixelSize:12;font.weight:Font.DemiBold;wrapMode:Text.Wrap;width:parent.width;textFormat:Text.PlainText}
            Text {id:body;objectName:"tooltipBody";maximumLineCount:12;elide:Text.ElideRight;text:tip.text;color:theme.foreground;font.pixelSize:12;wrapMode:Text.Wrap;width:parent.width;textFormat:Text.PlainText}
            Loader {id:extra;active:tip.extraContent!==null;sourceComponent:tip.extraContent;width:parent.width}
        }
    }
}

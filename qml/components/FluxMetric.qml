import QtQuick
import QtQuick.Controls
Column {
    property string label:""
    property string value:"—"
    property string caption:""
    property color valueColor:theme.foreground
    spacing:6
    Label {text:parent.label;color:theme.muted;font.pixelSize:theme.tokens.caption}
    Label {text:parent.value;color:parent.valueColor;font.pixelSize:theme.tokens.display;font.weight:Font.DemiBold}
    Label {visible:text.length>0;text:parent.caption;color:theme.muted;font.pixelSize:theme.tokens.caption;wrapMode:Text.WordWrap;width:parent.width}
}


import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Rectangle {
    id:tile
    property string heading:""
    property string value:""
    property string detail:""
    property string glyph:""
    property color accent:theme.accent
    property bool actionable:false
    signal activated()
    implicitHeight:104
    radius:16;color:Qt.rgba(theme.raised.r,theme.raised.g,theme.raised.b,hover.hovered&&actionable?0.9:0.6)
    Behavior on color {ColorAnimation {duration:theme.motionDuration("Hover")}}
    ColumnLayout {anchors.fill:parent;anchors.margins:12;spacing:5
        RowLayout {Layout.fillWidth:true;spacing:6
            Image {source:tile.glyph?"qrc:/qt/qml/FluxBar/assets/icons/"+tile.glyph+".svg":"";visible:tile.glyph.length>0;Layout.preferredWidth:14;Layout.preferredHeight:14;opacity:0.7}
            Label {text:tile.heading;font.pixelSize:11;color:theme.muted;Layout.fillWidth:true;elide:Text.ElideRight}
        }
        Label {text:tile.value;textFormat:Text.PlainText;font.pixelSize:20;font.weight:Font.DemiBold;color:tile.accent;Layout.fillWidth:true;elide:Text.ElideRight}
        Label {text:tile.detail;textFormat:Text.PlainText;font.pixelSize:10;color:theme.muted;Layout.fillWidth:true;Layout.fillHeight:true;wrapMode:Text.WordWrap;maximumLineCount:2;elide:Text.ElideRight}
    }
    HoverHandler {id:hover}
    TapHandler {enabled:tile.actionable;onTapped:tile.activated()}
    Accessible.role:tile.actionable?Accessible.Button:Accessible.StaticText
    Accessible.name:heading+" · "+value+" · "+detail
    Accessible.onPressAction:if(tile.actionable)tile.activated()
}

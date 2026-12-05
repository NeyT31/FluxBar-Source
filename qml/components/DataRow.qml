import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Item {
    id:row;property string label:"";property string value:"—"
    implicitHeight:Math.max(key.implicitHeight,val.implicitHeight)+20
    FluxGlassSurface {anchors.fill:parent;radius:13;tint:theme.raised;interactive:false}
    RowLayout {anchors.fill:parent;anchors.margins:10;spacing:12
        Label {id:key;text:row.label;color:theme.muted;font.pixelSize:theme.tokens.caption;Layout.fillWidth:true;wrapMode:Text.WordWrap}
        Label {id:val;text:row.value;color:theme.foreground;font.pixelSize:theme.tokens.body;Layout.maximumWidth:parent.width*0.6;wrapMode:Text.WordWrap;horizontalAlignment:Text.AlignRight}
    }
}

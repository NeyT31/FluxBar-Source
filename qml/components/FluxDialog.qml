import QtQuick
import QtQuick.Controls
Dialog {
    id: dialog
    padding:20
    palette.windowText:theme.foreground;palette.text:theme.foreground
    background:Rectangle {radius:18;color:"#24272e";border.color:"#454b56"}
    header:Label {text:dialog.title;color:theme.foreground;font.pixelSize:18;font.weight:Font.DemiBold;padding:20;wrapMode:Text.WordWrap}
}

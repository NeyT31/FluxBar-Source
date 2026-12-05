import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"
FluxPopup {
    id:win;objectName:"overflowWindow"
    property var entries:[]
    property bool applications:false
    property bool ru:settings.language==="ru"
    signal widgetRequested(string id,string instanceId)
    width:Math.min(430,panelController.availableWidth-16);height:Math.min(panelController.availableHeight,Math.max(150,Math.min(520,entries.length*64+74)))
    visible:false;color:"transparent";flags:Qt.Tool|Qt.FramelessWindowHint|Qt.WindowStaysOnTopHint
    FluxGlassSurface {anchors.fill:parent;radius:22;tint:theme.surface
        ColumnLayout {anchors.fill:parent;anchors.margins:14;spacing:10
            RowLayout {Label {text:win.applications?(win.ru?"Другие приложения":"More applications"):(win.ru?"Другие виджеты":"More widgets");color:theme.foreground;font.pixelSize:17;Layout.fillWidth:true} IconButton {glyph:"close";onClicked:win.dismiss()}}
            ListView {Layout.fillWidth:true;Layout.fillHeight:true;clip:true;model:win.entries;spacing:4;ScrollBar.vertical:ScrollBar {}
                delegate:Rectangle {id:entry;required property var modelData;width:ListView.view.width;height:Math.max(52,titleLabel.implicitHeight+16);radius:10;color:hover.hovered?"#363d45":"#292f36"
                    HoverHandler {id:hover}
                    RowLayout {anchors.fill:parent;anchors.margins:8;spacing:10
                        Loader {active:win.applications;visible:active;Layout.preferredWidth:40;Layout.preferredHeight:38;sourceComponent:Component {AppButton {modelData:entry.modelData}}}
                        Label {id:titleLabel;Layout.fillWidth:true;wrapMode:Text.WordWrap;color:theme.foreground;textFormat:Text.PlainText;text:entry.modelData.name||entry.modelData.id}
                        IconButton {glyph:"next";Accessible.name:win.ru?"Открыть":"Open";onClicked:{if(win.applications) windowManager.trigger(entry.modelData.key);else win.widgetRequested(entry.modelData.id,entry.modelData.instanceId);win.dismiss()}}
                    }
                }
            }
        }
    }
    onActiveChanged:if(!active&&visible) hide()
}

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
Window {
    id:toolbar
    objectName:"widgetEditToolbar"
    property bool ru:settings.language==="ru"
    signal addRequested()
    signal studioRequested()
    readonly property var history:typeof configurationHistory!=="undefined"?configurationHistory:widgetManager.engine
    color:"transparent";flags:Qt.Tool|Qt.FramelessWindowHint|Qt.WindowStaysOnTopHint|Qt.WindowDoesNotAcceptFocus
    visible:widgetManager.engine.editMode
    width:Math.min(520,panelController.availableWidth-16);height:56
    function place(){let p=panelController.popupPosition(width,height);x=p.x;y=p.y}
    onVisibleChanged:if(visible)place()
    Connections {target:panelController;function onMonitorsChanged(){toolbar.place()}}
    FluxGlassSurface {anchors.fill:parent;radius:18;tint:theme.surface
        RowLayout {anchors.fill:parent;anchors.margins:9;spacing:6
            Label {text:toolbar.ru?"Редактирование":"Editing";color:theme.muted;font.pixelSize:11;visible:toolbar.width>400}
            FluxButton {text:toolbar.ru?"Добавить":"Add";onClicked:toolbar.addRequested();Layout.fillWidth:true}
            IconButton {glyph:"left";enabled:toolbar.history.canUndo;Accessible.name:toolbar.ru?"Отменить":"Undo";onClicked:toolbar.history.undo()}
            IconButton {glyph:"right";enabled:toolbar.history.canRedo;Accessible.name:toolbar.ru?"Повторить":"Redo";onClicked:toolbar.history.redo()}
            FluxButton {text:"Studio";onClicked:toolbar.studioRequested();visible:toolbar.width>400}
            FluxButton {text:toolbar.ru?"Готово":"Done";accent:true;onClicked:widgetManager.engine.editMode=false;Layout.fillWidth:true}
        }
    }
}

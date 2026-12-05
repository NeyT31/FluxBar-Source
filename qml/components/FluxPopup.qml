import QtQuick
import QtQuick.Controls
ApplicationWindow {
    id:popup
    property bool revealing:false
    function dismiss(){revealing=false;closeTimer.restart()}
    onVisibleChanged:{if(visible){closeTimer.stop();revealing=true}else revealing=false}
    opacity:revealing?1:0
    Behavior on opacity {NumberAnimation {duration:theme.motionDuration(popup.revealing?"Enter":"Exit")}}
    Timer {id:closeTimer;interval:Math.max(1,theme.motionDuration("Exit"));onTriggered:popup.visible=false}
}

import QtQuick
Item {
    id:material
    property int mode:settings.visual.panelMaterial
    property bool desktop:typeof windowManager!=="undefined"?windowManager.desktop:true
    property bool stableDesktop:desktop
    property bool maximized:typeof windowManager!=="undefined"?windowManager.maximized:false
    property bool stableMaximized:maximized
    property real opacityScale:settings.visual.panelOpacity
    property real alpha:(mode===3?0.99:mode===1?settings.visual.desktopOpacity:mode===2?settings.visual.appOpacity:stableDesktop&&!stableMaximized?settings.visual.desktopOpacity:settings.visual.appOpacity)*opacityScale
    property color color:Qt.rgba(mode===3?0.055:theme.surface.r,mode===3?0.064:theme.surface.g,mode===3?0.075:theme.surface.b,alpha)
    onDesktopChanged:stabilize.restart()
    onMaximizedChanged:stabilize.restart()
    Timer {id:stabilize;interval:240;onTriggered:{material.stableDesktop=material.desktop;material.stableMaximized=material.maximized}}
    Behavior on alpha {NumberAnimation {duration:theme.duration(250)}}
}

import QtQuick
Item {
    id:glass
    property real radius:theme.radius
    property color tint:theme.surface
    property real emphasis:0
    property color accent:theme.accent
    property bool interactive:true
    property bool surfaceVisible:true
    property real inset:3
    property bool edgeAttached:false
    property bool topBorderOnly:false
    property real borderStrength:1
    property real shadowStrength:1
    Rectangle {visible:glass.surfaceVisible&&!glass.topBorderOnly;anchors.fill:parent;anchors.margins:glass.inset>0?1:0;radius:glass.radius+1;color:Qt.rgba(0,0,0,theme.shadow*0.32*glass.shadowStrength)}
    Rectangle {visible:glass.surfaceVisible;anchors.fill:parent;anchors.margins:glass.inset;radius:glass.radius;topLeftRadius:glass.edgeAttached?0:radius;topRightRadius:glass.edgeAttached?0:radius;color:glass.tint;border.width:glass.edgeAttached||glass.topBorderOnly?0:1;border.color:Qt.rgba(theme.border.r,theme.border.g,theme.border.b,theme.border.a*glass.borderStrength)
        gradient:Gradient {
            GradientStop {position:0;color:Qt.tint(glass.tint,Qt.rgba(0.8,0.92,1,theme.quality===2?0.025:0.09))}
            GradientStop {position:0.48;color:glass.tint}
            GradientStop {position:1;color:Qt.tint(glass.tint,Qt.rgba(0,0,0,0.12))}
        }
    }
    Rectangle {visible:glass.surfaceVisible&&glass.topBorderOnly;anchors.top:parent.top;anchors.topMargin:glass.inset;anchors.left:parent.left;anchors.right:parent.right;anchors.leftMargin:glass.inset;anchors.rightMargin:glass.inset;height:1;color:Qt.rgba(theme.border.r,theme.border.g,theme.border.b,theme.border.a*glass.borderStrength)}
    Rectangle {visible:glass.surfaceVisible&&theme.quality<2&&!glass.edgeAttached&&!glass.topBorderOnly;anchors.top:parent.top;anchors.topMargin:glass.inset+1;anchors.left:parent.left;anchors.right:parent.right;anchors.leftMargin:glass.radius;anchors.rightMargin:glass.radius;height:1;color:Qt.rgba(0.86,0.96,1,0.18*theme.highlight*glass.borderStrength)}
    Rectangle {visible:glass.surfaceVisible&&theme.quality===0&&!glass.edgeAttached&&!glass.topBorderOnly;anchors.fill:parent;anchors.margins:glass.inset+2;radius:Math.max(2,glass.radius-3);color:"transparent";border.color:Qt.rgba(1,1,1,0.035)}
    Rectangle {width:Math.min(110,Math.max(0,glass.width-10));height:Math.min(64,Math.max(0,glass.height-10));y:Math.max(5,Math.min(glass.height-height-5,hover.point.position.y-height/2));radius:Math.min(glass.radius,height/2);x:Math.max(5,Math.min(glass.width-width-5,hover.point.position.x-width/2));color:Qt.rgba(glass.accent.r,glass.accent.g,glass.accent.b,0.08*theme.highlight);opacity:(hover.hovered?1:glass.emphasis);Behavior on opacity {NumberAnimation {duration:theme.motionDuration("Hover")}}}
    HoverHandler {id:hover;enabled:glass.interactive&&theme.quality<2}
}

import QtQuick
Rectangle {
    id:control
    property real value:0
    implicitWidth:160;implicitHeight:6;radius:3;color:"#343c45";clip:true
    Rectangle {height:parent.height;width:parent.width*Math.max(0,Math.min(1,control.value));radius:3;color:theme.accent
        Behavior on width {NumberAnimation {duration:theme.duration(200);easing.type:Easing.OutCubic}}
    }
}

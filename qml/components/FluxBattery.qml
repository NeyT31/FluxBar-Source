import QtQuick
Item {
    id:battery
    property real value:-1
    property bool charging:false
    property bool ready:false
    property color ink:value>=0&&value<=15?theme.warning:charging?theme.accent:theme.foreground
    implicitWidth:44;implicitHeight:28
    Component.onCompleted:ready=true
    onChargingChanged:if(ready&&charging&&theme.animations&&visible&&Window.window&&Window.window.visible)pulse.restart()
    SequentialAnimation {id:pulse;NumberAnimation {target:battery;property:"opacity";to:0.45;duration:theme.duration(150)} NumberAnimation {target:battery;property:"opacity";to:1;duration:theme.duration(220)}}
    Rectangle {id:frame;x:0;anchors.verticalCenter:parent.verticalCenter;width:parent.width*0.85;height:parent.height*0.57;radius:Math.max(2,height*0.22);color:"transparent";border.color:battery.ink;border.width:1.3}
    Rectangle {x:frame.width+1;anchors.verticalCenter:parent.verticalCenter;width:Math.max(1,parent.width*0.09);height:frame.height*0.4;radius:1;color:battery.ink}
    Rectangle {visible:battery.value>=0;x:2;y:frame.y+2;width:Math.max(0,(frame.width-4)*Math.max(0,Math.min(1,battery.value/100)));height:Math.max(1,frame.height-4);radius:1;color:battery.ink;opacity:0.8;Behavior on width {NumberAnimation {duration:theme.duration(250)}}}
    Canvas {id:bolt;anchors.fill:parent;visible:battery.charging;onVisibleChanged:requestPaint();onWidthChanged:requestPaint();onHeightChanged:requestPaint();Connections {target:theme;function onChanged(){bolt.requestPaint()}}
        onPaint:{let c=getContext("2d");c.reset();if(!battery.charging)return;c.scale(width/24,height/24);c.strokeStyle=theme.accent;c.lineWidth=1.7;c.lineJoin="round";c.beginPath();c.moveTo(14,2);c.lineTo(8,12);c.lineTo(14,12);c.lineTo(10,22);c.stroke()}
    }
}

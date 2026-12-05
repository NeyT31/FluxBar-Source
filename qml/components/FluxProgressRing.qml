import QtQuick
Item {
    id:ring;property real value:-1;property color color:theme.accent;implicitWidth:116;implicitHeight:116
    property real displayed:value
    Behavior on displayed {NumberAnimation {duration:theme.duration(320)}}
    onDisplayedChanged:paint.requestPaint()
    onColorChanged:paint.requestPaint()
    Canvas {id:paint;anchors.fill:parent;onPaint:{let c=getContext("2d");c.reset();let r=Math.min(width,height)/2-7;c.lineWidth=6;c.lineCap="round";c.strokeStyle=theme.border;c.beginPath();c.arc(width/2,height/2,r,0,Math.PI*2);c.stroke();if(ring.displayed>=0){c.strokeStyle=ring.color;c.beginPath();c.arc(width/2,height/2,r,-Math.PI/2,-Math.PI/2+Math.min(1,ring.displayed)*Math.PI*2);c.stroke()}}}
    Text {anchors.centerIn:parent;text:ring.value>=0?Math.round(ring.value*100)+"%":"—";color:theme.foreground;font.pixelSize:23;font.weight:Font.DemiBold}
}

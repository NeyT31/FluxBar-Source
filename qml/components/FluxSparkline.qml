import QtQuick
Canvas {
    id:chart;property var values:[];property color lineColor:theme.accent
    implicitHeight:78;onValuesChanged:requestPaint();onWidthChanged:requestPaint();onHeightChanged:requestPaint()
    Connections {target:theme;function onChanged(){chart.requestPaint()}}
    onPaint:{let c=getContext("2d");c.reset();let good=values.filter(v=>typeof v==="number"&&v>=0);if(good.length<2)return;let max=Math.max(1,...good);c.strokeStyle=lineColor;c.lineWidth=2;c.lineJoin="round";c.beginPath();let open=false;for(let i=0;i<values.length;++i){let v=values[i];if(v<0){open=false;continue};let x=2+i*(width-4)/Math.max(1,values.length-1),y=height-3-v/max*(height-8);if(open)c.lineTo(x,y);else c.moveTo(x,y);open=true}c.stroke()}
}

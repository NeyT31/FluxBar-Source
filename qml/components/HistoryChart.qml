import QtQuick
Canvas {
    id: chart
    property var values: []
    onValuesChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    Connections { target: theme; function onChanged() { chart.requestPaint() } }
    onPaint: {
        let ctx = getContext("2d"); ctx.reset()
        ctx.strokeStyle = "#34373e"; ctx.lineWidth = 1
        for (let i=0; i<=4; i++) { let y=4+(height-8)*i/4; ctx.beginPath(); ctx.moveTo(0,y); ctx.lineTo(width,y); ctx.stroke() }
        if (values.length < 2) return
        let step=width/(values.length-1); let start=0
        ctx.beginPath(); ctx.moveTo(start,height-4)
        for(let i=0; i<values.length; i++) ctx.lineTo(start+i*step,4+(height-8)*(1-values[i]/100))
        ctx.lineTo(width,height-4); ctx.closePath(); ctx.fillStyle="#2090e4c1"; ctx.fill()
        ctx.beginPath()
        for(let i=0; i<values.length; i++) { let x=start+i*step, y=4+(height-8)*(1-values[i]/100); if(i===0) ctx.moveTo(x,y); else ctx.lineTo(x,y) }
        ctx.strokeStyle=theme.accent; ctx.lineWidth=2; ctx.stroke()
    }
}


import QtQuick
import QtQuick.Controls
FluxGlassSurface {
 id:preview;implicitHeight:170;radius:22;property bool engaged:false
 property color groupTint:settings.visual.panelMode===0?theme.surface:Qt.rgba(theme.surface.r,theme.surface.g,theme.surface.b,settings.visual.groupStrength)
 Text {x:18;y:14;text:settings.language==="ru"?"ЖИВОЙ ПРЕДПРОСМОТР":"LIVE PREVIEW";color:theme.muted;font.pixelSize:10;font.letterSpacing:1.4}
 FluxGlassSurface {anchors.horizontalCenter:parent.horizontalCenter;y:38;width:142;height:34;radius:16;edgeAttached:settings.visual.islandAttached
  Text {anchors.centerIn:parent;text:clockService.time||"—";color:theme.foreground;font.pixelSize:18;font.weight:Font.DemiBold}
 }
 FluxGlassSurface {anchors.left:parent.left;anchors.right:parent.right;y:106;height:50;visible:settings.visual.panelMode!==0;inset:0;radius:0;tint:previewMaterial.color;interactive:false}
 AdaptiveMaterial {id:previewMaterial}
 FluxGlassSurface {x:14;y:110;width:parent.width*0.23;height:42;surfaceVisible:settings.visual.panelMode!==2;tint:preview.groupTint;borderStrength:settings.visual.panelMode===0?1:0.25
  Image {anchors.centerIn:parent;source:"qrc:/qt/qml/FluxBar/assets/icons/network.svg";width:19;height:19}
 }
 FluxGlassSurface {anchors.horizontalCenter:parent.horizontalCenter;y:110;width:parent.width*0.22;height:42;surfaceVisible:settings.visual.panelMode!==2;tint:preview.groupTint;borderStrength:settings.visual.panelMode===0?1:0.25
  FluxButton {anchors.centerIn:parent;implicitWidth:48;text:"F";accent:true;scale:preview.engaged?1.08:1;SpringBehavior on scale {} onClicked:preview.engaged=!preview.engaged}
 }
 FluxGlassSurface {anchors.right:parent.right;anchors.rightMargin:14;y:110;width:parent.width*0.29;height:42;surfaceVisible:settings.visual.panelMode!==2;tint:preview.groupTint;borderStrength:settings.visual.panelMode===0?1:0.25
  Text {anchors.centerIn:parent;text:"CPU  "+(hardware.cpuState==="ready"?Math.round(hardware.cpu)+"%":"—");color:theme.foreground;font.pixelSize:12}
 }
}


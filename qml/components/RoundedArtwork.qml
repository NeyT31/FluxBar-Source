import QtQuick
import QtQuick.Effects
Item {
    id:art
    property url source
    property real radius:8
    property real reveal:1
    onSourceChanged:if(fadeIn){reveal=0.65;fadeIn.restart()}
    NumberAnimation {id:fadeIn;target:art;property:"reveal";to:1;duration:theme.motionDuration("Enter")}
    Rectangle {anchors.fill:parent;radius:art.radius;color:theme.raised}
    Image {id:image;anchors.fill:parent;source:art.source;fillMode:Image.PreserveAspectCrop;visible:false;sourceSize.width:Math.round(art.width*Screen.devicePixelRatio);sourceSize.height:Math.round(art.height*Screen.devicePixelRatio)}
    Rectangle {id:mask;anchors.fill:parent;radius:art.radius;visible:false;layer.enabled:true;layer.smooth:true;color:"white"}
    MultiEffect {anchors.fill:parent;source:image;maskEnabled:true;maskSource:mask;visible:image.status===Image.Ready}
    Image {anchors.centerIn:parent;visible:image.status!==Image.Ready;source:"qrc:/qt/qml/FluxBar/assets/icons/music.svg";width:Math.min(24,art.width*0.6);height:width}
    opacity:(image.status===Image.Loading?0.65:1)*reveal
}

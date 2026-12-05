import QtQuick
FluxGlassSurface {
    id:card
    radius:22
    property int padding:theme.tokens.padding
    property real contentWidth:Math.max(0,width-padding*2)
    default property alias contentData:body.data
    implicitHeight:180
    Item {id:body;x:card.padding;y:card.padding;width:card.contentWidth;height:Math.max(0,card.height-card.padding*2)}
}


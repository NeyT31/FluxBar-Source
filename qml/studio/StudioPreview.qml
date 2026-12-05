import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"
import "../components/WidgetValues.js" as Values
import "../components/IslandValues.js" as AmbientValues

Item {
    id:preview
    objectName:"studioPreview"
    property string selectedInstanceId:""
    property string focusZone:""
    readonly property var engine:widgetManager.engine
    readonly property bool ru:settings.language==="ru"
    readonly property real sceneWidth:Math.max(640,panelController.availableWidth)
    readonly property real sceneHeight:Math.max(1,panelController.availableHeight)
    readonly property real scaleFactor:Math.max(0,Math.min(width/sceneWidth,height/sceneHeight))
    readonly property var applications:typeof windowManager!=="undefined"?windowManager.applications:[]
    readonly property var plan:panelLayout.planWithCenter(sceneWidth-24,requests(widgetManager.leftWidgets),requests(widgetManager.centerWidgets),requests(widgetManager.rightWidgets),applications.length,settings.visual.spacing,settings.visual.trayEnabled?36:0)
    readonly property var desktopEntries:engine.instances.filter(w=>w.zone==="desktop"&&w.enabled)
    readonly property var launcherEntry:engine.instances.find(w=>w.typeId==="launcher"&&w.enabled)||({})
    signal selected(string instanceId)

    implicitWidth:720
    implicitHeight:360
    function requests(rows){return rows.map(w=>{const key=w.typeId||w.id,full=Values.primary(key,false,ru,w.settings),compact=Values.primary(key,true,ru,w.settings);return Object.assign({},w,{normalWidth:Math.max(Number(w.width)||72,panelLayout.textWidth(full)+41),compactWidth:Math.max(38,panelLayout.textWidth(compact)+41)})})}
    function choose(id){selectedInstanceId=id;selected(id)}
    function syncDesktop(){const rows=desktopEntries;for(let i=0;i<rows.length;++i){const id=rows[i].instanceId;let found=-1;for(let j=i;j<desktopModel.count;++j)if(desktopModel.get(j).instanceKey===id){found=j;break}if(found<0)desktopModel.insert(i,{instanceKey:id});else if(found!==i)desktopModel.move(found,i,1)}while(desktopModel.count>rows.length)desktopModel.remove(desktopModel.count-1)}
    onDesktopEntriesChanged:syncDesktop()
    Component.onCompleted:syncDesktop()
    ListModel {id:desktopModel}

    FluxGlassSurface {anchors.fill:parent;radius:22;inset:0;tint:theme.canvas;borderStrength:0.35;interactive:false;clip:true
        Rectangle {width:parent.width*0.8;height:width;radius:width/2;x:parent.width*0.35;y:-height*0.65;color:Qt.rgba(theme.accent.r,theme.accent.g,theme.accent.b,0.025);border.width:1;border.color:Qt.rgba(theme.accent.r,theme.accent.g,theme.accent.b,0.06)}
    }
    Item {
        id:scene
        x:(preview.width-preview.sceneWidth*preview.scaleFactor)/2
        y:(preview.height-preview.sceneHeight*preview.scaleFactor)/2
        width:preview.sceneWidth;height:preview.sceneHeight;scale:preview.scaleFactor;transformOrigin:Item.TopLeft
        Rectangle {anchors.fill:parent;radius:24;color:"transparent";border.width:1;border.color:Qt.rgba(1,1,1,0.025)}
        Repeater {model:desktopModel
            StudioInstanceTile {
                id:desktopTile
                required property string instanceKey
                entry:preview.engine.instances.find(w=>w.instanceId===instanceKey)||({})
                width:Math.max(38,Math.min(preview.sceneWidth,Number(entry.width)||320))
                height:Math.max(40,Math.min(preview.sceneHeight-70,Number(entry.height)||240))
                x:Math.max(0,Math.min(preview.sceneWidth-width,Number((entry.desktop||{}).x)||0))
                y:Math.max(0,Math.min(preview.sceneHeight-height,Number((entry.desktop||{}).y)||0))
                full:true;draggable:false;selected:preview.selectedInstanceId===instanceId
                onSelectedRequested:id=>preview.choose(id)
                MouseArea {
                    anchors.left:parent.left;anchors.right:parent.right;anchors.top:parent.top;height:32
                    cursorShape:(desktopTile.entry.desktop||{}).locked?Qt.ArrowCursor:Qt.SizeAllCursor
                    property real startX:0;property real startY:0;property real originX:0;property real originY:0
                    onPressed:mouse=>{const pos=mapToGlobal(mouse.x,mouse.y);startX=pos.x;startY=pos.y;originX=Number((desktopTile.entry.desktop||{}).x)||0;originY=Number((desktopTile.entry.desktop||{}).y)||0;if(!(desktopTile.entry.desktop||{}).locked)preview.engine.beginEditorChange(desktopTile.instanceId)}
                    onPositionChanged:mouse=>{if(pressed&&preview.engine.interactiveInstanceId===desktopTile.instanceId){const pos=mapToGlobal(mouse.x,mouse.y),options=Object.assign({},desktopTile.entry.desktop||{});let nx=originX+(pos.x-startX)/Math.max(0.01,preview.scaleFactor),ny=originY+(pos.y-startY)/Math.max(0.01,preview.scaleFactor);if(options.snap){nx=Math.round(nx/8)*8;ny=Math.round(ny/8)*8}options.x=Math.round(Math.max(0,Math.min(preview.sceneWidth-desktopTile.width,nx)));options.y=Math.round(Math.max(0,Math.min(preview.sceneHeight-desktopTile.height,ny)));preview.engine.previewInstance(desktopTile.instanceId,{desktop:options})}}
                    onReleased:{const id=desktopTile.instanceId;if(preview.engine.interactiveInstanceId===id)preview.engine.commitInteractiveChange();preview.choose(id)}
                    onCanceled:if(preview.engine.interactiveInstanceId===desktopTile.instanceId)preview.engine.cancelInteractiveChange()
                }
            }
        }
        FluxGlassSurface {
            id:island
            visible:settings.islandEnabled
            anchors.horizontalCenter:parent.horizontalCenter
            y:settings.islandTopMargin
            width:300*settings.islandSize/100;height:58*settings.islandSize/100
            radius:18;edgeAttached:settings.visual.islandAttached&&settings.islandTopMargin===0;inset:0;tint:theme.surface;interactive:false;borderStrength:0.3
            RowLayout {anchors.fill:parent;anchors.margins:12;spacing:10
                Image {source:"qrc:/qt/qml/FluxBar/assets/icons/"+AmbientValues.atmosphere(clockService.hour).icon+".svg";Layout.preferredWidth:22;Layout.preferredHeight:22;visible:!settings.islandMusic||mediaService.data.state!=="ready"}
                Label {text:settings.islandMusic&&mediaService.data.state==="ready"?mediaService.data.title:settings.islandClock?clockService.time:(preview.ru?"Островок":"Island");textFormat:Text.PlainText;font.pixelSize:settings.islandClock?22:14;font.weight:Font.DemiBold;color:theme.foreground;Layout.fillWidth:true;elide:Text.ElideRight;horizontalAlignment:Text.AlignHCenter}
                Label {text:settings.islandClock?clockService.shortDate:"";font.pixelSize:11;color:theme.muted}
            }
            Rectangle {anchors.bottom:parent.bottom;anchors.bottomMargin:2;anchors.horizontalCenter:parent.horizontalCenter;width:36;height:2;radius:1;color:theme.accent}
            MouseArea {anchors.fill:parent;onClicked:{const rows=preview.engine.instances.filter(w=>String(w.zone).startsWith("island.")&&w.enabled);if(rows.length)preview.choose(rows[0].instanceId)}}
        }
        Item {
            id:panel
            anchors.left:parent.left;anchors.right:parent.right;anchors.bottom:parent.bottom;anchors.margins:8;height:settings.panelHeight
            FluxGlassSurface {anchors.fill:parent;visible:settings.visual.panelMode!==0;radius:0;inset:0;topBorderOnly:true;tint:theme.surface;interactive:false}
            Row {x:4;anchors.verticalCenter:parent.verticalCenter;spacing:4
                Repeater {model:preview.plan.left.visible;StudioInstanceTile {required property var modelData;entry:modelData;minimal:true;width:modelData.allocatedWidth;selected:preview.selectedInstanceId===instanceId;onSelectedRequested:id=>preview.choose(id)}}
                Label {visible:!!preview.plan.left.more;text:"•••";color:theme.accent;anchors.verticalCenter:parent.verticalCenter;font.pixelSize:14}
            }
            Row {anchors.right:parent.right;anchors.rightMargin:4;anchors.verticalCenter:parent.verticalCenter;spacing:4
                Repeater {model:preview.plan.right.visible;StudioInstanceTile {required property var modelData;entry:modelData;minimal:true;width:modelData.allocatedWidth;selected:preview.selectedInstanceId===instanceId;onSelectedRequested:id=>preview.choose(id)}}
                Label {visible:!!preview.plan.right.more;text:"•••";color:theme.accent;anchors.verticalCenter:parent.verticalCenter;font.pixelSize:14}
                Image {source:"qrc:/qt/qml/FluxBar/assets/icons/settings.svg";width:24;height:24;anchors.verticalCenter:parent.verticalCenter}
            }
            Item {
                id:center
                anchors.centerIn:parent;width:preview.plan.centerWidth;height:parent.height
                Rectangle {objectName:"studioPreviewStart";visible:!!preview.launcherEntry.instanceId;anchors.centerIn:parent;width:44;height:40;radius:12;color:theme.accent;Image {anchors.centerIn:parent;source:"qrc:/qt/qml/FluxBar/assets/icons/start.svg";width:24;height:24} MouseArea {anchors.fill:parent;onClicked:preview.choose(preview.launcherEntry.instanceId)}}
                Row {anchors.right:parent.horizontalCenter;anchors.rightMargin:28;anchors.verticalCenter:parent.verticalCenter;spacing:settings.visual.spacing
                    Repeater {model:preview.applications.slice(0,preview.plan.leftApps);delegate:appPreview}
                }
                Row {anchors.left:parent.horizontalCenter;anchors.leftMargin:28;anchors.verticalCenter:parent.verticalCenter;spacing:settings.visual.spacing
                    Repeater {model:preview.applications.slice(preview.plan.leftApps,preview.plan.leftApps+preview.plan.rightApps);delegate:appPreview}
                }
                Item {id:appFrame;anchors.centerIn:parent;width:preview.plan.centerAppWidth;height:parent.height}
                Row {anchors.right:appFrame.left;anchors.rightMargin:6;anchors.verticalCenter:parent.verticalCenter;spacing:4
                    Repeater {model:preview.plan.centerLeftWidgets;StudioInstanceTile {required property var modelData;entry:modelData;minimal:true;width:modelData.allocatedWidth;selected:preview.selectedInstanceId===instanceId;onSelectedRequested:id=>preview.choose(id)}}
                }
                Row {anchors.left:appFrame.right;anchors.leftMargin:6;anchors.verticalCenter:parent.verticalCenter;spacing:4
                    Repeater {model:preview.plan.centerRightWidgets;StudioInstanceTile {required property var modelData;entry:modelData;minimal:true;width:modelData.allocatedWidth;selected:preview.selectedInstanceId===instanceId;onSelectedRequested:id=>preview.choose(id)}}
                    Label {visible:!!preview.plan.centerWidgetMore;text:"•••";color:theme.accent;anchors.verticalCenter:parent.verticalCenter}
                }
            }
        }
    }
    Component {id:appPreview
        Item {required property var modelData;width:40;height:40
            Image {anchors.centerIn:parent;width:24;height:24;sourceSize.width:32;sourceSize.height:32;source:modelData.running?"image://windowicon/"+modelData.iconHandle:"image://appicon/"+encodeURIComponent(modelData.path||"")}
            Rectangle {anchors.bottom:parent.bottom;anchors.horizontalCenter:parent.horizontalCenter;width:modelData.active?16:5;height:3;radius:1;color:modelData.active?theme.accent:theme.muted;visible:!!modelData.running}
        }
    }
}

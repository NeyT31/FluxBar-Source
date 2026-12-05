import QtQuick
import QtQuick.Controls
AbstractButton {
                    id: appButton
                    required property var modelData
                    property var dockItem:null
                    property real proximity:dockItem?dockItem.proximity(appKey):(hovered?1:0)
                    property real launchLift:0
                    SequentialAnimation {id:launchBounce;NumberAnimation {target:appButton;property:"launchLift";to:-2;duration:theme.motionDuration("Press")} SpringAnimation {target:appButton;property:"launchLift";to:0;spring:4;damping:0.22;epsilon:0.05}}
                    onHoveredChanged:if(dockItem){if(hovered)dockItem.hoverKey=appKey;else if(dockItem.hoverKey===appKey)dockItem.hoverKey=""}
                    property bool ru:settings.language==="ru"
                    property string appKey: modelData.key
                    width: 40; height: settings.panelHeight - 6; hoverEnabled: true
                    onClicked:{if(!modelData.running&&settings.visual.launchMotion&&theme.animations)launchBounce.restart();windowManager.trigger(appKey)}
                    scale: down ? 0.90 : 1
                    SpringBehavior on scale {}
                    background:FluxGlassSurface {radius:11;tint:appButton.modelData.active?Qt.rgba(theme.accent.r,theme.accent.g,theme.accent.b,0.2):theme.raised;opacity:appButton.modelData.active?1:appButton.proximity;emphasis:appButton.proximity;Behavior on opacity {NumberAnimation {duration:theme.duration(150)}}}
                    contentItem: Item {
                        Image {anchors.centerIn:parent;property real zoom:theme.animations?1+Math.max(0,Math.min(settings.visual.zoom-1,(appButton.height-3)/settings.iconSize-1))*appButton.proximity:1;scale:zoom;anchors.verticalCenterOffset:-Math.min(3,Math.max(0,(appButton.height-settings.iconSize*zoom)/2-1))*appButton.proximity+appButton.launchLift;SpringBehavior on scale {} SpringBehavior on anchors.verticalCenterOffset {} source:appButton.modelData.running?"image://windowicon/"+appButton.modelData.iconHandle:"image://appicon/"+encodeURIComponent(appButton.modelData.path);sourceSize.width:settings.iconSize;sourceSize.height:settings.iconSize;width:settings.iconSize;height:settings.iconSize;fillMode:Image.PreserveAspectFit}
                        Rectangle {anchors.bottom:parent.bottom;anchors.horizontalCenter:parent.horizontalCenter;height:appButton.modelData.minimized?2:3;width:appButton.modelData.active?17:5;radius:2;color:appButton.modelData.attention?theme.warning:appButton.modelData.active?theme.accent:theme.muted;opacity:appButton.modelData.running?1:0;Behavior on opacity {NumberAnimation {duration:theme.duration(160)}} Behavior on width {NumberAnimation {duration:theme.duration(180)}}}
                    }
                    FluxTooltip {anchorItem:appButton;wanted:appButton.hovered&&!dragger.active&&!appButton.down;heading:appButton.modelData.name;text:(appButton.ru?"Окон: ":"Windows: ")+appButton.modelData.windows.length+(windowManager.error.length?"\n"+windowManager.error:"")}
                    Accessible.name: modelData.name
                    Item { id: proxy; width: 40; height: appButton.height; Drag.hotSpot.x: width/2; Drag.hotSpot.y: height/2; Drag.source: appButton; Drag.keys: ["fluxbar-app"]
                        Rectangle { anchors.fill: parent; visible: dragger.active; radius: 9; color: "#8090e4c1" }
                    }
                    DragHandler { id: dragger; target: proxy; onActiveChanged: { if (active) proxy.Drag.active = true; else { proxy.Drag.drop(); proxy.Drag.active = false; proxy.x = 0; proxy.y = 0 } } }
                    DropArea { anchors.fill: parent; keys: ["fluxbar-app"]; onDropped: drop => { let from=drop.source.appKey, to=appButton.appKey; Qt.callLater(() => windowManager.moveApplication(from,to)) } }
                    TapHandler { acceptedButtons: Qt.RightButton; onTapped: appMenu.open() }
                    Menu {
                        id: appMenu
                        palette.window: "#292b30"; palette.base: "#292b30"; palette.text: theme.foreground; palette.buttonText: theme.foreground; palette.highlight: theme.accent; palette.highlightedText: "#17221d"
                        Instantiator {
                            model: appButton.modelData.windows
                            delegate: MenuItem { required property var modelData
                    property bool ru:settings.language==="ru"; text: modelData.title; onTriggered: windowManager.activateWindow(modelData.handle) }
                            onObjectAdded: (index, object) => appMenu.insertItem(index, object)
                            onObjectRemoved: (index, object) => appMenu.removeItem(object)
                        }
                        MenuSeparator { visible: appButton.modelData.running }
                        MenuItem { text: appButton.modelData.pinned ? (appButton.ru ? "Открепить" : "Unpin") : (appButton.ru ? "Закрепить" : "Pin"); enabled: appButton.modelData.path.length > 0; onTriggered: launcher.togglePin(appButton.modelData.path, appButton.modelData.name) }
                        MenuItem { text: appButton.ru ? "Запустить" : "Launch"; enabled: appButton.modelData.path.length > 0; onTriggered: launcher.launch(appButton.modelData.path) }
                        MenuItem { text: appButton.ru ? "Свернуть окна" : "Minimize windows"; enabled: appButton.modelData.running; onTriggered: appButton.modelData.windows.forEach(w => windowManager.minimizeWindow(w.handle)) }
                        MenuItem { text: appButton.ru ? "Закрыть окна" : "Close windows"; enabled: appButton.modelData.running; onTriggered: appButton.modelData.windows.forEach(w => windowManager.closeWindow(w.handle)) }
                    }
                }

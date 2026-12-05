import QtQuick
import QtQuick.Controls
import "components"
import "settings"
import "popups"
import "studio"
import "desktop"
import "components/WidgetValues.js" as Values
Window {
    id:bar;visible:!windowManager.fullscreen;title:"FluxBar";color:"transparent"
    flags:Qt.FramelessWindowHint|Qt.WindowStaysOnTopHint|Qt.Tool
    property bool ru:settings.language==="ru"
    property var widgetOverflow:[]
    property var desktopWindows:({})
    property real desktopWidth:settings.visual.showDesktop?settings.visual.desktopWidth:0
    property var layoutPlan:panelLayout.planWithCenter(Math.max(180,width-2*settings.visual.padding-2*desktopWidth),requests(widgetManager.leftWidgets),requests(widgetManager.centerWidgets),requests(widgetManager.rightWidgets),windowManager.applications.length,settings.visual.spacing,settings.visual.trayEnabled?36:0)
    property int overflowWidgetCount:layoutPlan.left.overflow.length+layoutPlan.right.overflow.length+(layoutPlan.centerOverflow||[]).length
    property int overflowAppCount:layoutPlan.hiddenApps
    property real startCenter:width/2
    property bool layoutHealthy:leftGroup.x+leftGroup.width<=centerDock.x-8 && centerDock.x+centerDock.width<=rightGroup.x-8
    function requests(list) {return list.map(w=>{let full=Values.primary(w.id,false,ru,w.settings,w.instanceId),small=Values.primary(w.id,true,ru,w.settings,w.instanceId),secondary=Values.secondary(w.id,ru,w.settings,w.instanceId);return Object.assign({},w,{normalWidth:Math.max(w.width,panelLayout.textWidth(full)+41,secondary.length?panelLayout.textWidth(secondary)+41:0),compactWidth:Math.max(38,panelLayout.textWidth(small)+41)})})}
    function openSettings() {settingsWindowController.open()}
    function openStudio() {if(typeof studioWindowController!=="undefined")studioWindowController.open()}
    function createStudio() {if(typeof studioWindowController!=="undefined"&&!studioWindowController.window)studioWindowController.attach(studioFactory.createObject(bar))}
    function createDesktopWidget(id){
        if(typeof desktopWidgetController==="undefined"||desktopWindows[id])return
        const window=desktopFactory.createObject(bar,{instanceId:id,controller:desktopWidgetController})
        if(!window)return
        desktopWindows[id]=window
        if(!desktopWidgetController.attach(id,window)){delete desktopWindows[id];window.destroy()}
    }
    function removeDesktopWidget(id){const window=desktopWindows[id];if(!window)return;delete desktopWindows[id];desktopWidgetController.detach(id);window.destroy()}
    function editDesktopWidget(id){openStudio();if(typeof studioWindowController!=="undefined"&&studioWindowController.window){const window=studioWindowController.window;window.openSection("desktop");window.selectInstance(id)}else editInstance(id)}
    function editInstance(id){settingsWindowController.open();if(settingsWindowController.window){settingsWindowController.window.selectedInstanceId=id;settingsWindowController.window.section=10}}
    function createSettings() {if(!settingsWindowController.window) settingsWindowController.attach(settingsFactory.createObject(bar))}
    function place(win) {let p=panelController.popupPosition(win.width,win.height);win.x=p.x;win.y=p.y}
    function openLauncher() {details.hide();overflow.hide();islandController.expanded=false;windowManager.openStartMenu()}
    function showDetails(kind) {showInstanceDetails(kind,"")}
    function showInstanceDetails(kind,instanceId) {details.instanceId=instanceId||"";details.kind=kind;place(details);details.show();details.raise();details.requestActivate()}
    function openOverflow(entries,applications) {widgetOverflow=entries;overflow.applications=applications;place(overflow);overflow.show();overflow.raise();overflow.requestActivate()}
    function smokeExercise() {openSettings();showDetails("cpu")}
    function smokeScroll() {if(overflowWidgetCount) openOverflow(layoutPlan.right.overflow.length?layoutPlan.right.overflow:layoutPlan.left.overflow.length?layoutPlan.left.overflow:layoutPlan.centerOverflow,false);else if(overflowAppCount) openOverflow(windowManager.applications.slice(layoutPlan.shownApps),true)}
    function smokeExpandIsland() {islandController.expanded=true}
    function applyMask() {let rects=[];if(widgetManager.engine.editMode)rects.push({x:0,y:0,width:width,height:settings.panelHeight,square:true});else for(let item of [leftGroup,centerDock,rightGroup]) if(item.visible&&item.width>0) {let p=item.mapToItem(bar.contentItem,0,0);rects.push({x:p.x,y:0,width:item.width,height:settings.panelHeight})};if(desktopWidth)rects.push({x:bar.width-desktopWidth,y:0,width:desktopWidth,height:bar.height,square:true});panelController.setGroupRects(rects)}
    function syncSurfaces(){for(let zone of ["bottom.left","bottom.center","bottom.right"])widgetManager.engine.setSurfaceActive(zone,visible)}
    onVisibleChanged:syncSurfaces()
    onWidthChanged:maskTimer.restart()
    Timer {id:maskTimer;interval:0;onTriggered:bar.applyMask()}
    AdaptiveMaterial {id:material}
    FluxGlassSurface {objectName:"unifiedSurface";anchors.fill:parent;visible:settings.visual.panelMode!==0;inset:0;radius:0;topBorderOnly:true;tint:material.color;interactive:false}
    Item {id:layout;anchors.left:parent.left;anchors.right:parent.right;anchors.top:parent.top;anchors.leftMargin:settings.visual.padding;anchors.rightMargin:settings.visual.padding;height:settings.panelHeight
        WidgetDropZone {id:leftDrop;targetZone:"bottom.left";label:bar.ru?"Слева":"Left";width:Math.max(leftGroup.width,Math.min(72,layout.width*0.2));height:parent.height}
        WidgetDropZone {id:rightDrop;targetZone:"bottom.right";label:bar.ru?"Справа":"Right";anchors.right:parent.right;anchors.rightMargin:bar.desktopWidth;width:Math.max(44,rightGroup.width);height:parent.height}
        WidgetDropZone {targetZone:"bottom.center";label:bar.ru?"Центр":"Center";x:leftDrop.width+8;width:Math.max(0,rightDrop.x-x-8);height:parent.height}
        AdaptiveGroup {id:leftGroup;objectName:"leftGroup";plan:bar.layoutPlan.left;zone:"left";onTriggered:(kind,key)=>bar.showInstanceDetails(kind,key);onOverflowRequested:entries=>bar.openOverflow(entries,false);onSettingsRequested:key=>bar.editInstance(key);onWidthChanged:maskTimer.restart()}
        AppDock {id:centerDock;plan:bar.layoutPlan;anchors.horizontalCenter:parent.horizontalCenter;onStartRequested:bar.openLauncher();onOverflowRequested:entries=>bar.openOverflow(entries,true);onWidgetOverflowRequested:entries=>bar.openOverflow(entries,false);onWidgetRequested:(type,key)=>bar.showInstanceDetails(type,key);onSettingsRequested:key=>bar.editInstance(key);onWidthChanged:maskTimer.restart()}
        AdaptiveGroup {id:rightGroup;objectName:"rightGroup";anchors.right:parent.right;anchors.rightMargin:bar.desktopWidth;plan:bar.layoutPlan.right;zone:"right";settingsButton:true;onTriggered:(kind,key)=>bar.showInstanceDetails(kind,key);onOverflowRequested:entries=>bar.openOverflow(entries,false);onSettingsRequested:key=>bar.editInstance(key);onWidthChanged:maskTimer.restart()}
    }
    ShowDesktopButton {anchors.right:parent.right;anchors.top:parent.top;anchors.bottom:parent.bottom;width:bar.desktopWidth;visible:width>0}
    Component.onCompleted:{maskTimer.restart();syncSurfaces();if(typeof desktopWidgetController!=="undefined")desktopWidgetController.sync()}
    Connections {target:widgetManager.engine;function onEditModeChanged(){maskTimer.restart()}}
    Connections {target:settingsWindowController;function onCreateRequested() {bar.createSettings()} function onOpening() {details.hide();overflow.hide();islandController.expanded=false}}
    Connections {target:typeof studioWindowController!=="undefined"?studioWindowController:null;function onCreateRequested(){bar.createStudio()} function onOpening(){details.hide();overflow.hide();catalog.dismiss();islandController.expanded=false}}
    Connections {target:typeof desktopWidgetController!=="undefined"?desktopWidgetController:null;function onCreateRequested(id){bar.createDesktopWidget(id)} function onRemoveRequested(id){bar.removeDesktopWidget(id)}}
    Connections {target:settings;function onChanged(){maskTimer.restart()}}
    Component {id:settingsFactory;SettingsWindow {onDetailsRequested:kind=>bar.showDetails(kind);onInstanceDetailsRequested:(kind,key)=>bar.showInstanceDetails(kind,key);onStudioRequested:bar.openStudio()}}
    Component {id:studioFactory;StudioWindow {}}
    Component {id:desktopFactory;DesktopWidgetWindow {onSettingsRequested:id=>bar.editDesktopWidget(id);onDetailsRequested:(type,key)=>bar.showInstanceDetails(type,key)}}
    DetailsWindow {id:details}
    WidgetEditToolbar {onAddRequested:catalog.openFor("bottom.left");onStudioRequested:bar.openStudio();visible:widgetManager.engine.editMode&&!windowManager.fullscreen}
    WidgetCatalogWindow {id:catalog;onAdded:id=>bar.editInstance(id)}
    OverflowWindow {id:overflow;entries:applications?windowManager.applications.slice(bar.layoutPlan.shownApps):bar.widgetOverflow;onWidgetRequested:(kind,key)=>bar.showInstanceDetails(kind,key)}
    DynamicIsland {
        onDetailsRequested:(kind,key)=>bar.showInstanceDetails(kind,key)
        onCatalogRequested:zone=>catalog.openFor(zone)
        onSettingsRequested:key=>bar.editInstance(key)
    }
}

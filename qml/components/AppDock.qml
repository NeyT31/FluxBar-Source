import QtQuick
import QtQuick.Controls
FluxGlassSurface {
    id:dock;objectName:"applicationDock"
    property bool ru:settings.language==="ru"
    property string hoverKey:""
    function proximity(key){if(!hoverKey)return 0;let a=windowManager.applications.findIndex(w=>w.key===hoverKey),b=windowManager.applications.findIndex(w=>w.key===key);return a===b?1:settings.visual.neighbors&&Math.abs(a-b)===1?0.35:0}
    property var plan:({centerWidth:68+84*Math.ceil(windowManager.applications.length/2),leftApps:Math.ceil(windowManager.applications.length/2),rightApps:Math.floor(windowManager.applications.length/2),shownApps:windowManager.applications.length,hiddenApps:0,appMore:false,smallAppMore:false})
    property var overflowEntries:windowManager.applications.slice(plan.shownApps)
    property var startEntry:typeof widgetManager!=="undefined"&&widgetManager.engine?(widgetManager.engine.instances.find(w=>w.typeId==="launcher"&&w.zone==="bottom.center")||({})):({enabled:true,typeId:"launcher",name:ru?"Пуск":"Start"})
    property var startContext:null
    function openStartContext(){if(!startContext)startContext=startContextFactory.createObject(dock);if(startContext)startContext.open()}
    signal startRequested()
    signal overflowRequested(var entries)
    signal widgetOverflowRequested(var entries)
    signal widgetRequested(string typeId,string instanceId)
    signal settingsRequested(string instanceId)
    width:plan.centerWidth;height:settings.panelHeight;radius:settings.radius;surfaceVisible:settings.visual.panelMode!==2;borderStrength:settings.visual.panelMode===0?1:0.25;shadowStrength:borderStrength;tint:settings.visual.panelMode===0?theme.surface:Qt.rgba(theme.surface.r,theme.surface.g,theme.surface.b,settings.visual.groupStrength)
    AbstractButton {
        id:start;objectName:"startButton";visible:!!dock.startEntry.enabled;anchors.centerIn:parent;width:44;height:settings.panelHeight-6;hoverEnabled:true
        Accessible.name:dock.ru?"Пуск FluxBar":"FluxBar Start"
        onClicked:dock.startRequested()
        scale:down?0.94:1;SpringBehavior on scale {}
        background:FluxGlassSurface {radius:13;tint:theme.accent;emphasis:start.hovered||windowManager.startMenuOpen?1:0}
        contentItem:Image {source:"qrc:/qt/qml/FluxBar/assets/icons/start.svg";sourceSize.width:24;sourceSize.height:24;fillMode:Image.Pad}
        FluxTooltip {anchorItem:start;wanted:start.hovered&&!start.down;heading:dock.ru?"Пуск FluxBar":"FluxBar Start";text:dock.overflowEntries.length?(dock.ru?"Пуск Windows · правый клик: другие приложения":"Windows Start · right click: more applications"):(dock.ru?"Оригинальное меню Пуск Windows":"Original Windows Start menu")}
        TapHandler {acceptedButtons:Qt.RightButton;onTapped:dock.openStartContext()}
        Rectangle {visible:dock.plan.mergedApps===true||dock.plan.mergedCenterWidgets===true;width:5;height:5;radius:3;color:"#1c392b";anchors.right:parent.right;anchors.top:parent.top;anchors.margins:3}
    }
    Row {anchors.right:start.left;anchors.rightMargin:6;anchors.verticalCenter:parent.verticalCenter;spacing:settings.visual.spacing
        Repeater {model:windowManager.applications.slice(0,dock.plan.leftApps);AppButton {dockItem:dock}}
    }
    Row {anchors.left:start.right;anchors.leftMargin:6;anchors.verticalCenter:parent.verticalCenter;spacing:settings.visual.spacing
        Repeater {model:windowManager.applications.slice(dock.plan.leftApps,dock.plan.leftApps+dock.plan.rightApps);AppButton {dockItem:dock}}
        IconButton {visible:!!dock.plan.appMore||!!dock.plan.smallAppMore;implicitWidth:dock.plan.smallAppMore?28:40;implicitHeight:settings.panelHeight-6;glyph:"more";Accessible.name:dock.ru?"Другие приложения":"More applications";onClicked:dock.overflowRequested(dock.overflowEntries)}
    }
    Item {id:appFrame;anchors.centerIn:parent;width:dock.plan.centerAppWidth||dock.plan.centerWidth;height:parent.height}
    WidgetStrip {objectName:"centerLeftWidgetStrip";anchors.right:appFrame.left;anchors.rightMargin:6;anchors.verticalCenter:parent.verticalCenter;entries:dock.plan.centerLeftWidgets||[];zone:"center";onTriggered:(type,id)=>dock.widgetRequested(type,id);onSettingsRequested:id=>dock.settingsRequested(id)}
    Row {objectName:"centerRightWidgetRow";anchors.left:appFrame.right;anchors.leftMargin:6;anchors.verticalCenter:parent.verticalCenter;spacing:4
        WidgetStrip {objectName:"centerRightWidgetStrip";entries:dock.plan.centerRightWidgets||[];zone:"center";onTriggered:(type,id)=>dock.widgetRequested(type,id);onSettingsRequested:id=>dock.settingsRequested(id)}
        IconButton {objectName:"centerWidgetOverflowButton";visible:!!dock.plan.centerWidgetMore;implicitWidth:32;implicitHeight:settings.panelHeight-6;glyph:"more";Accessible.name:dock.ru?"Другие центральные виджеты":"More center widgets";onClicked:dock.widgetOverflowRequested(dock.plan.centerOverflow||[])}
    }
    IconButton {objectName:"hiddenStartOverflowButton";visible:!start.visible&&(dock.overflowEntries.length>0||(dock.plan.centerOverflow||[]).length>0);anchors.centerIn:parent;glyph:"more";Accessible.name:dock.ru?"Переполнение панели":"Panel overflow";onClicked:dock.openStartContext()}
    Component {id:startContextFactory;WidgetEditMenu {entry:dock.startEntry;onSettingsRequested:id=>dock.settingsRequested(id)
        WidgetEditMenuItem {text:dock.ru?"Другие приложения":"More applications";visible:dock.overflowEntries.length>0;onTriggered:dock.overflowRequested(dock.overflowEntries)}
        WidgetEditMenuItem {text:dock.ru?"Другие виджеты":"More widgets";visible:(dock.plan.centerOverflow||[]).length>0;onTriggered:dock.widgetOverflowRequested(dock.plan.centerOverflow||[])}
    }}
}

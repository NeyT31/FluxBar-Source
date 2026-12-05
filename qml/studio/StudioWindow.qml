import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

ApplicationWindow {
    id:studio
    objectName:"studioWindow"
    title:"FluxBar Studio"
    visible:false
    transientParent:null
    color:theme.canvas
    width:Math.min(1320,Math.max(1,panelController.availableWidth-32))
    height:Math.min(860,Math.max(1,panelController.availableHeight-48))
    minimumWidth:Math.min(900,Math.max(1,panelController.availableWidth-32))
    minimumHeight:Math.min(600,Math.max(1,panelController.availableHeight-48))
    property string section:"catalog"
    property string selectedInstanceId:""
    property string catalogZone:"bottom.left"
    property bool inspectorPage:false
    readonly property bool ru:settings.language==="ru"
    readonly property bool wideLayout:width>=1100
    readonly property var engine:widgetManager.engine
    readonly property var history:typeof configurationHistory!=="undefined"?configurationHistory:null
    readonly property var profilesBackend:typeof profileManager!=="undefined"?profileManager:null
    readonly property var pluginsBackend:typeof pluginManager!=="undefined"?pluginManager:null
    readonly property var desktopBackend:typeof desktopWidgetController!=="undefined"?desktopWidgetController:null
    readonly property var selectedEntry:engine.instances.find(w=>w.instanceId===selectedInstanceId)||({})
    readonly property string errorText:history&&history.error?history.error:engine.error||settings.error||(desktopBackend?desktopBackend.error:"")||""
    readonly property var desktopMonitorOptions:{
        let rows=[{name:"",label:ru?"Автоматически":"Automatic"}]
        if(desktopBackend)rows=rows.concat(desktopBackend.screens||[])
        const saved=String((selectedEntry.desktop||{}).screen||"")
        if(saved&&!rows.some(item=>item.name===saved))rows.push({name:saved,label:ru?"Монитор недоступен":"Monitor unavailable"})
        return rows
    }
    readonly property var sections:[
        {id:"catalog",icon:"grid",name:ru?"Каталог":"Catalog",hint:ru?"Всё нужное — на своём месте":"Everything you need, in its place"},
        {id:"bottom",icon:"start",name:ru?"Нижняя панель":"Bottom panel",hint:ru?"Точный центр. Свободный порядок.":"A fixed center. Your own arrangement."},
        {id:"island",icon:"music",name:"Flux Island",hint:ru?"Компактно снаружи, полезно внутри":"Small outside, useful within"},
        {id:"desktop",icon:"window",name:ru?"Рабочий стол":"Desktop",hint:ru?"Информация рядом, когда она нужна":"Information close at hand"},
        {id:"profiles",icon:"pin",name:ru?"Профили":"Profiles",hint:ru?"Свой ритм для каждого сценария":"Your rhythm for every situation"},
        {id:"plugins",icon:"settings",name:ru?"Плагины":"Plugins",hint:ru?"Дополнительные возможности":"Extend your workspace"}
    ]
    readonly property var currentSection:sections.find(s=>s.id===section)||sections[0]
    readonly property var activeZones:section==="bottom"?["bottom.left","bottom.center","bottom.right"]:section==="island"?["island.compact","island.hover","island.expanded"]:["desktop"]

    function selectInstance(id){selectedInstanceId=id;if(!wideLayout)inspectorPage=true}
    function openSection(name){if(sections.some(s=>s.id===name)){section=name;inspectorPage=false}}
    function addToZone(zone){catalogZone=zone;openSection("catalog")}
    function zoneName(zone){return ({"bottom.left":ru?"Левая группа":"Left group","bottom.center":ru?"Центральная группа":"Center group","bottom.right":ru?"Правая группа":"Right group","island.compact":ru?"Компактный островок":"Compact Island","island.hover":ru?"При наведении":"On hover","island.expanded":ru?"Bento Dashboard":"Bento dashboard","desktop":ru?"На рабочем столе":"On the desktop"})[zone]||zone}
    function undo(){engine.cancelInteractiveChange();if(history)history.undo();else engine.undo()}
    function redo(){engine.cancelInteractiveChange();if(history)history.redo();else engine.redo()}
    function beginGroup(){if(history)history.beginGroup()}
    function endGroup(){if(history)history.endGroup()}
    function settleEdits(){if(engine)engine.cancelInteractiveChange();if(history&&history.groupActive)history.endGroup()}
    function setDesktopOption(key,value){if(selectedEntry.zone!=="desktop")return;let desktop=Object.assign({},selectedEntry.desktop||{});desktop[key]=value;engine.updateInstance(selectedInstanceId,{desktop:desktop})}
    onSectionChanged:{settleEdits();inspectorPage=false}
    onSelectedInstanceIdChanged:if(engine)engine.cancelInteractiveChange()
    onInspectorPageChanged:settleEdits()
    onWideLayoutChanged:{settleEdits();if(wideLayout)inspectorPage=false}
    onVisibleChanged:{if(visible){panelController.styleWindow(studio);if(history)history.checkpoint()}else settleEdits()}
    onClosing:event=>{event.accepted=false;settleEdits();hide()}
    Shortcut {sequences:[StandardKey.Undo];enabled:studio.visible;onActivated:studio.undo()}
    Shortcut {sequences:[StandardKey.Redo];enabled:studio.visible;onActivated:studio.redo()}
    palette.windowText:theme.foreground;palette.text:theme.foreground;palette.base:theme.canvas;palette.buttonText:theme.foreground;palette.highlight:theme.accent;palette.highlightedText:"#15251e"

    ColumnLayout {
        anchors.fill:parent;anchors.margins:16;spacing:14
        RowLayout {
            Layout.fillWidth:true;spacing:12
            Image {source:"qrc:/qt/qml/FluxBar/assets/fluxbar.svg";sourceSize.width:32;sourceSize.height:32;Layout.preferredWidth:32;Layout.preferredHeight:32}
            ColumnLayout {Layout.fillWidth:true;spacing:2
                Label {text:"FluxBar Studio";font.pixelSize:26;font.weight:Font.DemiBold;font.letterSpacing:-0.6;color:theme.foreground}
                RowLayout {spacing:6
                    Rectangle {width:4;height:4;radius:2;color:studio.errorText.length?theme.warning:theme.accent}
                    Label {text:studio.errorText.length?(studio.ru?"Проверьте изменения":"Check your changes"):studio.engine.interactiveChange?(studio.ru?"Предпросмотр размера":"Size preview"):(studio.ru?"Сохраняется автоматически":"Changes save automatically");color:theme.muted;font.pixelSize:10}
                }
            }
            IconButton {objectName:"studioUndoButton";glyph:"left";enabled:studio.history?studio.history.canUndo:studio.engine.canUndo;Accessible.name:studio.ru?"Отменить":"Undo";onClicked:studio.undo()}
            IconButton {objectName:"studioRedoButton";glyph:"right";enabled:studio.history?studio.history.canRedo:studio.engine.canRedo;Accessible.name:studio.ru?"Повторить":"Redo";onClicked:studio.redo()}
            FluxButton {objectName:"studioRollbackButton";text:studio.width>800?(studio.ru?"Вернуть как было":"Revert session"):(studio.ru?"Вернуть":"Revert");enabled:studio.history&&studio.history.dirty;onClicked:{studio.engine.cancelInteractiveChange();studio.history.rollback()}}
            FluxButton {objectName:"studioResetLayoutButton";visible:studio.width>700;text:studio.ru?"Сбросить компоновку":"Reset layout";onClicked:studio.engine.resetLayout()}
        }
        Label {visible:studio.errorText.length>0;text:studio.errorText;textFormat:Text.PlainText;color:theme.warning;Layout.fillWidth:true;wrapMode:Text.WordWrap;font.pixelSize:11}
        RowLayout {
            Layout.fillWidth:true;Layout.fillHeight:true;spacing:12
            FluxGlassSurface {
                Layout.preferredWidth:studio.width>=1000?176:58;Layout.fillHeight:true
                tint:theme.surface;radius:22;borderStrength:0.22;shadowStrength:0.2;interactive:false
                ColumnLayout {anchors.fill:parent;anchors.margins:9;spacing:5
                    Label {visible:studio.width>=1000;text:studio.ru?"ВАШЕ ПРОСТРАНСТВО":"YOUR WORKSPACE";font.pixelSize:8;font.letterSpacing:1.2;color:theme.muted;Layout.leftMargin:7;Layout.topMargin:8;Layout.bottomMargin:12}
                    Repeater {model:studio.sections
                        FluxButton {required property var modelData;Layout.fillWidth:true;implicitHeight:43;accent:studio.section===modelData.id;text:modelData.name;onClicked:studio.openSection(modelData.id)
                            contentItem:RowLayout {spacing:9
                                Image {source:"qrc:/qt/qml/FluxBar/assets/icons/"+modelData.icon+".svg";sourceSize.width:17;sourceSize.height:17;Layout.preferredWidth:17;Layout.preferredHeight:17;opacity:studio.section===modelData.id?0.85:0.7}
                                Label {visible:studio.width>=1000;text:modelData.name;color:studio.section===modelData.id?"#15251e":theme.foreground;font.pixelSize:12;Layout.fillWidth:true;elide:Text.ElideRight}
                            }
                        }
                    }
                    Item {Layout.fillHeight:true}
                    FluxSwitch {visible:studio.width>=1000;text:studio.ru?"Править на панели":"Edit on panel";checked:studio.engine.editMode;Layout.fillWidth:true;onClicked:studio.engine.editMode=checked;font.pixelSize:10}
                    Label {visible:studio.width>=1000;text:"WIDGET ENGINE";font.pixelSize:8;font.letterSpacing:1.8;color:theme.accent;Layout.leftMargin:7;Layout.bottomMargin:7}
                }
            }
            ColumnLayout {
                Layout.fillWidth:true;Layout.fillHeight:true;spacing:12
                RowLayout {Layout.fillWidth:true
                    ColumnLayout {Layout.fillWidth:true;spacing:3
                        Label {text:studio.inspectorPage&&!studio.wideLayout?(studio.ru?"Параметры виджета":"Widget settings"):studio.currentSection.name;color:theme.foreground;font.pixelSize:25;font.weight:Font.DemiBold;Layout.fillWidth:true;elide:Text.ElideRight}
                        Label {visible:!studio.inspectorPage||studio.wideLayout;text:studio.currentSection.hint;color:theme.muted;font.pixelSize:11;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                    }
                    FluxButton {visible:studio.section!=="profiles"&&!studio.wideLayout&&!!studio.selectedEntry.instanceId;text:studio.inspectorPage?(studio.ru?"К редактору":"Back to editor"):(studio.ru?"Параметры":"Settings");onClicked:studio.inspectorPage=!studio.inspectorPage}
                }
                Loader {id:pageLoader;objectName:"studioPageLoader";active:studio.visible;Layout.fillWidth:true;Layout.fillHeight:true;sourceComponent:!studio.wideLayout&&studio.inspectorPage?inspectorContent:studio.section==="catalog"?catalogContent:studio.section==="profiles"?profilesContent:studio.section==="plugins"?pluginsContent:editorContent}
            }
            FluxGlassSurface {
                objectName:"studioWidgetInspectorPane"
                visible:studio.wideLayout&&studio.section!=="profiles"&&studio.section!=="plugins";Layout.preferredWidth:300;Layout.fillHeight:true;tint:theme.surface;radius:22;borderStrength:0.25;shadowStrength:0.2;interactive:false
                Loader {anchors.fill:parent;anchors.margins:16;active:studio.visible&&studio.wideLayout&&studio.section!=="profiles"&&studio.section!=="plugins";sourceComponent:inspectorContent}
            }
        }
    }

    Component {id:catalogContent
        WidgetCatalog {targetZone:studio.catalogZone;selectedInstanceId:studio.selectedInstanceId;onAdded:id=>studio.selectInstance(id);onTargetZoneChanged:studio.catalogZone=targetZone}
    }
    Component {id:inspectorContent
        ScrollView {
            id:inspectorScroll;clip:true;contentWidth:availableWidth
            ColumnLayout {width:inspectorScroll.availableWidth;spacing:14
                RowLayout {Layout.fillWidth:true
                    Label {text:studio.ru?"ВЫБРАННЫЙ ВИДЖЕТ":"SELECTED WIDGET";color:theme.muted;font.pixelSize:9;font.letterSpacing:1.1;Layout.fillWidth:true}
                    IconButton {visible:!!studio.selectedEntry.instanceId;glyph:"close";implicitWidth:24;implicitHeight:24;Accessible.name:studio.ru?"Снять выделение":"Clear selection";onClicked:{studio.selectedInstanceId="";studio.inspectorPage=false}}
                }
                Loader {active:!!studio.selectedEntry.instanceId;Layout.fillWidth:true;sourceComponent:Component {WidgetInspector {instanceId:studio.selectedInstanceId;onSelected:id=>studio.selectInstance(id)}}}
                ColumnLayout {visible:!studio.selectedEntry.instanceId;Layout.fillWidth:true;spacing:12
                    Item {Layout.preferredHeight:20}
                    Image {source:"qrc:/qt/qml/FluxBar/assets/icons/grip.svg";Layout.preferredWidth:30;Layout.preferredHeight:30;Layout.alignment:Qt.AlignHCenter;opacity:0.5}
                    Label {text:studio.ru?"Начните с одного виджета":"Start with one widget";color:theme.foreground;font.pixelSize:16;Layout.fillWidth:true;wrapMode:Text.WordWrap;horizontalAlignment:Text.AlignHCenter}
                    Label {text:studio.ru?"Добавьте его из каталога или выберите в предпросмотре. Здесь — его положение, размер и параметры.":"Add one from the catalog or select it in the preview. Its position, size and options will appear here.";color:theme.muted;font.pixelSize:11;Layout.fillWidth:true;wrapMode:Text.WordWrap;horizontalAlignment:Text.AlignHCenter}
                }
            }
        }
    }
    Component {id:editorContent
        ColumnLayout {
            spacing:12
            StudioPreview {Layout.fillWidth:true;Layout.preferredHeight:Math.min(330,Math.max(180,parent.height*0.43));selectedInstanceId:studio.selectedInstanceId;focusZone:studio.section;onSelected:id=>studio.selectInstance(id)}
            ScrollView {id:zonesScroll;Layout.fillWidth:true;Layout.fillHeight:true;clip:true;contentWidth:availableWidth
                ColumnLayout {width:zonesScroll.availableWidth;spacing:12
                    Flow {visible:studio.section==="bottom";Layout.fillWidth:true;spacing:6
                        Repeater {model:[{id:"glass",name:studio.ru?"Стекло":"Glass"},{id:"minimal",name:studio.ru?"Минимализм":"Minimal"},{id:"fluent",name:"Fluent"}]
                            FluxButton {required property var modelData;text:modelData.name;accent:settings.theme===modelData.id;onClicked:settings.theme=modelData.id}
                        }
                        FluxCombo {width:180;model:["Floating Islands","Unified Glass","Seamless"];currentIndex:settings.visual.panelMode;onActivated:settings.setVisual("panelMode",currentIndex)}
                    }
                    RowLayout {visible:studio.section==="bottom";Layout.fillWidth:true
                        Label {text:studio.ru?"Прозрачность":"Opacity";color:theme.muted;font.pixelSize:11}
                        FluxSlider {Layout.fillWidth:true;from:0.35;to:1;stepSize:0.01;value:settings.opacity;onPressedChanged:{if(pressed)studio.beginGroup();else studio.endGroup()} onMoved:settings.opacity=value}
                        Label {text:Math.round(settings.opacity*100)+"%";color:theme.foreground;font.pixelSize:11}
                    }
                    Flow {visible:studio.section==="island";Layout.fillWidth:true;spacing:10
                        FluxSwitch {text:studio.ru?"Включён":"Enabled";checked:settings.islandEnabled;onClicked:settings.islandEnabled=checked}
                        FluxSwitch {text:studio.ru?"Скрывать в полном экране":"Hide in fullscreen";checked:settings.islandHideFullscreen;onClicked:settings.islandHideFullscreen=checked}
                        FluxSwitch {text:studio.ru?"Резервировать место":"Reserve space";checked:settings.islandReserve;onClicked:settings.islandReserve=checked}
                    }
                    RowLayout {visible:studio.section==="island";Layout.fillWidth:true
                        Label {text:studio.ru?"Отступ сверху":"Top offset";color:theme.muted;font.pixelSize:11}
                        FluxSlider {Layout.fillWidth:true;from:0;to:100;stepSize:1;value:settings.islandTopMargin;onPressedChanged:{if(pressed)studio.beginGroup();else studio.endGroup()} onMoved:settings.islandTopMargin=Math.round(value)}
                        Label {text:settings.islandTopMargin+" px";color:theme.foreground;font.pixelSize:11}
                    }
                    Loader {active:studio.section==="island";Layout.fillWidth:true;sourceComponent:Component {IslandEventSettings {}}}
                    Flow {visible:studio.section==="desktop"&&studio.selectedEntry.zone==="desktop";Layout.fillWidth:true;spacing:12
                        FluxSwitch {text:studio.ru?"Зафиксировать":"Lock position";checked:!!(studio.selectedEntry.desktop||{}).locked;onClicked:studio.setDesktopOption("locked",checked)}
                        FluxSwitch {text:studio.ru?"Привязка к сетке":"Snap to grid";checked:!!(studio.selectedEntry.desktop||{}).snap;onClicked:studio.setDesktopOption("snap",checked)}
                    }
                    RowLayout {visible:studio.section==="desktop"&&studio.selectedEntry.zone==="desktop"&&!!studio.desktopBackend;Layout.fillWidth:true
                        FluxCombo {objectName:"studioDesktopMonitor";Layout.fillWidth:true;textRole:"label";model:studio.desktopMonitorOptions;currentIndex:Math.max(0,studio.desktopMonitorOptions.findIndex(item=>item.name===String((studio.selectedEntry.desktop||{}).screen||"")));onActivated:index=>studio.setDesktopOption("screen",studio.desktopMonitorOptions[index].name)}
                        Label {text:Math.round(Number((studio.selectedEntry.desktop||{}).x)||0)+" · "+Math.round(Number((studio.selectedEntry.desktop||{}).y)||0)+" DIP";color:theme.muted;font.pixelSize:11}
                    }
                    Repeater {model:studio.activeZones
                        StudioZone {required property string modelData;Layout.fillWidth:true;targetZone:modelData;heading:studio.zoneName(modelData);selectedInstanceId:studio.selectedInstanceId;onSelected:id=>studio.selectInstance(id);onAddRequested:zone=>studio.addToZone(zone)}
                    }
                }
            }
        }
    }
    Component {id:profilesContent
        ProfileEditor {backend:studio.profilesBackend}
    }
    Component {id:pluginsContent
        PluginEditor {backend:studio.pluginsBackend}
    }
}

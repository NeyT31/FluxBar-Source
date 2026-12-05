import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
ColumnLayout {
    id: inspector
    property string instanceId:""
    readonly property var engine:widgetManager.engine
    readonly property var entry:engine.instances.find(w=>w.instanceId===instanceId)||({})
    readonly property var definition:engine.catalog.find(w=>w.typeId===entry.typeId)||({})
    readonly property bool ru:settings.language==="ru"
    readonly property bool onPanel:String(entry.zone||"").startsWith("bottom.")
    readonly property bool compact:onPanel||entry.format==="compact"
    readonly property var options:entry.settings||({})
    signal selected(string instanceId)
    spacing:12
    function zoneName(zone){return ({"bottom.left":ru?"Панель · слева":"Panel · left","bottom.center":ru?"Панель · центр":"Panel · center","bottom.right":ru?"Панель · справа":"Panel · right","island.compact":ru?"Островок · компактно":"Island · compact","island.hover":ru?"Островок · наведение":"Island · hover","island.expanded":ru?"Островок · дашборд":"Island · dashboard","desktop":ru?"Рабочий стол":"Desktop"})[zone]||zone}
    function setOption(key,value){let next=Object.assign({},options);next[key]=value;engine.updateInstance(instanceId,{settings:next})}
    function resize(key,value,pressed){let patch={};patch[key]=Math.round(value);if(pressed){if(engine.interactiveInstanceId===instanceId)engine.previewInstance(instanceId,patch)}else engine.updateInstance(instanceId,patch)}
    function formatName(format){return format==="compact"?(ru?"Компактный":"Compact"):format==="expanded"?(ru?"Расширенный":"Expanded"):(ru?"Свой размер":"Custom")}
    Label {visible:!inspector.entry.instanceId;text:inspector.ru?"Выберите виджет на панели или в каталоге.":"Select a widget on a surface or in the catalog.";color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
    ColumnLayout {visible:!!inspector.entry.instanceId;Layout.fillWidth:true;spacing:12
        RowLayout {
            Image {source:"qrc:/qt/qml/FluxBar/assets/icons/"+(inspector.definition.icon||"grid")+".svg";Layout.preferredWidth:24;Layout.preferredHeight:24}
            Label {text:inspector.entry.name||"";color:theme.foreground;font.pixelSize:20;font.weight:Font.DemiBold;Layout.fillWidth:true;wrapMode:Text.WordWrap}
            FluxSwitch {checked:!!inspector.entry.enabled;onClicked:inspector.engine.updateInstance(inspector.instanceId,{enabled:checked});Accessible.name:inspector.ru?"Включить виджет":"Enable widget"}
        }
        Label {text:inspector.definition.description||"";color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
        Label {visible:!!inspector.definition.capabilityNote;text:inspector.definition.capabilityNote||"";color:theme.muted;font.pixelSize:11;Layout.fillWidth:true;wrapMode:Text.WordWrap}
        FluxCombo {objectName:"instanceZoneSelector";Layout.fillWidth:true;model:(inspector.definition.allowedZones||[]).map(z=>({value:z,name:inspector.zoneName(z)}));textRole:"name";currentIndex:model.findIndex(z=>z.value===inspector.entry.zone);onActivated:inspector.engine.move(inspector.instanceId,model[currentIndex].value)}
        FluxCombo {objectName:"instanceFormatSelector";Layout.fillWidth:true;model:(inspector.definition.formats||[]).map(f=>({value:f,name:inspector.formatName(f)}));textRole:"name";currentIndex:model.findIndex(f=>f.value===inspector.entry.format);onActivated:{let format=model[currentIndex].value;let compact=inspector.onPanel||format==="compact";inspector.engine.updateInstance(inspector.instanceId,{format:format,width:format==="custom"?inspector.entry.width:format==="compact"?inspector.definition.defaultWidth:inspector.definition.expandedWidth,height:format==="custom"?inspector.entry.height:compact?40:inspector.definition.expandedHeight})}}
        Label {text:(inspector.ru?"Ширина · ":"Width · ")+(inspector.entry.width||0)+" px";color:theme.muted}
        FluxSlider {objectName:"instanceWidthSlider";Layout.fillWidth:true;from:inspector.compact?(inspector.definition.minWidth||38):(inspector.definition.minExpandedWidth||160);to:Math.min(inspector.compact?240:720,inspector.definition.maxWidth||720);stepSize:2;value:inspector.entry.width||from;onPressedChanged:{if(pressed)inspector.engine.beginEditorChange(inspector.instanceId);else if(inspector.engine.interactiveInstanceId===inspector.instanceId)inspector.engine.commitInteractiveChange()} onMoved:inspector.resize("width",value,pressed)}
        Label {visible:!inspector.onPanel;text:(inspector.ru?"Высота · ":"Height · ")+(inspector.entry.height||0)+" px";color:theme.muted}
        FluxSlider {objectName:"instanceHeightSlider";visible:!inspector.onPanel;Layout.fillWidth:true;from:inspector.compact?(inspector.definition.minHeight||32):(inspector.definition.minExpandedHeight||100);to:Math.min(inspector.compact?80:720,inspector.definition.maxHeight||720);stepSize:2;value:inspector.entry.height||from;onPressedChanged:{if(pressed)inspector.engine.beginEditorChange(inspector.instanceId);else if(inspector.engine.interactiveInstanceId===inspector.instanceId)inspector.engine.commitInteractiveChange()} onMoved:inspector.resize("height",value,pressed)}
        ColumnLayout {visible:(inspector.definition.minRefreshMs||0)>0;Layout.fillWidth:true
            Label {text:(inspector.ru?"Обновление · ":"Refresh · ")+Math.round((inspector.entry.refreshMs||0)/1000)+(inspector.ru?" с":" s");color:theme.muted}
            FluxSlider {Layout.fillWidth:true;from:inspector.definition.minRefreshMs||1000;to:inspector.definition.maxRefreshMs||3600000;stepSize:1000;value:inspector.entry.refreshMs||from;onPressedChanged:if(!pressed)inspector.engine.updateInstance(inspector.instanceId,{refreshMs:Math.round(value)})}
        }
        Repeater {model:inspector.definition.settingsSchema||[]
            ColumnLayout {required property var modelData;Layout.fillWidth:true;spacing:5
                readonly property var current:inspector.options[modelData.key]!==undefined?inspector.options[modelData.key]:modelData.default
                Label {visible:modelData.type!=="bool";text:modelData.label;color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                FluxSwitch {visible:modelData.type==="bool";text:modelData.label;checked:!!parent.current;Layout.fillWidth:true;onClicked:inspector.setOption(modelData.key,checked)}
                FluxField {visible:modelData.type!=="bool";Layout.fillWidth:true;maximumLength:2048;text:{let value=parent.current;return Array.isArray(value)?value.join(", "):String(value===undefined?"":value)}
                    onEditingFinished:{let kind=modelData.type,value=text;if(kind==="int"||kind==="double"){value=Number(text);if(!isFinite(value))return}else if(kind==="stringList"||kind==="intList"){value=text.split(",").map(v=>v.trim()).filter(v=>v.length);if(kind==="intList"){value=value.map(Number);if(value.some(v=>!isFinite(v)))return}}inspector.setOption(modelData.key,value)}
                }
            }
        }
        Flow {Layout.fillWidth:true;spacing:8
            FluxButton {text:inspector.ru?"Дублировать":"Duplicate";enabled:inspector.definition.maxInstances!==1;onClicked:{let copy=inspector.engine.duplicate(inspector.instanceId);if(copy)inspector.selected(copy)}}
            FluxButton {text:inspector.ru?"Удалить":"Remove";enabled:inspector.entry.typeId!=="launcher";onClicked:inspector.engine.remove(inspector.instanceId)}
        }
        Label {visible:!!inspector.engine.error;text:inspector.engine.error;color:theme.warning;Layout.fillWidth:true;wrapMode:Text.WordWrap}
    }
}

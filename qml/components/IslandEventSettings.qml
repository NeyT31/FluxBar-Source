import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ColumnLayout {
    id: root
    objectName: "islandEventSettings"
    property bool expanded: false
    readonly property bool ru: settings.language === "ru"
    readonly property var entries: settings.islandEventKinds
    readonly property int enabledCount: entries.filter(item=>item.enabled).length
    spacing: 10
    function sync(){for(let i=0;i<entries.length;++i){const kind=entries[i].kind;let found=-1;for(let j=i;j<kinds.count;++j)if(kinds.get(j).kindKey===kind){found=j;break}if(found<0)kinds.insert(i,{kindKey:kind});else if(found!==i)kinds.move(found,i,1)}while(kinds.count>entries.length)kinds.remove(kinds.count-1)}
    onEntriesChanged:sync()
    Component.onCompleted:sync()
    ListModel {id:kinds}
    RowLayout {
        Layout.fillWidth:true
        Label {text:root.ru?"События Flux Island":"Flux Island events";textFormat:Text.PlainText;color:theme.foreground;font.pixelSize:15;font.weight:Font.DemiBold;Layout.fillWidth:true;wrapMode:Text.WordWrap}
        FluxSwitch {
            id:master
            objectName:"islandEventsMaster"
            checked:!!settings.visual.islandContext
            Accessible.name:root.ru?"Показывать события в островке":"Show events in the Island"
            onClicked:{settings.setVisual("islandContext",checked);checked=Qt.binding(()=>!!settings.visual.islandContext)}
        }
    }
    Label {text:root.ru?"События поступают от включённых источников. Больший приоритет показывается первым. Запуск Happ означает запуск клиента, а не подтверждённое VPN-соединение.":"Events come from enabled sources. Higher priority is shown first. Happ startup means the client started, without confirming a VPN connection.";textFormat:Text.PlainText;color:theme.muted;font.pixelSize:10;Layout.fillWidth:true;wrapMode:Text.WordWrap}
    FluxButton {objectName:"islandEventTypesToggle";text:(root.expanded?(root.ru?"Скрыть типы событий":"Hide event types"):(root.ru?"Настроить типы событий":"Customize event types"))+" · "+root.enabledCount+"/"+root.entries.length;Layout.fillWidth:true;onClicked:root.expanded=!root.expanded}
    Label {visible:root.expanded&&!settings.visual.islandContext;text:root.ru?"Параметры сохраняются; показ событий сейчас выключен.":"Preferences are saved; event display is currently off.";textFormat:Text.PlainText;color:theme.muted;font.pixelSize:10;Layout.fillWidth:true;wrapMode:Text.WordWrap}
    ColumnLayout {
        visible:root.expanded
        Layout.fillWidth:true
        spacing:6
        Repeater {
            model:kinds
            FluxGlassSurface {
                id:row
                required property string kindKey
                readonly property var policy:root.entries.find(item=>item.kind===kindKey)||({})
                objectName:"islandEventRow_"+kindKey
                Layout.fillWidth:true
                Layout.preferredHeight:Math.max(48,rowContent.implicitHeight+12)
                radius:12;inset:0;tint:theme.raised;interactive:false;borderStrength:0.2
                RowLayout {
                    id:rowContent;anchors.fill:parent;anchors.margins:6;spacing:8
                    FluxSwitch {
                        id:enabledSwitch;objectName:"islandEventEnabled_"+row.kindKey
                        checked:!!row.policy.enabled
                        Accessible.name:row.policy.name||row.kindKey
                        onClicked:{const kind=row.kindKey;settings.setIslandEventPolicy(kind,{enabled:checked});checked=Qt.binding(()=>!!row.policy.enabled)}
                    }
                    Label {objectName:"islandEventName_"+row.kindKey;text:row.policy.name||row.kindKey;textFormat:Text.PlainText;color:theme.foreground;font.pixelSize:11;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                    FluxCombo {
                        id:priority;objectName:"islandEventPriority_"+row.kindKey
                        Layout.preferredWidth:76
                        model:[0,1,2,3,4,5,6,7,8,9,10]
                        currentIndex:Number(row.policy.priority)||0
                        Accessible.name:root.ru?"Приоритет события":"Event priority"
                        tooltipText:(root.ru?"Приоритет · ":"Priority · ")+(row.policy.name||row.kindKey)
                        onActivated:{const kind=row.kindKey;settings.setIslandEventPolicy(kind,{priority:currentIndex});currentIndex=Qt.binding(()=>Number(row.policy.priority)||0)}
                    }
                }
            }
        }
    }
    Label {visible:!!settings.error;text:settings.error;textFormat:Text.PlainText;color:theme.warning;font.pixelSize:10;Layout.fillWidth:true;wrapMode:Text.WordWrap}
}

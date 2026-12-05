import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Dialogs
import "../components"
import "../components/Format.js" as Format
ScrollView {
    id:root;objectName:"pluginEditor";clip:true
    property var backend:null
    readonly property bool ru:settings.language==="ru"
    readonly property var entries:backend?backend.plugins:[]
    contentWidth:availableWidth
    function sync(){if(!ids)return;for(let i=0;i<entries.length;++i){const key=entries[i].id;let at=-1;for(let j=i;j<ids.count;++j)if(ids.get(j).pluginId===key){at=j;break}if(at<0)ids.insert(i,{pluginId:key});else if(at!==i)ids.move(at,i,1)}while(ids.count>entries.length)ids.remove(ids.count-1)}
    onEntriesChanged:sync()
    Component.onCompleted:sync()
    ListModel {id:ids}
    FileDialog {id:fileDialog;title:root.ru?"Манифест плагина JSON":"Plugin JSON manifest";nameFilters:["JSON (*.json)"];onAccepted:if(root.backend)root.backend.installFile(selectedFile)}
    ColumnLayout {width:root.availableWidth;spacing:12
        Label {text:root.ru?"Плагины вашего пространства":"Extend your workspace";color:theme.foreground;font.pixelSize:24;Layout.fillWidth:true;wrapMode:Text.WordWrap}
        Label {text:root.ru?"Основа API v1: декларативные часы в отдельном процессе. Лимиты ресурсов не являются полной песочницей. Чужие QML, DLL, EXE и сетевые провайдеры не запускаются.":"API v1 foundation: declarative clocks in a separate process. Resource limits are not a full sandbox. External QML, DLL, EXE and network providers are not executed.";textFormat:Text.PlainText;color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
        Flow {Layout.fillWidth:true;spacing:8
            FluxButton {objectName:"pluginInstallDemo";text:root.ru?"Установить пример":"Install demo";enabled:!!root.backend;onClicked:root.backend.installDemo()}
            FluxButton {text:root.ru?"Открыть манифест…":"Open manifest…";enabled:!!root.backend;onClicked:fileDialog.open()}
        }
        Label {visible:!root.entries.length;text:root.ru?"Установленных плагинов нет. Установка примера не включает его автоматически.":"No installed plugins. Installing the demo does not enable it automatically.";color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
        Repeater {model:ids
            FluxGlassSurface {id:card;required property string pluginId;readonly property var record:root.entries.find(p=>p.id===pluginId)||({});property bool permissionGranted:false
                objectName:"pluginCard_"+pluginId;Layout.fillWidth:true;Layout.preferredHeight:column.implicitHeight+32;radius:18;tint:theme.surface;interactive:false
                ColumnLayout {id:column;anchors.left:parent.left;anchors.right:parent.right;anchors.top:parent.top;anchors.margins:16;spacing:10
                    Label {text:(card.record.name||card.pluginId)+" · "+(card.record.version||"");textFormat:Text.PlainText;font.pixelSize:18;color:theme.foreground;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                    Label {text:card.pluginId+" · "+(card.record.enabled?(card.record.inUse?(root.ru?"Используется":"In use"):(root.ru?"Ожидает виджет":"Waiting for a widget")):(root.ru?"Отключён":"Disabled"))+" · "+Format.status(card.record.state||"disabled",root.ru);textFormat:Text.PlainText;color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                    Label {text:(root.ru?"Типы в каталоге: ":"Catalog types: ")+(card.record.widgetTypes||[]).join(", ");textFormat:Text.PlainText;color:theme.muted;font.pixelSize:10;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                    RowLayout {visible:!card.record.enabled;Layout.fillWidth:true
                        FluxSwitch {objectName:"pluginGrant_"+card.pluginId;checked:card.permissionGranted;onClicked:card.permissionGranted=checked}
                        Label {text:root.ru?"Разрешить clock.read — чтение местного времени":"Allow clock.read — read local time";color:theme.foreground;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                    }
                    Flow {Layout.fillWidth:true;spacing:8
                        FluxButton {objectName:"pluginEnable_"+card.pluginId;text:card.record.enabled?(root.ru?"Отключить":"Disable"):(root.ru?"Включить":"Enable");enabled:!!card.record.enabled||card.permissionGranted;onClicked:root.backend.setEnabled(card.pluginId,!card.record.enabled,card.record.enabled?[]:["clock.read"])}
                        FluxButton {text:root.ru?"Повторить подключение":"Retry connection";enabled:!!card.record.enabled&&!!card.record.inUse;onClicked:root.backend.retry(card.pluginId)}
                        FluxButton {objectName:"pluginRemove_"+card.pluginId;text:root.ru?"Удалить плагин и его виджеты":"Remove plugin and its widgets";onClicked:root.backend.uninstall(card.pluginId)}
                    }
                    Label {visible:!!card.record.error;text:card.record.error||"";textFormat:Text.PlainText;color:theme.warning;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                }
            }
        }
        Label {visible:!!root.backend&&!!root.backend.error;text:root.backend?root.backend.error:"";textFormat:Text.PlainText;color:theme.warning;Layout.fillWidth:true;wrapMode:Text.WordWrap}
    }
}

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root
    property var entry: ({})
    property bool interactive: true
    readonly property bool ru: settings.language === "ru"
    readonly property string type: entry.typeId || ""
    readonly property var service: typeof nativeControlsService !== "undefined" ? nativeControlsService : null
    readonly property var reading: { const revision = service ? service.snapshot : ({}); return service ? service.dataFor(type, entry.settings || {}, entry.instanceId || "") : ({state:"disabled"}) }
    readonly property bool commandsEnabled: interactive && service && !service.busy && entry.enabled !== false
    readonly property var sessions:(reading.sessions||[]).filter(s=>s.endpoint===(reading.output||{}).id)
    implicitHeight: content.implicitHeight
    implicitWidth: 280

    function choose(key,value) { if (!interactive) return; let options=Object.assign({},entry.settings||{});options[key]=value;widgetManager.engine.updateInstance(entry.instanceId,{settings:options}) }
    function syncSessions(){for(let i=0;i<sessions.length;++i){const key=sessions[i].id;let found=-1;for(let j=i;j<sessionModel.count;++j)if(sessionModel.get(j).sessionId===key){found=j;break}if(found<0)sessionModel.insert(i,{sessionId:key});else if(found!==i)sessionModel.move(found,i,1)}while(sessionModel.count>sessions.length)sessionModel.remove(sessionModel.count-1)}
    onSessionsChanged:syncSessions()
    Component.onCompleted:syncSessions()
    ListModel {id:sessionModel}
    ColumnLayout {
        id: content
        width: root.width
        spacing: 10
        Label { visible:root.service&&root.service.error.length>0;text:root.service?root.service.error.split(" / ")[root.ru?1:0]||root.service.error:"";textFormat:Text.PlainText;color:theme.warning;font.pixelSize:10;Layout.fillWidth:true;wrapMode:Text.WordWrap }
        Loader { Layout.fillWidth:true;sourceComponent:root.type==="audio"?audioContent:root.type==="display"?displayContent:root.type==="power"?powerContent:notificationContent }
        FluxButton { objectName:"nativeSystemSettings";text:root.ru?"Открыть настройки Windows":"Open Windows settings";Layout.fillWidth:true;enabled:root.interactive&&!!root.service;onClicked:root.service.openSettings(root.entry.instanceId) }
    }
    Component { id:audioContent
        ColumnLayout {
            spacing:10
            Repeater { model:["output","input"]
                ColumnLayout {
                    id: endpoint
                    required property string modelData
                    readonly property bool input:modelData==="input"
                    readonly property var reading:root.reading[modelData]||({})
                    Layout.fillWidth:true
                    Label { text:endpoint.input?(root.ru?"Микрофон":"Microphone"):(root.ru?"Устройство воспроизведения":"Playback device");color:theme.muted;font.pixelSize:11 }
                    FluxCombo {
                        Layout.fillWidth:true
                        enabled:root.interactive
                        model:[{id:"",name:root.ru?"Системное устройство":"System default"}].concat(root.reading[endpoint.modelData+"s"]||[])
                        textRole:"name"
                        currentIndex:Math.max(0,model.findIndex(item=>item.id===(root.entry.settings||{})[endpoint.modelData+"Device"]))
                        onActivated:root.choose(endpoint.modelData+"Device",model[currentIndex].id)
                    }
                    RowLayout {
                        Layout.fillWidth:true
                        FluxSlider { id:endpointSlider;property real draft:0;objectName:endpoint.input?"nativeInputVolume":"nativeOutputVolume";Layout.fillWidth:true;from:0;to:100;stepSize:1;enabled:root.commandsEnabled&&!!endpoint.reading.canVolume;Binding {target:endpointSlider;property:"value";value:endpoint.reading.volume>=0?endpoint.reading.volume:0;when:!endpointSlider.pressed;restoreMode:Binding.RestoreNone} onPressedChanged:{if(pressed)draft=value;else if(enabled)root.service.setVolume(root.entry.instanceId,endpoint.input,draft)} onMoved:{draft=value;if(!pressed&&enabled)root.service.setVolume(root.entry.instanceId,endpoint.input,value)} }
                        Label { text:endpoint.reading.volume>=0?Math.round(endpoint.reading.volume)+"%":"—";color:theme.foreground;font.pixelSize:12 }
                    }
                    FluxSwitch { text:root.ru?"Без звука":"Mute";checked:!!endpoint.reading.muted;enabled:root.commandsEnabled&&!!endpoint.reading.canVolume;onClicked:root.service.setMuted(root.entry.instanceId,endpoint.input,checked) }
                    ProgressBar { visible:endpoint.input&&(root.entry.settings||{}).showInputMeter!==false;Layout.fillWidth:true;from:0;to:1;value:endpoint.reading.peak>=0?endpoint.reading.peak:0;palette.highlight:theme.accent;opacity:endpoint.reading.peak>=0?1:0.3 }
                    Label { visible:endpoint.input&&(root.entry.settings||{}).showInputMeter!==false;text:endpoint.reading.peak>=0?(root.ru?"Уровень сигнала · без записи":"Signal level · no recording"):(root.ru?"Индикатор сигнала недоступен":"Signal meter unavailable");color:theme.muted;font.pixelSize:9;Layout.fillWidth:true;wrapMode:Text.WordWrap }
                }
            }
            Label { text:root.ru?"Аудиосессии":"Audio sessions";color:theme.foreground;font.pixelSize:12 }
            Repeater { model:sessionModel
                ColumnLayout {
                    id: session
                    required property string sessionId
                    readonly property var modelData:root.sessions.find(s=>s.id===sessionId)||({})
                    Layout.fillWidth:true
                    Label { text:session.modelData.name;textFormat:Text.PlainText;Layout.fillWidth:true;elide:Text.ElideRight;color:theme.muted;font.pixelSize:10 }
                    RowLayout {
                        Layout.fillWidth:true
                        FluxSlider { id:sessionSlider;property real draft:0;Layout.fillWidth:true;from:0;to:100;stepSize:1;enabled:root.commandsEnabled;Binding {target:sessionSlider;property:"value";value:session.modelData.volume||0;when:!sessionSlider.pressed;restoreMode:Binding.RestoreNone} onPressedChanged:{if(pressed)draft=value;else if(enabled)root.service.setSessionVolume(root.entry.instanceId,session.sessionId,draft)} onMoved:{draft=value;if(!pressed&&enabled)root.service.setSessionVolume(root.entry.instanceId,session.sessionId,value)} }
                        FluxSwitch { checked:!!session.modelData.muted;enabled:root.commandsEnabled;Accessible.name:root.ru?"Выключить звук приложения":"Mute application";onClicked:root.service.setSessionMuted(root.entry.instanceId,session.modelData.id,checked) }
                    }
                }
            }
            Label { text:root.ru?"Выбор здесь управляет устройством. Системное устройство по умолчанию меняется в настройках Windows.":"Selection here chooses a device to control. Change Windows defaults in Windows settings.";Layout.fillWidth:true;wrapMode:Text.WordWrap;color:theme.muted;font.pixelSize:10 }
        }
    }
    Component { id:displayContent
        ColumnLayout {
            spacing:10
            FluxCombo { Layout.fillWidth:true;enabled:root.interactive;model:[{id:"",name:root.ru?"Автоматически":"Automatic"}].concat(root.reading.monitors||[]);textRole:"name";currentIndex:Math.max(0,model.findIndex(m=>m.id===((root.entry.settings||{}).monitor||"")));onActivated:root.choose("monitor",model[currentIndex].id) }
            DataRow { Layout.fillWidth:true;label:root.ru?"Аппаратная яркость":"Hardware brightness";value:root.reading.brightness>=0?Math.round(root.reading.brightness)+"%":"—" }
            FluxSlider { id:brightnessSlider;property real draft:0;objectName:"nativeBrightness";Layout.fillWidth:true;from:0;to:100;stepSize:1;enabled:root.commandsEnabled&&!!root.reading.canSet;Binding {target:brightnessSlider;property:"value";value:root.reading.brightness>=0?root.reading.brightness:0;when:!brightnessSlider.pressed;restoreMode:Binding.RestoreNone} onPressedChanged:{if(pressed)draft=value;else if(enabled)root.service.setBrightness(root.entry.instanceId,draft)} onMoved:{draft=value;if(!pressed&&enabled)root.service.setBrightness(root.entry.instanceId,value)} }
            Flow { Layout.fillWidth:true;spacing:6;Repeater { model:(root.entry.settings||{}).presets||[25,50,75,100];FluxButton { required property var modelData;text:modelData+"%";enabled:root.commandsEnabled&&!!root.reading.canSet;onClicked:root.service.setBrightness(root.entry.instanceId,Number(modelData)) } } }
            Label { text:root.reading.canSet?(root.ru?"Управление через ":"Control via ")+(root.reading.method||""):(root.ru?"Дисплей не предоставил поддерживаемый аппаратный интерфейс яркости.":"This display did not provide a supported hardware brightness interface.");Layout.fillWidth:true;wrapMode:Text.WordWrap;color:theme.muted;font.pixelSize:10 }
        }
    }
    Component { id:powerContent
        ColumnLayout {
            spacing:10
            Label { text:root.ru?"План питания Windows":"Windows power plan";color:theme.muted;font.pixelSize:11 }
            FluxCombo { objectName:"nativePowerScheme";Layout.fillWidth:true;enabled:root.commandsEnabled&&root.reading.state==="ready";model:root.reading.schemes||[];textRole:"name";currentIndex:model.findIndex(m=>m.id===root.reading.activeId);onActivated:root.service.activateScheme(root.entry.instanceId,model[currentIndex].id) }
            DataRow { Layout.fillWidth:true;label:root.ru?"Заряд":"Battery";value:systemWidgets.battery.present&&systemWidgets.battery.percent>=0?Math.round(systemWidgets.battery.percent)+"%":"—" }
            DataRow { Layout.fillWidth:true;label:root.ru?"Источник питания":"Power source";value:systemWidgets.battery.ac===1?(root.ru?"Электросеть":"AC power"):systemWidgets.battery.ac===0?(root.ru?"Батарея":"Battery"):"—" }
        }
    }
    Component { id:notificationContent
        ColumnLayout {
            spacing:10
            Label { text:root.ru?"История уведомлений недоступна в этой сборке":"Notification history is unavailable in this build";color:theme.foreground;font.pixelSize:15;Layout.fillWidth:true;wrapMode:Text.WordWrap }
            Label { text:root.ru?"Для чтения уведомлений Windows нужен доступ через пакет приложения. Откройте системные настройки или нажмите Win+N, чтобы увидеть центр уведомлений.":"Reading Windows notifications requires access through an application package. Open Windows settings, or press Win+N to view Notification Center.";color:theme.muted;font.pixelSize:11;Layout.fillWidth:true;wrapMode:Text.WordWrap }
        }
    }
}

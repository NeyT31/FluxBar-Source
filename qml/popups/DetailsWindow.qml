import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"
import "../widgets"
import "../components/Format.js" as Format
import "../components/WidgetValues.js" as Values
FluxPopup {
    id:win
    objectName:"detailsWindow"
    width:Math.min(420,panelController.availableWidth-16);height:Math.min(panelController.availableHeight,Math.max(260,detailsColumn.implicitHeight+40))
    onHeightChanged:if(visible){let p=panelController.popupPosition(width,height);x=p.x;y=p.y}
    visible:false;color:"transparent";title:ru?"FluxBar · Подробности":"FluxBar · Details";flags:Qt.Tool|Qt.FramelessWindowHint|Qt.WindowStaysOnTopHint
    property string kind:"cpu"
    property string instanceId:""
    property string leasedInstanceId:""
    function syncLease(){
        const next=visible?instanceId:""
        if(leasedInstanceId===next)return
        if(leasedInstanceId)widgetManager.engine.setInstanceViewActive(leasedInstanceId,false)
        leasedInstanceId=next
        if(leasedInstanceId)widgetManager.engine.setInstanceViewActive(leasedInstanceId,true)
    }
    onInstanceIdChanged:syncLease()
    Component.onDestruction:if(leasedInstanceId)widgetManager.engine.setInstanceViewActive(leasedInstanceId,false)
    property var instance:widgetManager.engine.instances.find(w=>w.instanceId===instanceId)||Object.assign({},widgetManager.engine.catalog.find(w=>w.typeId===kind)||{},{typeId:kind,settings:{}})
    property var options:instance.settings||({})
    property bool ru:settings.language==="ru"
    property var info:kind==="music"&&!instanceId?mediaService.data:Values.dataFor(kind,options,instanceId)
    readonly property bool newType:["clipboard","thermal","storage","focus","notes","planner","audio","display","notifications","power","github","currency","process","fps"].indexOf(kind)>=0
    function setOption(key,value){if(!instanceId)return;let next=Object.assign({},options);next[key]=value;widgetManager.engine.updateInstance(instanceId,{settings:next})}
    function mediaCommand(command){if(instanceId)mediaService.commandForSession(options.session||"",command);else mediaService.command(command)}
    property var samples:kind==="cpu"?hardware.cpuHistory:hardware.ramHistory
    property var networkHistory:(systemWidgets.histories.interfaces||{})[info.id]||({download:[],upload:[]})
    property string dataState:Values.dataFor(kind,options,instanceId).state||"unavailable"
    onVisibleChanged:{syncLease();if(visible) {card.opacity=0;card.scale=0.96;fade.restart();grow.restart()}}
    NumberAnimation {id:fade;target:card;property:"opacity";to:1;duration:theme.duration(260)}
    NumberAnimation {id:grow;target:card;property:"scale";to:1;duration:theme.duration(280);easing.type:Easing.OutCubic}
    FluxGlassSurface {
        id:card;anchors.fill:parent;radius:22;tint:theme.surface
        ScrollView {id:detailScroll;anchors.fill:parent;anchors.margins:20;clip:true
        ColumnLayout {id:detailsColumn
            width:Math.max(160,detailScroll.width-12);height:Math.max(implicitHeight,detailScroll.height);spacing:12
            RowLayout {Layout.fillWidth:true
                Label {text:win.instance.name||(win.kind==="cpu"?(win.ru?"Процессор":"Processor"):win.kind==="ram"?(win.ru?"Оперативная память":"Memory"):win.kind==="gpu"?(win.ru?"Видеокарта":"Graphics"):win.kind==="network"?(win.ru?"Интернет":"Internet"):win.kind==="battery"?(win.ru?"Батарея":"Battery"):win.kind==="music"?(win.ru?"Музыка":"Music"):win.kind==="codex"?"Codex":win.kind==="happ"?"Happ VPN":(win.ru?"Календарь":"Calendar"));color:theme.foreground;font.pixelSize:18;font.weight:Font.DemiBold;Layout.fillWidth:true}
                IconButton {glyph:"close";onClicked:win.dismiss();Accessible.name:win.ru?"Закрыть":"Close"}
            }
            Label {visible:win.kind!=="clock";text:Format.status(win.dataState,win.ru);color:win.dataState==="ready"?theme.accent:theme.muted;font.pixelSize:11;Layout.fillWidth:true;wrapMode:Text.WordWrap}
            Loader {active:win.visible&&win.newType;visible:active;Layout.fillWidth:true;Layout.preferredHeight:item?Math.min(640,item.implicitHeight):0;sourceComponent:Component {NewWidgetContent {entry:win.instance;interactive:true}}}
            ColumnLayout {visible:win.kind==="cpu"||win.kind==="ram";Layout.fillWidth:true;Layout.fillHeight:true;spacing:12
                Label {text:win.kind==="cpu"?(hardware.cpuState==="ready"?Format.number(hardware.cpu,"%"):"—"):(hardware.ramState==="ready"?hardware.ramUsedGb.toFixed(1)+" / "+hardware.ramTotalGb.toFixed(1)+(win.ru?" ГиБ":" GiB"):"—");color:theme.foreground;font.pixelSize:32;font.weight:Font.DemiBold}
                FluxBentoCard {Layout.fillWidth:true;Layout.fillHeight:true;Layout.minimumHeight:160
                    HistoryChart {anchors.fill:parent;values:win.samples}
                }
                Label {text:win.samples.length<2?(win.ru?"Сбор истории…":"Collecting history…"):(win.ru?"История: ":"History: ")+win.samples.length+(win.ru?" измерений · 0–100%":" samples · 0–100%");color:theme.muted;font.pixelSize:11}
            }
            ColumnLayout {visible:win.kind==="gpu";Layout.fillWidth:true;spacing:14
                FluxSparkline {Layout.fillWidth:true;values:systemWidgets.histories.gpu}
                Label {text:Format.number(win.info.usage,"%");font.pixelSize:34;font.weight:Font.DemiBold;color:theme.foreground}
                DataRow {Layout.fillWidth:true;label:win.ru?"Адаптер":"Adapter";value:win.info.name||"—"}
                DataRow {Layout.fillWidth:true;label:win.ru?"Выделенная видеопамять":"Dedicated VRAM";value:Format.bytes(win.info.dedicatedUsed,win.ru)+" / "+Format.bytes(win.info.dedicatedTotal,win.ru)}
                DataRow {Layout.fillWidth:true;label:win.ru?"Общая память · используется":"Shared memory · used";value:Format.bytes(win.info.sharedUsed,win.ru)}
                DataRow {Layout.fillWidth:true;label:win.ru?"Температура":"Temperature";value:typeof win.info.temperature==="number"&&win.info.temperature>=0?Math.round(win.info.temperature)+" °C":(win.ru?"Датчик недоступен":"Sensor unavailable")}
                Label {text:win.ru?"Загрузка самого занятого GPU-движка. VRAM — общая по адаптеру, не только FluxBar.":"Busiest GPU engine. VRAM is adapter-wide, not just FluxBar.";color:theme.muted;font.pixelSize:11;Layout.fillWidth:true;wrapMode:Text.WordWrap}
            }
            ColumnLayout {visible:win.kind==="network";Layout.fillWidth:true;spacing:16
                FluxSparkline {Layout.fillWidth:true;values:win.networkHistory.download}
                FluxSparkline {Layout.fillWidth:true;values:win.networkHistory.upload;lineColor:theme.warning}
                DataRow {Layout.fillWidth:true;label:win.ru?"Входящая скорость":"Download";value:Format.speed(win.info.receivedBps,win.ru)}
                DataRow {Layout.fillWidth:true;label:win.ru?"Исходящая скорость":"Upload";value:Format.speed(win.info.sentBps,win.ru)}
                Label {text:win.ru?"Сетевой интерфейс":"Network interface";color:theme.muted}
                FluxCombo {model:win.info.interfaces||[];textRole:"name";Layout.fillWidth:true;currentIndex:{let list=win.info.interfaces||[];return list.findIndex(i=>i.id===win.info.id)}
onActivated:{if(win.instanceId)win.setOption("interface",model[currentIndex].id);else settings.networkInterface=model[currentIndex].id}}
                FluxButton {text:win.ru?"Выбирать автоматически":"Select automatically";onClicked:{if(win.instanceId)win.setOption("interface","");else settings.networkInterface=""}}
                Label {text:win.ru?"Скорость выбранного интерфейса без двойного суммирования TUN и физической сети.":"One interface at a time, without counting both tunnel and physical traffic.";color:theme.muted;font.pixelSize:11;Layout.fillWidth:true;wrapMode:Text.WordWrap}
            }
            ColumnLayout {visible:win.kind==="battery";Layout.fillWidth:true;spacing:18
                FluxBattery {visible:!!win.info.present;value:typeof win.info.percent==="number"?win.info.percent:-1;charging:win.info.charging===true;Layout.preferredWidth:150;Layout.preferredHeight:70;Layout.alignment:Qt.AlignHCenter}
                Label {text:win.info.present?Format.number(win.info.percent,"%"):win.info.ac===1?(win.ru?"От сети":"AC power"):"—";color:theme.foreground;font.pixelSize:34;font.weight:Font.DemiBold}
                DataRow {Layout.fillWidth:true;label:win.ru?"Источник питания":"Power source";value:win.info.ac===1?(win.ru?"Электросеть":"AC"):win.info.ac===0?(win.ru?"Батарея":"Battery"):"—"}
                DataRow {Layout.fillWidth:true;label:win.ru?"Зарядка":"Charging";value:typeof win.info.charging!=="boolean"?"—":win.info.charging?(win.ru?"Да":"Yes"):(win.ru?"Нет":"No")}
                DataRow {Layout.fillWidth:true;label:win.ru?"Оставшееся время · Windows":"Remaining · Windows";value:win.info.seconds>=0&&win.info.ac!==1?Math.floor(win.info.seconds/3600)+(win.ru?" ч ":" h ")+Math.floor(win.info.seconds%3600/60)+(win.ru?" мин":" min"):(win.ru?"Неизвестно":"Unknown")}
            }
            ColumnLayout {visible:win.kind==="music";Layout.fillWidth:true;spacing:10
                RowLayout {spacing:14;Layout.fillWidth:true
                    Rectangle {width:90;height:90;radius:14;color:"#313843";clip:true
                        Image {anchors.fill:parent;source:win.info.artwork||"";fillMode:Image.PreserveAspectFit}
                    }
                    ColumnLayout {Layout.fillWidth:true
                        Label {text:win.info.title||(win.dataState==="ready"?(win.ru?"Без названия":"Untitled"):Format.status(win.dataState,win.ru));font.pixelSize:16;font.weight:Font.DemiBold;color:theme.foreground;Layout.fillWidth:true;wrapMode:Text.WordWrap;maximumLineCount:2;elide:Text.ElideRight}
                        Label {text:win.info.artist||"";color:theme.muted;Layout.fillWidth:true;elide:Text.ElideRight}
                    }
                }
                FluxProgress {Layout.fillWidth:true;value:win.info.duration>0?Math.min(1,win.info.position/win.info.duration):0}
                RowLayout {Layout.alignment:Qt.AlignHCenter
                    IconButton {glyph:"previous";enabled:!!win.info.canPrevious;onClicked:win.mediaCommand("previous");Accessible.name:win.ru?"Предыдущий трек":"Previous track"}
                    IconButton {glyph:win.info.playing?"pause":"play";enabled:!!win.info.canToggle;onClicked:win.mediaCommand("toggle");Accessible.name:win.ru?"Воспроизведение / пауза":"Play / pause"}
                    IconButton {glyph:"next";enabled:!!win.info.canNext;onClicked:win.mediaCommand("next");Accessible.name:win.ru?"Следующий трек":"Next track"}
                }
                Label {text:win.ru?"Медиасессия":"Media session";color:theme.muted}
                FluxCombo {model:win.info.sessions||[];textRole:"name";Layout.fillWidth:true;currentIndex:{let s=win.info.sessions||[];return s.findIndex(i=>i.id===win.info.sessionId)}
onActivated:{if(win.instanceId)win.setOption("session",model[currentIndex].id);else mediaService.selectedSession=model[currentIndex].id}}
                Label {visible:win.info.commandAccepted===false;text:win.ru?"Приложение отклонило команду.":"The media app declined the command.";color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
            }
            ColumnLayout {visible:win.kind==="codex";Layout.fillWidth:true;spacing:10
                RowLayout {Layout.fillWidth:true;spacing:22
                    FluxProgressRing {value:codex.primaryRemaining<0?-1:codex.primaryRemaining/100;color:codex.primaryRemaining<15?theme.warning:theme.accent}
                    FluxMetric {Layout.fillWidth:true;label:win.ru?"Остаток основного окна":"Primary window remaining";value:Format.number(codex.primaryRemaining,"%");caption:Format.reset(codex.primaryReset,win.ru)}
                }
                DataRow {Layout.fillWidth:true;label:win.ru?"Основной лимит · осталось":"Primary window · remaining";value:Format.number(codex.primaryRemaining,"%")}
                FluxProgress {Layout.fillWidth:true;visible:codex.primaryRemaining>=0;value:Math.max(0,codex.primaryRemaining)/100}
                DataRow {Layout.fillWidth:true;label:win.ru?"Восстановление":"Resets";value:Format.reset(codex.primaryReset,win.ru)}
                DataRow {Layout.fillWidth:true;label:codex.secondaryMinutes===10080?(win.ru?"Недельный лимит · осталось":"Weekly window · remaining"):(win.ru?"Дополнительный лимит":"Secondary window");value:Format.number(codex.secondaryRemaining,"%")}
                FluxProgress {Layout.fillWidth:true;visible:codex.secondaryRemaining>=0;value:Math.max(0,codex.secondaryRemaining)/100}
                DataRow {Layout.fillWidth:true;label:win.ru?"Восстановление":"Resets";value:Format.reset(codex.secondaryReset,win.ru)}
                FluxButton {text:win.ru?"Обновить":"Refresh";enabled:codex.state!=="disabled"&&codex.state!=="loading";onClicked:codex.refresh()}
                Label {text:(win.ru?"Обновлено: ":"Updated: ")+(codex.lastUpdated>0?new Date(codex.lastUpdated*1000).toLocaleTimeString(Qt.locale(win.ru?"ru_RU":"en_US")):"—");color:theme.muted;font.pixelSize:11}
            }
            ColumnLayout {visible:win.kind==="happ";Layout.fillWidth:true;spacing:14
                DataRow {Layout.fillWidth:true;label:win.ru?"Процесс Happ":"Happ process";value:typeof win.info.running!=="boolean"?"—":win.info.running?(win.ru?"Запущен":"Running"):(win.ru?"Не запущен":"Stopped")}
                DataRow {Layout.fillWidth:true;label:win.ru?"TUN-интерфейс":"TUN interface";value:typeof win.info.tunnelUp!=="boolean"?"—":win.info.tunnelUp?(win.ru?"Поднят":"Up"):(win.ru?"Не обнаружен активным":"Not detected as active")}
                Label {text:win.ru?"Эти признаки не подтверждают VPN-соединение. Сервер, профиль, страна и подписка недоступны через подтверждённый API.":"These signals do not verify a VPN connection. Server, profile, country and subscription are unavailable through a confirmed API.";color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
                FluxButton {text:win.ru?"Открыть Happ":"Open Happ";onClicked:systemWidgets.openHapp()}
            }
            CalendarPanel {visible:win.kind==="clock";Layout.fillWidth:true;Layout.fillHeight:true;Layout.minimumHeight:360}
            Loader {active:["calendar","weather","screen"].includes(win.kind)||win.kind.indexOf("plugin:")===0;visible:active;Layout.fillWidth:true;Layout.fillHeight:true;Layout.minimumHeight:320;sourceComponent:Component {WidgetPresentation {entry:win.instance;onSettingsRequested:{settingsWindowController.open();if(settingsWindowController.window)settingsWindowController.window.section=3}}}}
            Item {Layout.fillHeight:true;visible:win.kind!=="cpu"&&win.kind!=="ram"&&win.kind!=="clock"}
        }
        }
    }
}

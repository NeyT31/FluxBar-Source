.import "Format.js" as Format
function dataFor(id,options,instanceId) {
    options=options||{}
    if(String(id).indexOf("plugin:")===0&&typeof pluginManager!=="undefined"){const snapshot=pluginManager.snapshot;return snapshot?pluginManager.dataFor(id,options,instanceId||""):({state:"unavailable"})}
    if(["clipboard","focus","notes","planner"].indexOf(id)>=0&&typeof productivityService!=="undefined"){const snapshot=productivityService.snapshot;return snapshot?productivityService.dataFor(id,options,instanceId||""):({state:"unavailable"})}
    if(["thermal","storage","process","fps"].indexOf(id)>=0&&typeof resourceMonitorService!=="undefined"){const snapshot=resourceMonitorService.snapshot;return snapshot?resourceMonitorService.dataFor(id,options,instanceId||""):({state:"unavailable"})}
    if(["audio","display","power","notifications"].indexOf(id)>=0&&typeof nativeControlsService!=="undefined"){const snapshot=nativeControlsService.snapshot;return snapshot?nativeControlsService.dataFor(id,options,instanceId||""):({state:"unavailable"})}
    if(["github","currency"].indexOf(id)>=0&&typeof onlineWidgetService!=="undefined"){const snapshot=onlineWidgetService.snapshot;return snapshot?onlineWidgetService.dataFor(id,options,instanceId||""):({state:"unavailable"})}
    if(id==="cpu") return {state:hardware.cpuState,value:hardware.cpu}
    if(id==="ram") return {state:hardware.ramState,value:hardware.ramPercent}
    if(id==="gpu") return systemWidgets.gpu
    if(id==="network") {let snapshot=systemWidgets.network;if(snapshot.state==="disabled")return snapshot;return systemWidgets.networkFor(options.interface!==undefined?options.interface:settings.networkInterface)}
    if(id==="battery") return systemWidgets.battery
    if(id==="happ") return systemWidgets.happ
    if(id==="music") {let snapshot=mediaService.data;if(snapshot.state==="disabled")return snapshot;return mediaService.sessionData(options.session||"")}
    if(id==="codex") return {state:codex.state,value:codex.primaryRemaining}
    if(id==="clock") return {state:"ready",time:options.seconds?clockService.secondsTime:clockService.time,date:options.date===false?"":clockService.date}
    if(id==="calendar") return {state:"ready",time:clockService.time,date:clockService.fullDate}
    if(id==="weather") return typeof ambientService!=="undefined"?ambientService.weather:{state:"unavailable"}
    if(id==="screen") return {state:typeof ambientService!=="undefined"&&ambientService.screenActive?"ready":"disabled",seconds:typeof ambientService!=="undefined"?ambientService.screenSeconds:0}
    return {state:"unavailable"}
}
function primary(id,compact,ru,options,instanceId) {
    let d=dataFor(id,options,instanceId)
    if(String(id).indexOf("plugin:")===0)return d.state==="ready"?String(d.value||"—"):"—"
    if(id==="cpu"||id==="ram"||id==="codex") return d.state==="ready"?Format.number(d.value,"%"):"—"
    if(id==="gpu") return Format.number(d.usage,"%")
    if(id==="network") return Format.speed(d.receivedBps,ru)
    if(id==="battery") return d.present?Format.number(d.percent,"%"):d.ac===1?(ru?"Сеть":"AC"):"—"
    if(id==="happ"&&typeof d.running!=="boolean") return "—"
    if(id==="happ") return compact?(d.running?"?":"—"):d.running?"Happ":(ru?"Не запущен":"Stopped")
    if(id==="music") return d.state!=="ready"?"—":d.playing?(ru?"Играет":"Playing"):(ru?"Пауза":"Paused")
    if(id==="clock") return d.time||"—"
    if(id==="calendar") return clockService.shortDate
    if(id==="weather") return d.state==="ready"?Math.round(d.temperature)+"°":"—"
    if(id==="screen") return d.state==="ready"?Math.floor(d.seconds/60)+(ru?" мин":" min"):"—"
    if(["clipboard","notes","planner"].indexOf(id)>=0)return d.state==="ready"?String((d.items||[]).length):"—"
    if(id==="focus"){const seconds=d.mode==="stopwatch"?d.elapsedSeconds:d.remainingSeconds;return typeof seconds==="number"?Math.floor(seconds/60)+":"+String(Math.floor(seconds%60)).padStart(2,"0"):"—"}
    if(id==="thermal")return typeof d.gpuTemperature==="number"&&d.gpuTemperature>=0?Math.round(d.gpuTemperature)+"°":typeof d.cpuTemperature==="number"&&d.cpuTemperature>=0?Math.round(d.cpuTemperature)+"°":"—"
    if(id==="storage")return typeof d.usedPercent==="number"?Math.round(d.usedPercent)+"%":"—"
    if(id==="fps")return typeof d.fps==="number"&&d.fps>=0?"CSV "+d.fps.toFixed(0):"CSV —"
    if(id==="process")return (d.rows||[]).length?(d.rows[0].name||"—"):"—"
    if(id==="audio")return d.output&&typeof d.output.volume==="number"?Math.round(d.output.volume)+"%":"—"
    if(id==="display")return typeof d.brightness==="number"?Math.round(d.brightness)+"%":"—"
    if(id==="power")return ru?"Питание":"Power"
    if(id==="notifications")return "Win+N"
    if(id==="github")return d.state==="ready"?String((d.repositories||[]).length)+(ru?" репо":" repos"):"GitHub"
    if(id==="currency"){const item=(d.items||[])[0];return item&&item.state==="ready"?Number(item.value).toFixed(2)+" "+item.currency:"—"}
    return ""
}
function secondary(id,ru,options,instanceId) {let d=dataFor(id,options,instanceId);return String(id).indexOf("plugin:")===0?String(d.caption||""):id==="clock"?d.date||"":id==="network"?Format.speed(d.sentBps,ru):id==="weather"?d.place||"":id==="currency"?String(d.source||"")+" · "+String(d.asOf||""):id==="fps"?(ru?"Запись кадров":"Frame capture"):""}

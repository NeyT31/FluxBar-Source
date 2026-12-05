#include "ResourceMonitorService.h"
#include "platform/windows/ResourceMonitorSystem.h"
#include <QDir>
#include <QFileInfo>
#include <QSet>
#include <QtConcurrent>
#include <algorithm>
#include <cmath>

namespace {
const QStringList types{"thermal","storage","process","fps"};
QString capturePath(const QVariantMap &options){auto value=options["provider"].toString().trimmed();if(value.startsWith("presentmon-csv:",Qt::CaseInsensitive))value=value.mid(15);return QDir::cleanPath(QDir::fromNativeSeparators(value));}
void append(QVariantList &values,const QVariant &value){values.append(value);if(values.size()>90)values.removeFirst();}
}
ResourceMonitorService::ResourceMonitorService(QObject *parent):QObject(parent),m_system(std::make_shared<ResourceMonitorSystem>()){
    m_clock.start();m_timer.setTimerType(Qt::CoarseTimer);
    for(const auto &type:types)m_snapshot[type]=QVariantMap{{"state","disabled"}};
    connect(&m_timer,&QTimer::timeout,this,&ResourceMonitorService::refresh);
    connect(&m_watcher,&QFutureWatcher<QVariantMap>::finished,this,[this]{
        const auto result=m_watcher.result();
        if(m_requestedGeneration==m_generation){
            for(auto it=result.cbegin();it!=result.cend();++it)if(requested(it.key()))m_snapshot[it.key()]=it.value();
            if(result.contains("storage"))appendHistories();publishThermal();emit changed();
        }
        else if(active()||m_cleanupNeeded)refresh();
    });
}
ResourceMonitorService::~ResourceMonitorService(){m_timer.stop();if(m_cancel)m_cancel->store(true);m_watcher.waitForFinished();}
bool ResourceMonitorService::requested(const QString &type) const {for(const auto &row:m_instances)if(row.toMap()["typeId"]==type)return true;return false;}

void ResourceMonitorService::configure(const QVariantList &instances){
    QVariantList normalized;
    for(const auto &value:instances){const auto row=value.toMap();if(!types.contains(row["typeId"].toString())||!row["enabled"].toBool())continue;
        normalized.append(QVariantMap{{"instanceId",row["instanceId"]},{"typeId",row["typeId"]},
            {"refreshMs",qBound(250,row.value("refreshMs",2000).toInt(),3600000)},{"settings",row["settings"]}});}
    std::sort(normalized.begin(),normalized.end(),[](const auto &a,const auto &b){return a.toMap()["instanceId"].toString()<b.toMap()["instanceId"].toString();});
    if(normalized==m_instances)return;
    if(m_cancel)m_cancel->store(true);++m_generation;
    m_instances=normalized;m_lastRequested.clear();m_cleanupNeeded=true;
    int interval=3600000;bool native=false;
    for(const auto &value:m_instances){const auto row=value.toMap();if(row["typeId"]!="thermal"){native=true;interval=qMin(interval,row["refreshMs"].toInt());}}
    for(const auto &type:types)if(!requested(type)){m_snapshot[type]=QVariantMap{{"state","disabled"}};m_histories.remove(type);}
        else if(m_snapshot[type].toMap()["state"]=="disabled")m_snapshot[type]=QVariantMap{{"state","loading"}};
    if(native){m_timer.setInterval(interval);m_timer.start();}else m_timer.stop();
    publishThermal();emit changed();
    // Even the empty plan is sent once to release native PDH handles and baselines.
    refresh();
}

QVariantMap ResourceMonitorService::request() const {
    QVariantMap plan{{"storageEnabled",requested("storage")},{"processEnabled",requested("process")}};
    QHash<QString,int> intervals;QStringList drives,files;
    for(const auto &value:m_instances){const auto row=value.toMap();const auto type=row["typeId"].toString();
        intervals[type]=qMin(intervals.value(type,3600000),row["refreshMs"].toInt());
        if(type=="storage"){const auto drive=row["settings"].toMap()["drive"].toString().trimmed().toUpper();if(!drives.contains(drive))drives.append(drive);}
        if(type=="fps"&&row["settings"].toMap()["processId"].toULongLong()>0){const auto path=capturePath(row["settings"].toMap());if(path!="."&&!path.isEmpty()&&!files.contains(path)&&files.size()<16)files.append(path);}
    }
    const auto now=m_clock.elapsed();
    auto due=[&](const QString &type){return intervals.contains(type)&&(!m_lastRequested.contains(type)||now-m_lastRequested.value(type)>=intervals[type]);};
    plan["drives"]=drives;plan["storageDue"]=due("storage");plan["process"]=due("process");
    if(due("fps"))plan["fpsFiles"]=files;
    return plan;
}

void ResourceMonitorService::refresh(){
    if(m_watcher.isRunning())return;
    const auto plan=request();
    const bool due=plan["storageDue"].toBool()||plan["process"].toBool()||!plan["fpsFiles"].toStringList().isEmpty();
    // Release on transition to disabled, but do not spin a worker for a thermal proxy.
    if(!due && !m_cleanupNeeded)return;
    m_cleanupNeeded=false;
    m_requestedGeneration=m_generation;m_cancel=std::make_shared<std::atomic_bool>(false);
    const auto now=m_clock.elapsed();if(plan["storageDue"].toBool())m_lastRequested["storage"]=now;
    if(plan["process"].toBool())m_lastRequested["process"]=now;
    if(!plan["fpsFiles"].toStringList().isEmpty())m_lastRequested["fps"]=now;
    const auto system=m_system;const auto cancel=m_cancel;
    m_watcher.setFuture(QtConcurrent::run([system,plan,cancel]{
        try{return system->sample(plan,cancel);}
        catch(...){QVariantMap failed;for(const auto &type:QStringList{"storage","process","fps"})
            failed[type]=QVariantMap{{"state","unavailable"},{"reason","Resource sampling failed"}};return failed;}
    }));
}

void ResourceMonitorService::setGpuData(const QVariantMap &gpu){if(m_gpu==gpu)return;m_gpu=gpu;if(requested("thermal")){
    auto history=m_histories["thermal"].toMap();auto temperatures=history["gpu"].toList();
    const auto temperature=gpu.value("temperature",-1).toDouble();
    append(temperatures,gpu["state"]=="ready"&&std::isfinite(temperature)&&temperature>=0&&temperature<=150?temperature:-1);
    history["gpu"]=temperatures;m_histories["thermal"]=history;publishThermal();emit changed();}}
void ResourceMonitorService::publishThermal(){
    if(!requested("thermal"))return;
    bool valid=false;const auto temperature=m_gpu.value("temperature",-1).toDouble(&valid);
    valid=valid&&std::isfinite(temperature)&&temperature>=0&&temperature<=150&&m_gpu.value("state")=="ready";
    auto histories=m_histories["thermal"].toMap();
    // GPU samples arrive from the existing service; no CPU/ACPI approximation.
    const QVariantMap data{{"state",valid?"ready":"unavailable"},{"cpuTemperature",-1},{"cpuState","unavailable"},
        {"gpuTemperature",valid?temperature:-1},{"gpuState",valid?"ready":"unavailable"},{"gpuName",m_gpu.value("name")},
        {"history",histories},{"reason","CPU temperature requires a supported sensor; ACPI zones are not CPU package readings"}};
    m_snapshot["thermal"]=data;
}

void ResourceMonitorService::appendHistories(){
    if(requested("storage")){
        auto source=m_snapshot["storage"].toMap();auto rows=source["drives"].toList();auto histories=m_histories["storage"].toMap();
        QSet<QString> active;
        for(auto &value:rows){auto row=value.toMap();const auto id=row["id"].toString();active.insert(id);auto history=histories[id].toMap();
            for(const auto &key:QStringList{"readBps","writeBps","usedPercent"}){auto values=history[key].toList();append(values,row.value(key,-1));history[key]=values;}
            histories[id]=history;row["history"]=history;value=row;}
        for(const auto &key:histories.keys())if(!active.contains(key))histories.remove(key);
        m_histories["storage"]=histories;source["drives"]=rows;m_snapshot["storage"]=source;
    }
}

QVariantMap ResourceMonitorService::dataFor(const QString &type,const QVariantMap &options,const QString &instanceId) const {
    if(!types.contains(type))return {{"state","unavailable"}};
    if(!instanceId.isEmpty()){
        bool enabled=false;for(const auto &value:m_instances){const auto row=value.toMap();if(row["instanceId"]==instanceId&&row["typeId"]==type){enabled=true;break;}}
        if(!enabled)return {{"state","disabled"}};
    }
    auto result=m_snapshot[type].toMap();if(result["state"]=="disabled")return result;
    if(type=="thermal"){
        result["cpuWarning"]=qBound(40,options.value("cpuWarning",90).toInt(),110);result["gpuWarning"]=qBound(40,options.value("gpuWarning",85).toInt(),110);
        result["warning"]=result["gpuTemperature"].toDouble()>=result["gpuWarning"].toDouble()&&result["gpuState"]=="ready";
    }else if(type=="storage"){
        QString selected=options["drive"].toString().trimmed().toUpper();if(selected.isEmpty())selected=result["systemDrive"].toString();if(selected.size()>2)selected=selected.left(2);
        QVariantMap drive;for(const auto &value:result["drives"].toList())if(value.toMap()["id"]==selected){drive=value.toMap();break;}
        if(drive.isEmpty())return {{"state",result["state"]=="loading"?"loading":"unavailable"},{"reason","The selected local volume is unavailable"},{"id",selected},{"drives",result["drives"]}};
        drive["drives"]=result["drives"];drive["lowSpacePercent"]=qBound(1,options.value("lowSpacePercent",10).toInt(),50);
        drive["warning"]=drive["state"]=="ready"&&100-drive["usedPercent"].toDouble()<=drive["lowSpacePercent"].toDouble();return drive;
    }else if(type=="process"){
        auto rows=result["rows"].toList();const auto query=options["search"].toString().trimmed();
        rows.erase(std::remove_if(rows.begin(),rows.end(),[&](const auto &value){const auto row=value.toMap();return !query.isEmpty()&&!row["name"].toString().contains(query,Qt::CaseInsensitive)&&!row["pid"].toString().contains(query);}),rows.end());
        const auto key=options["sort"]=="ram"?QString("ramBytes"):QString("cpu");
        std::stable_sort(rows.begin(),rows.end(),[&](const auto &a,const auto &b){return a.toMap().value(key,-1).toDouble()>b.toMap().value(key,-1).toDouble();});
        result["totalMatches"]=rows.size();while(rows.size()>qBound(1,options.value("limit",8).toInt(),50))rows.removeLast();result["rows"]=rows;
    }else if(type=="fps"){
        const auto path=capturePath(options);
        if(path.isEmpty()||path==".")return {{"state","unconfigured"},{"reason","Choose a PresentMon CSV capture"},{"capture",true}};
        result=result["files"].toMap().value(path,QVariantMap{{"state","loading"}}).toMap();
        auto streams=result["streams"].toList();const auto pid=options.value("processId",0).toULongLong();
        if(!pid)return {{"state","unconfigured"},{"reason","Choose the application process ID"},{"capture",true}};
        streams.erase(std::remove_if(streams.begin(),streams.end(),[&](const auto &row){return row.toMap()["pid"].toULongLong()!=pid;}),streams.end());
        std::sort(streams.begin(),streams.end(),[](const auto &a,const auto &b){return a.toMap()["frames"].toInt()>b.toMap()["frames"].toInt();});
        result["streams"]=streams;result["capture"]=true;
        if(streams.isEmpty()){
            if(result["state"]!="loading"){
                result["state"]="unavailable";if(result["reason"].toString().isEmpty())result["reason"]="No valid frames for the selected process";
            }
        }
        else {const auto stream=streams.first().toMap();for(auto it=stream.cbegin();it!=stream.cend();++it)result[it.key()]=it.value();if(stream["staleStream"].toBool())result["state"]="stale";}
    }
    return result;
}
bool ResourceMonitorService::openTaskManager(){return ResourceMonitorSystem::openTaskManager();}

#include "NativeControlsService.h"
#include "platform/windows/WindowSystem.h"
#include <QCoreApplication>
#include <QDir>
#include <QJsonDocument>
#include <QTimer>
#include <QUuid>
#include <cmath>

namespace {
const QStringList types{"audio","display","power","notifications"};
QVariantMap state(const QString &value){return {{"state",value}};}
QVariantMap selected(const QVariantList &list,const QString &id){for(const auto &v:list){const auto m=v.toMap();if(m["id"].toString()==id)return m;}return {};}
bool percentage(double n){return std::isfinite(n)&&n>=0&&n<=100;}
}
NativeControlsService::NativeControlsService(QObject *parent):NativeControlsService(Transport{},parent){}
NativeControlsService::NativeControlsService(Transport transport,QObject *parent):QObject(parent),m_transport(std::move(transport)) {
    for(const auto &type:types)m_snapshot[type]=state("disabled");
    m_poll.setInterval(1000);connect(&m_poll,&QTimer::timeout,this,&NativeControlsService::refresh);
    m_timeout.setSingleShot(true);m_timeout.setInterval(8000);
    connect(&m_timeout,&QTimer::timeout,this,[this]{failed("Windows provider timed out / Превышено время ожидания Windows");});
    connect(&m_process,&QProcess::readyReadStandardOutput,this,[this]{
        m_buffer+=m_process.readAllStandardOutput();
        if(m_buffer.size()>2*1024*1024){failed("Oversized Windows response / Слишком большой ответ Windows");return;}
        const auto newline=m_buffer.indexOf('\n');if(newline<0)return;
        const auto bytes=m_buffer.left(newline);m_buffer.remove(0,newline+1);
        QJsonParseError error;const auto json=QJsonDocument::fromJson(bytes,&error);
        if(error.error!=QJsonParseError::NoError||!json.isObject()){failed("Invalid Windows response / Некорректный ответ Windows");return;}
        accept(json.toVariant().toMap());
    });
    connect(&m_process,&QProcess::errorOccurred,this,[this](QProcess::ProcessError){if(!m_stopping)failed("Windows helper is unavailable / Помощник Windows недоступен");});
    connect(&m_process,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[this](int,QProcess::ExitStatus){if(!m_stopping&&m_busy)failed("Windows helper exited / Помощник Windows завершился");});
}
NativeControlsService::~NativeControlsService(){stop();}
void NativeControlsService::stop(){
    m_stopping=true;m_timeout.stop();m_poll.stop();m_commands.clear();m_busy=false;m_buffer.clear();
    if(m_process.state()!=QProcess::NotRunning){m_process.kill();m_process.waitForFinished(300);}
    m_stopping=false;
}
void NativeControlsService::configure(const QVariantList &instances){
    QVariantMap next;int interval=3600000;QMap<QString,int> periods;
    for(const auto &v:instances){const auto m=v.toMap();const auto type=m["typeId"].toString();if(!types.contains(type)||!m["enabled"].toBool())continue;
        const auto id=m["instanceId"].toString();if(id.isEmpty()||id.size()>256||next.size()>=128)continue;
        const int period=qBound(type=="audio"?250:1000,m.value("refreshMs",type=="audio"?1000:5000).toInt(),3600000);
        // Presentation changes and RAM-only geometry previews must never reset
        // a source generation or terminate its in-flight helper operation.
        next[id]=QVariantMap{{"instanceId",id},{"typeId",type},{"enabled",true},{"settings",m["settings"].toMap()},{"refreshMs",period}};
        if(type!="notifications"){periods[type]=qMin(periods.value(type,3600000),period);interval=qMin(interval,period);}}
    if(next==m_instances)return;
    ++m_generation;stop();m_instances=next;m_intervals=periods;m_lastRead.clear();m_clock.start();m_error.clear();
    for(const auto &type:types){bool enabled=false;for(const auto &v:next)if(v.toMap()["typeId"]==type){enabled=true;break;}
        m_snapshot[type]=state(!enabled?"disabled":type=="notifications"?"unavailable":"loading");}
    if(!periods.isEmpty()){m_poll.setInterval(qMin(interval,60000));m_poll.start();refresh();}
    emit changed();
}
QVariantMap NativeControlsService::request(bool force) {
    QVariantMap r{{"op","read"}};
    const auto now=m_clock.elapsed();for(auto it=m_intervals.cbegin();it!=m_intervals.cend();++it)if(force||!m_lastRead.contains(it.key())||now-m_lastRead[it.key()]>=it.value()){r[it.key()]=true;m_lastRead[it.key()]=now;}
    bool meter=false;for(const auto &v:m_instances){const auto m=v.toMap();if(m["typeId"]=="audio"&&m["settings"].toMap().value("showInputMeter",true).toBool())meter=true;}
    r["meter"]=meter;return r;
}
void NativeControlsService::refresh(){if(m_busy||m_instances.isEmpty())return;const auto r=request();if(r.size()>2)send(r);}
void NativeControlsService::send(QVariantMap r){
    m_busy=true;m_request=r;m_sentGeneration=m_generation;m_timeout.start();emit changed();
    if(m_transport){const auto generation=m_generation;QTimer::singleShot(0,this,[this,r,generation]{if(generation==m_generation&&m_busy)accept(m_transport(r));});return;}
    if(m_process.state()==QProcess::NotRunning){
        m_process.setProgram(QDir(QCoreApplication::applicationDirPath()).filePath("FluxBarNativeControlsHost.exe"));m_process.setArguments({"--parent-pid",QString::number(QCoreApplication::applicationPid())});
        m_process.setProcessChannelMode(QProcess::SeparateChannels);m_process.start();
    }
    if(!m_busy||m_process.state()==QProcess::NotRunning)return;
    m_process.write(QJsonDocument::fromVariant(r).toJson(QJsonDocument::Compact)+'\n');
}
void NativeControlsService::accept(const QVariantMap &response){
    if(!m_busy)return;m_timeout.stop();m_busy=false;
    const auto previous=m_request;m_request.clear();
    if(m_sentGeneration==m_generation){
        if(previous["op"]=="command"){
            const bool success=response.value("success",false).toBool();if(!success)m_error="Windows rejected the change / Windows отклонила изменение";
            emit commandFinished(previous["instanceId"].toString(),success);
        }else for(const auto &type:types)if(previous.value(type).toBool())m_snapshot[type]=response.value(type,state("unavailable"));
    }
    emit changed();
    if(!m_commands.isEmpty()){send(m_commands.takeFirst());return;}
    if(previous["op"]=="command"){m_lastRead.remove(previous["type"].toString());refresh();}
}
void NativeControlsService::failed(const QString &message){
    const auto pending=m_request;++m_generation;stop();m_request.clear();m_error=message;
    for(const auto &type:types)if(m_snapshot[type].toMap()["state"]!="disabled")m_snapshot[type]=state("unavailable");
    if(pending["op"]=="command")emit commandFinished(pending["instanceId"].toString(),false);
    m_lastRead.clear();if(!m_intervals.isEmpty())m_poll.start();emit changed();
}
QVariantMap NativeControlsService::dataFor(const QString &type,const QVariantMap &options,const QString &id) const {
    if(!id.isEmpty()&&(!m_instances.contains(id)||m_instances[id].toMap()["typeId"]!=type))return state("disabled");
    const auto all=m_snapshot.value(type,state("disabled")).toMap();if(type!="audio"&&type!="display")return all;
    if(all["state"]!="ready")return all;
    if(type=="display"){
        auto pick=options.value("monitor").toString();if(pick.isEmpty())pick=all["defaultId"].toString();
        auto result=selected(all["monitors"].toList(),pick);if(result.isEmpty())result=state("unavailable");result["monitors"]=all["monitors"];return result;
    }
    QVariantMap result=all;
    for(const auto &direction:QStringList{"output","input"}){auto pick=options.value(direction+"Device").toString();if(pick.isEmpty())pick=all[direction+"Default"].toString();auto endpoint=selected(all[direction+"s"].toList(),pick);if(endpoint.isEmpty())endpoint=state("unavailable");result[direction]=endpoint;}
    return result;
}
bool NativeControlsService::enqueue(const QString &id,const QString &type,QVariantMap c){
    const auto instance=m_instances.value(id).toMap();if(instance.isEmpty()||instance["typeId"]!=type||m_commands.size()>=8)return false;
    m_error.clear();c["op"]="command";c["instanceId"]=id;c["type"]=type;if(m_busy)m_commands.append(c);else send(c);return true;
}
bool NativeControlsService::setVolume(const QString &id,bool input,double percent){
    if(!percentage(percent))return false;const auto row=m_instances.value(id).toMap();const auto data=dataFor("audio",row["settings"].toMap(),id)[input?"input":"output"].toMap();
    if(data["state"]!="ready"||!data["canVolume"].toBool())return false;return enqueue(id,"audio",{{"action","volume"},{"endpoint",data["id"]},{"value",percent}});
}
bool NativeControlsService::setMuted(const QString &id,bool input,bool muted){
    const auto row=m_instances.value(id).toMap();const auto data=dataFor("audio",row["settings"].toMap(),id)[input?"input":"output"].toMap();
    if(data["state"]!="ready"||!data["canVolume"].toBool())return false;return enqueue(id,"audio",{{"action","mute"},{"endpoint",data["id"]},{"value",muted}});
}
bool NativeControlsService::setSessionVolume(const QString &id,const QString &session,double percent){
    const auto row=m_instances.value(id).toMap();const auto data=dataFor("audio",row["settings"].toMap(),id);const auto s=selected(data["sessions"].toList(),session);
    if(!percentage(percent)||s.isEmpty()||s["endpoint"]!=data["output"].toMap()["id"])return false;
    return enqueue(id,"audio",{{"action","sessionVolume"},{"endpoint",s["endpoint"]},{"session",session},{"value",percent}});
}
bool NativeControlsService::setSessionMuted(const QString &id,const QString &session,bool muted){
    const auto row=m_instances.value(id).toMap();const auto data=dataFor("audio",row["settings"].toMap(),id);const auto s=selected(data["sessions"].toList(),session);
    if(s.isEmpty()||s["endpoint"]!=data["output"].toMap()["id"])return false;
    return enqueue(id,"audio",{{"action","sessionMute"},{"endpoint",s["endpoint"]},{"session",session},{"value",muted}});
}
bool NativeControlsService::setBrightness(const QString &id,double percent){
    const auto row=m_instances.value(id).toMap();const auto data=dataFor("display",row["settings"].toMap(),id);
    if(!percentage(percent)||data["state"]!="ready"||!data["canSet"].toBool())return false;
    return enqueue(id,"display",{{"action","brightness"},{"monitor",data["id"]},{"value",percent}});
}
bool NativeControlsService::activateScheme(const QString &id,const QString &scheme){
    if(QUuid(scheme).isNull()||selected(m_snapshot["power"].toMap()["schemes"].toList(),scheme).isEmpty())return false;
    return enqueue(id,"power",{{"action","scheme"},{"scheme",scheme}});
}
bool NativeControlsService::openSettings(const QString &id){
    const auto type=m_instances.value(id).toMap()["typeId"].toString();
    const QMap<QString,QString> pages{{"audio","ms-settings:sound"},{"display","ms-settings:display"},{"power","ms-settings:powersleep"},{"notifications","ms-settings:notifications"}};
    return pages.contains(type)&&WindowSystem::launchFile(pages[type])>32;
}

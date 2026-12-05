#include "PluginSession.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QDir>
#include <QJsonArray>
#include <QProcessEnvironment>
#include <QLibraryInfo>
PluginSession::PluginSession(QJsonObject manifest,QObject *parent):QObject(parent),m_manifest(std::move(manifest)){
    m_poll.setInterval(1000);m_deadline.setSingleShot(true);m_deadline.setInterval(3000);m_restart.setSingleShot(true);m_budget.start();
    connect(&m_poll,&QTimer::timeout,this,[this]{if(!m_pending)request("sample");});
    connect(&m_deadline,&QTimer::timeout,this,[this]{fail("Plugin response timed out",true);});
    connect(&m_restart,&QTimer::timeout,this,&PluginSession::start);
    connect(&m_process,&QProcess::started,this,[this]{if(!m_requested){stop();return;}if(!m_limits.attach(m_process.processId())){fail(m_limits.errorDetails(),false);return;}request("initialize");});
    connect(&m_process,&QProcess::readyReadStandardOutput,this,&PluginSession::receive);
    connect(&m_process,&QProcess::readyReadStandardError,this,[this]{if(m_process.readAllStandardError().size()>65536)fail("Plugin diagnostic limit exceeded",false);});
    connect(&m_process,&QProcess::errorOccurred,this,[this](QProcess::ProcessError error){if(!m_stopping&&!m_failed&&error==QProcess::FailedToStart)fail("Plugin Host could not start",true);});
    connect(&m_process,qOverload<int,QProcess::ExitStatus>(&QProcess::finished),this,[this](int,QProcess::ExitStatus){m_limits.close();if(!m_stopping&&!m_failed&&m_requested)fail("Plugin Host exited unexpectedly",true);});
}
PluginSession::~PluginSession(){m_requested=false;stop();if(m_process.state()!=QProcess::NotRunning){m_process.kill();m_process.waitForFinished(1000);}}
void PluginSession::setRequested(bool requested,int interval){m_interval=qBound(1000,interval,60000);m_poll.setInterval(m_interval);if(requested==m_requested)return;m_requested=requested;if(requested){m_restarts=0;m_budget.restart();start();}else stop();}
void PluginSession::retry(){if(!m_requested)return;m_restarts=0;m_budget.restart();stop();start();}
void PluginSession::start(){
    if(!m_requested)return;
    if(m_process.state()!=QProcess::NotRunning){m_restart.start(100);return;}
    m_stopping=false;m_failed=false;m_pending=0;m_decoder.reset();m_reading={{"state","loading"}};emit changed();
    const auto directory=QCoreApplication::applicationDirPath();m_process.setProgram(directory+"/FluxBarPluginHost.exe");m_process.setArguments({});m_process.setWorkingDirectory(directory);
    QProcessEnvironment environment;const auto inherited=QProcessEnvironment::systemEnvironment();
    for(const auto &key:QStringList{"SystemRoot","WINDIR","TEMP","TMP"})if(inherited.contains(key))environment.insert(key,inherited.value(key));
    environment.insert("PATH",directory+";"+QLibraryInfo::path(QLibraryInfo::BinariesPath)+";"+inherited.value("SystemRoot")+"/System32");m_process.setProcessEnvironment(environment);m_process.start();m_deadline.start();
}
void PluginSession::stop(){
    m_stopping=true;m_poll.stop();m_deadline.stop();m_restart.stop();m_pending=0;
    // Closing the resource job terminates only this owned host. Pipe EOF also
    // exits the synchronous host if the parent is torn down normally.
    m_process.closeWriteChannel();m_limits.close();if(m_process.state()!=QProcess::NotRunning)m_process.kill();
    m_reading={{"state","disabled"}};emit changed();
}
void PluginSession::request(const QString &op){
    if(!m_requested||m_pending||m_process.state()!=QProcess::Running)return;
    if(m_serial==2147483647){fail("Plugin request limit reached",false);return;}
    QJsonObject frame{{"protocol",1},{"id",++m_serial},{"op",op}};
    if(op=="initialize"){frame["manifest"]=m_manifest;frame["grants"]=QJsonArray{"clock.read"};}
    const auto bytes=PluginProtocol::encodeFrame(frame);if(bytes.isEmpty()){fail("Plugin request exceeds protocol limit",false);return;}
    m_pending=m_serial;m_operation=op;m_process.write(bytes);m_deadline.start();
}
void PluginSession::receive(){
    QString error;const auto frames=m_decoder.feed(m_process.readAllStandardOutput(),&error);
    if(m_decoder.failed()){fail(error,false);return;}
    for(const auto &frame:frames){
        if(!PluginProtocol::validateReply(frame)||!m_pending||frame["id"].toInt()!=m_pending||!frame["ok"].toBool()){fail("Invalid or unsolicited plugin reply",false);return;}
        const auto operation=m_operation;const auto data=frame["data"].toObject();m_pending=0;m_deadline.stop();
        if(operation=="initialize"){
            if(data["ready"]!=true||data["apiVersion"]!=1){fail("Incompatible Plugin Host handshake",false);return;}
            m_poll.start();request("sample");
        }else{
            const auto time=QDateTime::fromString(data["timestamp"].toString(),Qt::ISODateWithMs);
            if(operation!="sample"||data.size()!=5||data["state"]!="ready"||!time.isValid()||!data["unixMs"].isDouble()||qAbs(time.toMSecsSinceEpoch()-qint64(data["unixMs"].toDouble()))>1||qAbs(time.secsTo(QDateTime::currentDateTime()))>30){fail("Plugin sample is invalid or stale",false);return;}
            m_reading=data.toVariantMap();emit changed();
        }
    }
}
void PluginSession::fail(const QString &why,bool restart){
    if(m_failed)return;m_failed=true;m_poll.stop();m_deadline.stop();m_pending=0;m_limits.close();if(m_process.state()!=QProcess::NotRunning)m_process.kill();
    m_reading={{"state","error"},{"reason",why.left(512)}};emit changed();
    if(m_budget.elapsed()>60000){m_restarts=0;m_budget.restart();}
    if(restart&&m_requested&&m_restarts<2)m_restart.start(500*(1<<m_restarts++));
}

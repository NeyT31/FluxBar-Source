#include "CodexAdapter.h"
#include "platform/windows/SystemSampler.h"
#include <QJsonDocument>
#include <QDateTime>
#include <QFileInfo>
#include <cmath>
CodexAdapter::CodexAdapter(QObject *p):QObject(p) {
    m_timer.setInterval(300000); m_timeout.setSingleShot(true); m_timeout.setInterval(20000);
    connect(&m_timer,&QTimer::timeout,this,&CodexAdapter::refresh);
    connect(&m_timeout,&QTimer::timeout,this,[this]{fail("timeout");});
    connect(&m_process,&QProcess::readyReadStandardOutput,this,&CodexAdapter::receive);
    connect(&m_process,&QProcess::readyReadStandardError,this,[this]{m_process.readAllStandardError();});
    connect(&m_process,&QProcess::started,this,[this]{send({{"id",1},{"method","initialize"},{"params",QJsonObject{{"clientInfo",QJsonObject{{"name","fluxbar"},{"title","FluxBar"},{"version","0.0.4"}}}}}});});
    connect(&m_process,&QProcess::errorOccurred,this,[this]{if(m_enabled && m_state=="loading") fail("unavailable");});
    connect(&m_process,&QProcess::finished,this,[this]{if(m_enabled && m_state=="loading") fail("unavailable");});
}
CodexAdapter::~CodexAdapter() {m_timer.stop(); stop(); m_process.waitForFinished(2000);}
void CodexAdapter::stop() {m_timeout.stop(); if(m_process.state()!=QProcess::NotRunning) m_process.kill();}
void CodexAdapter::configure(bool enabled,const QString &path) {
    if(enabled==m_enabled && path==m_configuredPath) return;
    m_enabled=enabled; m_configuredPath=path; m_state=enabled?"loading":"disabled";
    m_primary=m_secondary=-1; m_primaryReset=m_secondaryReset=0; stop();
    m_executable=path.isEmpty()?SystemSampler::codexExecutable():path;
    if(enabled) {m_timer.start(); if(m_process.state()==QProcess::NotRunning) refresh(); else connect(&m_process,&QProcess::finished,this,[this]{if(m_enabled) refresh();},Qt::SingleShotConnection);} else m_timer.stop();
    emit changed();
}
void CodexAdapter::refresh() {
    if(!m_enabled || m_process.state()!=QProcess::NotRunning) return;
    m_executable=m_configuredPath.isEmpty()?SystemSampler::codexExecutable():m_configuredPath;
    if(!QFileInfo(m_executable).isFile()) {fail("notInstalled"); return;}
    m_state="loading"; m_buffer.clear(); m_timeout.start();
    m_process.start(m_executable,{"app-server","--stdio"}); emit changed();
}
void CodexAdapter::send(const QJsonObject &message) {m_process.write(QJsonDocument(message).toJson(QJsonDocument::Compact)+"\n");}
QJsonObject CodexAdapter::bucket(const QJsonObject &result) {
    auto buckets=result["rateLimitsByLimitId"].toObject();
    if(buckets.contains("codex")) return buckets["codex"].toObject();
    return result["rateLimits"].toObject();
}
double CodexAdapter::remaining(const QJsonObject &window) {auto used=window["usedPercent"]; if(!used.isDouble() || !std::isfinite(used.toDouble()) || used.toDouble()<0) return -1; return qBound(0.0,100.0-used.toDouble(),100.0);}
void CodexAdapter::receive() {
    m_buffer+=m_process.readAllStandardOutput(); if(m_buffer.size()>1024*1024) {fail("protocolError"); return;}
    while(m_buffer.contains('\n')) {
        auto end=m_buffer.indexOf('\n'); auto line=m_buffer.left(end); m_buffer.remove(0,end+1);
        auto doc=QJsonDocument::fromJson(line); if(!doc.isObject()) continue; auto message=doc.object();
        if(message.contains("method")) continue;
        if(message["id"].toInt()==1) {
            if(message.contains("error")) {fail("protocolError"); return;}
            send({{"method","initialized"}}); send({{"id",2},{"method","account/rateLimits/read"}});
        } else if(message["id"].toInt()==2) {
            if(message.contains("error")) {const auto code=message["error"].toObject()["code"].toInt(); fail(code==401 || code==403?"authRequired":"unavailable"); return;}
            apply(message["result"].toObject()); m_timeout.stop(); m_process.closeWriteChannel();
            QTimer::singleShot(1500,this,[this]{if(m_state!="loading" && m_process.state()!=QProcess::NotRunning) m_process.kill();});
        }
    }
}
void CodexAdapter::apply(const QJsonObject &result) {
    auto b=bucket(result); auto p=b["primary"].toObject(),s=b["secondary"].toObject();
    m_primary=remaining(p); m_secondary=remaining(s); m_primaryReset=p["resetsAt"].toDouble(); m_secondaryReset=s["resetsAt"].toDouble();
    m_primaryMinutes=p["windowDurationMins"].toInt(); m_secondaryMinutes=s["windowDurationMins"].toInt();
    m_updated=double(QDateTime::currentSecsSinceEpoch()); m_state=m_primary>=0 || m_secondary>=0?"ready":"unavailable"; emit changed();
}
void CodexAdapter::fail(const QString &state) {m_state=state; m_primary=m_secondary=-1; stop(); emit changed();}

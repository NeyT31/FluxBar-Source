#include "MediaService.h"
#include "platform/windows/MediaSystem.h"
#include <QtConcurrent>
#include <QImage>
#include <QColor>
#include <QElapsedTimer>
#include <utility>
MediaService::MediaService(QObject *p):MediaService(MediaSystem::read,p) {}
MediaService::MediaService(Reader reader,QObject *p):QObject(p),m_reader(std::move(reader)) {
    m_timer.setInterval(2000); connect(&m_timer,&QTimer::timeout,this,&MediaService::refresh);
    connect(&m_watcher,&QFutureWatcher<QVariantMap>::finished,this,[this]{
        if(m_enabled && m_requestGeneration==m_generation) {
            auto views=m_watcher.result().value("views").toMap();
            for(auto it=views.begin();it!=views.end();++it) {
                auto result=it.value().toMap();
                const auto previous=m_sessionData.value(it.key()).toMap();
                if(!result.value("trackKey").toString().isEmpty() && result.value("trackKey")==previous.value("trackKey")) {
                    if(!result.contains("artwork")) result["artwork"]=previous.value("artwork");
                    if(result.value("artwork")==previous.value("artwork")) result["artworkAccent"]=previous.value("artworkAccent");
                }
                it.value()=result;
            }
            m_sessionData=views;
            m_data=sessionData(m_selected); emit changed();
        }
        m_busy=false;
        if(m_enabled && (!m_pending.isEmpty() || m_requestGeneration!=m_generation)) refresh();
    });
}
MediaService::~MediaService() {m_timer.stop(); if(m_cancel)m_cancel->store(true); m_watcher.waitForFinished();}
void MediaService::configure(bool enabled) {
    if(enabled==m_enabled) return;
    if(m_cancel)m_cancel->store(true);
    m_enabled=enabled; ++m_generation; m_pending.clear(); m_sessionData.clear(); m_data={{"state",enabled?"loading":"disabled"}};
    if(enabled) {m_timer.start(); refresh();} else m_timer.stop(); emit changed();
}
void MediaService::setSelectedSession(const QString &s) {
    if(s==m_selected) return;
    if(m_cancel)m_cancel->store(true);
    m_selected=s; ++m_generation; m_pending.clear();
    m_data=sessionData(m_selected);
    refresh(); emit changed();
}
void MediaService::configureSessions(const QStringList &sessions) {
    QStringList normalized;
    for(const auto &id:sessions) {
        if(id.size()>1024 || normalized.contains(id)) continue;
        if(normalized.size()>=MaxConfiguredViews) break;
        normalized.append(id);
    }
    if(normalized==m_sessions) return;
    if(m_cancel)m_cancel->store(true);
    m_sessions=normalized; ++m_generation; m_pending.clear();
    for(auto it=m_sessionData.begin();it!=m_sessionData.end();) {
        if(it.key()!=m_selected && !m_sessions.contains(it.key())) it=m_sessionData.erase(it);
        else ++it;
    }
    refresh(); emit changed();
}
QVariantMap MediaService::sessionData(const QString &id) const {
    if(!m_enabled) return {{"state","disabled"}};
    const auto found=m_sessionData.constFind(id);
    if(found!=m_sessionData.cend()) return found->toMap();
    const auto automatic=m_sessionData.value(QString{}).toMap();
    if(!id.isEmpty() && automatic.value("sessionId").toString()==id) return automatic;
    return {{"state",id==m_selected || m_sessions.contains(id)?"loading":"unavailable"}};
}
void MediaService::command(const QString &s) {commandForSession(m_selected,s);}
void MediaService::commandForSession(const QString &id,const QString &s) {
    if(!m_enabled || !QStringList{"toggle","next","previous"}.contains(s)
        || m_pending.size()>=MaxPendingCommands) return;
    const auto view=sessionData(id);
    const auto session=view.value("sessionId").toString();
    if(view.value("state")!="ready" || session.isEmpty() || (!id.isEmpty() && session!=id)) return;
    m_pending.enqueue({s,session,id});
    refresh();
}
void MediaService::refresh() {
    if(!m_enabled || m_busy) return;
    const auto next=m_pending.isEmpty()?PendingCommand{}:m_pending.dequeue();
    auto sessions=m_sessions;
    if(!sessions.contains(m_selected)) sessions.prepend(m_selected);
    const auto previousViews=m_sessionData;
    m_cancel=std::make_shared<std::atomic_bool>(false);
    m_requestGeneration=m_generation;
    m_busy=true;
    m_watcher.setFuture(QtConcurrent::run([reader=m_reader,sessions,previousViews,next,cancel=m_cancel] {
        auto read=[&](const QString &id,const QString &previous,const QString &command) {
            QVariantMap result;
            try {result=reader(id,previous,command);}
            catch(...) {return QVariantMap{{"state","unavailable"},{"errorCode","readerFailure"},{"artwork",""}};}
            // An explicit player view must never adopt another session's data.
            if(!id.isEmpty() && result.value("state")=="ready" && result.value("sessionId").toString()!=id)
                return QVariantMap{{"state","idle"},{"sessions",result.value("sessions")},{"artwork",""},{"commandAccepted",false}};
            return result;
        };
        QElapsedTimer budget; budget.start();
        QVariantMap views;
        QVariantMap commandResult;
        int explicitViews=0;
        if(!next.name.isEmpty()) {
            if(cancel->load())return QVariantMap{{"views",views}};
            const auto previous=previousViews.value(next.view).toMap().value("trackKey").toString();
            // Native read pins the command target even if Windows changes its current player.
            // Keep the originating auto view compatible with that returned session snapshot.
            try {commandResult=reader(next.session,previous,next.name);}
            catch(...) {commandResult={{"state","unavailable"},{"errorCode","readerFailure"},{"artwork",""}};}
        }
        for(const auto &id:sessions) {
            if(cancel->load())break;
            QVariantMap result;
            if(!id.isEmpty() && ++explicitViews>MaxSessionViews) {
                result={{"state","limited"},{"errorCode","sessionLimit"},{"artwork",""}};
            } else if(!next.name.isEmpty() && (id==next.view || id==next.session)) {
                result=commandResult;
                if(!id.isEmpty() && result.value("state")=="ready" && result.value("sessionId").toString()!=id)
                    result={{"state","idle"},{"sessions",result.value("sessions")},{"artwork",""},{"commandAccepted",false}};
            } else if(budget.elapsed()>8000) {
                result={{"state","unavailable"},{"errorCode","batchDeadline"},{"artwork",""}};
            } else {
                result=read(id,previousViews.value(id).toMap().value("trackKey").toString(),{});
            }
            views.insert(id,result);
        }
        return QVariantMap{{"views",views}};
    }));
}

#include "IslandEventRouter.h"
#include <cmath>

void IslandEventRouter::configure(const QVariantList &instances,const QString &language) {
    m_ru=language=="ru";
    QSet<QString> retained;
    for(const auto &value:instances) {
        const auto row=value.toMap();const auto id=row["instanceId"].toString(),type=row["typeId"].toString();
        if(id.isEmpty()||!row["enabled"].toBool()||(type!="thermal"&&type!="storage"&&type!="github"))continue;
        if(type=="github"&&!row["settings"].toMap()["includeNotifications"].toBool())continue;
        retained.insert(id);
        auto &state=m_states[id];
        if(state.entry["typeId"]!=row["typeId"]||state.entry["settings"]!=row["settings"])state=State{};
        state.entry=row;
    }
    for(auto it=m_states.begin();it!=m_states.end();) {
        if(!retained.contains(it.key()))it=m_states.erase(it);else ++it;
    }
}
void IslandEventRouter::warning(State &state,QList<QVariantMap> &events,const QString &key,bool active,const QString &kind,const QString &title) {
    const bool previous=state.warnings.value(key,false);state.warnings[key]=active;
    if(active&&!previous)events.append({{"id",kind+":"+state.entry["instanceId"].toString()+":"+key+":"+QString::number(++m_sequence)},
        {"kind",kind},{"source",state.entry["typeId"]},{"title",title},{"priority",3}});
}
void IslandEventRouter::observe(const QString &instanceId,const QVariantMap &reading) {
    auto it=m_states.find(instanceId);if(it==m_states.end())return;
    auto &state=it.value();const auto type=state.entry["typeId"].toString();const auto options=state.entry["settings"].toMap();
    const auto observedEntry=state.entry;QList<QVariantMap> events;
    if(type=="thermal") {
        for(const auto &sensor:QStringList{"cpu","gpu"}) {
            bool ok=false;const double temperature=reading[sensor+"Temperature"].toDouble(&ok);
            // Unknown samples preserve the previous episode; they cannot rearm it.
            if(reading[sensor+"State"]!="ready"||!ok||!std::isfinite(temperature)||temperature<0||temperature>150)continue;
            const int limit=qBound(40,options.value(sensor+"Warning",sensor=="cpu"?90:85).toInt(),110);
            warning(state,events,sensor,temperature>=limit,"thermal-high",sensor.toUpper()+(m_ru?" · температура ":" · temperature ")+QString::number(qRound(temperature))+" °C");
        }
    } else if(type=="storage") {
        bool ok=false;const double used=reading["usedPercent"].toDouble(&ok);
        if(reading["state"]!="ready"||!ok||!std::isfinite(used)||used<0||used>100||reading["id"].toString().isEmpty())return;
        const double free=100-used;const int limit=qBound(1,options.value("lowSpacePercent",10).toInt(),50);
        warning(state,events,reading["id"].toString(),free<=limit,"disk-low",reading["id"].toString()+(m_ru?" · свободно ":" · free ")+QString::number(qRound(free))+"%");
    } else if(type=="github") {
        if(reading["notificationState"]!="ready")return;
        const bool baseline=state.notificationsInitialized;
        for(const auto &value:reading["notifications"].toList()) {
            const auto row=value.toMap();const auto id=row["id"].toString();if(id.isEmpty()||id.size()>256||state.seen.contains(id))continue;
            state.seen.insert(id);state.seenOrder.append(id);
            while(state.seenOrder.size()>256)state.seen.remove(state.seenOrder.takeFirst());
            const auto title=row["title"].toString().left(256);
            if(baseline&&row["unread"].toBool()&&!title.isEmpty())events.append({{"id","github:"+id},{"kind","github-notification"},{"source","github"},{"title","GitHub · "+title},{"priority",1}});
        }
        state.notificationsInitialized=true;
    }
    // Slots may synchronously change profiles and remove this instance. Finish
    // mutating transition memory before publishing, and discard obsolete events.
    for(const auto &event:events) {
        const auto current=m_states.constFind(instanceId);
        if(current==m_states.cend()||current->entry!=observedEntry)break;
        emit eventReady(event);
    }
}

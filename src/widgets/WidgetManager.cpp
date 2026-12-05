#include "WidgetManager.h"

WidgetManager::WidgetManager(SettingsManager *settings,QObject *parent)
    :QObject(parent),m_settings(settings),m_engine(new WidgetEngine(settings,this)) {
    // WidgetEngine also observes legacy-settings/reset migrations. One signal
    // path keeps all three editors on the same committed configuration.
    connect(m_engine,&WidgetEngine::instancesChanged,this,[this]{m_modelsDirty=true;});
    connect(m_engine,&WidgetEngine::policyChanged,this,[this]{m_modelsDirty=true;});
    // Both can change in one profile/reset transaction. Publish their final
    // models once, while unrelated visual settings never reset a QML model.
    connect(m_engine,&WidgetEngine::changed,this,[this]{if(m_modelsDirty){m_modelsDirty=false;emit changed();}});
    connect(m_engine,&WidgetEngine::instancesChanged,this,&WidgetManager::syncIslandRuntime);
    connect(settings,&SettingsManager::changed,this,&WidgetManager::syncIslandRuntime);
    syncIslandRuntime();
}

QVariantList WidgetManager::widgets() const {
    QVariantList result;
    const auto snapshot=m_engine->instances();
    for (const auto &value:snapshot) {
        auto item=value.toMap();
        const auto zone=item["zone"].toString();
        if (!zone.startsWith("bottom.")) continue;
        // Existing presentation code dispatches by type; identity is separate
        // so two copies of that presentation keep independent settings/order.
        item["id"]=item["typeId"];
        item["region"]=zone.mid(7);
        item["intervalMs"]=item["refreshMs"];
        item["version"]="0.0.7";
        result.append(item);
    }
    return result;
}

QVariantList WidgetManager::region(const QString &zone) const {
    QVariantList result;
    for (const auto &value:widgets()) {
        const auto item=value.toMap();
        const auto type=item["typeId"].toString();
        if (type=="launcher" || !item["enabled"].toBool() || item["region"]!=zone) continue;
        if ((item["instanceId"]=="legacy:clock" || item["instanceId"]=="legacy:music") &&
            (m_settings->islandEnabled() || !m_settings->islandReturnWidgets())) continue;
        result.append(item);
    }
    return result;
}

bool WidgetManager::enabled(const QString &type) const {
    for (const auto &value:widgets()) {
        const auto item=value.toMap();
        if ((item["typeId"]==type || item["instanceId"]==type) && item["enabled"].toBool()) return true;
    }
    return false;
}

QString WidgetManager::resolve(const QString &id) const {
    if (!m_engine->instance(id).isEmpty()) return id;
    const auto legacy="legacy:"+id;
    if (!m_engine->instance(legacy).isEmpty()) return legacy;
    for (const auto &value:widgets()) {
        const auto item=value.toMap();
        if (item["typeId"]==id) return item["instanceId"].toString();
    }
    return {};
}

void WidgetManager::setEnabled(const QString &id,bool value) {
    const auto key=resolve(id);
    if (key.isEmpty() || m_engine->instance(key)["typeId"]=="launcher") return;
    m_engine->updateInstance(key,{{"enabled",value}});
}

void WidgetManager::setRegion(const QString &id,const QString &region) {
    const auto key=resolve(id);
    if (key.isEmpty()) return;
    const auto zone=region.startsWith("bottom.")?region:"bottom."+region;
    if (!QStringList{"bottom.left","bottom.center","bottom.right"}.contains(zone)) return;
    m_engine->move(key,zone);
}

void WidgetManager::setSize(const QString &id,int width) {
    const auto key=resolve(id);
    if (!key.isEmpty()) m_engine->updateInstance(key,{{"width",qBound(38,width,240)}});
}

void WidgetManager::moveTo(const QString &id,const QString &before) {
    const auto key=resolve(id),target=resolve(before);
    if (key.isEmpty() || target.isEmpty() || key==target) return;
    m_engine->move(key,m_engine->instance(key)["zone"].toString(),target);
}

void WidgetManager::move(const QString &id,int direction) {
    if (!direction) return;
    const auto key=resolve(id);
    const auto list=widgets();
    int from=-1;
    for (int i=0;i<list.size();++i)
        if (list[i].toMap()["instanceId"]==key) {from=i;break;}
    if (from<0) return;
    const int destination=from+(direction<0?-1:1);
    if (destination<0 || destination>=list.size()) return;
    const int before=direction<0?destination:destination+1;
    const auto target=before<list.size()?list[before].toMap()["instanceId"].toString():QString{};
    m_engine->move(key,list[from].toMap()["zone"].toString(),target);
}

bool WidgetManager::clockRequested() const {
    if (m_engine->requested("clock") || m_engine->requested("calendar")) return true;
    if(m_islandStateKnown)return m_settings->islandEnabled()&&m_islandVisible&&m_ambientClock;
    if(m_engine->requested("music"))return true;
    if (!m_settings->islandEnabled()) return false;
    if (m_settings->islandCalendar()) return true;
    // Even a clock-free ambient shell uses time-of-day atmosphere. This is a
    // demand from an actual enabled Island view, not a second clock service.
    const auto snapshot=m_engine->instances();
    for (const auto &value:snapshot) {
        const auto item=value.toMap();
        if (item["enabled"].toBool() && item["zone"].toString().startsWith("island.") && (item["typeId"]!="calendar"||m_settings->islandCalendar())) return true;
    }
    return false;
}

bool WidgetManager::musicRequested() const {return m_engine->requested("music");}

void WidgetManager::setIslandViewState(bool visible,bool hover,bool expanded,bool calendarOnly,bool ambientClock){
    if(m_islandStateKnown&&m_islandVisible==visible&&m_islandHover==hover&&m_islandExpanded==expanded&&m_calendarOnly==calendarOnly&&m_ambientClock==ambientClock)return;
    // Install every facade field before Engine publishes demand changes: main
    // configure() can synchronously ask clockRequested/musicRequested there.
    m_islandStateKnown=true;m_islandVisible=visible;m_islandHover=hover;m_islandExpanded=expanded;m_calendarOnly=calendarOnly;m_ambientClock=ambientClock;
    syncIslandRuntime();emit changed();
}
void WidgetManager::syncIslandRuntime(){
    QVariantMap consumers,surfaces;
    if(m_islandStateKnown)surfaces={{"island.compact",m_islandVisible},{"island.hover",m_islandVisible&&m_islandHover},
        {"island.expanded",m_islandVisible&&m_islandExpanded&&!m_calendarOnly}};
    auto add=[&](const QString &owner,const QString &id){auto ids=consumers[owner].toStringList();ids.append(id);consumers[owner]=ids;};
    const QMap<QString,QStringList> events{{"codex",{"codex-reset","codex-low"}},{"happ",{"happ-client-started","happ-client-stopped"}},
        {"battery",{"battery-low","power-change"}},{"power",{"battery-low","power-change"}},{"focus",{"timer-finished"}},
        {"planner",{"task-reminder"}},{"thermal",{"thermal-high"}},{"storage",{"disk-low"}},{"github",{"github-notification"}},{"music",{"music-track"}}};
    const auto instances=m_engine->instances();
    for(const auto &value:instances){const auto row=value.toMap();if(!row["enabled"].toBool())continue;
        const auto id=row["instanceId"].toString(),type=row["typeId"].toString(),zone=row["zone"].toString();
        if(zone.startsWith("island.")&&!m_settings->islandEnabled())continue;
        if(type=="calendar"&&zone.startsWith("island.")&&!m_settings->islandCalendar())continue;
        if(type=="music"&&zone.startsWith("island."))add("island:auto-music",id);
        if(type=="screen")add("semantic:screen-counter",id);
        if(m_islandVisible&&m_calendarOnly&&type=="calendar"&&zone.startsWith("island."))add("island:calendar-view",id);
        if(type=="github"&&!row["settings"].toMap()["includeNotifications"].toBool())continue;
        for(const auto &kind:events.value(type))if(m_settings->islandEventAllowed(kind))add("island:event:"+kind,id);
    }
    m_engine->setRuntimeConsumers(consumers,surfaces);
}

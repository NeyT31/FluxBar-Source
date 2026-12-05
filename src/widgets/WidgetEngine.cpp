#include "WidgetEngine.h"
#include "WidgetCatalog.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QFile>
#include <QFileInfo>
#include <QUuid>
#include <QSize>
#include <algorithm>
#include <cmath>

namespace {
const QStringList zones{"bottom.left","bottom.center","bottom.right","island.compact","island.hover","island.expanded","desktop"};
QJsonObject entry(const QString &id,const QString &type,const QString &zone,int order,bool enabled=true,int width=0) {
    const auto d=WidgetCatalog::definition(type,false);
    const bool compact=zone.startsWith("bottom.")||zone=="island.compact";
    QJsonObject options;for(const auto &value:d["settingsSchema"].toList()){const auto field=value.toMap();options[field["key"].toString()]=QJsonValue::fromVariant(field["default"]);}
    return {{"instanceId",id},{"typeId",type},{"zone",zone},{"order",order},{"enabled",enabled},
        {"format",zone.startsWith("bottom.")||zone=="island.compact"?"compact":"expanded"},
        {"width",width>0?width:compact?d.value("defaultWidth",96).toInt():d.value("expandedWidth",320).toInt()},{"height",compact?40:d.value("expandedHeight",240).toInt()},
        {"refreshMs",d.value("refreshMs",2000).toInt()},{"settings",options},
        {"desktop",QJsonObject{{"screen",""},{"x",24},{"y",96},{"locked",true},{"snap",true}}}};
}
}
WidgetEngine::WidgetEngine(SettingsManager *settings,QObject *parent):QObject(parent),m_settings(settings) {
    if(migrate())migrateIslandLayout();checkpoint();publishChange(false);
    connect(settings,&SettingsManager::changed,this,[this]{
        // A different editor/profile wins over an unfinished pointer gesture.
        // Discard the preview before observers read the new committed document.
        clearInteractiveChange(false);
        if(!m_migrating&&migrate())migrateIslandLayout();
        publishChange();
    });
}
QJsonObject WidgetEngine::createInstance(const QString &type,const QString &zone,int order,const QString &id){return entry(id.isEmpty()?QUuid::createUuid().toString(QUuid::WithoutBraces):id,type,zone,order);}
QJsonObject WidgetEngine::normalizeLegacyIslandGeometry(QJsonObject config){
    if(config["version"].toInt()!=1||!config["instances"].isArray())return config;
    auto rows=config["instances"].toArray();
    const QMap<QString,QSize> sizes{{"island:codex",{176,64}},{"island:happ",{176,64}},{"island:screen",{176,64}},{"island:weather",{176,64}},
        {"island:hover-weather",{196,40}},{"island:hover-screen",{120,40}}};
    for(int i=0;i<rows.size();++i){auto row=rows[i].toObject();const auto id=row["instanceId"].toString();
        if(!sizes.contains(id)||row["width"].toDouble()!=320||row["height"].toDouble()!=240||row["format"]!="expanded")continue;
        const auto type=id.mid(id.contains("hover-")?13:7);const auto zone=id.contains("hover-")?QString("island.hover"):QString("island.expanded");
        if(row["typeId"]!=type||row["zone"]!=zone)continue;
        row["format"]="compact";row["width"]=sizes[id].width();row["height"]=sizes[id].height();rows[i]=row;
    }config["instances"]=rows;return config;
}
QVariantList WidgetEngine::catalog() const {return WidgetCatalog::definitions(m_settings->language()=="ru");}
void WidgetEngine::refreshCatalog(){m_instanceCacheValid=false;m_demandCacheValid=false;m_validationCached=false;emit catalogChanged();publishChange();}
QJsonObject WidgetEngine::configuration() const {return m_settings->document()["widgetEngine"].toObject();}
QJsonObject WidgetEngine::viewConfiguration() const {return interactiveChange()?m_preview:configuration();}
QJsonObject WidgetEngine::defaults(bool legacy) const {
    QJsonArray rows;const QStringList types{"network","codex","happ","launcher","ram","cpu","gpu","battery","clock","music"};
    for(int i=0;i<types.size();++i){auto type=types[i];auto c=legacy?m_settings->widget(type):QJsonObject{};QString region=c["region"].toString(i<3?"left":"right");if(type=="launcher")region="center";else if(!QStringList{"left","right"}.contains(region))region=i<3?"left":"right";
        rows.append(entry("legacy:"+type,type,"bottom."+region,qBound(0,c["order"].toInt(i),10000),type=="launcher"||c["enabled"].toBool(type!="music"),qBound(38,c["width"].toInt(type=="launcher"?38:type=="network"?120:type=="clock"?100:type=="happ"?68:type=="codex"?76:72),type=="launcher"?60:240)));}
    if(legacy){for(int i=0;i<rows.size();++i){auto row=rows[i].toObject();if(row["instanceId"]=="legacy:network"){auto options=row["settings"].toObject();options["interface"]=m_settings->networkInterface();row["settings"]=options;rows[i]=row;}}}
    rows.append(entry("island:clock","clock","island.compact",0,m_settings->islandClock()));
    rows.append(entry("island:music","music","island.compact",1,m_settings->islandMusic()));
    const QStringList cards{"codex","happ","screen","weather","calendar"};
    for(int i=0;i<cards.size();++i)rows.append(entry("island:"+cards[i],cards[i],"island.expanded",i,m_settings->islandWidgets()[cards[i]].toBool()));
    rows.append(entry("island:hover-weather","weather","island.hover",0,m_settings->islandWidgets()["weather"].toBool()));
    rows.append(entry("island:hover-screen","screen","island.hover",1,m_settings->islandWidgets()["screen"].toBool()));
    return normalizeLegacyIslandGeometry({{"version",1},{"instances",rows}});
}
bool WidgetEngine::migrateIslandLayout(){
    const auto original=m_settings->document();const auto revision=original.value("islandEngineLayoutVersion");
    if(!revision.isUndefined()){
        if(revision.isDouble()&&revision.toDouble()>=1)return true;
        return fail("Unsupported Island layout migration marker");
    }
    if(!m_settings->error().isEmpty())return false;
    auto next=original;auto config=normalizeLegacyIslandGeometry(configuration());QString error;
    if(!validate(config,&error))return fail(error);next["widgetEngine"]=config;
    // QJsonObject::operator[] inserts a null value for an absent key. Reading
    // this optional section must not manufacture a future-profile placeholder
    // and prevent SmartProfileManager from seeding fresh configurations.
    auto profiles=next.value("smartProfiles").toObject();
    if(profiles.value("version").toDouble()==1&&profiles.value("profiles").isArray()){
        auto rows=profiles.value("profiles").toArray();
        for(int i=0;i<rows.size();++i){auto profile=rows[i].toObject();auto payload=profile["payload"].toObject();
            if(!payload["widgetEngine"].isObject())continue;
            auto nested=payload["widgetEngine"].toObject();if(!validate(nested))continue;
            nested=normalizeLegacyIslandGeometry(nested);if(!validate(nested,&error))return fail(error);
            payload["widgetEngine"]=nested;profile["payload"]=payload;rows[i]=profile;
        }
        profiles["profiles"]=rows;next["smartProfiles"]=profiles;
    }
    next["islandEngineLayoutVersion"]=1;next["schema"]=1;
    const auto path=m_settings->configPath(),backup=path+".island-engine-v1.backup";
    const QFileInfo target(backup);
    if(QFile::exists(path)&&((target.exists()&&(!target.isFile()||target.isSymLink()))||(!target.exists()&&!QFile::copy(path,backup))))return fail("Cannot back up the pre-Island-engine configuration");
    m_migrating=true;const bool committed=m_settings->commitDocument(next);m_migrating=false;
    if(!committed)return fail(m_settings->errorDetails());
    if(m_settings->document()!=next)return fail("Configuration changed during Island layout migration");
    return true;
}
bool WidgetEngine::migrate() {
    if(m_settings->document().contains("widgetEngine")){
        const auto config=configuration();if(m_validationCached&&m_validatedConfig==config)return m_validationResult;
        QString error;m_validationResult=validate(config,&error);m_validatedConfig=config;m_validationCached=true;
        return m_validationResult||fail(error);
    }
    if(!m_settings->error().isEmpty())return fail(m_settings->error());
    const auto path=m_settings->configPath();
    const auto backup=path+".v006.backup";
    if(QFile::exists(path)&&((QFile::exists(backup)&&(!QFileInfo(backup).isFile()||QFileInfo(backup).isSymLink()))||(!QFile::exists(backup)&&!QFile::copy(path,backup))))return fail("Cannot back up pre-v007 configuration");
    m_migrating=true;m_settings->migrateLayoutV4();
    const auto config=defaults();QString error;
    const bool ok=m_settings->error().isEmpty()&&validate(config,&error)&&m_settings->setSection("widgetEngine",config);m_migrating=false;if(!ok&&!error.isEmpty())fail(error);
    if(ok){m_validatedConfig=config;m_validationCached=true;m_validationResult=true;}
    return ok;
}
QVariantList WidgetEngine::instances() const {
    const auto config=viewConfiguration();const auto language=m_settings->language();
    if(m_instanceCacheValid&&m_cachedInstanceConfig==config&&m_cachedInstanceLanguage==language)return m_instanceCache;
    QVariantList result;QSet<QString> seen;QMap<QString,int> counts;
    for(const auto &value:config["instances"].toArray()) {
        if(result.size()>=128)break;
        auto item=value.toObject().toVariantMap();const auto d=WidgetCatalog::definition(item["typeId"].toString(),language=="ru");
        QString error;const auto id=item["instanceId"].toString();
        if(config["version"].toInt()!=1||seen.contains(id)||(!d.isEmpty()&&++counts[item["typeId"].toString()]>d["maxInstances"].toInt())||!validate({{"version",1},{"instances",QJsonArray{value}}},&error)){item["enabled"]=false;item["state"]="error";item["error"]=error.isEmpty()?"Unsupported version or duplicate instance":error;}
        seen.insert(id);
        for(const auto &key:QStringList{"name","description","icon","category","source","channels","minWidth","maxWidth","minHeight","maxHeight","formats","allowedZones"})item[key]=d.value(key);
        if(d.isEmpty()){item["enabled"]=false;item["state"]="unavailable";item["name"]=item["typeId"];}
        result.append(item);
    }
    std::stable_sort(result.begin(),result.end(),[](const auto &a,const auto &b){return a.toMap()["order"].toInt()<b.toMap()["order"].toInt();});
    m_cachedInstanceConfig=config;m_cachedInstanceLanguage=language;if(!m_instanceCacheValid||m_instanceCache!=result)m_instanceCache=result;m_instanceCacheValid=true;return m_instanceCache;
}
QVariantMap WidgetEngine::instance(const QString &id) const {const auto snapshot=instances();for(const auto &v:snapshot)if(v.toMap().value("instanceId")==id)return v.toMap();return {};}
QVariantList WidgetEngine::zoneInstances(const QString &zone) const {QVariantList list;const auto snapshot=instances();for(const auto &v:snapshot){const auto m=v.toMap();if(m["zone"]==zone&&m["enabled"].toBool())list.append(v);}return list;}
bool WidgetEngine::effective(const QVariantMap &m) const {
    if(!m["enabled"].toBool())return false;
    const auto zone=m["zone"].toString(),type=m["typeId"].toString();
    if(zone.startsWith("island.")){if(!m_settings->islandEnabled())return false;if(type=="calendar"&&!m_settings->islandCalendar())return false;}
    const auto id=m["instanceId"].toString();
    if((id=="legacy:clock"||id=="legacy:music")&&zone.startsWith("bottom.")&&(m_settings->islandEnabled()||!m_settings->islandReturnWidgets()))return false;
    if(m_viewLeases.contains(id))return true;
    for(auto it=m_runtimeConsumers.begin();it!=m_runtimeConsumers.end();++it){
        if(!it.value().toStringList().contains(id))continue;
        if(it.key().startsWith("island:event:")&&!m_settings->islandEventAllowed(it.key().mid(13)))continue;
        return true;
    }
    if(m_inactiveSurfaces.contains(zone))return false;
    return true;
}
bool WidgetEngine::requested(const QString &type) const {const auto snapshot=instances();for(const auto &v:snapshot){const auto m=v.toMap();if(m["typeId"]==type&&effective(m))return true;}return false;}
int WidgetEngine::interval(const QString &type) const {int ms=3600000;const auto snapshot=instances();for(const auto &v:snapshot){const auto m=v.toMap();if(m["typeId"]==type&&effective(m))ms=qMin(ms,m["refreshMs"].toInt());}return ms;}
QVariantList WidgetEngine::demands() const {
    const auto config=viewConfiguration();const auto policy=policySnapshot();
    if(m_demandCacheValid&&m_cachedDemandConfig==config&&m_cachedDemandPolicy==policy)return m_demandCache;
    QMap<QString,QVariantMap> sources;
    const auto snapshot=instances();for(const auto &v:snapshot){const auto m=v.toMap();if(!effective(m))continue;const auto d=WidgetCatalog::definition(m["typeId"].toString(),false);auto key=d["source"].toString();if(key.isEmpty())continue;
        auto data=sources.value(key,{{"source",key},{"references",0},{"intervalMs",3600000},{"channels",QStringList{}},{"channelIntervals",QVariantMap{}}});
        data["references"]=data["references"].toInt()+1;data["intervalMs"]=qMin(data["intervalMs"].toInt(),m["refreshMs"].toInt());
        auto channels=data["channels"].toStringList();auto intervals=data["channelIntervals"].toMap();for(const auto &channel:d["channels"].toStringList()){if(!channels.contains(channel))channels.append(channel);intervals[channel]=qMin(intervals.value(channel,3600000).toInt(),m["refreshMs"].toInt());}channels.sort();data["channels"]=channels;data["channelIntervals"]=intervals;sources[key]=data;
    }
    QVariantList list;for(const auto &value:sources)list.append(value);
    m_cachedDemandConfig=config;m_cachedDemandPolicy=policy;if(!m_demandCacheValid||m_demandCache!=list)m_demandCache=list;m_demandCacheValid=true;return m_demandCache;
}
QVariantMap WidgetEngine::policySnapshot() const {
    auto inactive=m_inactiveSurfaces.values();inactive.sort();
    return {{"islandEnabled",m_settings->islandEnabled()},{"islandReturnWidgets",m_settings->islandReturnWidgets()},
        {"islandCalendar",m_settings->islandCalendar()},{"inactiveSurfaces",inactive},{"viewLeases",[this]{QStringList ids=m_viewLeases.values();ids.sort();return ids;}()},
        {"runtimeConsumers",m_runtimeConsumers},{"eventPolicies",m_settings->islandEventPolicies()},{"eventMaster",m_settings->visual()["islandContext"]}};
}
void WidgetEngine::publishChange(bool notify) {
    const auto language=m_settings->language();const auto currentInstances=instances(),currentDemands=demands();const auto policy=policySnapshot();
    const bool catalogDirty=language!=m_publishedLanguage,instancesDirty=currentInstances!=m_publishedInstances,
        demandsDirty=currentDemands!=m_publishedDemands,policyDirty=policy!=m_publishedPolicy;
    // Install all snapshots before observers run; a reentrant getter must see
    // the same committed/preview state as every other binding in this update.
    m_publishedLanguage=language;m_publishedInstances=currentInstances;m_publishedDemands=currentDemands;m_publishedPolicy=policy;
    if(!notify)return;
    if(catalogDirty){emit catalogChanged();if(!m_error.isEmpty())emit errorChanged();}
    if(instancesDirty)emit instancesChanged();
    if(demandsDirty)emit demandsChanged();
    if(policyDirty)emit policyChanged();
    emit changed();
}
bool WidgetEngine::validate(const QJsonObject &config,QString *error) {
    auto reject=[&](const QString &s){if(error)*error=s;return false;};
    if(config["version"].toInt()!=1||!config["instances"].isArray())return reject("Unsupported widget configuration version");
    const auto rows=config["instances"].toArray();if(rows.size()>128||QJsonDocument(config).toJson(QJsonDocument::Compact).size()>512*1024)return reject("Widget configuration exceeds limits");
    QSet<QString> ids;QMap<QString,int> counts;
    for(const auto &v:rows){if(!v.isObject())return reject("Invalid widget instance");auto m=v.toObject();const auto id=m["instanceId"].toString(),type=m["typeId"].toString(),zone=m["zone"].toString();
        if(id.isEmpty()||id.size()>96||ids.contains(id)||type.isEmpty()||type.size()>96)return reject("Invalid or duplicate widget ID");ids.insert(id);
        if(!zones.contains(zone))return reject("Invalid widget zone");
        if(!QStringList{"compact","expanded","custom"}.contains(m["format"].toString()))return reject("Invalid widget format");
        if(!m["settings"].isObject()||!m["desktop"].isObject()||!m["enabled"].isBool())return reject("Invalid widget settings");
        for(const auto &key:QStringList{"width","height","refreshMs","order"})if(!m[key].isDouble()||!std::isfinite(m[key].toDouble()))return reject("Invalid widget dimensions or interval");
        if(m["width"].toDouble()<32||m["width"].toDouble()>1600||m["height"].toDouble()<24||m["height"].toDouble()>1200||m["refreshMs"].toDouble()<0||m["refreshMs"].toDouble()>3600000)return reject("Widget value outside limits");
        const auto d=WidgetCatalog::definition(type,false);
        if(d.isEmpty()){if(m["enabled"].toBool())return reject("Unknown widget must remain disabled");continue;}
        if(!d["allowedZones"].toStringList().contains(zone))return reject("Widget cannot be placed in this zone");
        if(!d["formats"].toStringList().contains(m["format"].toString()))return reject("Widget format is not supported");
        const bool compact=zone.startsWith("bottom.")||m["format"]=="compact";
        const int minWidth=compact?d["minWidth"].toInt():d["minExpandedWidth"].toInt(),minHeight=compact?d["minHeight"].toInt():d["minExpandedHeight"].toInt();
        if(m["width"].toDouble()<minWidth||m["width"].toDouble()>qMin(compact?240:1600,d["maxWidth"].toInt())||m["height"].toDouble()<minHeight||m["height"].toDouble()>qMin(compact?80:1200,d["maxHeight"].toInt()))return reject("Widget size exceeds catalog bounds");
        if(++counts[type]>d["maxInstances"].toInt())return reject("Widget instance count exceeds catalog limit");
        QSet<QString> fields;
        const auto saved=m["settings"].toObject();
        for(const auto &schemaField:d["settingsSchema"].toList()){const auto field=schemaField.toMap();const auto key=field["key"].toString(),kind=field["type"].toString();fields.insert(key);if(!saved.contains(key))continue;const auto setting=saved[key];
            if((kind=="bool"&&!setting.isBool())||(kind=="string"&&(!setting.isString()||setting.toString().size()>2048))||((kind=="int"||kind=="double")&&(!setting.isDouble()||!std::isfinite(setting.toDouble())))||((kind=="stringList"||kind=="intList")&&!setting.isArray()))return reject("Invalid individual widget setting");
            if(kind=="int"&&(setting.toDouble()!=std::floor(setting.toDouble())||setting.toDouble()<field.value("min",-2147483648.0).toDouble()||setting.toDouble()>field.value("max",2147483647.0).toDouble()))return reject("Widget setting outside limits");
            if(kind=="stringList"||kind=="intList"){if(setting.toArray().size()>128)return reject("Widget setting list exceeds limits");for(const auto &value:setting.toArray())if(kind=="stringList"?(!value.isString()||value.toString().size()>512):(!value.isDouble()||!std::isfinite(value.toDouble())))return reject("Invalid widget setting list");}
        }
        for(auto p=saved.begin();p!=saved.end();++p)if(!fields.contains(p.key()))return reject("Unknown individual widget setting");
        if(m["refreshMs"].toInt()<d["minRefreshMs"].toInt()||m["refreshMs"].toInt()>d["maxRefreshMs"].toInt())return reject("Refresh interval is outside source limits");
        auto desktop=m["desktop"].toObject();if(!desktop["screen"].isString()||desktop["screen"].toString().size()>256||!desktop["locked"].isBool()||!desktop["snap"].isBool())return reject("Invalid desktop placement settings");for(const auto &key:QStringList{"x","y"})if(!desktop[key].isDouble()||!std::isfinite(desktop[key].toDouble())||qAbs(desktop[key].toDouble())>100000)return reject("Invalid desktop coordinates");
    }return true;
}
bool WidgetEngine::fail(const QString &message){m_error=message;emit errorChanged();return false;}
bool WidgetEngine::applyConfiguration(const QJsonObject &config,bool remember) {
    cancelInteractiveChange();
    QString error;if(!validate(config,&error))return fail(error);auto previous=configuration();if(previous==config){if(!m_error.isEmpty()){m_error.clear();emit errorChanged();}return true;}
    if(!m_settings->setSection("widgetEngine",config))return fail(m_settings->error());
    if(remember){m_undo.append(previous);if(m_undo.size()>50)m_undo.removeFirst();m_redo.clear();}
    m_error.clear();emit errorChanged();emit historyChanged();return true;
}
QString WidgetEngine::add(const QString &type,const QString &zone) {
    cancelInteractiveChange();
    if(!WidgetCatalog::known(type)) {fail("Unknown widget");return {};}
    auto config=configuration();auto rows=config["instances"].toArray();const auto id=QUuid::createUuid().toString(QUuid::WithoutBraces);
    auto value=entry(id,type,zone,rows.size());if(zone.startsWith("bottom."))value["width"]=qBound(38,value["width"].toInt(),240);
    rows.append(value);config["instances"]=rows;return applyConfiguration(config)?id:QString{};
}
QString WidgetEngine::duplicate(const QString &id) {
    cancelInteractiveChange();
    auto config=configuration();auto rows=config["instances"].toArray();for(const auto &v:rows)if(v.toObject()["instanceId"]==id){auto copy=v.toObject();const auto newId=QUuid::createUuid().toString(QUuid::WithoutBraces);copy["instanceId"]=newId;copy["order"]=rows.size();rows.append(copy);config["instances"]=rows;return applyConfiguration(config)?newId:QString{};}return {};
}
bool WidgetEngine::remove(const QString &id){cancelInteractiveChange();auto c=configuration();auto rows=c["instances"].toArray();for(int i=0;i<rows.size();++i)if(rows[i].toObject()["instanceId"]==id){rows.removeAt(i);c["instances"]=rows;return applyConfiguration(c);}return false;}
bool WidgetEngine::patchedConfiguration(const QJsonObject &base,const QString &id,const QVariantMap &patch,QJsonObject *result,QString *error) {
    auto reject=[&](const QString &message){if(error)*error=message;return false;};
    auto c=base;auto rows=c["instances"].toArray();const QStringList allowed{"enabled","zone","order","format","width","height","refreshMs","settings","desktop"};
    for(const auto &key:QStringList{"width","height","order","refreshMs"})if(patch.contains(key)){const auto value=QJsonValue::fromVariant(patch[key]);if(!value.isDouble()||!std::isfinite(value.toDouble()))return reject("Invalid numeric widget setting");}
    for(int i=0;i<rows.size();++i)if(rows[i].toObject()["instanceId"]==id){auto m=rows[i].toObject();for(auto p=patch.cbegin();p!=patch.cend();++p){if(!allowed.contains(p.key()))return reject("Unknown instance setting");m[p.key()]=QJsonValue::fromVariant(p.value());}
        const auto d=WidgetCatalog::definition(m["typeId"].toString(),false);if(!d.isEmpty()){
            const bool compact=m["zone"].toString().startsWith("bottom.")||m["format"]=="compact";
            const auto width=qBound(double(compact?d["minWidth"].toInt():d["minExpandedWidth"].toInt()),m["width"].toDouble(),double(qMin(compact?240:1600,d["maxWidth"].toInt())));
            const auto height=qBound(double(compact?d["minHeight"].toInt():d["minExpandedHeight"].toInt()),m["height"].toDouble(),double(qMin(compact?80:1200,d["maxHeight"].toInt())));
            m["width"]=qRound(width);m["height"]=qRound(height);}
        rows[i]=m;c["instances"]=rows;
        if(!validate(c,error))return false;
        if(result)*result=c;
        return true;
    }
    return reject("Unknown widget instance");
}
bool WidgetEngine::updateInstance(const QString &id,const QVariantMap &patch) {
    cancelInteractiveChange();
    QJsonObject result;QString error;
    if(!patchedConfiguration(configuration(),id,patch,&result,&error))return fail(error);
    return applyConfiguration(result);
}
bool WidgetEngine::move(const QString &id,const QString &zone,const QString &before) {
    cancelInteractiveChange();
    auto c=configuration();auto rows=c["instances"].toArray();int from=-1;for(int i=0;i<rows.size();++i)if(rows[i].toObject()["instanceId"]==id)from=i;if(from<0)return false;
    auto m=rows.takeAt(from).toObject();
    if(m["zone"]!=zone){const auto d=WidgetCatalog::definition(m["typeId"].toString(),false);const bool compact=zone.startsWith("bottom.")||zone=="island.compact",previousCompact=m["zone"].toString().startsWith("bottom.")||m["format"]=="compact";if(compact!=previousCompact){m["format"]=compact?"compact":"expanded";m["width"]=d.value(compact?"defaultWidth":"expandedWidth",96).toInt();m["height"]=compact?40:d.value("expandedHeight",240).toInt();}}
    m["zone"]=zone;int to=int(rows.size());for(int i=0;i<rows.size();++i)if(rows[i].toObject()["instanceId"]==before)to=i;rows.insert(to,m);
    for(int i=0;i<rows.size();++i){auto value=rows[i].toObject();value["order"]=i;rows[i]=value;}c["instances"]=rows;return applyConfiguration(c);
}
bool WidgetEngine::beginChange(const QString &id,bool requireEditMode) {
    if(requireEditMode&&!m_editMode)return fail("Enable edit mode before changing a surface widget");
    if(interactiveChange()&&m_interactiveId==id)return true;
    cancelInteractiveChange();
    const auto base=configuration();QString error;
    if(!validate(base,&error))return fail(error);
    bool found=false;for(const auto &value:base["instances"].toArray())if(value.toObject()["instanceId"]==id){found=true;break;}
    if(!found)return fail("Unknown widget instance");
    m_interactiveBase=base;m_preview=base;m_interactiveId=id;m_interactiveSurfaceRequired=requireEditMode;
    m_error.clear();emit errorChanged();emit interactiveChangeChanged();return true;
}
bool WidgetEngine::beginInteractiveChange(const QString &id){return beginChange(id,true);}
bool WidgetEngine::beginEditorChange(const QString &id){return beginChange(id,false);}
bool WidgetEngine::previewInstance(const QString &id,const QVariantMap &patch) {
    if(!interactiveChange()||id!=m_interactiveId)return fail("No interactive change for this widget");
    QJsonObject next;QString error;
    if(!patchedConfiguration(m_preview,id,patch,&next,&error))return fail(error);
    if(next==m_preview){if(!m_error.isEmpty()){m_error.clear();emit errorChanged();}return true;}
    m_preview=next;m_error.clear();emit errorChanged();publishChange();return true;
}
bool WidgetEngine::clearInteractiveChange(bool notifyViews) {
    if(!interactiveChange())return false;
    m_interactiveId.clear();m_interactiveBase={};m_preview={};m_interactiveSurfaceRequired=false;
    emit interactiveChangeChanged();if(notifyViews)publishChange();return true;
}
bool WidgetEngine::cancelInteractiveChange(){return clearInteractiveChange(true);}
bool WidgetEngine::commitInteractiveChange() {
    if(!interactiveChange())return fail("No interactive change to commit");
    if(configuration()!=m_interactiveBase){cancelInteractiveChange();return fail("Widget configuration changed during editing");}
    const auto next=m_preview,base=m_interactiveBase;
    // Hide the transient state without publishing an intermediate old geometry.
    // A successful SettingsManager commit publishes the final document once.
    clearInteractiveChange(false);
    if(configuration()!=base){publishChange();return fail("Widget configuration changed during editing");}
    if(applyConfiguration(next))return true;
    publishChange(); // A failed write must visibly roll back to the committed state.
    return false;
}
bool WidgetEngine::undo(){cancelInteractiveChange();if(!canUndo())return false;auto next=m_undo.last(),old=configuration();if(!applyConfiguration(next,false))return false;m_undo.removeLast();m_redo.append(old);emit historyChanged();return true;}
bool WidgetEngine::redo(){cancelInteractiveChange();if(!canRedo())return false;auto next=m_redo.last(),old=configuration();if(!applyConfiguration(next,false))return false;m_redo.removeLast();m_undo.append(old);emit historyChanged();return true;}
bool WidgetEngine::resetLayout(){cancelInteractiveChange();return applyConfiguration(defaults(false));}
void WidgetEngine::checkpoint(){cancelInteractiveChange();m_checkpoint=configuration();}
bool WidgetEngine::rollback(){cancelInteractiveChange();return applyConfiguration(m_checkpoint);}
void WidgetEngine::setEditMode(bool value){if(value==m_editMode)return;m_editMode=value;if(!value)cancelInteractiveChange();emit editModeChanged();}
void WidgetEngine::setSurfaceActive(const QString &zone,bool active){
    if(!zones.contains(zone)||active==!m_inactiveSurfaces.contains(zone))return;
    if(active)m_inactiveSurfaces.remove(zone);else m_inactiveSurfaces.insert(zone);
    // A hidden pointer target must not later commit its unfinished geometry.
    // Publish only the final committed/inactive state to the shared sources.
    if(!active&&interactiveChange()&&instance(m_interactiveId)["zone"]==zone&&(m_interactiveSurfaceRequired||!m_viewLeases.contains(m_interactiveId)))clearInteractiveChange(false);
    publishChange();
}
bool WidgetEngine::setInstanceViewActive(const QString &id,bool active){
    if(active&&instance(id).isEmpty())return false;
    if(active==m_viewLeases.contains(id))return true;
    if(active)m_viewLeases.insert(id);else m_viewLeases.remove(id);
    publishChange();return true;
}
void WidgetEngine::setRuntimeConsumers(const QVariantMap &consumers,const QVariantMap &surfaces){
    QVariantMap normalized;
    for(auto it=consumers.begin();it!=consumers.end();++it){auto ids=it.value().toStringList();ids.removeDuplicates();ids.removeAll("");ids.sort();if(!ids.isEmpty())normalized[it.key()]=ids;}
    auto inactive=m_inactiveSurfaces;
    for(auto it=surfaces.begin();it!=surfaces.end();++it)if(zones.contains(it.key())){if(it.value().toBool())inactive.remove(it.key());else inactive.insert(it.key());}
    if(normalized==m_runtimeConsumers&&inactive==m_inactiveSurfaces)return;
    m_runtimeConsumers=normalized;m_inactiveSurfaces=inactive;
    if(interactiveChange()&&(m_interactiveSurfaceRequired||!m_viewLeases.contains(m_interactiveId))&&m_inactiveSurfaces.contains(instance(m_interactiveId)["zone"].toString()))clearInteractiveChange(false);
    publishChange();
}

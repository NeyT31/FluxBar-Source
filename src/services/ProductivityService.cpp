#include "ProductivityService.h"
#include <QBuffer>
#include <QCryptographicHash>
#include <QDateTime>
#include <QImageReader>
#include <QJsonDocument>
#include <QSet>
#include <QTimeZone>
#include <QUuid>
#include <algorithm>

namespace {
QString now(){return QDateTime::currentDateTimeUtc().toString(Qt::ISODateWithMs);}
QString uuid(){return QUuid::createUuid().toString(QUuid::WithoutBraces);}
QDateTime date(const QString &value){return QDateTime::fromString(value,Qt::ISODateWithMs);}
QString iso(const QDateTime &value){return value.toUTC().toString(Qt::ISODateWithMs);}
QJsonArray sorted(QJsonArray rows,const QString &key){
    QList<QJsonObject> list;for(const auto &row:rows)list.append(row.toObject());
    std::stable_sort(list.begin(),list.end(),[&](const auto &a,const auto &b){if(a["pinned"].toBool()!=b["pinned"].toBool())return a["pinned"].toBool();return a[key].toString()>b[key].toString();});
    QJsonArray result;for(const auto &row:list)result.append(row);return result;
}
QString digest(const QJsonObject &entry){return QString::fromLatin1(QCryptographicHash::hash((entry["kind"]=="image"?entry["png"].toString():entry["text"].toString()).toUtf8(),QCryptographicHash::Sha256).toHex());}
QDateTime nextOccurrence(const QDateTime &due,const QString &recurrence,const QString &zone){
    QTimeZone timezone(zone.toUtf8());const auto local=timezone.isValid()?due.toTimeZone(timezone):due;
    return recurrence=="daily"?local.addDays(1):recurrence=="weekly"?local.addDays(7):recurrence=="monthly"?local.addMonths(1):QDateTime{};
}
bool imageValid(const QByteArray &png){
    if(png.isEmpty()||png.size()>2*1024*1024)return false;
    QBuffer input;input.setData(png);input.open(QIODevice::ReadOnly);QImageReader reader(&input,"PNG");const auto size=reader.size();
    return size.isValid()&&size.width()<=4096&&size.height()<=4096&&qint64(size.width())*size.height()<=4*1024*1024&&!reader.read().isNull();
}
}
ProductivityService::ProductivityService(QString storagePath,QObject *parent,bool nativeClipboard)
    :QObject(parent),m_store(std::move(storagePath)),m_clipboard(this),m_document(m_store.document()),m_error(m_store.error()),m_nativeClipboard(nativeClipboard){
    m_monotonic.start();m_tick.setSingleShot(true);m_tick.setTimerType(Qt::PreciseTimer);m_autosave.setSingleShot(true);m_autosave.setInterval(400);
    connect(&m_tick,&QTimer::timeout,this,&ProductivityService::processTime);
    connect(&m_autosave,&QTimer::timeout,this,[this]{flushNotes();});
    connect(&m_clipboard,&ClipboardSystem::captured,this,[this](const QVariantMap &entry){ingestClipboard(entry);});
}
ProductivityService::~ProductivityService(){m_tick.stop();m_autosave.stop();m_clipboard.configure(false);flushNotes();}
bool ProductivityService::fail(const QString &message){m_error=message;publish();return false;}
void ProductivityService::publish(){++m_revision;emit changed();}
QVariantMap ProductivityService::snapshot() const{return {{"revision",QVariant::fromValue(m_revision)},{"active",active()},{"pendingNotes",!m_noteDrafts.isEmpty()},{"state",m_error.isEmpty()?"ready":"error"}};}
bool ProductivityService::active() const{return m_clipboard.active()||m_tick.isActive()||m_autosave.isActive();}
bool ProductivityService::requested(const QString &type) const{for(const auto &value:m_instances)if(value.toMap()["typeId"]==type)return true;return false;}
QJsonArray ProductivityService::visibleNotes() const{
    auto rows=m_document["notes"].toArray();for(int i=0;i<rows.size();++i){auto row=rows[i].toObject();const auto id=row["id"].toString();if(m_noteDrafts.contains(id))row["text"]=m_noteDrafts[id];rows[i]=row;}return rows;
}
bool ProductivityService::commit(QJsonObject candidate){
    auto notes=candidate["notes"].toArray();
    for(int i=0;i<notes.size();++i){auto row=notes[i].toObject();const auto id=row["id"].toString();if(m_noteDrafts.contains(id)){row["text"]=m_noteDrafts[id];row["updated"]=now();notes[i]=row;}}
    candidate["notes"]=notes;
    if(!m_store.commit(candidate))return fail(m_store.error());
    m_document=m_store.document();m_noteDrafts.clear();m_autosave.stop();m_error.clear();publish();return true;
}
void ProductivityService::configure(QVariantList enabledInstances){
    QVariantList consumers;QHash<QString,QVariantMap> focus;
    QStringList excluded;int retention=90,maximum=500;bool paused=false;
    for(const auto &value:enabledInstances){const auto input=value.toMap();if(!input.value("enabled",true).toBool())continue;
        const auto type=input["typeId"].toString();if(!QStringList{"clipboard","focus","notes","planner"}.contains(type))continue;
        // Presentation geometry, names and layout order are not source inputs.
        // Keep only semantic demand, so editor previews cannot reset views.
        const QVariantMap row{{"instanceId",input["instanceId"]},{"typeId",type},{"enabled",true},{"settings",input["settings"].toMap()},{"refreshMs",input.value("refreshMs",0)}};
        consumers.append(row);const auto options=row["settings"].toMap();
        if(type=="clipboard"){retention=qMin(retention,qBound(1,options.value("retentionDays",7).toInt(),90));maximum=qMin(maximum,qBound(10,options.value("maxEntries",100).toInt(),500));paused|=options.value("paused",false).toBool();for(const auto &name:options.value("excludedApps").toStringList())if(name.size()<=32768)excluded.append(name);}
        if(type=="focus"&&!row["instanceId"].toString().isEmpty())focus.insert(row["instanceId"].toString(),row);
    }
    std::sort(consumers.begin(),consumers.end(),[](const auto &a,const auto &b){return a.toMap()["instanceId"].toString()<b.toMap()["instanceId"].toString();});
    const bool wasClipboard=m_clipboardRequested;const auto previous=m_instances;
    m_instances=consumers;m_focusInstances=focus;m_clipboardRequested=requested("clipboard");m_retentionDays=retention;m_maxEntries=maximum;m_clipboardPaused=paused;
    excluded.removeDuplicates();m_clipboard.configure(m_nativeClipboard&&m_clipboardRequested&&!paused&&!m_document["clipboardPaused"].toBool()&&m_store.writable(),excluded);
    auto timers=m_document["focus"].toObject();bool modified=false;
    for(const auto &id:timers.keys()){auto timer=timers[id].toObject();
        if(timer["status"]=="running"){
            if(!focus.contains(id)){timer["elapsedMs"]=double(elapsed(id,timer));timer["status"]="paused";timer["startedUtc"]="";timers[id]=timer;m_started.remove(id);modified=true;}
            else if(!m_started.contains(id)){
                const auto started=date(timer["startedUtc"].toString());const auto delta=started.isValid()?qMax<qint64>(0,started.msecsTo(QDateTime::currentDateTimeUtc())):0;
                timer["elapsedMs"]=double(qMin<qint64>(315360000000, qint64(timer["elapsedMs"].toDouble())+delta));timer["startedUtc"]=now();timers[id]=timer;m_started[id]=m_monotonic.elapsed();modified=true;
            }
        }
    }
    if(modified){auto candidate=m_document;candidate["focus"]=timers;if(!commit(candidate)){
        // Disabled timers stop even if disk is unavailable. Their paused state
        // remains explicit in this process; retrying persistence is safe.
        m_document["focus"]=timers;
    }}
    if(m_clipboardRequested)pruneClipboard();
    if(!requested("notes"))flushNotes();
    schedule();if(previous!=consumers||wasClipboard!=m_clipboardRequested)publish();
}
void ProductivityService::pruneClipboard(){
    const auto cutoff=QDateTime::currentDateTimeUtc().addDays(-m_retentionDays);const auto original=m_document["clipboard"].toArray();QJsonArray rows;
    for(const auto &value:original)if(date(value.toObject()["created"].toString())>=cutoff)rows.append(value);
    while(rows.size()>m_maxEntries){int index=-1;for(int i=rows.size()-1;i>=0;--i)if(!rows[i].toObject()["pinned"].toBool()){index=i;break;}if(index<0)break;rows.removeAt(index);}
    if(rows!=original){auto candidate=m_document;candidate["clipboard"]=rows;commit(candidate);}
}
bool ProductivityService::ingestClipboard(const QVariantMap &entry){
    if(!m_clipboardRequested||m_clipboardPaused||m_document["clipboardPaused"].toBool())return false;
    QJsonObject item{{"id",uuid()},{"created",now()},{"pinned",false},{"kind",entry["kind"].toString()}};
    if(item["kind"]=="text"){const auto text=entry["text"].toString();if(text.isEmpty()||text.toUtf8().size()>256*1024)return false;item["text"]=text;}
    else if(item["kind"]=="image"){const auto png=entry["png"].toByteArray();if(!imageValid(png))return false;item["png"]=QString::fromLatin1(png.toBase64());}
    else return false;
    auto rows=m_document["clipboard"].toArray();const auto cutoff=QDateTime::currentDateTimeUtc().addDays(-m_retentionDays);
    for(int i=rows.size()-1;i>=0;--i)if(date(rows[i].toObject()["created"].toString())<cutoff)rows.removeAt(i);
    const auto hash=digest(item);
    for(int i=0;i<rows.size();++i)if(rows[i].toObject()["kind"]==item["kind"]&&digest(rows[i].toObject())==hash){auto existing=rows.takeAt(i).toObject();existing["created"]=item["created"];item=existing;break;}
    rows.prepend(item);
    const auto totalBytes=[&]{return QJsonDocument(rows).toJson(QJsonDocument::Compact).size();};
    while(rows.size()>m_maxEntries||totalBytes()>16*1024*1024){int index=-1;for(int i=rows.size()-1;i>=1;--i)if(!rows[i].toObject()["pinned"].toBool()){index=i;break;}if(index<0)return fail("Clipboard capacity is occupied by pinned entries");rows.removeAt(index);}
    auto candidate=m_document;candidate["clipboard"]=rows;const bool saved=commit(candidate);schedule();return saved;
}
bool ProductivityService::setClipboardPaused(bool paused){if(!m_clipboardRequested)return false;auto candidate=m_document;candidate["clipboardPaused"]=paused;if(!commit(candidate))return false;configure(m_instances);return true;}
bool ProductivityService::mutateArray(const QString &key,const QString &id,const std::function<void(QJsonObject &)> &mutation,bool remove){
    auto candidate=m_document;auto rows=candidate[key].toArray();for(int i=0;i<rows.size();++i){auto row=rows[i].toObject();if(row["id"]!=id)continue;if(remove)rows.removeAt(i);else{mutation(row);rows[i]=row;}candidate[key]=rows;return commit(candidate);}return false;
}
bool ProductivityService::pinClipboard(QString id,bool pinned){return m_clipboardRequested&&mutateArray("clipboard",id,[&](QJsonObject &row){row["pinned"]=pinned;});}
bool ProductivityService::removeClipboard(QString id){return m_clipboardRequested&&mutateArray("clipboard",id,[](QJsonObject &){},true);}
bool ProductivityService::clearClipboard(){if(!m_clipboardRequested)return false;auto candidate=m_document;candidate["clipboard"]=QJsonArray{};const bool saved=commit(candidate);schedule();return saved;}
bool ProductivityService::copyClipboard(QString id){
    if(!m_clipboardRequested||!m_nativeClipboard)return false;
    // Pausing capture must not prevent an explicit recopy. The native adapter
    // retains an owner window without subscribing to user changes in this case.
    for(const auto &value:m_document["clipboard"].toArray()){auto row=value.toObject().toVariantMap();if(row["id"]!=id)continue;if(row["kind"]=="image")row["png"]=QByteArray::fromBase64(row["png"].toString().toLatin1());const bool copied=m_clipboard.copy(row);return copied||fail("Clipboard could not be updated");}return false;
}
qint64 ProductivityService::elapsed(const QString &id,const QJsonObject &timer) const{
    const auto base=qint64(timer["elapsedMs"].toDouble());if(timer["status"]!="running"||!m_started.contains(id))return base;
    return qMin<qint64>(315360000000,base+qMax<qint64>(0,m_monotonic.elapsed()-m_started[id]));
}
QVariantMap ProductivityService::focusData(const QString &id) const{
    const auto timer=m_document["focus"].toObject()[id].toObject();if(timer.isEmpty())return {{"state",m_focusInstances.contains(id)?"ready":"disabled"},{"status","idle"},{"elapsedSeconds",0},{"remainingSeconds",0},{"mode","countdown"},{"phase","work"}};
    const auto ms=elapsed(id,timer);auto data=timer.toVariantMap();data["state"]=m_focusInstances.contains(id)?"ready":"disabled";data["elapsedSeconds"]=ms/1000;data["remainingSeconds"]=qMax<qint64>(0,(qint64(timer["durationMs"].toDouble())-ms+999)/1000);return data;
}
bool ProductivityService::startFocus(QString id,QString mode){
    if(!m_focusInstances.contains(id)||!QStringList{"pomodoro","countdown","stopwatch"}.contains(mode))return false;
    const auto options=m_focusInstances[id]["settings"].toMap();auto timers=m_document["focus"].toObject();auto timer=timers[id].toObject();
    const bool resume=timer["mode"]==mode&&timer["status"]=="paused";
    const auto phase=mode=="pomodoro"&&timer["mode"]==mode&&timer["status"]=="finished"?(timer["phase"]=="work"?QString("break"):QString("work")):resume?timer["phase"].toString():QString("work");
    const int duration=mode=="stopwatch"?0:mode=="pomodoro"?60*qBound(1,options.value(phase=="break"?"breakMinutes":"workMinutes",phase=="break"?5:25).toInt(),phase=="break"?120:240):qBound(1,options.value("durationSeconds",1500).toInt(),86400);
    const auto runId=resume?timer["runId"].toString(uuid()):uuid();
    timer={{"mode",mode},{"status","running"},{"phase",phase},{"runId",runId},{"elapsedMs",resume?timer["elapsedMs"].toDouble():0.0},{"durationMs",double(duration)*1000},{"startedUtc",now()},{"notified",false}};timers[id]=timer;
    auto candidate=m_document;candidate["focus"]=timers;if(!commit(candidate))return false;m_started[id]=m_monotonic.elapsed();schedule();return true;
}
bool ProductivityService::pauseFocus(QString id){
    if(!m_focusInstances.contains(id))return false;auto timers=m_document["focus"].toObject();auto timer=timers[id].toObject();if(timer["status"]!="running")return false;
    timer["elapsedMs"]=double(elapsed(id,timer));timer["startedUtc"]="";timer["status"]="paused";timers[id]=timer;auto candidate=m_document;candidate["focus"]=timers;if(!commit(candidate))return false;m_started.remove(id);schedule();return true;
}
bool ProductivityService::resetFocus(QString id){if(!m_focusInstances.contains(id))return false;auto timers=m_document["focus"].toObject();timers.remove(id);auto candidate=m_document;candidate["focus"]=timers;if(!commit(candidate))return false;m_started.remove(id);schedule();return true;}
QString ProductivityService::createNote(QString text){
    if(!requested("notes")||text.size()>64000)return {};auto candidate=m_document;auto rows=candidate["notes"].toArray();if(rows.size()>=1000){fail("The note limit has been reached");return {};}
    const auto id=uuid(),timestamp=now();rows.append(QJsonObject{{"id",id},{"text",text},{"pinned",false},{"created",timestamp},{"updated",timestamp}});candidate["notes"]=rows;return commit(candidate)?id:QString{};
}
bool ProductivityService::updateNote(QString id,QString text){
    if(!requested("notes")||text.size()>64000)return false;for(const auto &value:m_document["notes"].toArray())if(value.toObject()["id"]==id){m_noteDrafts[id]=text;m_autosave.start();publish();return true;}return false;
}
bool ProductivityService::flushNotes(){if(m_noteDrafts.isEmpty())return true;return commit(m_document);}
bool ProductivityService::pinNote(QString id,bool pinned){return requested("notes")&&mutateArray("notes",id,[&](QJsonObject &row){row["pinned"]=pinned;row["updated"]=now();});}
bool ProductivityService::removeNote(QString id){if(!requested("notes"))return false;const bool removed=mutateArray("notes",id,[](QJsonObject &){},true);if(removed)m_noteDrafts.remove(id);return removed;}
QString ProductivityService::addTask(QString title,QString dueIso,int priority,QString recurrence){
    if(!requested("planner")||title.trimmed().isEmpty()||title.size()>512||priority<0||priority>2||!QStringList{"none","daily","weekly","monthly"}.contains(recurrence)||(!dueIso.isEmpty()&&!date(dueIso).isValid())||(dueIso.isEmpty()&&recurrence!="none"))return {};
    auto candidate=m_document;auto tasks=candidate["tasks"].toArray();if(tasks.size()>=5000){fail("The task limit has been reached");return {};}
    int reminder=10;for(const auto &value:m_instances){const auto row=value.toMap();if(row["typeId"]=="planner")reminder=qBound(0,row["settings"].toMap().value("reminderMinutes",10).toInt(),10080);}
    const auto id=uuid();tasks.append(QJsonObject{{"id",id},{"title",title.trimmed()},{"due",dueIso.isEmpty()?QString{}:iso(date(dueIso))},{"timeZone",QString::fromUtf8(QTimeZone::systemTimeZoneId())},{"priority",priority},{"completed",false},{"recurrence",recurrence},{"reminderMinutes",reminder},{"remindedFor",""},{"created",now()}});candidate["tasks"]=tasks;if(!commit(candidate))return {};schedule();return id;
}
bool ProductivityService::updateTask(QString id,QVariantMap fields){
    if(!requested("planner"))return false;const QSet<QString> allowed{"title","due","priority","recurrence","reminderMinutes","timeZone"};for(auto it=fields.begin();it!=fields.end();++it)if(!allowed.contains(it.key()))return false;
    if(fields.contains("due")){const auto input=fields["due"].toString();if(!input.isEmpty()&&!date(input).isValid())return false;fields["due"]=input.isEmpty()?QString{}:iso(date(input));}
    const bool result=mutateArray("tasks",id,[&](QJsonObject &row){for(auto it=fields.begin();it!=fields.end();++it)row[it.key()]=QJsonValue::fromVariant(it.value());if(fields.contains("due"))row["remindedFor"]="";});schedule();return result;
}
bool ProductivityService::removeTask(QString id){const bool result=requested("planner")&&mutateArray("tasks",id,[](QJsonObject &){},true);schedule();return result;}
bool ProductivityService::completeTask(QString id,bool completed){
    if(!requested("planner"))return false;
    const bool result=mutateArray("tasks",id,[&](QJsonObject &row){
        if(completed&&row["recurrence"]!="none"){
            auto next=nextOccurrence(date(row["due"].toString()),row["recurrence"].toString(),row["timeZone"].toString());int limit=0;
            while(next.isValid()&&next<=QDateTime::currentDateTimeUtc()&&++limit<3660)next=nextOccurrence(next,row["recurrence"].toString(),row["timeZone"].toString());
            if(next.isValid()&&next>QDateTime::currentDateTimeUtc()){row["due"]=iso(next);row["remindedFor"]="";row["completed"]=false;}else row["completed"]=true;
        }else row["completed"]=completed;
    });schedule();return result;
}
QString ProductivityService::exportPlanner() const{return requested("planner")?QString::fromUtf8(QJsonDocument(QJsonObject{{"format","FluxBarPlanner"},{"version",1},{"tasks",m_document["tasks"]}}).toJson()):QString{};}
bool ProductivityService::importPlanner(QString json){
    if(!requested("planner")||json.toUtf8().size()>4*1024*1024)return false;QJsonParseError parse;const auto imported=QJsonDocument::fromJson(json.toUtf8(),&parse).object();
    if(parse.error!=QJsonParseError::NoError||imported["format"]!="FluxBarPlanner"||imported["version"]!=1||!imported["tasks"].isArray())return fail("Unsupported planner import format");
    auto candidate=m_document;auto tasks=candidate["tasks"].toArray();QSet<QString> seen;
    for(const auto &value:imported["tasks"].toArray()){
        if(!value.isObject())return fail("Invalid planner import");const auto row=value.toObject();const auto id=row["id"].toString();if(seen.contains(id))return fail("Duplicate task in planner import");seen.insert(id);
        int existing=-1;for(int i=0;i<tasks.size();++i)if(tasks[i].toObject()["id"]==id){existing=i;break;}if(existing<0)tasks.append(row);else tasks[existing]=row;
    }
    candidate["tasks"]=tasks;if(!commit(candidate))return false;schedule();return true;
}
void ProductivityService::schedule(){
    int delay=60000;bool needed=false;const auto timers=m_document["focus"].toObject();
    for(auto it=timers.begin();it!=timers.end();++it){
        const auto timer=it.value().toObject();
        if(!m_focusInstances.contains(it.key())||timer["status"]!="running")continue;
        needed=true;
        const qint64 remaining=timer["mode"]=="stopwatch"?1000:
            qint64(timer["durationMs"].toDouble())-elapsed(it.key(),timer);
        delay=qMin(delay,int(std::clamp<qint64>(remaining,1,1000)));
    }
    if(requested("planner"))for(const auto &value:m_document["tasks"].toArray()){const auto task=value.toObject();const auto due=date(task["due"].toString());if(!task["completed"].toBool()&&due.isValid()&&task["remindedFor"]!=task["due"]){needed=true;const auto until=QDateTime::currentDateTimeUtc().msecsTo(due.addSecs(-60*task["reminderMinutes"].toInt()));delay=qMin(delay,int(std::clamp<qint64>(until,1,60000)));}}
    if(m_clipboardRequested&&!m_document["clipboard"].toArray().isEmpty()){needed=true;for(const auto &value:m_document["clipboard"].toArray()){const auto expires=date(value.toObject()["created"].toString()).addDays(m_retentionDays);delay=qMin(delay,int(std::clamp<qint64>(QDateTime::currentDateTimeUtc().msecsTo(expires),1,60000)));}}
    if(!m_error.isEmpty())delay=qMax(delay,5000);
    if(needed){
        // Configuration previews must never push a scheduled tick further out.
        if(!m_tick.isActive()||m_tick.remainingTime()>delay)m_tick.start(delay);
    }else m_tick.stop();
}
void ProductivityService::processTime(){
    if(m_clipboardRequested)pruneClipboard();
    auto candidate=m_document;auto timers=candidate["focus"].toObject();QVariantList events;QStringList finished;
    for(const auto &id:timers.keys()){auto timer=timers[id].toObject();if(!m_focusInstances.contains(id)||timer["status"]!="running"||timer["mode"]=="stopwatch"||elapsed(id,timer)<qint64(timer["durationMs"].toDouble()))continue;
        timer["elapsedMs"]=timer["durationMs"];timer["status"]="finished";timer["startedUtc"]="";timer["notified"]=true;timers[id]=timer;finished.append(id);
        events.append(QVariantMap{{"id","focus:"+id+":"+timer["runId"].toString()},{"source","focus"},{"kind","timer-finished"},{"priority",1},{"instanceId",id}});
    }
    candidate["focus"]=timers;
    if(requested("planner")){auto tasks=candidate["tasks"].toArray();for(int i=0;i<tasks.size();++i){auto task=tasks[i].toObject();const auto due=date(task["due"].toString());if(task["completed"].toBool()||!due.isValid()||task["remindedFor"]==task["due"]||QDateTime::currentDateTimeUtc()<due.addSecs(-60*task["reminderMinutes"].toInt()))continue;
        task["remindedFor"]=task["due"];tasks[i]=task;events.append(QVariantMap{{"id","task:"+task["id"].toString()+":"+task["due"].toString()},{"source","planner"},{"kind","task-reminder"},{"priority",1},{"taskId",task["id"].toString()},{"text",task["title"].toString()}});
    }candidate["tasks"]=tasks;}
    if(candidate!=m_document){if(commit(candidate)){for(const auto &id:finished)m_started.remove(id);for(const auto &event:events)emit eventReady(event.toMap());}}
    else publish();
    schedule();
}
QVariantMap ProductivityService::dataFor(QString type,QVariantMap options,QString instanceId) const{
    bool eligible=requested(type);
    if(!instanceId.isEmpty()){
        eligible=false;for(const auto &value:m_instances){const auto row=value.toMap();if(row["typeId"]==type&&row["instanceId"]==instanceId){eligible=true;break;}}
    }
    if(!eligible)return {{"state","disabled"},{"items",QVariantList{}},{"count",0},{"status","idle"},{"elapsedSeconds",0},{"remainingSeconds",0}};
    if(type=="focus")return focusData(instanceId);
    QVariantMap data{{"state",requested(type)?"ready":"disabled"},{"pending",!m_noteDrafts.isEmpty()}};
    const auto query=options.value("query").toString();QVariantList items;
    if(type=="clipboard"){
        const auto rows=sorted(m_document["clipboard"].toArray(),"created");for(const auto &value:rows){auto row=value.toObject();if(!query.isEmpty()&&!row["text"].toString().contains(query,Qt::CaseInsensitive))continue;auto item=row.toVariantMap();if(row["kind"]=="image")item["imageSource"]="data:image/png;base64,"+row["png"].toString();items.append(item);}
        data["paused"]=m_clipboardPaused||m_document["clipboardPaused"].toBool();data["pausedByConfiguration"]=m_clipboardPaused;data["unknownOwnerExcluded"]=true;
    }else if(type=="notes"){
        for(const auto &value:sorted(visibleNotes(),"updated")){const auto row=value.toObject();if((options.value("pinnedOnly").toBool()&&!row["pinned"].toBool())||(!query.isEmpty()&&!row["text"].toString().contains(query,Qt::CaseInsensitive)))continue;items.append(row.toVariantMap());}
    }else if(type=="planner"){
        QList<QVariantMap> tasks;for(const auto &value:m_document["tasks"].toArray()){const auto row=value.toObject();if((!options.value("showCompleted").toBool()&&row["completed"].toBool())||(!query.isEmpty()&&!row["title"].toString().contains(query,Qt::CaseInsensitive)))continue;tasks.append(row.toVariantMap());}
        std::stable_sort(tasks.begin(),tasks.end(),[](const auto &a,const auto &b){if(a["completed"]!=b["completed"])return !a["completed"].toBool();if(a["due"].toString().isEmpty()!=b["due"].toString().isEmpty())return !a["due"].toString().isEmpty();return a["due"]!=b["due"]?a["due"].toString()<b["due"].toString():a["priority"].toInt()>b["priority"].toInt();});for(const auto &row:tasks)items.append(row);
    }else data["state"]="unavailable";
    data["items"]=items;data["count"]=items.size();return data;
}

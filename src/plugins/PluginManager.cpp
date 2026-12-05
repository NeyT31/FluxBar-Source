#include "PluginManager.h"
#include "widgets/WidgetCatalog.h"
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QStandardPaths>
#include <QScopedValueRollback>
#include <QLocale>
#include <QDateTime>
namespace {
QString typeId(const QString &id,const QString &widget){return "plugin:"+id+"/"+widget;}
QJsonArray records(const QJsonObject &section){return section.value("installed").toArray();}
}
PluginManager::PluginManager(SettingsManager *settings,QString directory,QObject *parent):QObject(parent),m_settings(settings),m_directory(directory.isEmpty()?QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/plugins/v1":QDir(directory).absolutePath()){
    connect(settings,&SettingsManager::changed,this,&PluginManager::load);load();
}
PluginManager::~PluginManager(){qDeleteAll(m_sessions);m_sessions.clear();WidgetCatalog::setExternalDefinitions({},{});if(m_engine)m_engine->refreshCatalog();}
QString PluginManager::error() const{return m_error.isEmpty()?QString{}:m_settings->language()=="ru"?QStringLiteral("Не удалось выполнить действие с плагином. Проверьте манифест, разрешения и доступ к файлу."):QStringLiteral("Could not update the plugin. Check its manifest, permissions and file access.");}
bool PluginManager::fail(const QString &error){m_error=error.left(512);emit changed();return false;}
QString PluginManager::path(const QString &id) const{return QDir(m_directory).filePath("plugin-"+id+".json");}
bool PluginManager::safeDirectory(bool create) const{
    // Reject links/junctions anywhere in the owned directory chain; no recursive
    // removal or imported directory contents are ever used.
    auto info=QFileInfo(m_directory);for(auto current=info;!current.absoluteFilePath().isEmpty();){if(current.isSymLink()||current.isJunction())return false;const auto parent=current.dir().absolutePath();if(parent==current.absoluteFilePath())break;current=QFileInfo(parent);}
    if(create&&!QDir().mkpath(m_directory))return false;
    return !QFileInfo(m_directory).exists()||QFileInfo(m_directory).isDir();
}
void PluginManager::attachEngine(WidgetEngine *engine){m_engine=engine;if(engine)engine->refreshCatalog();sync();}
void PluginManager::load(){
    if(m_loading)return;QScopedValueRollback<bool> guard(m_loading,true);
    const auto section=m_settings->document().value("plugins").toObject();
    if(m_loaded&&section==m_section){emit changed();return;}
    m_loaded=true;m_section=section;QHash<QString,QJsonObject> next;
    if(!section.isEmpty()&&(section.value("version")!=1||!section.value("installed").isArray()||records(section).size()>32))m_error="Unsupported plugin collection";
    else for(const auto &value:records(section)){
        const auto record=value.toObject();const auto manifest=PluginProtocol::normalizeManifest(record.value("manifest").toObject());const auto id=manifest.value("id").toString();
        if(manifest.isEmpty()||next.contains(id)||!record.value("enabled").isBool()||!record.value("grants").isArray()){m_error="Invalid installed plugin record";continue;}
        const auto grants=record.value("grants").toArray();if(!grants.isEmpty()&&grants!=QJsonArray{"clock.read"}){m_error="Unsupported saved plugin grants";continue;}
        auto normalized=record;normalized["manifest"]=manifest;next[id]=normalized;
    }
    for(auto i=m_sessions.begin();i!=m_sessions.end();)if(!next.contains(i.key())||next.value(i.key()).value("manifest")!=m_records.value(i.key()).value("manifest")){delete i.value();i=m_sessions.erase(i);}else ++i;
    m_records=next;
    for(auto i=m_records.begin();i!=m_records.end();++i)if(!m_sessions.contains(i.key())){auto session=new PluginSession(i.value()["manifest"].toObject(),this);m_sessions[i.key()]=session;connect(session,&PluginSession::changed,this,&PluginManager::changed);}
    registerDefinitions();if(m_engine)m_engine->refreshCatalog();sync();emit changed();
}
void PluginManager::registerDefinitions(){
    QVariantList ru,en;auto ids=m_records.keys();ids.sort();
    for(const auto &id:ids)for(const auto &value:m_records[id].value("manifest").toObject().value("widgets").toArray())for(bool russian:{false,true}){
        const auto row=value.toObject();auto d=WidgetCatalog::definition("clock",russian);const auto type=typeId(id,row["id"].toString());
        d["typeId"]=type;d["name"]=row["name"].toObject()[russian?"ru":"en"].toString();d["description"]=russian?QStringLiteral("Декларативный источник в отдельном Plugin Host. Реальные локальные часы."):QStringLiteral("Declarative source in a separate Plugin Host. Real local clock.");
        d["pluginId"]=id;d["source"]="plugin:"+id;d["sources"]=QStringList{"plugin:"+id};d["channels"]=QStringList{"clock"};d["category"]="development";d["settingsSchema"]=QVariantList{};d["requirements"]=QStringList{"clock.read"};
        for(const auto &key:QStringList{"defaultWidth","defaultHeight","expandedWidth","expandedHeight","minWidth","maxWidth","minHeight","maxHeight","minExpandedWidth","minExpandedHeight","refreshMs","minRefreshMs","maxRefreshMs"})d[key]=row[key].toInt();
        (russian?ru:en).append(d);
    }WidgetCatalog::setExternalDefinitions(ru,en);
}
void PluginManager::configure(const QVariantList &instances){
    QVariantList normalized;for(const auto &value:instances){const auto row=value.toMap();if(row["enabled"].toBool()&&row["typeId"].toString().startsWith("plugin:"))normalized.append(QVariantMap{{"instanceId",row["instanceId"]},{"typeId",row["typeId"]},{"enabled",true},{"refreshMs",row["refreshMs"]}});}
    if(normalized==m_instances)return;m_instances=normalized;sync();
}
void PluginManager::sync(){
    for(auto i=m_sessions.begin();i!=m_sessions.end();++i){const auto record=m_records.value(i.key());bool requested=false;int interval=60000;
        for(const auto &value:m_instances){const auto row=value.toMap();if(row["typeId"].toString().startsWith("plugin:"+i.key()+"/")){requested=true;interval=qMin(interval,row["refreshMs"].toInt());}}
        bool approved=record["enabled"].toBool()&&record["grants"].toArray()==QJsonArray{"clock.read"};
        if(requested&&approved){QFile file(path(i.key()));approved=safeDirectory()&&QFileInfo(file).isFile()&&!QFileInfo(file).isSymLink()&&file.size()<=PluginProtocol::MaximumManifestBytes&&file.open(QIODevice::ReadOnly)&&PluginProtocol::normalizeManifest(QJsonDocument::fromJson(file.readAll()).object())==record["manifest"].toObject();if(!approved)m_error="Installed manifest is unavailable or changed";}
        i.value()->setRequested(requested&&approved,interval);
    }emit changed();
}
QVariantList PluginManager::plugins() const{
    QVariantList rows;auto ids=m_records.keys();ids.sort();for(const auto &id:ids){const auto record=m_records[id];const auto manifest=record["manifest"].toObject();QStringList types;for(const auto &value:manifest["widgets"].toArray())types.append(typeId(id,value.toObject()["id"].toString()));
        bool inUse=false;for(const auto &value:m_instances)if(types.contains(value.toMap()["typeId"].toString()))inUse=true;
        const auto data=m_sessions.value(id)->reading();rows.append(QVariantMap{{"id",id},{"name",manifest["name"].toObject()[m_settings->language()].toString()},{"version",manifest["version"].toString()},{"permissions",QStringList{"clock.read"}},{"widgetTypes",types},{"enabled",record["enabled"].toBool()},{"inUse",inUse},{"state",data["state"]},{"error",data["reason"]}});
    }return rows;
}
QVariantMap PluginManager::snapshot() const{QVariantMap result;for(auto i=m_sessions.begin();i!=m_sessions.end();++i)result[i.key()]=i.value()->reading();return result;}
QVariantMap PluginManager::dataFor(const QString &type,const QVariantMap &,const QString &instanceId) const{
    bool active=false;for(const auto &value:m_instances){const auto row=value.toMap();if(row["typeId"]==type&&(instanceId.isEmpty()||row["instanceId"]==instanceId)){active=true;break;}}
    if(!active)return {{"state","disabled"}};
    for(auto i=m_sessions.begin();i!=m_sessions.end();++i)for(const auto &value:m_records[i.key()]["manifest"].toObject()["widgets"].toArray())if(typeId(i.key(),value.toObject()["id"].toString())==type){
        auto result=i.value()->reading();const auto time=QDateTime::fromString(result["timestamp"].toString(),Qt::ISODateWithMs);if(result["state"]=="ready"&&time.isValid()){result["value"]=time.toString("HH:mm:ss");result["caption"]=QLocale(m_settings->language()=="ru"?QLocale::Russian:QLocale::English).toString(time.date(),QLocale::LongFormat);}return result;}
    return {{"state","unavailable"}};
}
bool PluginManager::installFile(const QUrl &url){
    const QFileInfo info(url.toLocalFile());if(!url.isLocalFile()||url.host().size()||info.isSymLink()||info.isJunction()||!info.isFile()||info.size()>PluginProtocol::MaximumManifestBytes)return fail("Choose a local JSON manifest file");
    QFile file(info.absoluteFilePath());if(!file.open(QIODevice::ReadOnly))return fail("Manifest cannot be read");QJsonParseError error;const auto doc=QJsonDocument::fromJson(file.readAll(),&error);return error.error==QJsonParseError::NoError&&doc.isObject()?install(doc.object()):fail("Invalid manifest JSON");
}
bool PluginManager::installDemo(){QFile file(":/qt/qml/FluxBar/plugins/demo-clock/manifest.json");if(!file.open(QIODevice::ReadOnly))return fail("Bundled demo manifest is unavailable");return install(QJsonDocument::fromJson(file.readAll()).object());}
bool PluginManager::install(const QJsonObject &input){
    QString why;const auto manifest=PluginProtocol::normalizeManifest(input,&why);if(manifest.isEmpty())return fail(why);const auto id=manifest["id"].toString();
    if(m_records.contains(id)||m_records.size()>=32)return fail("Plugin already installed or limit reached");if(!safeDirectory(true)||QFileInfo(path(id)).isSymLink()||QFileInfo(path(id)).isJunction())return fail("Unsafe plugin storage directory");
    QSaveFile file(path(id));const auto bytes=QJsonDocument(manifest).toJson();if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit())return fail("Could not save plugin manifest");
    auto section=m_section;if(!section.isEmpty()&&section["version"]!=1)return fail("Unsupported plugin collection");auto rows=records(section);rows.append(QJsonObject{{"manifest",manifest},{"enabled",false},{"grants",QJsonArray{}}});section["version"]=1;section["installed"]=rows;
    if(!m_settings->setSection("plugins",section))return fail(m_settings->errorDetails());m_error.clear();emit changed();return true;
}
bool PluginManager::setEnabled(const QString &id,bool enabled,const QStringList &grants){
    if(!m_records.contains(id))return fail("Plugin is unavailable");if(enabled&&grants!=QStringList{"clock.read"})return fail("Explicit clock.read permission is required");
    if(enabled){QFile file(path(id));const QFileInfo info(file);if(!safeDirectory()||!info.isFile()||info.isSymLink()||info.isJunction()||file.size()>PluginProtocol::MaximumManifestBytes||!file.open(QIODevice::ReadOnly)||PluginProtocol::normalizeManifest(QJsonDocument::fromJson(file.readAll()).object())!=m_records[id]["manifest"].toObject())return fail("Installed manifest is unavailable or changed");}
    auto section=m_section;auto rows=records(section);for(int i=0;i<rows.size();++i){auto row=rows[i].toObject();if(row["manifest"].toObject()["id"]==id){row["enabled"]=enabled;row["grants"]=enabled?QJsonArray{"clock.read"}:QJsonArray{};rows[i]=row;}}section["installed"]=rows;
    if(!m_settings->setSection("plugins",section))return fail(m_settings->errorDetails());m_error.clear();emit changed();return true;
}
bool PluginManager::uninstall(const QString &id){
    if(!m_records.contains(id)||!safeDirectory())return fail("Plugin is unavailable or storage is unsafe");
    const auto types=[&]{QStringList result;for(const auto &v:m_records[id]["manifest"].toObject()["widgets"].toArray())result.append(typeId(id,v.toObject()["id"].toString()));return result;}();
    auto filter=[&](QJsonObject config){auto rows=config["instances"].toArray();for(int i=rows.size()-1;i>=0;--i)if(types.contains(rows[i].toObject()["typeId"].toString()))rows.removeAt(i);config["instances"]=rows;return config;};
    auto next=m_settings->document();auto section=m_section;auto installed=records(section);for(int i=installed.size()-1;i>=0;--i)if(installed[i].toObject()["manifest"].toObject()["id"]==id)installed.removeAt(i);section["installed"]=installed;next["plugins"]=section;
    next["widgetEngine"]=filter(next.value("widgetEngine").toObject());
    if(next.value("smartProfiles").isObject()){auto profiles=next.value("smartProfiles").toObject();auto rows=profiles["profiles"].toArray();for(int i=0;i<rows.size();++i){auto row=rows[i].toObject();auto payload=row["payload"].toObject();payload["widgetEngine"]=filter(payload["widgetEngine"].toObject());row["payload"]=payload;rows[i]=row;}profiles["profiles"]=rows;next["smartProfiles"]=profiles;}
    if(!m_settings->commitDocument(next))return fail(m_settings->errorDetails());if(QFile::exists(path(id))&&!QFile::remove(path(id)))return fail("Plugin was removed from configuration; its owned manifest could not be deleted");m_error.clear();emit changed();return true;
}
void PluginManager::retry(const QString &id){if(m_sessions.contains(id))m_sessions[id]->retry();}

#include "SettingsManager.h"
#include <QStandardPaths>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonArray>
#include <cmath>
#include <QColor>
#include "widgets/WidgetEngine.h"
QVariantMap SettingsManager::defaultIslandEventPolicies(){
    QVariantMap policies;
    const QMap<QString,int> priorities{{"context",0},{"codex-reset",1},{"codex-low",2},{"happ-client-started",1},{"happ-client-stopped",1},
        {"timer-finished",3},{"task-reminder",2},{"thermal-high",3},{"disk-low",2},{"battery-low",3},{"power-change",1},{"github-notification",1},{"music-track",0}};
    for(auto it=priorities.begin();it!=priorities.end();++it)policies[it.key()]=QVariantMap{{"enabled",true},{"priority",it.value()}};
    return policies;
}
bool SettingsManager::validIslandEventPolicies(const QJsonObject &value){
    const auto defaults=defaultIslandEventPolicies();
    for(auto it=value.begin();it!=value.end();++it){
        if(!defaults.contains(it.key())||!it.value().isObject())return false;
        const auto row=it.value().toObject();
        for(auto field=row.begin();field!=row.end();++field)if(field.key()!="enabled"&&field.key()!="priority")return false;
        if(row.contains("enabled")&&!row["enabled"].isBool())return false;
        if(row.contains("priority")&&(!row["priority"].isDouble()||!std::isfinite(row["priority"].toDouble())
            ||row["priority"].toDouble()!=std::floor(row["priority"].toDouble())||row["priority"].toDouble()<0||row["priority"].toDouble()>10))return false;
    }return true;
}
QVariantMap SettingsManager::islandEventPolicies() const{
    auto policies=defaultIslandEventPolicies();const auto saved=m_data["islandEventPolicies"].toObject();
    for(auto it=saved.begin();it!=saved.end();++it)if(policies.contains(it.key())&&it.value().isObject()){
        const QJsonObject one{{it.key(),it.value()}};if(!validIslandEventPolicies(one))continue;
        auto value=policies[it.key()].toMap();const auto patch=it.value().toObject().toVariantMap();for(auto field=patch.begin();field!=patch.end();++field)value[field.key()]=field.value();policies[it.key()]=value;
    }return policies;
}
QVariantMap SettingsManager::islandEventPolicy(const QString &kind) const{return islandEventPolicies().value(kind).toMap();}
bool SettingsManager::islandEventAllowed(const QString &kind) const{return islandEnabled()&&visual()["islandContext"].toBool()&&islandEventPolicy(kind).value("enabled",false).toBool();}
bool SettingsManager::setIslandEventPolicy(const QString &kind,const QVariantMap &patch){
    const QJsonObject proposed{{kind,QJsonObject::fromVariantMap(patch)}};
    if(patch.isEmpty()||!validIslandEventPolicies(proposed)){fail("Invalid Island event policy");return false;}
    auto policies=islandEventPolicies();auto value=policies[kind].toMap();for(auto it=patch.begin();it!=patch.end();++it)value[it.key()]=it.value();policies[kind]=value;
    auto next=m_data;next["islandEventPolicies"]=QJsonObject::fromVariantMap(policies);return commitDocument(next);
}
QVariantList SettingsManager::islandEventKinds() const{
    const bool ru=language()=="ru";const auto policies=islandEventPolicies();QVariantList result;
    const QStringList kinds{"context","codex-reset","codex-low","happ-client-started","happ-client-stopped","timer-finished","task-reminder","thermal-high","disk-low","battery-low","power-change","github-notification","music-track"};
    const QStringList russian{QStringLiteral("Общий контекст"),QStringLiteral("Восстановление лимитов Codex"),QStringLiteral("Мало лимита Codex"),QStringLiteral("Клиент Happ запущен"),QStringLiteral("Клиент Happ закрыт"),QStringLiteral("Таймер завершён"),QStringLiteral("Напоминание о задаче"),QStringLiteral("Высокая температура"),QStringLiteral("Мало места на диске"),QStringLiteral("Низкий заряд"),QStringLiteral("Изменение питания"),QStringLiteral("Личное уведомление GitHub"),QStringLiteral("Смена композиции")};
    const QStringList english{"General context","Codex limits reset","Low Codex allowance","Happ client started","Happ client stopped","Timer finished","Task reminder","High temperature","Low disk space","Low battery","Power changed","Personal GitHub notification","Track changed"};
    for(int i=0;i<kinds.size();++i){auto row=policies[kinds[i]].toMap();row["kind"]=kinds[i];row["name"]=(ru?russian:english)[i];result.append(row);}return result;
}
bool SettingsManager::islandTypeEnabled(const QString &type,bool fallback) const {
    if(!m_data.contains("widgetEngine"))return fallback;
    for(const auto &value:m_data["widgetEngine"].toObject()["instances"].toArray()){const auto row=value.toObject();if(row["typeId"]==type&&row["zone"].toString().startsWith("island.")&&row["enabled"].toBool())return true;}
    return false;
}
QVariantMap SettingsManager::islandWidgets() const {
    QVariantMap result{{"codex",true},{"happ",true},{"screen",true},{"weather",true},{"calendar",true}};
    const auto saved=m_data["islandWidgets"].toObject().toVariantMap();
    for(auto i=result.begin();i!=result.end();++i)i.value()=islandTypeEnabled(i.key(),saved.value(i.key(),true).toBool());return result;
}
void SettingsManager::setIslandTypeEnabled(const QString &type,bool enabled,const QString &key) {
    auto next=m_data;
    if(key=="islandWidgets"){auto cards=next[key].toObject();cards[type]=enabled;next[key]=cards;}else next[key]=enabled;
    if(next.contains("widgetEngine")){
        auto config=next["widgetEngine"].toObject();auto rows=config["instances"].toArray();bool found=false;
        for(int i=0;i<rows.size();++i){auto row=rows[i].toObject();if(row["typeId"]==type&&row["zone"].toString().startsWith("island.")){row["enabled"]=enabled;rows[i]=row;found=true;}}
        if(enabled&&!found)rows.append(WidgetEngine::createInstance(type,type=="clock"||type=="music"?"island.compact":"island.expanded",rows.size()));
        config["instances"]=rows;QString error;if(!WidgetEngine::validate(config,&error)){fail(error);return;}next["widgetEngine"]=config;
    }
    commitDocument(next);
}
void SettingsManager::setIslandWidget(const QString &id,bool enabled){if(islandWidgets().contains(id))setIslandTypeEnabled(id,enabled,"islandWidgets");}
QVariantMap SettingsManager::visual() const {
    QVariantMap values{{"profile","Liquid Motion"},{"accent","#A2E8CE"},{"quality",1},{"motion",2},{"speed",1.0},{"spring",3.4},{"zoom",1.18},{"neighbors",true},{"launchMotion",true},{"widgetMotion",true},{"islandMotion",true},{"highlight",0.7},{"shadow",0.5},{"spacing",2},{"powerSaving",false},{"batterySaving",false},{"contrast",0}};
    values.insert({{"panelMode",1},{"panelMaterial",0},{"panelOpacity",1.0},{"desktopOpacity",0.76},{"appOpacity",0.97},{"groupStrength",0.22},{"padding",4},{"trayEnabled",true},{"showDesktop",true},{"desktopWidth",12},{"islandMaterial",3},{"islandAttached",true},{"islandCompactness",1.0},{"islandCover",28},{"pauseIdle",60},{"islandBehavior",0}});
    values["islandSpring"]=1.0;
    values.insert({{"islandGlow",true},{"islandHover",true},{"islandIndicators",true},{"islandContext",true}});
    const auto saved=m_data["visual"].toObject().toVariantMap();for(auto i=saved.begin();i!=saved.end();++i) if(values.contains(i.key())) values[i.key()]=i.value();return values;
}
void SettingsManager::setVisual(const QString &key,const QVariant &input) {
    auto values=visual();if(!values.contains(key)||key=="profile") return;QVariant value=input;
    if(key=="islandSpring"){const double n=input.toDouble();if(!std::isfinite(n))return;values[key]=qBound(0.5,n,1.5);values["profile"]="Custom";update("visual",QJsonObject::fromVariantMap(values));return;}
    const QMap<QString,QPair<double,double>> bounds{{"quality",{0,2}},{"motion",{0,3}},{"speed",{0.5,2}},{"spring",{1,5}},{"zoom",{1,1.35}},{"highlight",{0,1}},{"shadow",{0,1}},{"spacing",{0,6}},{"contrast",{0,1}},{"panelMode",{0,2}},{"panelMaterial",{0,3}},{"panelOpacity",{0.65,1}},{"desktopOpacity",{0.4,1}},{"appOpacity",{0.85,1}},{"groupStrength",{0,0.5}},{"padding",{2,8}},{"desktopWidth",{8,28}},{"islandMaterial",{0,3}},{"islandCompactness",{0.8,1.15}},{"islandCover",{26,30}},{"pauseIdle",{0,600}},{"islandBehavior",{0,2}}};
    if(bounds.contains(key)) {const double n=input.toDouble();if(!std::isfinite(n)) return;auto b=bounds[key];value=qBound(b.first,n,b.second);}
    else if(key=="accent") {QColor color(input.toString());if(!color.isValid()) return;value=color.name();}
    else value=input.toBool();
    values[key]=value;values["profile"]="Custom";update("visual",QJsonObject::fromVariantMap(values));
}
void SettingsManager::applyProfile(const QString &profile) {
    if(!QStringList{"Liquid Motion","Pure Glass","Obsidian","Minimal","Performance"}.contains(profile)) return;
    QVariantMap v{{"profile",profile},{"quality",profile=="Performance"?2:profile=="Pure Glass"?0:1},{"motion",profile=="Performance"?0:profile=="Minimal"?1:2},{"highlight",profile=="Minimal"?0.15:0.7},{"powerSaving",profile=="Performance"}};
    auto merged=visual();for(auto i=v.begin();i!=v.end();++i)merged[i.key()]=i.value();auto next=m_data;next["visual"]=QJsonObject::fromVariantMap(merged);next["opacity"]=profile=="Pure Glass"?0.72:profile=="Obsidian"?0.98:0.92;next["theme"]=profile=="Minimal"?"minimal":"glass";commitDocument(next);
}

SettingsManager::SettingsManager(QString path, QObject *parent) : QObject(parent) {
    m_path = path.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation) + "/settings.json" : path;
    QFile file(m_path);
    if (file.exists()) {
        if (!file.open(QIODevice::ReadOnly)) { fail(file.errorString()); return; }
        QJsonParseError parse;
        auto doc = QJsonDocument::fromJson(file.readAll(), &parse);
        if (parse.error != QJsonParseError::NoError || !doc.isObject()) {
            fail(QStringLiteral("Invalid settings; defaults active. Original file preserved.")); return;
        }
        if (doc.object().value("schema").toInt(1) != 1) {
            fail(QStringLiteral("Unsupported settings schema; defaults active.")); return;
        }
        m_data = doc.object();
    }
}
QString SettingsManager::theme() const {
    QString t = m_data.value("theme").toString("glass");
    return QStringList{"glass", "minimal", "fluent"}.contains(t) ? t : "glass";
}
QString SettingsManager::language() const { return m_data.value("language").toString() == "en" ? "en" : "ru"; }
QString SettingsManager::error() const {
    if(m_error.isEmpty() || language()=="en") return m_error;
    if(m_error.startsWith("Invalid settings")) return QStringLiteral("Файл настроек повреждён. Используются стандартные значения; исходный файл сохранён.");
    if(m_error.startsWith("Unsupported settings")) return QStringLiteral("Версия настроек не поддерживается. Используются стандартные значения.");
    if(m_error.startsWith("Cannot create settings")) return QStringLiteral("Не удалось создать папку настроек.");
    if(m_error.startsWith("Cannot back up")) return QStringLiteral("Не удалось создать резервную копию настроек.");
    return QStringLiteral("Не удалось прочитать или сохранить настройки. Подробности — в разделе «О программе».");
}
int SettingsManager::panelHeight() const { return qBound(44, m_data.value("height").toInt(46), 80); }
int SettingsManager::radius() const { return qBound(0, m_data.value("radius").toInt(14), 36); }
double SettingsManager::opacity() const { return qBound(0.35, m_data.value("opacity").toDouble(0.92), 1.0); }
int SettingsManager::monitor() const { return qMax(0, m_data.value("monitor").toInt(0)); }
void SettingsManager::setTheme(const QString &s) { if (QStringList{"glass","minimal","fluent"}.contains(s)) update("theme",s); }
void SettingsManager::setLanguage(const QString &s) { if (s=="ru" || s=="en") {update("language",s); emit errorChanged();} }
void SettingsManager::setPanelHeight(int v) { update("height",qBound(44,v,80)); }
void SettingsManager::setRadius(int v) { update("radius",qBound(0,v,36)); }
void SettingsManager::setOpacity(double v) { if (std::isfinite(v)) update("opacity",qBound(0.35,v,1.0)); }
void SettingsManager::setMonitor(int v) { update("monitor",qMax(0,v)); }
void SettingsManager::update(const QString &key, const QJsonValue &value) {
    if (m_data.value(key) == value) return;
    auto next=m_data;next.insert(key,value);commitDocument(next);
}
void SettingsManager::fail(const QString &s) { m_error=s; emit errorChanged(); }
bool SettingsManager::setSection(const QString &key,const QJsonValue &value) {
    if(!QStringList{"widgetEngine","smartProfiles","plugins"}.contains(key))return false;
    auto next=m_data;next[key]=value;return commitDocument(next);
}
bool SettingsManager::commitDocument(QJsonObject candidate) {
    candidate["schema"]=1;
    if(candidate==m_data)return true;
    if (!QDir().mkpath(QFileInfo(m_path).absolutePath())) { fail("Cannot create settings directory"); return false; }
    // Preserve corrupt/future-schema input before the first explicit edit.
    if (!m_error.isEmpty() && QFile::exists(m_path) && !QFile::exists(m_path+".backup")) {
        if (!QFile::copy(m_path,m_path+".backup")) { fail("Cannot back up unreadable settings"); return false; }
    }
    QSaveFile file(m_path);
    if (!file.open(QIODevice::WriteOnly)) { fail(file.errorString()); return false; }
    const auto bytes = QJsonDocument(candidate).toJson();
    if (file.write(bytes) != bytes.size() || !file.commit()) { fail(file.errorString()); return false; }
    m_data=std::move(candidate);
    if (!m_error.isEmpty()) { m_error.clear(); emit errorChanged(); }
    emit changed();return true;
}
QJsonObject SettingsManager::widget(const QString &id) const { return m_data.value("widgets").toObject().value(id).toObject(); }
void SettingsManager::setWidget(const QString &id, const QJsonObject &value) {
    auto all=m_data.value("widgets").toObject(); all.insert(id,value); update("widgets",all);
}
QVariantList SettingsManager::pins() const { return m_data.value("pins").toArray().toVariantList(); }
void SettingsManager::setPins(const QVariantList &p) { update("pins",QJsonArray::fromVariantList(p)); }
void SettingsManager::setApplicationOrder(const QVariantList &p) {update("applicationOrder",QJsonArray::fromVariantList(p));}
void SettingsManager::reset() { commitDocument(QJsonObject{{"layoutVersion",4}}); }

void SettingsManager::migrateLayoutV4() {
    if(!m_error.isEmpty()) {m_data["layoutVersion"]=4;return;}
    if(m_data["layoutVersion"].toInt()>=4) return;
    if(QFile::exists(m_path) && !QFile::exists(m_path+".v0031.backup") && !QFile::copy(m_path,m_path+".v0031.backup")) {fail("Cannot back up layout settings");return;}
    auto all=m_data["widgets"].toObject();
    const QStringList order{"network","codex","happ","launcher","ram","cpu","gpu","battery","clock","music"};
    for(int i=0;i<order.size();++i) {const auto id=order[i];auto item=all[id].toObject();item["order"]=i;item["region"]=i<3?"left":id=="launcher"?"center":"right";all[id]=item;}
    auto next=m_data;next["widgets"]=all;next["layoutVersion"]=4;commitDocument(next);
}

#include "SmartProfileManager.h"
#include "storage/SettingsManager.h"
#include "widgets/WidgetEngine.h"
#include <QColor>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QScopedValueRollback>
#include <QSet>
#include <QTime>
#include <QUuid>
#include <algorithm>
#include <cmath>

namespace {
constexpr int Debounce=1500,Cooldown=10000;
const QStringList builtinKeys{"everyday","development","gaming","minimal","powerSaving"};
const QStringList booleanKeys{"islandEnabled","islandClock","islandMusic","islandCalendar","islandReserve","islandHideFullscreen","islandReturnWidgets"};
const QMap<QString,QPair<double,double>> numericKeys{
    {"height",{44,80}},{"radius",{0,36}},{"opacity",{0.35,1}},{"bottomMargin",{0,40}},{"iconSize",{18,32}},
    {"islandTopMargin",{0,100}},{"islandSize",{80,130}},{"islandAnimation",{100,600}},{"islandOpacity",{0.45,1}}};
const QStringList visualBooleans{"neighbors","launchMotion","widgetMotion","islandMotion","powerSaving","batterySaving", "trayEnabled","showDesktop","islandAttached","islandGlow","islandHover","islandIndicators","islandContext"};
const QMap<QString,QPair<double,double>> visualNumbers{
    {"quality",{0,2}},{"motion",{0,3}},{"speed",{0.5,2}},{"spring",{1,5}},{"zoom",{1,1.35}},
    {"highlight",{0,1}},{"shadow",{0,1}},{"spacing",{0,6}},{"contrast",{0,1}},{"panelMode",{0,2}},
    {"panelMaterial",{0,3}},{"panelOpacity",{0.65,1}},{"desktopOpacity",{0.4,1}},{"appOpacity",{0.85,1}},
    {"groupStrength",{0,0.5}},{"padding",{2,8}},{"desktopWidth",{8,28}},{"islandMaterial",{0,3}},
    {"islandCompactness",{0.8,1.15}},{"islandCover",{26,30}},{"pauseIdle",{0,600}},{"islandBehavior",{0,2}},{"islandSpring",{0.5,1.5}}};
QString id(){return QUuid::createUuid().toString(QUuid::WithoutBraces);}
QString timestamp(){return QDateTime::currentDateTimeUtc().toString(Qt::ISODate);}
QString defaultName(const QString &key,bool ru){
    static const QStringList russian{QStringLiteral("Повседневный"),QStringLiteral("Разработка"),QStringLiteral("Игровой"),QStringLiteral("Минималистичный"),QStringLiteral("Энергосбережение")};
    static const QStringList english{"Everyday","Development","Gaming","Minimal","Power Saving"};
    const auto index=builtinKeys.indexOf(key);return index>=0?(ru?russian:english).value(index):QString{};
}
bool exactKeys(const QJsonObject &object,const QStringList &allowed,bool required=false){
    for(auto it=object.begin();it!=object.end();++it)if(!allowed.contains(it.key()))return false;
    if(required)for(const auto &key:allowed)if(!object.contains(key))return false;
    return true;
}
bool number(const QJsonValue &value,double low,double high,bool integer=false){
    const auto n=value.toDouble();return value.isDouble()&&std::isfinite(n)&&n>=low&&n<=high&&(!integer||std::floor(n)==n);
}
bool plainId(const QJsonValue &value){return value.isString()&&!value.toString().isEmpty()&&value.toString().size()<=96;}
int minute(const QString &value){
    static const QRegularExpression format("^[0-2][0-9]:[0-5][0-9]$");
    const auto time=QTime::fromString(value,"HH:mm");return format.match(value).hasMatch()&&time.isValid()?time.hour()*60+time.minute():-1;
}
QString power(const QVariantMap &context){
    const auto value=context["power"].toString();if(value=="ac"||value=="battery")return value;
    if(context.contains("ac")){bool ok=false;const auto ac=context["ac"].toInt(&ok);if(ok&&ac==1)return "ac";if(ok&&ac==0)return "battery";}
    return "unknown";
}
bool observedBool(const QVariantMap &context,const QString &key){return context.contains(key)&&context[key].metaType()==QMetaType::fromType<bool>();}
bool knownConditions(const QVariantMap &conditions,const QVariantMap &context){
    if((conditions.contains("runningApp")||conditions.contains("foregroundApp"))&&!context.contains("applications"))return false;
    if(conditions.contains("runningApp")&&(!observedBool(context,"processesKnown")||!context["processesKnown"].toBool()))return false;
    for(const auto &key:QStringList{"fullscreen","additionalMonitor"})if(conditions.contains(key)&&!observedBool(context,key))return false;
    if(conditions.contains("power")&&power(context)=="unknown")return false;
    if(conditions.contains("batteryBelow")&&!(context.contains("batteryPresent")&&!context["batteryPresent"].toBool())){
        bool ok=false;const auto level=context["batteryPercent"].toDouble(&ok);if(!ok||!std::isfinite(level)||level<0||level>100)return false;
    }
    if(conditions.contains("timeStart")){
        bool ok=false;const auto value=context["minuteOfDay"].toDouble(&ok);
        if(!context.contains("minuteOfDay")||!ok||!std::isfinite(value)||value<0||value>1439||std::floor(value)!=value)return false;
    }
    return true;
}
bool appMatch(QString expected,const QVariantMap &application){
    expected=QDir::fromNativeSeparators(expected.trimmed());
    for(const auto &key:QStringList{"path","key"}){
        const auto path=QDir::fromNativeSeparators(application[key].toString());
        if(path.compare(expected,Qt::CaseInsensitive)==0||path.section('/',-1).compare(expected,Qt::CaseInsensitive)==0)return true;
    }
    return false;
}
bool protectedKey(const QString &key){
    const auto lower=key.toLower();return lower.contains("token")||lower.contains("password")||lower.contains("credential")
        ||QStringList{"secret","permissions","installpermissions","plugins","autostart","replaceonlaunch","recovery","codexpath","smartprofiles"}.contains(lower);
}
bool safeNested(const QJsonValue &value){
    if(value.isObject()){const auto object=value.toObject();for(auto it=object.begin();it!=object.end();++it)if(protectedKey(it.key())||!safeNested(it.value()))return false;}
    else if(value.isArray())for(const auto &item:value.toArray())if(!safeNested(item))return false;
    return true;
}
}

SmartProfileManager::SmartProfileManager(SettingsManager *settings,WidgetEngine *engine,QObject *parent)
    :QObject(parent),m_settings(settings),m_engine(engine){
    m_debounce.setSingleShot(true);m_debounce.setInterval(Debounce);
    m_cooldown.setSingleShot(true);m_pause.setSingleShot(true);m_minute.setInterval(60000);
    connect(&m_debounce,&QTimer::timeout,this,[this]{
        if(inhibited())return clearPending();
        const auto target=m_pending;clearPending();
        if(!target.isEmpty())applyProfile(target,false);
    });
    connect(&m_cooldown,&QTimer::timeout,this,&SmartProfileManager::evaluate);
    connect(&m_pause,&QTimer::timeout,this,&SmartProfileManager::updatePause);
    connect(&m_minute,&QTimer::timeout,this,[this]{const auto time=QTime::currentTime();m_context["minuteOfDay"]=time.hour()*60+time.minute();evaluate();});
    connect(settings,&SettingsManager::changed,this,&SmartProfileManager::observe);
    connect(engine,&WidgetEngine::editModeChanged,this,[this]{evaluate();emit changed();});
    connect(engine,&WidgetEngine::interactiveChangeChanged,this,[this]{evaluate();emit changed();});
    initialize();
}

QJsonObject SmartProfileManager::section() const{return m_settings->document()["smartProfiles"].toObject();}
QString SmartProfileManager::activeProfileId() const{return m_valid?section()["activeProfileId"].toString():QString{};}
QString SmartProfileManager::fallbackProfileId() const{return m_valid?section()["fallbackProfileId"].toString():QString{};}
bool SmartProfileManager::automaticEnabled() const{return m_valid&&section()["automaticEnabled"].toBool();}
bool SmartProfileManager::automationPaused() const{return m_pausedUntil>=0;}
QVariantList SmartProfileManager::rules() const{return m_valid?section()["rules"].toArray().toVariantList():QVariantList{};}
QJsonObject SmartProfileManager::profile(const QString &id) const{
    if(!m_valid)return {};for(const auto &value:section()["profiles"].toArray())if(value.toObject()["id"]==id)return value.toObject();return {};
}
QVariantList SmartProfileManager::profiles() const{
    QVariantList result;if(!m_valid)return result;
    for(const auto &value:section()["profiles"].toArray()){
        const auto row=value.toObject();const auto key=row["builtinKey"].toString();
        result.append(QVariantMap{{"id",row["id"].toString()},{"name",row["name"].toString().isEmpty()?defaultName(key,m_settings->language()=="ru"):row["name"].toString()},
            {"builtinKey",key},{"builtin",!key.isEmpty()},{"updatedAt",row["updatedAt"].toString()},
            {"widgetCount",row["payload"].toObject()["widgetEngine"].toObject()["instances"].toArray().size()}});
    }return result;
}
bool SmartProfileManager::modified() const{
    const auto current=profile(activeProfileId());if(current.isEmpty())return false;
    auto stored=current["payload"].toObject();auto actual=capture();
    if(!stored.contains("islandEventPolicies"))actual.remove("islandEventPolicies");
    else {
        auto policies=SettingsManager::defaultIslandEventPolicies();const auto saved=stored["islandEventPolicies"].toObject().toVariantMap();
        for(auto it=saved.begin();it!=saved.end();++it){auto value=policies[it.key()].toMap();const auto patch=it.value().toMap();for(auto field=patch.begin();field!=patch.end();++field)value[field.key()]=field.value();policies[it.key()]=value;}
        stored["islandEventPolicies"]=QJsonObject::fromVariantMap(policies);
    }
    return stored!=actual;
}
QString SmartProfileManager::error() const{
    if(m_error.isEmpty())return {};
    return m_settings->language()=="ru"?QStringLiteral("Не удалось изменить профиль или правило. Проверьте параметры, формат файла и доступ к настройкам.")
        :QStringLiteral("Could not update the profile or rule. Check its values, file format and settings access.");
}
bool SmartProfileManager::fail(const QString &value){if(m_error!=value){m_error=value;emit errorChanged();}return false;}
void SmartProfileManager::clearError(){if(!m_error.isEmpty()){m_error.clear();emit errorChanged();}}
QString SmartProfileManager::cleanName(const QString &value){
    const auto name=value.trimmed();if(name.isEmpty()||name.size()>80)return {};for(const auto c:name)if(c.category()==QChar::Other_Control||c=='\n'||c=='\r')return {};return name;
}

QJsonObject SmartProfileManager::capture() const{
    return {{"theme",m_settings->theme()},{"height",m_settings->panelHeight()},{"radius",m_settings->radius()},
        {"opacity",m_settings->opacity()},{"bottomMargin",m_settings->bottomMargin()},{"iconSize",m_settings->iconSize()},
        {"visual",QJsonObject::fromVariantMap(m_settings->visual())},{"widgetEngine",m_engine->configuration()},
        {"islandEnabled",m_settings->islandEnabled()},{"islandClock",m_settings->islandClock()},
        {"islandMusic",m_settings->islandMusic()},{"islandCalendar",m_settings->islandCalendar()},
        {"islandReserve",m_settings->islandReserve()},{"islandHideFullscreen",m_settings->islandHideFullscreen()},
        {"islandReturnWidgets",m_settings->islandReturnWidgets()},{"islandTopMargin",m_settings->islandTopMargin()},
        {"islandSize",m_settings->islandSize()},{"islandAnimation",m_settings->islandAnimation()},
        {"islandOpacity",m_settings->islandOpacity()},{"islandWidgets",QJsonObject::fromVariantMap(m_settings->islandWidgets())},
        {"islandEventPolicies",QJsonObject::fromVariantMap(m_settings->islandEventPolicies())}};
}

bool SmartProfileManager::bounded(const QJsonValue &value,int depth,int *count){
    int local=0;if(!count)count=&local;if(depth>16||++*count>100000)return false;
    if(value.isString())return value.toString().size()<=16384;
    if(value.isArray()){if(value.toArray().size()>1024)return false;for(const auto &item:value.toArray())if(!bounded(item,depth+1,count))return false;}
    if(value.isObject()){if(value.toObject().size()>256)return false;const auto object=value.toObject();for(auto it=object.begin();it!=object.end();++it)if(it.key().size()>128||!bounded(it.value(),depth+1,count))return false;}
    return true;
}
bool SmartProfileManager::validPayload(const QJsonObject &payload,QString *error){
    auto reject=[&](const QString &why){if(error)*error=why;return false;};
    auto keys=booleanKeys+numericKeys.keys()+QStringList{"theme","visual","widgetEngine","islandWidgets"};
    if(!exactKeys(payload,keys+QStringList{"islandEventPolicies"})||!bounded(payload)||!safeNested(payload)||QJsonDocument(payload).toJson(QJsonDocument::Compact).size()>MaximumPayloadBytes)return reject("Profile payload contains unsupported fields or exceeds limits");
    for(const auto &key:keys)if(!payload.contains(key))return reject("Profile presentation is incomplete");
    if(payload.contains("islandEventPolicies")&&(!payload["islandEventPolicies"].isObject()||!SettingsManager::validIslandEventPolicies(payload["islandEventPolicies"].toObject())))return reject("Invalid profile event policy");
    if(!QStringList{"glass","minimal","fluent"}.contains(payload["theme"].toString()))return reject("Unknown profile theme");
    for(const auto &key:booleanKeys)if(!payload[key].isBool())return reject("Invalid profile boolean");
    for(auto it=numericKeys.begin();it!=numericKeys.end();++it)if(!number(payload[it.key()],it.value().first,it.value().second,it.key()!="opacity"&&it.key()!="islandOpacity"))return reject("Invalid profile geometry or opacity");
    if(!payload["visual"].isObject())return reject("Invalid appearance configuration");const auto visual=payload["visual"].toObject();
    if(!exactKeys(visual,visualBooleans+visualNumbers.keys()+QStringList{"profile","accent"},true))return reject("Unknown profile appearance setting");
    for(const auto &key:visualBooleans)if(!visual[key].isBool())return reject("Invalid appearance boolean");
    for(auto it=visualNumbers.begin();it!=visualNumbers.end();++it)if(!number(visual[it.key()],it.value().first,it.value().second))return reject("Invalid appearance range");
    if(!visual["accent"].isString()||!QColor(visual["accent"].toString()).isValid()||!visual["profile"].isString()||visual["profile"].toString().size()>80)return reject("Invalid appearance color or preset");
    const auto island=payload["islandWidgets"].toObject();if(!payload["islandWidgets"].isObject()||!exactKeys(island,{"codex","happ","screen","weather","calendar"},true))return reject("Invalid Island widget configuration");
    for(auto it=island.begin();it!=island.end();++it)if(!it.value().isBool())return reject("Invalid Island widget flag");
    const auto engine=payload["widgetEngine"].toObject();
    if(!payload["widgetEngine"].isObject()||!exactKeys(engine,{"version","instances"},true))return reject("Unsupported widget configuration in profile");
    if(!WidgetEngine::validate(engine,error))return false;
    for(const auto &value:engine["instances"].toArray()){
        const auto row=value.toObject();
        if(!exactKeys(row,{"instanceId","typeId","zone","enabled","order","format","width","height","refreshMs","settings","desktop"},true)
            ||!exactKeys(row["desktop"].toObject(),{"screen","x","y","locked","snap"},true))return reject("Unsupported widget metadata in profile");
    }
    return true;
}

bool SmartProfileManager::validConditions(const QJsonObject &conditions,QString *error){
    auto reject=[&](const QString &why){if(error)*error=why;return false;};
    if(conditions.isEmpty()||!exactKeys(conditions,{"runningApp","foregroundApp","fullscreen","power","batteryBelow","timeStart","timeEnd","additionalMonitor"}))return reject("A rule needs supported conditions");
    for(const auto &key:QStringList{"runningApp","foregroundApp"})if(conditions.contains(key)){
        const auto value=conditions[key];if(!value.isString()||value.toString().trimmed().isEmpty()||value.toString().size()>260||value.toString().contains('\n')||value.toString().contains('\r'))return reject("Invalid rule application name");
    }
    for(const auto &key:QStringList{"fullscreen","additionalMonitor"})if(conditions.contains(key)&&!conditions[key].isBool())return reject("Invalid rule boolean");
    if(conditions.contains("power")&&(!conditions["power"].isString()||!QStringList{"ac","battery"}.contains(conditions["power"].toString())))return reject("Invalid rule power condition");
    if(conditions.contains("batteryBelow")&&!number(conditions["batteryBelow"],1,100,true))return reject("Invalid battery threshold");
    if(conditions.contains("timeStart")||conditions.contains("timeEnd")){
        const auto start=minute(conditions["timeStart"].toString()),end=minute(conditions["timeEnd"].toString());
        if(!conditions["timeStart"].isString()||!conditions["timeEnd"].isString()||start<0||end<0||start==end)return reject("Invalid rule time range");
    }
    return true;
}
bool SmartProfileManager::validSection(const QJsonObject &section,QString *error){
    auto reject=[&](const QString &why){if(error)*error=why;return false;};
    if(!number(section["version"],1,1,true))return reject("Unsupported Smart Profiles version");
    if(!exactKeys(section,{"version","profiles","rules","activeProfileId","fallbackProfileId","automaticEnabled"},true)||!bounded(section)
        ||QJsonDocument(section).toJson(QJsonDocument::Compact).size()>MaximumSectionBytes)return reject("Profile collection exceeds limits or contains unsupported fields");
    if(!section["profiles"].isArray()||section["profiles"].toArray().isEmpty()||section["profiles"].toArray().size()>MaximumProfiles
        ||!section["rules"].isArray()||section["rules"].toArray().size()>MaximumRules||!section["automaticEnabled"].isBool())return reject("Invalid profile collection");
    QSet<QString> profiles,rules,builtins;
    for(const auto &value:section["profiles"].toArray()){
        const auto row=value.toObject();const auto key=row["builtinKey"].toString();
        if(!value.isObject()||!exactKeys(row,{"id","name","builtinKey","payload","updatedAt"},true)||!plainId(row["id"])||profiles.contains(row["id"].toString())
            ||!row["name"].isString()||(!row["name"].toString().isEmpty()&&cleanName(row["name"].toString())!=row["name"].toString())
            ||!row["builtinKey"].isString()||(!key.isEmpty()&&(!builtinKeys.contains(key)||builtins.contains(key)))
            ||(row["name"].toString().isEmpty()&&key.isEmpty())||!row["updatedAt"].isString()||!QDateTime::fromString(row["updatedAt"].toString(),Qt::ISODate).isValid()
            ||!row["payload"].isObject())return reject("Invalid or duplicate profile record");
        if(!validPayload(row["payload"].toObject(),error))return false;
        profiles.insert(row["id"].toString());if(!key.isEmpty())builtins.insert(key);
    }
    for(const auto &key:QStringList{"activeProfileId","fallbackProfileId"})if(!section[key].isString()||(!section[key].toString().isEmpty()&&!profiles.contains(section[key].toString())))return reject("Profile reference is unavailable");
    for(const auto &value:section["rules"].toArray()){
        const auto row=value.toObject();
        if(!value.isObject()||!exactKeys(row,{"id","name","profileId","enabled","priority","conditions"},true)||!plainId(row["id"])||rules.contains(row["id"].toString())
            ||!row["name"].isString()||cleanName(row["name"].toString())!=row["name"].toString()||row["name"].toString().isEmpty()
            ||!row["profileId"].isString()||!profiles.contains(row["profileId"].toString())||!row["enabled"].isBool()||!number(row["priority"],0,1000,true)||!row["conditions"].isObject())return reject("Invalid rule record or profile reference");
        if(!validConditions(row["conditions"].toObject(),error))return false;rules.insert(row["id"].toString());
    }
    return true;
}

bool SmartProfileManager::initialize(){
    if(m_settings->document().contains("smartProfiles")){QString why;m_valid=validSection(section(),&why);if(!m_valid)return fail(why);clearError();evaluate();return true;}
    const auto original=capture();QString why;if(!validPayload(original,&why))return fail(why);
    QJsonArray rows;
    for(const auto &key:builtinKeys){auto payload=original;auto visual=payload["visual"].toObject();
        if(key=="development"){visual["spacing"]=4;visual["profile"]="Custom";}
        if(key=="gaming"){visual["quality"]=2;visual["motion"]=1;visual["profile"]="Custom";payload["islandHideFullscreen"]=true;}
        if(key=="minimal"){payload["theme"]="minimal";visual["motion"]=1;visual["highlight"]=0.15;visual["profile"]="Custom";}
        if(key=="powerSaving"){visual["quality"]=2;visual["motion"]=0;visual["powerSaving"]=true;visual["batterySaving"]=true;visual["profile"]="Custom";}
        payload["visual"]=visual;
        rows.append(QJsonObject{{"id","default:"+key},{"name",""},{"builtinKey",key},{"payload",payload},{"updatedAt",timestamp()}});
    }
    const QJsonObject initial{{"version",1},{"profiles",rows},{"rules",QJsonArray{}},{"activeProfileId","default:everyday"},{"fallbackProfileId","default:everyday"},{"automaticEnabled",false}};
    return commitSection(initial);
}
bool SmartProfileManager::commitDocument(const QJsonObject &candidate){
    if(m_applying)return fail("A profile action is already in progress");
    const auto before=m_settings->document();bool success=false;
    {QScopedValueRollback<bool> guard(m_applying,true);success=m_settings->commitDocument(candidate);}
    const auto actual=m_settings->document();auto expected=candidate;expected["schema"]=1;
    if((success&&actual!=expected)||(!success&&actual!=before)){observe();return fail("Configuration changed in another editor during this action");}
    if(!success)return fail(m_settings->errorDetails().isEmpty()?QStringLiteral("Profile configuration could not be saved"):m_settings->errorDetails());
    m_valid=validSection(section());clearError();emit changed();evaluate();return true;
}
bool SmartProfileManager::commitSection(QJsonObject candidate){
    QString why;if(!validSection(candidate,&why))return fail(why);auto next=m_settings->document();next["smartProfiles"]=candidate;return commitDocument(next);
}
void SmartProfileManager::observe(){
    if(m_applying)return;
    if(!m_settings->document().contains("smartProfiles")){m_valid=false;initialize();return;}
    QString why;m_valid=validSection(section(),&why);if(!m_valid){clearPending();fail(why);}else clearError();
    emit changed();if(!m_error.isEmpty())emit errorChanged();evaluate();
}

QString SmartProfileManager::createProfile(const QString &name){
    if(!m_valid||cleanName(name).isEmpty()){fail("Provide a valid profile name");return {};}
    m_engine->cancelInteractiveChange();auto next=section();auto rows=next["profiles"].toArray();const auto newId=id();
    rows.append(QJsonObject{{"id",newId},{"name",cleanName(name)},{"builtinKey",""},{"payload",capture()},{"updatedAt",timestamp()}});
    next["profiles"]=rows;return commitSection(next)?newId:QString{};
}
bool SmartProfileManager::saveCurrent(const QString &id){
    if(profile(id).isEmpty())return fail("Profile is unavailable");m_engine->cancelInteractiveChange();auto next=section();auto rows=next["profiles"].toArray();
    for(int i=0;i<rows.size();++i){auto row=rows[i].toObject();if(row["id"]==id){row["payload"]=capture();row["updatedAt"]=timestamp();rows[i]=row;}}
    next["profiles"]=rows;return commitSection(next);
}
bool SmartProfileManager::renameProfile(const QString &id,const QString &name){
    if(profile(id).isEmpty()||cleanName(name).isEmpty())return fail("Profile or name is invalid");auto next=section();auto rows=next["profiles"].toArray();
    for(int i=0;i<rows.size();++i){auto row=rows[i].toObject();if(row["id"]==id){row["name"]=cleanName(name);row["updatedAt"]=timestamp();rows[i]=row;}}
    next["profiles"]=rows;return commitSection(next);
}
QString SmartProfileManager::duplicateProfile(const QString &id,const QString &name){
    auto copy=profile(id);if(copy.isEmpty()){fail("Profile is unavailable");return {};}
    QString title=name;if(title.isEmpty()){
        title=copy["name"].toString();if(title.isEmpty())title=defaultName(copy["builtinKey"].toString(),m_settings->language()=="ru");
        title=title.left(65)+(m_settings->language()=="ru"?QStringLiteral(" · копия"):QStringLiteral(" · copy"));
    }
    if(cleanName(title).isEmpty()){fail("Provide a valid profile name");return {};}
    const auto newId=::id();copy["id"]=newId;copy["name"]=cleanName(title);copy["builtinKey"]="";copy["updatedAt"]=timestamp();
    auto next=section();auto rows=next["profiles"].toArray();rows.append(copy);next["profiles"]=rows;return commitSection(next)?newId:QString{};
}
bool SmartProfileManager::removeProfile(const QString &id){
    if(profile(id).isEmpty())return fail("Profile is unavailable");auto next=section();auto rows=next["profiles"].toArray();if(rows.size()<=1)return fail("Keep at least one profile");
    for(int i=rows.size()-1;i>=0;--i)if(rows[i].toObject()["id"]==id)rows.removeAt(i);
    auto rules=next["rules"].toArray();for(int i=rules.size()-1;i>=0;--i)if(rules[i].toObject()["profileId"]==id)rules.removeAt(i);
    next["profiles"]=rows;next["rules"]=rules;if(next["activeProfileId"]==id)next["activeProfileId"]="";if(next["fallbackProfileId"]==id)next["fallbackProfileId"]="";
    return commitSection(next);
}
bool SmartProfileManager::applyProfile(const QString &id,bool manual){
    const auto target=profile(id);if(target.isEmpty())return fail("Profile is unavailable");
    QString why;const auto payload=target["payload"].toObject();if(!validPayload(payload,&why))return fail(why);
    if(!manual&&inhibited())return false;
    m_engine->cancelInteractiveChange();auto next=m_settings->document();for(auto it=payload.begin();it!=payload.end();++it)next[it.key()]=it.value();
    auto profiles=section();profiles["activeProfileId"]=id;next["smartProfiles"]=profiles;
    if(!commitDocument(next))return false;
    m_manual=manual;m_sinceSwitch.restart();clearPending();m_cooldown.stop();emit changed();evaluate();return true;
}

QString SmartProfileManager::exportProfile(const QString &id){
    const auto row=profile(id);if(row.isEmpty()){fail("Profile is unavailable");return {};}
    QString why;if(!validPayload(row["payload"].toObject(),&why)){fail(why);return {};}
    const auto name=row["name"].toString().isEmpty()?defaultName(row["builtinKey"].toString(),m_settings->language()=="ru"):row["name"].toString();
    const QJsonObject exported{{"format","FluxBar.Profile"},{"version",1},{"profile",QJsonObject{{"name",name},{"payload",row["payload"]}}}};
    clearError();return QString::fromUtf8(QJsonDocument(exported).toJson(QJsonDocument::Compact));
}
QString SmartProfileManager::importProfile(const QString &json){
    if(!m_valid||json.toUtf8().size()>MaximumImportBytes){fail("Profile import exceeds limits or the collection is unavailable");return {};}
    QJsonParseError parse;const auto document=QJsonDocument::fromJson(json.toUtf8(),&parse);const auto imported=document.object();
    if(parse.error!=QJsonParseError::NoError||!document.isObject()||!bounded(imported)||!exactKeys(imported,{"format","version","profile"},true)
        ||imported["format"]!="FluxBar.Profile"||!number(imported["version"],1,1,true)||!imported["profile"].isObject()){
        fail("Unsupported or invalid profile export format");return {};
    }
    auto record=imported["profile"].toObject();QString why;
    // Older exported v007 snapshots still carry the original oversized legacy
    // cards; normalize only their untouched known geometry on import.
    if(record["payload"].isObject()){
        auto payload=record["payload"].toObject();if(payload["widgetEngine"].isObject())payload["widgetEngine"]=WidgetEngine::normalizeLegacyIslandGeometry(payload["widgetEngine"].toObject());
        record["payload"]=payload;
    }
    if(!exactKeys(record,{"name","payload"},true)||!record["name"].isString()||cleanName(record["name"].toString()).isEmpty()||!record["payload"].isObject()||!validPayload(record["payload"].toObject(),&why)){
        fail(why.isEmpty()?QStringLiteral("Invalid imported profile"):why);return {};
    }
    const auto newId=id();auto next=section();auto rows=next["profiles"].toArray();
    rows.append(QJsonObject{{"id",newId},{"name",cleanName(record["name"].toString())},{"payload",record["payload"]},{"builtinKey",""},{"updatedAt",timestamp()}});
    next["profiles"]=rows;return commitSection(next)?newId:QString{};
}
bool SmartProfileManager::exportFile(const QString &id,const QUrl &url){
    if(!url.isLocalFile()||!url.host().isEmpty()||url.toLocalFile().isEmpty()||url.toLocalFile().startsWith("//")||url.toLocalFile().startsWith("\\\\"))return fail("Choose a local profile file");const auto json=exportProfile(id);if(json.isEmpty())return false;
    QSaveFile file(url.toLocalFile());file.setDirectWriteFallback(false);const auto bytes=json.toUtf8();
    if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit())return fail("Profile export could not be saved");clearError();return true;
}
QString SmartProfileManager::importFile(const QUrl &url){
    if(!url.isLocalFile()||!url.host().isEmpty()||url.toLocalFile().isEmpty()||url.toLocalFile().startsWith("//")||url.toLocalFile().startsWith("\\\\")){fail("Choose a local profile file");return {};}
    QFile file(url.toLocalFile());if(!file.open(QIODevice::ReadOnly)||file.size()>MaximumImportBytes){fail("Profile file is unavailable or exceeds limits");return {};}
    return importProfile(QString::fromUtf8(file.read(MaximumImportBytes+1)));
}

QString SmartProfileManager::upsertRule(const QVariantMap &input){
    if(!m_valid){fail("Profile collection is unavailable");return {};}
    auto row=QJsonObject::fromVariantMap(input);if(!row.contains("id")||row["id"].toString().isEmpty())row["id"]=id();
    auto next=section();auto rows=next["rules"].toArray();bool found=false;
    for(int i=0;i<rows.size();++i)if(rows[i].toObject()["id"]==row["id"]){rows[i]=row;found=true;break;}if(!found)rows.append(row);
    next["rules"]=rows;return commitSection(next)?row["id"].toString():QString{};
}
bool SmartProfileManager::removeRule(const QString &id){
    if(!m_valid)return fail("Profile collection is unavailable");auto next=section();auto rows=next["rules"].toArray();bool found=false;
    for(int i=rows.size()-1;i>=0;--i)if(rows[i].toObject()["id"]==id){rows.removeAt(i);found=true;}
    if(!found)return fail("Rule is unavailable");next["rules"]=rows;return commitSection(next);
}
void SmartProfileManager::setAutomaticEnabled(bool enabled){if(!m_valid){fail("Profile collection is unavailable");return;}auto next=section();next["automaticEnabled"]=enabled;commitSection(next);}
void SmartProfileManager::setFallbackProfileId(const QString &id){if(!m_valid){fail("Profile collection is unavailable");return;}auto next=section();next["fallbackProfileId"]=id;commitSection(next);}

bool SmartProfileManager::matches(const QVariantMap &conditions,const QVariantMap &context){
    if(!validConditions(QJsonObject::fromVariantMap(conditions))||!knownConditions(conditions,context))return false;
    for(const auto &key:QStringList{"runningApp","foregroundApp"})if(conditions.contains(key)){
        bool found=false;for(const auto &value:context["applications"].toList()){const auto app=value.toMap();if(app["running"].toBool()&&(key!="foregroundApp"||app["active"].toBool())&&appMatch(conditions[key].toString(),app)){found=true;break;}}
        if(!found)return false;
    }
    for(const auto &key:QStringList{"fullscreen","additionalMonitor"})if(conditions.contains(key)&&conditions[key].toBool()!=context[key].toBool())return false;
    if(conditions.contains("power")&&conditions["power"].toString()!=power(context))return false;
    if(conditions.contains("batteryBelow")&&((context.contains("batteryPresent")&&!context["batteryPresent"].toBool())||context["batteryPercent"].toDouble()>=conditions["batteryBelow"].toDouble()))return false;
    if(conditions.contains("timeStart")){
        const auto start=minute(conditions["timeStart"].toString()),end=minute(conditions["timeEnd"].toString()),now=context["minuteOfDay"].toInt();
        if(start<end?!(now>=start&&now<end):!(now>=start||now<end))return false;
    }return true;
}
bool SmartProfileManager::inhibited() const{return !automaticEnabled()||m_manual||automationPaused()||m_editor||m_engine->editMode()||m_engine->interactiveChange()||m_applying;}
bool SmartProfileManager::requiresBattery() const{
    if(inhibited())return false;for(const auto &value:rules()){const auto row=value.toMap(),conditions=row["conditions"].toMap();if(row["enabled"].toBool()&&(conditions.contains("power")||conditions.contains("batteryBelow")))return true;}return false;
}
bool SmartProfileManager::requiresProcesses() const{
    if(inhibited())return false;for(const auto &value:rules()){const auto row=value.toMap();if(row["enabled"].toBool()&&row["conditions"].toMap().contains("runningApp"))return true;}return false;
}
void SmartProfileManager::clearPending(){m_debounce.stop();if(!m_pending.isEmpty()){m_pending.clear();emit changed();}}
void SmartProfileManager::evaluate(){
    if(inhibited()){clearPending();m_cooldown.stop();m_minute.stop();return;}
    bool timeRules=false,unknown=false;QString winner;int priority=-1;
    for(const auto &value:rules()){
        const auto row=value.toMap();if(!row["enabled"].toBool())continue;const auto conditions=row["conditions"].toMap();timeRules|=conditions.contains("timeStart");
        // Wait for actual initial power/context data rather than briefly applying
        // the fallback before the demand-driven Windows sample arrives.
        if(!knownConditions(conditions,m_context)){unknown=true;continue;}
        if(matches(conditions,m_context)&&row["priority"].toInt()>priority){winner=row["profileId"].toString();priority=row["priority"].toInt();}
    }
    if(timeRules){if(!m_minute.isActive())m_minute.start();}else m_minute.stop();
    // Known positive rules may act while a different provider is warming up.
    // A lack of matches is not evidence for the fallback until data is known.
    if(winner.isEmpty()&&unknown){clearPending();return;}
    if(winner.isEmpty())winner=fallbackProfileId();
    if(winner.isEmpty()||winner==activeProfileId()){clearPending();return;}
    const auto elapsed=m_sinceSwitch.isValid()?m_sinceSwitch.elapsed():qint64(Cooldown);
    if(elapsed<Cooldown){clearPending();m_cooldown.start(qMax(1,int(Cooldown-elapsed)));return;}
    if(winner!=m_pending){m_pending=winner;m_debounce.start();emit changed();}
}
void SmartProfileManager::setContext(const QVariantMap &context){if(m_context==context)return;m_context=context;evaluate();}
void SmartProfileManager::setEditorActive(bool active){if(m_editor==active)return;m_editor=active;evaluate();emit changed();}
void SmartProfileManager::pauseAutomation(int minutes){
    if(minutes<0||minutes>1440){fail("Automation pause must be between zero and 1440 minutes");return;}
    m_pausedUntil=minutes?QDateTime::currentSecsSinceEpoch()+qint64(minutes)*60:0;
    m_pause.stop();if(minutes)m_pause.start(minutes*60000);evaluate();emit changed();
}
void SmartProfileManager::updatePause(){
    if(m_pausedUntil>0&&QDateTime::currentSecsSinceEpoch()<m_pausedUntil){m_pause.start(int(qMin<qint64>(m_pausedUntil-QDateTime::currentSecsSinceEpoch(),1440*60)*1000));return;}
    m_pausedUntil=-1;evaluate();emit changed();
}
void SmartProfileManager::resumeAutomatic(){m_manual=false;m_pausedUntil=-1;m_pause.stop();clearPending();evaluate();emit changed();}

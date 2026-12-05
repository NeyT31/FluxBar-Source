#include "OnlineWidgetService.h"
#include "platform/windows/WidgetCredentials.h"
#include "platform/windows/XmlEncoding.h"
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QXmlStreamReader>
#include <algorithm>
#include <cmath>

namespace {
constexpr qsizetype MaximumReply=2*1024*1024;
qint64 now(){return QDateTime::currentSecsSinceEpoch();}
bool code(const QString &value){static const QRegularExpression pattern("^[A-Z]{3}$");return pattern.match(value).hasMatch();}
bool positive(double value){return std::isfinite(value)&&value>0&&value<1e12;}
QVariantMap series(QVariantList records,const QString &source){
    std::sort(records.begin(),records.end(),[](const auto &a,const auto &b){return a.toMap()["date"].toString()>b.toMap()["date"].toString();});
    return {{"records",records},{"source",source},{"fetchedAt",QDateTime::currentDateTimeUtc().toString(Qt::ISODate)},{"state","ready"}};
}
QString safeGithubUrl(const QString &value){
    const QUrl url(value);return url.scheme()=="https"&&url.host()=="github.com"&&url.userInfo().isEmpty()?url.toString():QString{};
}
}

OnlineWidgetService::OnlineWidgetService(QString directory,bool credentials,QObject *parent)
    :QObject(parent),m_directory(directory.isEmpty()?QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/online":directory),m_systemCredentials(credentials){
    if(credentials)m_token=WidgetCredentials::githubToken();
    loadCurrency();
    connect(&m_githubTimer,&QTimer::timeout,this,&OnlineWidgetService::refreshGithub);
    connect(&m_currencyTimer,&QTimer::timeout,this,&OnlineWidgetService::refreshCurrency);
}
OnlineWidgetService::~OnlineWidgetService(){cancel();m_token.fill('\0');}
QStringList OnlineWidgetService::strings(const QVariant &value){
    QStringList result;for(const auto &item:value.toList()){const auto text=item.toString().trimmed();if(!text.isEmpty()&&!result.contains(text))result.append(text);}
    if(result.isEmpty())for(const auto &text:value.toStringList())if(!text.trimmed().isEmpty()&&!result.contains(text.trimmed()))result.append(text.trimmed());
    return result;
}
bool OnlineWidgetService::requested(const QString &type) const {for(const auto &entry:m_entries)if(entry.toMap()["typeId"]==type)return true;return false;}
QVariantMap OnlineWidgetService::snapshot() const {return {{"github",m_github.size()},{"currency",m_currency.size()},{"active",active()},{"hasToken",hasToken()},{"error",m_error}};}
void OnlineWidgetService::cancel(){
    m_jobs.clear();
    if(m_reply){auto reply=m_reply.data();m_reply=nullptr;disconnect(reply,nullptr,this,nullptr);reply->abort();reply->deleteLater();}
    if(m_currencyReply){auto reply=m_currencyReply.data();m_currencyReply=nullptr;disconnect(reply,nullptr,this,nullptr);reply->abort();reply->deleteLater();}
}
void OnlineWidgetService::configure(const QVariantList &instances){
    QVariantList entries;int githubMs=3600000,currencyMs=3600000;
    for(const auto &value:instances){
        const auto row=value.toMap();const auto type=row["typeId"].toString();
        if(!row["enabled"].toBool()||(type!="github"&&type!="currency"))continue;
        entries.append(QVariantMap{{"instanceId",row["instanceId"]},{"typeId",type},{"settings",row["settings"]},{"refreshMs",row["refreshMs"]}});
        if(type=="github")githubMs=qMin(githubMs,qBound(60000,row.value("refreshMs",60000).toInt(),3600000));
        else currencyMs=qMin(currencyMs,qBound(900000,row.value("refreshMs",3600000).toInt(),3600000));
    }
    std::sort(entries.begin(),entries.end(),[](const auto &a,const auto &b){return a.toMap()["instanceId"].toString()<b.toMap()["instanceId"].toString();});
    if(entries==m_entries)return;
    cancel();m_entries=entries;m_lastGithub=0;m_lastCurrency=0;
    if(requested("github")){m_githubTimer.start(qMax(githubMs,m_pollSeconds*1000));refreshGithub();}
    else {m_githubTimer.stop();m_github.clear();m_etags.clear();m_modified.clear();}
    if(requested("currency")){m_currencyTimer.start(currencyMs);refreshCurrency();}else m_currencyTimer.stop();
    emit changed();
}
bool OnlineWidgetService::validRepository(const QString &repository){
    static const QRegularExpression pattern("^[A-Za-z0-9][A-Za-z0-9_.-]{0,99}/[A-Za-z0-9_.-]{1,100}$");
    const auto name=repository.section('/',1);return pattern.match(repository).hasMatch()&&name!="."&&name!="..";
}
void OnlineWidgetService::enqueue(Job job){for(const auto &pending:m_jobs)if(pending.key==job.key&&pending.kind==job.kind)return;m_jobs.enqueue(std::move(job));}
void OnlineWidgetService::refreshGithub(){
    if(!requested("github")||now()<m_rateReset||now()-m_lastGithub<60)return;
    m_lastGithub=now();QStringList repositories;bool notifications=false;
    for(const auto &value:m_entries){const auto row=value.toMap();if(row["typeId"]!="github")continue;const auto options=row["settings"].toMap();notifications|=options["includeNotifications"].toBool();for(const auto &repo:strings(options["repositories"]))if(validRepository(repo)&&!repositories.contains(repo)){if(repositories.size()<8)repositories.append(repo);else m_github[repo]={{"name",repo},{"state","limited"}};}}
    for(const auto &repo:repositories){
        auto &data=m_github[repo];data["name"]=repo;data["state"]=data.contains("fetchedAt")?"stale":"loading";
        for(const auto &kind:QStringList{"info","pulls","issues","actions"})data[kind+"State"]=data.contains(kind)||(kind=="info"&&data.contains("url"))?"stale":"loading";
        const auto root="https://api.github.com/repos/"+repo;
        enqueue({repo,"info",QUrl(root),true});
        enqueue({repo,"pulls",QUrl(root+"/pulls?state=open&per_page=20"),true});
        enqueue({repo,"issues",QUrl(root+"/issues?state=open&per_page=20"),true});
        enqueue({repo,"actions",QUrl(root+"/actions/runs?per_page=5"),true});
    }
    if(notifications&&hasToken()&&now()>=m_notificationAfter)enqueue({"notifications","notifications",QUrl("https://api.github.com/notifications?per_page=20"),true});
    pump();emit changed();
}
void OnlineWidgetService::refreshCurrency(){
    if(!requested("currency")||now()-m_lastCurrency<60)return;
    m_lastCurrency=now();bool ecb=false,cbr=false;
    for(const auto &value:m_entries){const auto row=value.toMap();if(row["typeId"]!="currency")continue;const auto options=row["settings"].toMap();const bool rub=options["base"].toString().toUpper()=="RUB"||strings(options["currencies"]).contains("RUB",Qt::CaseInsensitive);if(rub)cbr=true;else ecb=true;}
    if(ecb)enqueue({"ECB","currency",QUrl("https://www.ecb.europa.eu/stats/eurofxref/eurofxref-hist-90d.xml"),false});
    if(cbr)enqueue({"CBR","currency",QUrl("https://www.cbr.ru/scripts/XML_daily.asp"),false});
    pump();
}
void OnlineWidgetService::refresh(const QString &type){if(type=="github")refreshGithub();if(type=="currency")refreshCurrency();}
void OnlineWidgetService::pump(){
    // Serialize GitHub requests, but never let that API's timeout/rate limit
    // block the independent reference-rate source.
    for(const bool currency:{false,true}){
    if(currency?bool(m_currencyReply):bool(m_reply))continue;
    int index=-1;for(int i=0;i<m_jobs.size();++i)if(m_jobs[i].authenticated!=currency){index=i;break;}
    if(index<0)continue;
    auto job=m_jobs.takeAt(index);
    if(job.authenticated&&now()<m_rateReset){for(int i=m_jobs.size()-1;i>=0;--i)if(m_jobs[i].authenticated)m_jobs.removeAt(i);continue;}
    QNetworkRequest request(job.url);request.setTransferTimeout(12000);
    request.setHeader(QNetworkRequest::UserAgentHeader,"FluxBar/0.0.7");
    request.setAttribute(QNetworkRequest::RedirectPolicyAttribute,job.authenticated?QNetworkRequest::SameOriginRedirectPolicy:QNetworkRequest::NoLessSafeRedirectPolicy);
    const auto key=job.key+"/"+job.kind;
    if(job.authenticated){
        request.setRawHeader("Accept","application/vnd.github+json");request.setRawHeader("X-GitHub-Api-Version","2026-03-10");
        if(hasToken())request.setRawHeader("Authorization","Bearer "+m_token);
        if(m_etags.contains(key))request.setRawHeader("If-None-Match",m_etags.value(key));
        if(job.kind=="notifications"&&m_modified.contains(key))request.setRawHeader("If-Modified-Since",m_modified.value(key));
    }
    auto reply=m_network.get(request);if(currency)m_currencyReply=reply;else m_reply=reply;reply->setReadBufferSize(MaximumReply+1);
    connect(reply,&QIODevice::readyRead,this,[reply]{if(reply->bytesAvailable()>MaximumReply)reply->abort();});
    connect(reply,&QNetworkReply::finished,this,[this,reply,job]{finish(reply,job);});
    }
}
QVariantList OnlineWidgetService::githubItems(const QByteArray &bytes,const QString &kind){
    if(bytes.size()>MaximumReply)return {};
    QJsonParseError error;const auto document=QJsonDocument::fromJson(bytes,&error);if(error.error!=QJsonParseError::NoError)return {};
    const auto array=kind=="actions"?document.object()["workflow_runs"].toArray():document.array();
    QVariantList result;
    for(const auto &value:array){if(result.size()>=20)break;const auto object=value.toObject();if(object.isEmpty()||(kind=="issues"&&object.contains("pull_request")))continue;
        auto url=safeGithubUrl(object["html_url"].toString());QString title=object["title"].toString();
        if(kind=="actions")title=object["name"].toString();
        if(kind=="notifications"){const auto subject=object["subject"].toObject();title=subject["title"].toString();url=safeGithubUrl(object["repository"].toObject()["html_url"].toString());}
        result.append(QVariantMap{{"id",object["id"].toVariant().toString()},{"number",object["number"].toInt()},{"title",title.left(1024)},{"url",url},{"state",object["state"].toString()},{"status",object["status"].toString()},{"conclusion",object["conclusion"].toString()},{"unread",object["unread"].toBool()},{"updatedAt",object["updated_at"].toString()}});
    }return result;
}
void OnlineWidgetService::finish(QNetworkReply *reply,Job job){
    if(m_reply==reply)m_reply=nullptr;
    else if(m_currencyReply==reply)m_currencyReply=nullptr;
    else {reply->deleteLater();return;}
    const auto bytes=reply->readAll();const int status=reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const auto key=job.key+"/"+job.kind;const bool ok=reply->error()==QNetworkReply::NoError&&bytes.size()<=MaximumReply;
    if(job.authenticated){
        bool valid=false;const int remaining=reply->rawHeader("X-RateLimit-Remaining").toInt(&valid);if(valid)m_rateRemaining=remaining;
        const int limit=reply->rawHeader("X-RateLimit-Limit").toInt(&valid);if(valid)m_rateLimit=limit;
        if(m_rateRemaining==0)m_rateReset=qMax(m_rateReset,reply->rawHeader("X-RateLimit-Reset").toLongLong());
        const auto retry=reply->rawHeader("Retry-After");if(!retry.isEmpty()){bool secondsOk=false;const auto seconds=retry.toLongLong(&secondsOk);m_rateReset=qMax(m_rateReset,secondsOk?now()+qBound(qint64(60),qint64(seconds),qint64(86400)):now()+60);}
        if(status==401)m_rateReset=qMax(m_rateReset,now()+300);
        if(job.kind=="notifications"){const int poll=reply->rawHeader("X-Poll-Interval").toInt(&valid);if(valid){m_pollSeconds=qBound(60,poll,86400);m_notificationAfter=now()+m_pollSeconds;if(m_githubTimer.isActive()&&m_githubTimer.interval()<m_pollSeconds*1000)m_githubTimer.setInterval(m_pollSeconds*1000);}}
        auto data=m_github.value(job.key);data["name"]=job.key;data["httpStatus"]=status;
        if(status==304&&!data.isEmpty()){data["state"]="ready";data[job.kind+"State"]="ready";data["fetchedAt"]=QDateTime::currentDateTimeUtc().toString(Qt::ISODate);}
        else if(ok&&status==200){
            QJsonParseError error;const auto json=QJsonDocument::fromJson(bytes,&error);
            const bool expected=error.error==QJsonParseError::NoError&&(job.kind=="info"?json.isObject():job.kind=="actions"?json.isObject()&&json.object()["workflow_runs"].isArray():json.isArray());
            if(expected){
                if(job.kind=="info"){const auto object=json.object();data["url"]=safeGithubUrl(object["html_url"].toString());data["description"]=object["description"].toString().left(1024);data["openItems"]=object["open_issues_count"].toInt();}
                else {data[job.kind]=githubItems(bytes,job.kind);data[job.kind+"Limited"]=job.kind=="actions"?json.object()["total_count"].toInt()>5:json.array().size()>=20;}
                data["state"]="ready";data[job.kind+"State"]="ready";data["fetchedAt"]=QDateTime::currentDateTimeUtc().toString(Qt::ISODate);
                if(!reply->rawHeader("ETag").isEmpty())m_etags[key]=reply->rawHeader("ETag");
                if(!reply->rawHeader("Last-Modified").isEmpty())m_modified[key]=reply->rawHeader("Last-Modified");
            }else {data["state"]="error";data[job.kind+"State"]="error";}
        }else {data["state"]=data.contains("fetchedAt")?"stale":"error";data[job.kind+"State"]="error";}
        m_github[job.key]=data;
    }else{
        auto parsed=job.key=="CBR"?parseCbr(bytes):parseEcb(bytes);
        if(ok&&status==200&&!parsed.isEmpty()){
            if(job.key=="CBR"){
                auto records=parsed["records"].toList();const auto date=records.first().toMap()["date"];
                for(const auto &old:m_currency.value("CBR")["records"].toList())if(old.toMap()["date"]!=date&&records.size()<90)records.append(old);
                parsed=series(records,"CBR");
                const auto old=m_currency.value("CBR");
                if(!old["records"].toList().isEmpty()&&old["records"].toList().first().toMap()["date"].toString()>date.toString()){
                    parsed["state"]="stale";parsed["fetchedAt"]=old["fetchedAt"];
                }
            }
            m_currency[job.key]=parsed;saveCurrency();
        }else{
            auto previous=m_currency.value(job.key);previous["state"]=previous.contains("records")?"stale":"error";m_currency[job.key]=previous;
        }
    }
    reply->deleteLater();emit changed();pump();
}
QVariantMap OnlineWidgetService::parseEcb(const QByteArray &bytes){
    if(bytes.isEmpty()||bytes.size()>MaximumReply)return {};
    QXmlStreamReader reader(bytes);QVariantList records;QString day;QVariantMap rates;
    auto append=[&]{if(!day.isEmpty()){records.append(QVariantMap{{"date",day},{"rates",rates}});day.clear();rates.clear();}};
    while(!reader.atEnd()){
        reader.readNext();if(reader.isDTD()||reader.isEntityReference())return {};
        if(!reader.isStartElement()||reader.name()!=u"Cube")continue;
        const auto attributes=reader.attributes();
        if(attributes.hasAttribute("time")){
            append();day=attributes.value("time").toString();if(!QDate::fromString(day,Qt::ISODate).isValid()||records.size()>=100)return {};rates["EUR"]=1.0;
        }else if(attributes.hasAttribute("currency")){
            const auto currency=attributes.value("currency").toString();const auto rate=attributes.value("rate").toDouble();
            if(day.isEmpty()||!code(currency)||!positive(rate)||rates.size()>=100)return {};rates[currency]=rate;
        }
    }
    append();return reader.hasError()||records.isEmpty()?QVariantMap{}:series(records,"ECB");
}
QVariantMap OnlineWidgetService::parseCbr(const QByteArray &bytes){
    if(bytes.isEmpty()||bytes.size()>MaximumReply)return {};
    const auto xml=XmlEncoding::cbrUtf8(bytes);if(xml.isEmpty())return {};
    QXmlStreamReader reader(xml);QString date,currency,nominal,value;QVariantMap rates{{"RUB",1.0}};
    while(!reader.atEnd()){
        reader.readNext();if(reader.isDTD()||reader.isEntityReference())return {};
        if(reader.isStartElement()){
            const auto name=reader.name();
            if(name==u"ValCurs")date=QDate::fromString(reader.attributes().value("Date").toString(),"dd.MM.yyyy").toString(Qt::ISODate);
            else if(name==u"Valute"){currency.clear();nominal.clear();value.clear();}
            else if(name==u"CharCode")currency=reader.readElementText();
            else if(name==u"Nominal")nominal=reader.readElementText();
            else if(name==u"Value")value=reader.readElementText();
        }else if(reader.isEndElement()&&reader.name()==u"Valute"){
            const double n=nominal.toDouble(),v=value.replace(',','.').toDouble();
            if(!code(currency)||!positive(n)||!positive(v)||rates.size()>=100)return {};rates[currency]=n/v;
        }
    }
    if(reader.hasError()||date.isEmpty()||rates.size()<2)return {};
    return series({QVariantMap{{"date",date},{"rates",rates}}},"CBR");
}
QVariantMap OnlineWidgetService::currencyView(const QVariantMap &data,const QString &base,const QStringList &currencies){
    const auto records=data["records"].toList();if(records.isEmpty()||!code(base))return {{"state",data.value("state","loading")}};
    const auto latest=records.first().toMap();const auto rates=latest["rates"].toMap();const double denominator=rates.value(base).toDouble();
    if(!positive(denominator))return {{"state","unavailable"},{"reason","currencyMissing"},{"source",data["source"]}};
    QVariantList result;
    for(auto currency:currencies){currency=currency.toUpper();if(!code(currency)||result.size()>=16)continue;
        const double current=rates.value(currency).toDouble()/denominator;QVariantList history;
        for(auto it=records.crbegin();it!=records.crend();++it){const auto record=it->toMap(),values=record["rates"].toMap();const double a=values.value(base).toDouble(),b=values.value(currency).toDouble();if(positive(a)&&positive(b))history.append(QVariantMap{{"date",record["date"]},{"value",b/a}});}
        QVariantMap row{{"currency",currency},{"base",base},{"state",positive(current)?"ready":"unavailable"},{"history",history}};
        if(positive(current))row["value"]=current;
        if(history.size()>=2){const auto previous=history[history.size()-2].toMap()["value"].toDouble();if(positive(previous)&&positive(current))row["changePercent"]=(current/previous-1)*100;}
        result.append(row);
    }
    const auto fetched=QDateTime::fromString(data["fetchedAt"].toString(),Qt::ISODate);const auto age=QDate::fromString(latest["date"].toString(),Qt::ISODate).daysTo(QDate::currentDate());
    const bool stale=data["state"]!="ready"||!fetched.isValid()||fetched.secsTo(QDateTime::currentDateTimeUtc())>86400||age>4;
    return {{"state",stale?"stale":"ready"},{"base",base},{"items",result},{"asOf",latest["date"]},{"fetchedAt",data["fetchedAt"]},{"source",data["source"]},{"reference",true}};
}
QVariantMap OnlineWidgetService::dataFor(const QString &type,const QVariantMap &options,const QString &) const {
    if(!requested(type))return {{"state","disabled"}};
    if(type=="currency"){
        const auto base=options.value("base","EUR").toString().toUpper();auto targets=strings(options.value("currencies",QStringList{"USD","GBP"}));
        const auto source=base=="RUB"||targets.contains("RUB",Qt::CaseInsensitive)?QString("CBR"):QString("ECB");
        return currencyView(m_currency.value(source),base,targets);
    }
    if(type=="github"){
        QVariantList repositories;bool anyReady=false;QString observedAt;
        for(const auto &repo:strings(options["repositories"])){
            auto row=m_github.value(repo,QVariantMap{{"state",validRepository(repo)?"loading":"unconfigured"},{"name",repo}});
            if(repositories.size()>=8){row={{"name",repo},{"state","limited"}};repositories.append(row);break;}
            anyReady|=row["state"]=="ready";observedAt=qMax(observedAt,row["fetchedAt"].toString());repositories.append(row);
        }
        const auto notifications=m_github.value("notifications");const bool include=options["includeNotifications"].toBool();
        const auto state=anyReady?"ready":repositories.isEmpty()?(include&&hasToken()?notifications.value("state","loading").toString():QString("unconfigured")):repositories.first().toMap()["state"].toString();
        return {{"state",state},{"repositories",repositories},{"notifications",include?notifications.value("notifications",QVariantList{}):QVariant(QVariantList{})},{"notificationState",!include?"disabled":!hasToken()?"unconfigured":notifications.value("state","loading").toString()},{"notificationLimited",include&&notifications["notificationsLimited"].toBool()},{"hasToken",hasToken()},{"remaining",m_rateRemaining},{"limit",m_rateLimit},{"reset",m_rateReset},{"observedAt",include?qMax(observedAt,notifications["fetchedAt"].toString()):observedAt}};
    }return {{"state","unavailable"}};
}
void OnlineWidgetService::resetCredentialPolicy(){
    m_notificationAfter=0;m_pollSeconds=60;m_rateReset=0;m_lastGithub=0;m_lastCurrency=0;m_rateRemaining=-1;m_rateLimit=-1;
    if(m_githubTimer.isActive()){int interval=3600000;for(const auto &value:m_entries){const auto row=value.toMap();if(row["typeId"]=="github")interval=qMin(interval,qBound(60000,row.value("refreshMs",60000).toInt(),3600000));}m_githubTimer.setInterval(interval);}
}
bool OnlineWidgetService::setGitHubToken(const QString &value){
    const auto token=value.trimmed().toLatin1();if(!m_systemCredentials||token.isEmpty()||token.size()>1024||QString::fromLatin1(token)!=value.trimmed())return false;
    for(const auto character:token)if(character<33||character>126)return false;
    if(!WidgetCredentials::saveGithubToken(token)){m_error="credentialWrite";emit changed();return false;}
    cancel();m_token.fill('\0');m_token=token;m_github.clear();m_etags.clear();m_modified.clear();resetCredentialPolicy();m_error.clear();refreshGithub();refreshCurrency();emit changed();return true;
}
bool OnlineWidgetService::clearGitHubToken(){
    if(!m_systemCredentials||!WidgetCredentials::removeGithubToken()){m_error="credentialDelete";emit changed();return false;}
    cancel();m_token.fill('\0');m_token.clear();m_github.clear();m_etags.clear();m_modified.clear();resetCredentialPolicy();m_error.clear();refreshGithub();refreshCurrency();emit changed();return true;
}
bool OnlineWidgetService::openLink(const QString &value){
    const QUrl url(value);if(url.scheme()!="https"||!url.userInfo().isEmpty()||!QStringList{"github.com","www.ecb.europa.eu","www.cbr.ru","cbr.ru"}.contains(url.host()))return false;
    return QDesktopServices::openUrl(url);
}
void OnlineWidgetService::loadCurrency(){
    QFile file(m_directory+"/currency-v1.json");if(!file.open(QIODevice::ReadOnly)||file.size()>MaximumReply)return;
    const auto document=QJsonDocument::fromJson(file.readAll()).object();if(document["version"].toInt()!=1)return;
    for(const auto &source:QStringList{"ECB","CBR"}){
        auto data=document[source].toObject().toVariantMap();const auto records=data["records"].toList();bool valid=!records.isEmpty()&&records.size()<=100;
        for(const auto &value:records){const auto record=value.toMap();const auto rates=record["rates"].toMap();if(!QDate::fromString(record["date"].toString(),Qt::ISODate).isValid()||rates.isEmpty()||rates.size()>100){valid=false;break;}for(auto it=rates.begin();it!=rates.end();++it)if(!code(it.key())||!positive(it.value().toDouble())){valid=false;break;}}
        if(valid){data["source"]=source;data["state"]="stale";m_currency[source]=data;}
    }
}
void OnlineWidgetService::saveCurrency(){
    if(!QDir().mkpath(m_directory)){m_error="cacheWrite";return;}
    QJsonObject document{{"version",1}};for(auto it=m_currency.begin();it!=m_currency.end();++it)document[it.key()]=QJsonObject::fromVariantMap(it.value());
    QSaveFile file(m_directory+"/currency-v1.json");file.setDirectWriteFallback(false);
    const auto bytes=QJsonDocument(document).toJson(QJsonDocument::Compact);
    if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit())m_error="cacheWrite";else if(m_error=="cacheWrite")m_error.clear();
}

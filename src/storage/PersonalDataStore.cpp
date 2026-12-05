#include "PersonalDataStore.h"
#include <QDateTime>
#include <QBuffer>
#include <QImageReader>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <QUuid>
#include <cmath>

namespace {
QJsonObject emptyDocument(){return {{"version",1},{"clipboard",QJsonArray{}},{"notes",QJsonArray{}},{"tasks",QJsonArray{}},{"focus",QJsonObject{}},{"clipboardPaused",false}};}
bool date(const QJsonValue &value,bool optional=false){return value.isString()&&((optional&&value.toString().isEmpty())||QDateTime::fromString(value.toString(),Qt::ISODateWithMs).isValid());}
bool number(const QJsonValue &value,double minimum,double maximum){return value.isDouble()&&std::isfinite(value.toDouble())&&value.toDouble()>=minimum&&value.toDouble()<=maximum&&std::floor(value.toDouble())==value.toDouble();}
}
PersonalDataStore::PersonalDataStore(QString path):m_path(path.isEmpty()?QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation)+"/productivity/v1.json":path),m_document(emptyDocument()){
    QFile file(m_path);if(!file.exists())return;
    if(file.size()>MaximumBytes||!file.open(QIODevice::ReadOnly)){m_error="Private data cannot be read; original file preserved";m_writable=false;return;}
    QJsonParseError parse;const auto json=QJsonDocument::fromJson(file.read(MaximumBytes+1),&parse);
    if(parse.error!=QJsonParseError::NoError||!json.isObject()||!validate(json.object())){m_error="Private data has an unsupported or invalid format; original file preserved";m_writable=false;return;}
    m_document=json.object();
}
bool PersonalDataStore::validate(const QJsonObject &document,QString *error){
    const auto invalid=[&]{if(error)*error="Private data has an invalid format or exceeds its limits";return false;};
    if(document["version"]!=1||!document["clipboardPaused"].isBool()||!document["focus"].isObject())return invalid();
    for(const auto &key:QStringList{"clipboard","notes","tasks"}){
        if(!document[key].isArray())return invalid();const auto rows=document[key].toArray();
        if(rows.size()>(key=="clipboard"?500:key=="notes"?1000:5000))return invalid();
        QSet<QString> ids;
        for(const auto &value:rows){
            if(!value.isObject())return invalid();const auto row=value.toObject();const auto id=row["id"].toString();
            if(QUuid(id).isNull()||ids.contains(id)||!date(row["created"]))return invalid();ids.insert(id);
            if(key=="clipboard"){
                if(!row["pinned"].isBool()||!row["kind"].isString())return invalid();
                if(row["kind"]=="text"){if(!row["text"].isString()||row["text"].toString().toUtf8().size()>256*1024)return invalid();}
                else if(row["kind"]=="image"){
                    if(!row["png"].isString()||row["png"].toString().size()>3*1024*1024)return invalid();
                    const auto decoded=QByteArray::fromBase64Encoding(row["png"].toString().toLatin1(),QByteArray::AbortOnBase64DecodingErrors);
                    if(!decoded||decoded.decoded.isEmpty()||decoded.decoded.size()>2*1024*1024||decoded.decoded.toBase64()!=row["png"].toString().toLatin1())return invalid();
                    QBuffer image;image.setData(decoded.decoded);image.open(QIODevice::ReadOnly);QImageReader reader(&image,"PNG");const auto size=reader.size();
                    if(!size.isValid()||size.width()>4096||size.height()>4096||qint64(size.width())*size.height()>4*1024*1024||reader.read().isNull())return invalid();
                }
                else return invalid();
            }else if(key=="notes"){
                if(!row["text"].isString()||row["text"].toString().size()>64000||!row["pinned"].isBool()||!date(row["updated"]))return invalid();
            }else{
                if(!row["title"].isString()||row["title"].toString().trimmed().isEmpty()||row["title"].toString().size()>512||!row["completed"].isBool()||!number(row["priority"],0,2)||!number(row["reminderMinutes"],0,10080)||!date(row["due"],true)||!row["remindedFor"].isString()||!row["timeZone"].isString()||row["timeZone"].toString().size()>128||!QStringList{"none","daily","weekly","monthly"}.contains(row["recurrence"].toString()))return invalid();
                if(row["recurrence"]!="none"&&row["due"].toString().isEmpty())return invalid();
            }
        }
    }
    const auto timers=document["focus"].toObject();if(timers.size()>128)return invalid();
    for(auto it=timers.begin();it!=timers.end();++it){
        const auto timer=it.value().toObject();
        if(it.key().isEmpty()||it.key().size()>128||!it.value().isObject()||!QStringList{"pomodoro","countdown","stopwatch"}.contains(timer["mode"].toString())||!QStringList{"running","paused","finished"}.contains(timer["status"].toString())||!number(timer["elapsedMs"],0,315360000000.0)||!number(timer["durationMs"],0,86400000)||!date(timer["startedUtc"],true)||!timer["notified"].isBool()||!QStringList{"work","break"}.contains(timer["phase"].toString()))return invalid();
    }
    return QJsonDocument(document).toJson(QJsonDocument::Compact).size()<=MaximumBytes||invalid();
}
bool PersonalDataStore::commit(QJsonObject candidate){
    if(!m_writable)return false;
    QString validation;if(!validate(candidate,&validation)){m_error=validation;return false;}
    if(candidate==m_document){m_error.clear();return true;}
    if(!QDir().mkpath(QFileInfo(m_path).absolutePath())){m_error="Private data directory is unavailable";return false;}
    QSaveFile file(m_path);file.setDirectWriteFallback(false);
    const auto bytes=QJsonDocument(candidate).toJson(QJsonDocument::Compact);
    if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit()){m_error="Private data could not be saved";return false;}
    m_document=std::move(candidate);m_error.clear();return true;
}

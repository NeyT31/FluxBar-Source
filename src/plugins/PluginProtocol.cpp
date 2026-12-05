#include "PluginProtocol.h"
#include <QJsonArray>
#include <QJsonDocument>
#include <QRegularExpression>
#include <cmath>
namespace {
bool keys(const QJsonObject &o,const QStringList &allowed){for(auto i=o.begin();i!=o.end();++i)if(!allowed.contains(i.key()))return false;return true;}
bool bounded(const QJsonValue &v,int depth=0){if(depth>8)return false;if(v.isString())return v.toString().size()<=4096;if(v.isArray()){if(v.toArray().size()>128)return false;for(const auto &x:v.toArray())if(!bounded(x,depth+1))return false;}if(v.isObject()){const auto o=v.toObject();if(o.size()>32)return false;for(auto i=o.begin();i!=o.end();++i)if(i.key().size()>96||!bounded(i.value(),depth+1))return false;}return true;}
bool number(const QJsonValue &v,int lo,int hi){return v.isDouble()&&std::isfinite(v.toDouble())&&v.toDouble()==std::floor(v.toDouble())&&v.toDouble()>=lo&&v.toDouble()<=hi;}
bool localized(const QJsonValue &v){const auto o=v.toObject();if(!v.isObject()||o.size()!=2||!o.contains("ru")||!o.contains("en"))return false;for(const auto &language:QStringList{"ru","en"}){const auto s=o[language].toString().trimmed();if(!o[language].isString()||s.isEmpty()||s.size()>80)return false;for(const auto c:s)if(c.category()==QChar::Other_Control)return false;}return true;}
bool fail(QString *e,const QString &s){if(e)*e=s;return false;}
}
QJsonObject PluginProtocol::normalizeManifest(const QJsonObject &input,QString *error){
    auto reject=[&](const QString &s){fail(error,s);return QJsonObject{};};
    if(!bounded(input)||QJsonDocument(input).toJson(QJsonDocument::Compact).size()>MaximumManifestBytes||!keys(input,{"manifestVersion","apiVersion","id","name","version","permissions","widgets","kind"}))return reject("Manifest contains unsupported fields or exceeds limits");
    if(!number(input["manifestVersion"],1,1)||!number(input["apiVersion"],1,1)||input["kind"]!="declarative")return reject("Unsupported manifest, API version or plugin kind");
    const auto id=input["id"].toString();static const QRegularExpression ids("^[a-z][a-z0-9]*(\\.[a-z0-9][a-z0-9-]*)+$"),versions("^[0-9]{1,3}\\.[0-9]{1,3}\\.[0-9]{1,3}$"),widgetIds("^[a-z][a-z0-9-]{0,15}$");
    if(id.isEmpty()||id.size()>64||ids.match(id).capturedLength()!=id.size()||!localized(input["name"])||versions.match(input["version"].toString()).capturedLength()!=input["version"].toString().size()||input["version"].toString().isEmpty())return reject("Invalid plugin identity or localized name");
    if(input["permissions"].toArray()!=QJsonArray{"clock.read"}||!input["widgets"].isArray()||input["widgets"].toArray().isEmpty()||input["widgets"].toArray().size()>MaximumWidgets)return reject("Unsupported permission or widget count");
    QJsonArray rows;QStringList seen;
    for(const auto &v:input["widgets"].toArray()){
        auto row=v.toObject();const auto key=row["id"].toString();
        if(!v.isObject()||!keys(row,{"id","name","provider","icon","defaultWidth","defaultHeight","expandedWidth","expandedHeight","minWidth","maxWidth","minHeight","maxHeight","minExpandedWidth","minExpandedHeight","refreshMs","minRefreshMs","maxRefreshMs","formats"})||key.isEmpty()||widgetIds.match(key).capturedLength()!=key.size()||seen.contains(key)||!localized(row["name"])||row["provider"]!="local-clock")return reject("Invalid or unsupported widget provider");
        seen.append(key);if(row.contains("icon")&&row["icon"]!="clock")return reject("Only the shipped clock icon is allowed");row["icon"]="clock";
        const QJsonObject defaults{{"defaultWidth",96},{"defaultHeight",40},{"expandedWidth",240},{"expandedHeight",140},{"minWidth",38},{"maxWidth",720},{"minHeight",32},{"maxHeight",720},{"minExpandedWidth",160},{"minExpandedHeight",100},{"refreshMs",1000},{"minRefreshMs",1000},{"maxRefreshMs",60000}};
        for(auto i=defaults.begin();i!=defaults.end();++i)if(!row.contains(i.key()))row[i.key()]=i.value();
        for(const auto &k:QStringList{"defaultWidth","defaultHeight","expandedWidth","expandedHeight","minWidth","maxWidth","minHeight","maxHeight","minExpandedWidth","minExpandedHeight"})if(!number(row[k],32,720))return reject("Invalid widget geometry");
        if(row["minWidth"].toInt()<38||row["defaultWidth"].toInt()>240||row["defaultHeight"].toInt()>80||row["minExpandedWidth"].toInt()<160||row["minExpandedHeight"].toInt()<100||row["defaultWidth"].toInt()<row["minWidth"].toInt()||row["defaultHeight"].toInt()<row["minHeight"].toInt()||row["expandedWidth"].toInt()<row["minExpandedWidth"].toInt()||row["expandedHeight"].toInt()<row["minExpandedHeight"].toInt()||row["maxWidth"].toInt()<qMax(row["expandedWidth"].toInt(),row["defaultWidth"].toInt())||row["maxHeight"].toInt()<qMax(row["expandedHeight"].toInt(),row["defaultHeight"].toInt()))return reject("Widget dimensions are inconsistent");
        if(!number(row["refreshMs"],1000,60000)||row["minRefreshMs"]!=1000||row["maxRefreshMs"]!=60000)return reject("Unsupported refresh interval");
        const QJsonArray formats{"compact","expanded","custom"};if(row.contains("formats")&&row["formats"].toArray()!=formats)return reject("Unsupported widget formats");row["formats"]=formats;rows.append(row);
    }
    auto result=input;result["widgets"]=rows;if(error)error->clear();return result;
}
bool PluginProtocol::validateRequest(const QJsonObject &o,QString *error){
    if(!bounded(o)||!number(o["protocol"],1,1)||!number(o["id"],1,2147483647))return fail(error,"Invalid protocol version or request ID");
    const auto op=o["op"].toString();if(op=="initialize"){
        if(!keys(o,{"protocol","id","op","manifest","grants"})||!o["manifest"].isObject()||normalizeManifest(o["manifest"].toObject(),error).isEmpty()||o["grants"].toArray()!=QJsonArray{"clock.read"})return fail(error,"Initialization manifest or grants are invalid");
    }else if((op!="sample"&&op!="shutdown")||!keys(o,{"protocol","id","op"}))return fail(error,"Unsupported request operation");return true;
}
bool PluginProtocol::validateReply(const QJsonObject &o,QString *error){
    if(!bounded(o)||!keys(o,{"protocol","id","ok","data","error"})||!number(o["protocol"],1,1)||!number(o["id"],1,2147483647)||!o["ok"].isBool())return fail(error,"Invalid plugin reply");
    if(o["ok"].toBool()?(!o["data"].isObject()||o.contains("error")):(!o["error"].isString()||o.contains("data")))return fail(error,"Invalid reply payload");return true;
}
QByteArray PluginProtocol::encodeFrame(const QJsonObject &o){const auto bytes=QJsonDocument(o).toJson(QJsonDocument::Compact);return bytes.size()<=MaximumFrameBytes?bytes+'\n':QByteArray{};}
bool PluginProtocol::FrameDecoder::fail(const QString &s,QString *e){m_failed=true;m_buffer.clear();return ::fail(e,s);}
QList<QJsonObject> PluginProtocol::FrameDecoder::feed(const QByteArray &bytes,QString *error){
    QList<QJsonObject> frames;if(m_failed)return frames;if(bytes.size()>2*MaximumFrameBytes||m_buffer.size()+bytes.size()>2*MaximumFrameBytes){fail("Plugin input buffer limit exceeded",error);return {};}
    m_buffer+=bytes;int count=0;
    while(m_buffer.contains('\n')){const auto end=m_buffer.indexOf('\n');if(end>MaximumFrameBytes||++count>32){fail("Plugin frame limit exceeded",error);return {};}
        auto line=m_buffer.left(end);m_buffer.remove(0,end+1);if(line.endsWith('\r'))line.chop(1);
        QJsonParseError parse;const auto d=QJsonDocument::fromJson(line,&parse);if(parse.error!=QJsonParseError::NoError||!d.isObject()||!bounded(d.object())){fail("Malformed or excessive plugin JSON",error);return {};}
        frames.append(d.object());}
    if(m_buffer.size()>MaximumFrameBytes){fail("Plugin frame is too large",error);return {};}return frames;
}
bool PluginProtocol::FrameDecoder::finish(QString *error){return !m_failed&&(m_buffer.isEmpty()||fail("Incomplete plugin frame",error));}
void PluginProtocol::FrameDecoder::reset(){m_buffer.clear();m_failed=false;}

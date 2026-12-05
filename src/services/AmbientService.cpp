#include "AmbientService.h"
#include "platform/windows/SystemMetrics.h"
#include <QJsonDocument>
#include <QJsonArray>
#include <QUrlQuery>
#include <QDateTime>
#include <cmath>
AmbientService::AmbientService(QObject *parent):QObject(parent){
    m_weatherTimer.setInterval(15*60*1000);connect(&m_weatherTimer,&QTimer::timeout,this,&AmbientService::refreshWeather);
    m_screenTimer.setInterval(5000);connect(&m_screenTimer,&QTimer::timeout,this,&AmbientService::sample);
}
void AmbientService::cancel(QPointer<QNetworkReply> &reply){if(reply){reply->disconnect(this);reply->abort();reply->deleteLater();reply=nullptr;}}
void AmbientService::configure(bool weather,bool screen,const QVariantMap &place){
    if(screen!=m_screenTimer.isActive()){
        if(screen){m_elapsed.start();m_previousActive=SystemMetrics::recentlyInteractive().value_or(false);m_screenTimer.start();}
        else {m_screenTimer.stop();m_elapsed.invalidate();m_previousActive=false;}
        emit changed();
    }
    if(weather==m_weatherEnabled&&place==m_place)return;
    cancel(m_reply);cancel(m_search);m_locations.clear();m_searchState="idle";m_weatherTimer.stop();m_weatherEnabled=weather;m_place=place;
    m_weather={{"state",weather?"unconfigured":"disabled"}};
    if(weather&&!place.isEmpty()){m_weatherTimer.start();refreshWeather();}emit changed();
}
void AmbientService::sample(){const auto elapsed=m_elapsed.restart();const bool active=SystemMetrics::recentlyInteractive().value_or(false);if(elapsed>0&&elapsed<=15000&&active&&m_previousActive)m_screenMs+=elapsed;m_previousActive=active;emit changed();}
QVariantMap AmbientService::parseWeather(const QJsonObject &object){
    const auto current=object["current"].toObject();
    for(const auto &key:{"temperature_2m","apparent_temperature","weather_code"})if(!current[key].isDouble()||!std::isfinite(current[key].toDouble()))return {{"state","unavailable"}};
    if(current["time"].toString().isEmpty())return {{"state","unavailable"}};
    return {{"state","ready"},{"temperature",current["temperature_2m"].toDouble()},{"feelsLike",current["apparent_temperature"].toDouble()},{"code",current["weather_code"].toInt()},{"modelTime",current["time"].toString()},{"updated",QDateTime::currentDateTime().toString(Qt::ISODate)}};
}
void AmbientService::refreshWeather(){
    if(!m_weatherEnabled||m_place.isEmpty()||m_reply)return;
    QUrl url("https://api.open-meteo.com/v1/forecast");QUrlQuery query;
    query.addQueryItem("latitude",QString::number(m_place["latitude"].toDouble(),'f',5));query.addQueryItem("longitude",QString::number(m_place["longitude"].toDouble(),'f',5));query.addQueryItem("current","temperature_2m,apparent_temperature,weather_code");query.addQueryItem("timezone","auto");url.setQuery(query);
    QNetworkRequest request(url);request.setTransferTimeout(12000);m_reply=m_network.get(request);m_weather={{"state","loading"}};emit changed();
    connect(m_reply,&QNetworkReply::finished,this,[this]{auto reply=m_reply;if(!reply)return;m_reply=nullptr;const auto bytes=reply->read(1024*1024);m_weather=reply->error()==QNetworkReply::NoError?parseWeather(QJsonDocument::fromJson(bytes).object()):QVariantMap{{"state","offline"}};m_weather["place"]=m_place["name"];reply->deleteLater();emit changed();});
}
void AmbientService::searchLocations(const QString &text,const QString &language){
    if(!m_weatherEnabled||text.trimmed().size()<2)return;cancel(m_search);m_locations.clear();m_searchState="loading";
    QUrl url("https://geocoding-api.open-meteo.com/v1/search");QUrlQuery query;query.addQueryItem("name",text.trimmed().left(100));query.addQueryItem("count","5");query.addQueryItem("language",language=="ru"?"ru":"en");url.setQuery(query);QNetworkRequest request(url);request.setTransferTimeout(12000);m_search=m_network.get(request);emit changed();
    connect(m_search,&QNetworkReply::finished,this,[this]{auto reply=m_search;if(!reply)return;m_search=nullptr;const auto object=QJsonDocument::fromJson(reply->read(1024*1024)).object();
        if(reply->error()!=QNetworkReply::NoError)m_searchState="offline";
        else {for(const auto &entry:object["results"].toArray()){const auto value=entry.toObject();if(!value["latitude"].isDouble()||!value["longitude"].isDouble())continue;m_locations.append(QVariantMap{{"name",value["name"].toString()},{"displayName",value["name"].toString()+", "+value["admin1"].toString()+", "+value["country"].toString()},{"latitude",value["latitude"].toDouble()},{"longitude",value["longitude"].toDouble()}});}m_searchState=m_locations.isEmpty()?"empty":"ready";}
        reply->deleteLater();emit changed();});
}

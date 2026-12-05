#pragma once
#include <QObject>
#include <QTimer>
#include <QElapsedTimer>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QJsonObject>
#include <QVariantMap>
class AmbientService:public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap weather READ weather NOTIFY changed)
    Q_PROPERTY(QVariantList locations READ locations NOTIFY changed)
    Q_PROPERTY(QString searchState READ searchState NOTIFY changed)
    Q_PROPERTY(qint64 screenSeconds READ screenSeconds NOTIFY changed)
    Q_PROPERTY(bool screenActive READ screenActive NOTIFY changed)
public:
    explicit AmbientService(QObject *parent=nullptr);
    void configure(bool weather,bool screen,const QVariantMap &place);
    void setPollIntervals(int weatherMs,int screenMs) {weatherMs=qBound(300000,weatherMs,3600000);screenMs=qBound(5000,screenMs,10000);if(m_weatherTimer.interval()!=weatherMs)m_weatherTimer.setInterval(weatherMs);if(m_screenTimer.interval()!=screenMs)m_screenTimer.setInterval(screenMs);}
    QVariantMap weather() const {return m_weather;}
    QVariantList locations() const {return m_locations;}
    QString searchState() const {return m_searchState;}
    qint64 screenSeconds() const {return m_screenMs/1000;}
    bool screenActive() const {return m_screenTimer.isActive();}
    Q_INVOKABLE void searchLocations(const QString &query,const QString &language="ru");
    Q_INVOKABLE void refreshWeather();
    static QVariantMap parseWeather(const QJsonObject &object);
signals:void changed();
private:
    void sample();void cancel(QPointer<QNetworkReply> &reply);
    QNetworkAccessManager m_network;QPointer<QNetworkReply> m_reply,m_search;
    QTimer m_weatherTimer,m_screenTimer;QElapsedTimer m_elapsed;
    bool m_weatherEnabled=false,m_previousActive=false;
    qint64 m_screenMs=0;QVariantMap m_place,m_weather{{"state","disabled"}};
    QVariantList m_locations;QString m_searchState="idle";
};

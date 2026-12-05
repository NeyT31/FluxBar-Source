#include "ClockService.h"
#include <QDate>
QString ClockService::shortDate() const {return m_locale.toString(QDate::currentDate(),"d MMM");}
#include <QDateTime>
ClockService::ClockService(QObject *p):QObject(p) {
    m_timer.setInterval(1000); connect(&m_timer,&QTimer::timeout,this,&ClockService::changed);
}
QString ClockService::time() const {return QDateTime::currentDateTime().toString("HH:mm");}
QString ClockService::secondsTime() const {return QDateTime::currentDateTime().toString("HH:mm:ss");}
QString ClockService::date() const {return m_locale.toString(QDate::currentDate(),"ddd, d MMM");}
int ClockService::hour() const {return QTime::currentTime().hour();}
QString ClockService::fullDate() const {return m_locale.toString(QDate::currentDate(),"dddd, d MMMM yyyy");}
QString ClockService::weekday() const {return m_locale.toString(QDate::currentDate(),"ddd");}
void ClockService::configure(bool enabled,const QString &language) {
    const auto locale=QLocale(language=="ru"?QLocale::Russian:QLocale::English);
    if(locale==m_locale && m_timer.isActive()==enabled) return;
    m_locale=locale;
    if(enabled) m_timer.start(); else m_timer.stop();
    emit changed();
}

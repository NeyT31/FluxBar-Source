#pragma once
#include <QObject>
#include <QTimer>
#include <QLocale>
class ClockService : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(QString time READ time NOTIFY changed)
    Q_PROPERTY(QString secondsTime READ secondsTime NOTIFY changed)
    Q_PROPERTY(QString date READ date NOTIFY changed)
    Q_PROPERTY(QString shortDate READ shortDate NOTIFY changed)
    Q_PROPERTY(int hour READ hour NOTIFY changed)
    Q_PROPERTY(QString fullDate READ fullDate NOTIFY changed)
    Q_PROPERTY(QString weekday READ weekday NOTIFY changed)
public:
    explicit ClockService(QObject *p=nullptr);
    bool active() const {return m_timer.isActive();}
    QString time() const; QString date() const;
    QString secondsTime() const;
    QString shortDate() const;
    int hour() const;
    QString fullDate() const;
    QString weekday() const;
    void configure(bool enabled,const QString &language);
signals: void changed();
private: QTimer m_timer; QLocale m_locale{QLocale::Russian};
};

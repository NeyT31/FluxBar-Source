#pragma once
#include <QObject>
#include <QColor>
#include "storage/SettingsManager.h"
#include "platform/windows/SystemPreferences.h"
class ThemeManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QColor surface READ surface NOTIFY changed)
    Q_PROPERTY(QColor raised READ raised NOTIFY changed)
    Q_PROPERTY(QColor canvas READ canvas NOTIFY changed)
    Q_PROPERTY(QColor foreground READ foreground NOTIFY changed)
    Q_PROPERTY(QColor muted READ muted NOTIFY changed)
    Q_PROPERTY(QColor accent READ accent NOTIFY changed)
    Q_PROPERTY(QColor border READ border NOTIFY changed)
    Q_PROPERTY(QColor warning READ warning CONSTANT)
    Q_PROPERTY(QColor danger READ danger CONSTANT)
    Q_PROPERTY(bool animations READ animations NOTIFY changed)
    Q_PROPERTY(bool reducedMotion READ reducedMotion NOTIFY changed)
    Q_PROPERTY(bool lowPower READ lowPower NOTIFY changed)
    Q_PROPERTY(int quality READ quality NOTIFY changed)
    Q_PROPERTY(double spring READ spring NOTIFY changed)
    Q_PROPERTY(double damping READ damping NOTIFY changed)
    Q_PROPERTY(double highlight READ highlight NOTIFY changed)
    Q_PROPERTY(double shadow READ shadow NOTIFY changed)
    Q_PROPERTY(int radius READ radius NOTIFY changed)
    Q_PROPERTY(QVariantMap tokens READ tokens NOTIFY changed)
public:
    explicit ThemeManager(SettingsManager *s):m_settings(s) {connect(s,&SettingsManager::changed,this,&ThemeManager::changed);connect(&m_preferences,&SystemPreferences::changed,this,&ThemeManager::changed);}
    QColor surface() const {QColor c(m_settings->theme()=="minimal"?"#171b21":m_settings->theme()=="fluent"?"#252c35":"#1b1f25");c.setAlphaF(qMax(0.65,m_settings->opacity()));return c;}
    QColor raised() const {return m_settings->visual()["contrast"].toInt()?"#11161b":"#242b34";}
    QColor canvas() const{return "#101216";}
    QColor foreground() const {return "#f4f6f8";}
    QColor muted() const {return "#929ca8";}
    QColor accent() const {return QColor(m_settings->visual()["accent"].toString());}
    QColor border() const {return QColor::fromRgbF(0.78f,0.87f,0.92f,quality()==2?0.16f:0.24f);}
    QColor warning() const{return "#f0bd76";} QColor danger() const{return "#ef777f";}
    bool reducedMotion() const{return m_preferences.reducedMotion;}
    bool lowPower() const{return m_settings->visual()["powerSaving"].toBool()||(m_settings->visual()["batterySaving"].toBool()&&m_preferences.onBattery);}
    bool animations() const{return !reducedMotion()&&m_settings->visual()["motion"].toInt()>0;}
    int quality() const{return lowPower()?2:m_settings->visual()["quality"].toInt();}
    double spring() const{return m_settings->visual()["spring"].toDouble()*m_settings->visual()["speed"].toDouble();}
    double damping() const{return m_settings->visual()["motion"].toInt()==3?0.32:0.22;}
    double highlight() const{return quality()==2?0:m_settings->visual()["highlight"].toDouble();}
    double shadow() const{return quality()==2?0:m_settings->visual()["shadow"].toDouble();}
    int radius() const{return m_settings->radius();}
    QVariantMap tokens() const{return {{"caption",11},{"body",13},{"metric",12},{"title",20},{"display",34},{"pageTitle",30},{"controlRadius",12},{"cardRadius",22},{"smallGap",4},{"gap",12},{"padding",18},{"largePadding",24},{"borderWidth",1}};}
    Q_INVOKABLE int duration(int ms) const{return animations()?qRound(ms/m_settings->visual()["speed"].toDouble()):0;}
    Q_INVOKABLE int motionDuration(const QString &preset) const {return duration(preset=="Press"?100:preset=="Hover"?150:preset=="Release"?220:preset=="Expand"?380:preset=="Collapse"?300:preset=="Enter"?260:preset=="Exit"?160:preset=="Reorder"?240:preset=="Notification"?320:280);}
signals:void changed();
private:SettingsManager *m_settings;SystemPreferences m_preferences;
};

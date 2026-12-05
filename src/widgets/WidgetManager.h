#pragma once
#include <QObject>
#include <QVariantList>
#include "storage/SettingsManager.h"
#include "WidgetEngine.h"

class WidgetManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(WidgetEngine *engine READ engine CONSTANT)
    Q_PROPERTY(bool clockRequested READ clockRequested NOTIFY changed)
    Q_PROPERTY(bool musicRequested READ musicRequested NOTIFY changed)
    Q_PROPERTY(QVariantList widgets READ widgets NOTIFY changed)
    Q_PROPERTY(QVariantList leftWidgets READ leftWidgets NOTIFY changed)
    Q_PROPERTY(QVariantList centerWidgets READ centerWidgets NOTIFY changed)
    Q_PROPERTY(QVariantList rightWidgets READ rightWidgets NOTIFY changed)
public:
    explicit WidgetManager(SettingsManager *, QObject *parent=nullptr);
    WidgetEngine *engine() const { return m_engine; }
    QVariantList widgets() const;
    QVariantList leftWidgets() const { return region("left"); }
    QVariantList centerWidgets() const { return region("center"); }
    QVariantList rightWidgets() const { return region("right"); }
    bool clockRequested() const;
    bool musicRequested() const;
    bool enabled(const QString &) const;
    Q_INVOKABLE void setEnabled(const QString &,bool);
    Q_INVOKABLE void setRegion(const QString &,const QString &);
    Q_INVOKABLE void move(const QString &,int direction);
    Q_INVOKABLE void moveTo(const QString &id,const QString &before);
    Q_INVOKABLE void setSize(const QString &id,int width);
    Q_INVOKABLE void setIslandViewState(bool visible,bool hover,bool expanded,bool calendarOnly,bool ambientClock);
signals: void changed();
private:
    QVariantList region(const QString &) const;
    QString resolve(const QString &) const;
    void syncIslandRuntime();
    SettingsManager *m_settings;
    WidgetEngine *m_engine;
    bool m_modelsDirty=false;
    bool m_islandStateKnown=false,m_islandVisible=false,m_islandHover=false;
    bool m_islandExpanded=false,m_calendarOnly=false,m_ambientClock=false;
};


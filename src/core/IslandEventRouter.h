#pragma once
#include <QObject>
#include <QHash>
#include <QSet>
#include <QStringList>
#include <QVariantMap>

// Translates observations from existing collectors into transitions. It never
// starts a collector, requests private data or invents unavailable readings.
class IslandEventRouter final : public QObject {
    Q_OBJECT
public:
    explicit IslandEventRouter(QObject *parent=nullptr):QObject(parent) {}
    void configure(const QVariantList &instances,const QString &language);
    void observe(const QString &instanceId,const QVariantMap &reading);
signals:
    void eventReady(const QVariantMap &event);
private:
    struct State {
        QVariantMap entry;
        QHash<QString,bool> warnings;
        bool notificationsInitialized=false;
        QSet<QString> seen;
        QStringList seenOrder;
    };
    void warning(State &,QList<QVariantMap> &,const QString &key,bool active,const QString &kind,const QString &title);
    QHash<QString,State> m_states;
    bool m_ru=true;
    quint64 m_sequence=0;
};

#pragma once
#include <QObject>
#include <QFutureWatcher>
#include <QTimer>
#include <QElapsedTimer>
#include <QHash>
#include <QVariantMap>
#include <atomic>
#include <memory>

class ResourceMonitorSystem;

// Shared, read-only resource providers. Instance presentation options never
// create another sampler or another process enumeration.
class ResourceMonitorService : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap snapshot READ snapshot NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)
public:
    explicit ResourceMonitorService(QObject *parent=nullptr);
    ~ResourceMonitorService() override;
    void configure(const QVariantList &instances);
    void setGpuData(const QVariantMap &gpu);
    QVariantMap snapshot() const {return m_snapshot;}
    bool active() const {return !m_instances.isEmpty();}
    Q_INVOKABLE QVariantMap dataFor(const QString &type,const QVariantMap &options={},const QString &instanceId={}) const;
    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool openTaskManager();
signals:
    void changed();
private:
    QVariantMap request() const;
    bool requested(const QString &type) const;
    void publishThermal();
    void appendHistories();
    std::shared_ptr<ResourceMonitorSystem> m_system;
    std::shared_ptr<std::atomic_bool> m_cancel;
    QFutureWatcher<QVariantMap> m_watcher;
    QTimer m_timer;
    QVariantList m_instances;
    QVariantMap m_snapshot,m_gpu,m_histories;
    QElapsedTimer m_clock;
    QHash<QString,qint64> m_lastRequested;
    quint64 m_generation=0,m_requestedGeneration=0;
    bool m_cleanupNeeded=false;
};

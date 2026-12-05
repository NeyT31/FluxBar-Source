#pragma once
#include <QObject>
#include <QFutureWatcher>
#include <QTimer>
#include <memory>
#include "platform/windows/SystemSampler.h"
class SystemWidgets : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap gpu READ gpu NOTIFY changed)
    Q_PROPERTY(QVariantMap network READ network NOTIFY changed)
    Q_PROPERTY(QVariantMap battery READ battery NOTIFY changed)
    Q_PROPERTY(QVariantMap happ READ happ NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(QVariantMap histories READ histories NOTIFY changed)
public:
    explicit SystemWidgets(QObject *p=nullptr);
    ~SystemWidgets() override;
    void configure(int sources,const QString &selected={});
    QVariantMap gpu() const {return m_gpu;} QVariantMap network() const {return m_network;}
    Q_INVOKABLE QVariantMap networkFor(const QString &id) const;
    QVariantMap battery() const {return m_battery;} QVariantMap happ() const {return m_happ;}
    bool active() const {return m_sources!=0;}
    QVariantMap histories() const {return {{"gpu",m_gpuHistory},{"download",m_downloadHistory},{"upload",m_uploadHistory},{"interfaces",m_interfaceHistories}};}
    void setPollInterval(int ms) {if(m_timer.interval()!=ms)m_timer.setInterval(ms);}
    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool openHapp();
signals: void changed();
private:
    std::shared_ptr<SystemSampler> m_sampler;
    QTimer m_timer; QFutureWatcher<QVariantMap> m_watcher;
    int m_sources=0,m_requested=0; QString m_selected,m_requestedInterface;
    QVariantMap m_gpu{{"state","disabled"}},m_network{{"state","disabled"}},m_battery{{"state","disabled"}},m_happ{{"state","disabled"}};
    QVariantList m_gpuHistory,m_downloadHistory,m_uploadHistory;
    QVariantMap m_interfaceHistories;
};

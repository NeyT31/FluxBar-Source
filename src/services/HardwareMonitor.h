#pragma once
#include <QObject>
#include <QTimer>
#include <QVariantList>
#include "platform/windows/SystemMetrics.h"
class HardwareMonitor : public QObject {
    Q_OBJECT
    Q_PROPERTY(double cpu READ cpu NOTIFY changed)
    Q_PROPERTY(double ramPercent READ ramPercent NOTIFY changed)
    Q_PROPERTY(double ramUsedGb READ ramUsedGb NOTIFY changed)
    Q_PROPERTY(double ramTotalGb READ ramTotalGb NOTIFY changed)
    Q_PROPERTY(QString cpuState READ cpuState NOTIFY changed)
    Q_PROPERTY(QString ramState READ ramState NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(QVariantList cpuHistory READ cpuHistory NOTIFY changed)
    Q_PROPERTY(QVariantList ramHistory READ ramHistory NOTIFY changed)
public:
    explicit HardwareMonitor(QObject *parent=nullptr);
    void configure(bool cpu,bool ram);
    void setPollInterval(int ms) {const auto interval=qBound(1000,ms,3600000);if(m_timer.interval()!=interval)m_timer.setInterval(interval);}
    double cpu() const {return m_cpu;}
    double ramPercent() const {return m_total>0 ? 100.0*m_used/m_total:0;}
    double ramUsedGb() const {return m_used/1073741824.0;}
    double ramTotalGb() const {return m_total/1073741824.0;}
    QString cpuState() const {return m_cpuState;} QString ramState() const {return m_ramState;}
    bool active() const {return m_timer.isActive();}
    QVariantList cpuHistory() const {return m_cpuHistory;}
    QVariantList ramHistory() const {return m_ramHistory;}
signals: void changed();
private:
    void sample();
    QTimer m_timer;
    bool m_cpuEnabled=false,m_ramEnabled=false;
    double m_cpu=0,m_used=0,m_total=0;
    QString m_cpuState="disabled",m_ramState="disabled";
    std::optional<SystemMetrics::CpuTimes> m_previous;
    QVariantList m_cpuHistory,m_ramHistory;
};

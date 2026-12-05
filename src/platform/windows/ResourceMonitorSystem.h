#pragma once
#include <QByteArray>
#include <QHash>
#include <QVariantMap>
#include <atomic>
#include <memory>

// Lives in one serialized worker. All Windows monitoring calls stay here.
class ResourceMonitorSystem {
public:
    ResourceMonitorSystem();
    ~ResourceMonitorSystem();
    QVariantMap sample(const QVariantMap &request,const std::shared_ptr<std::atomic_bool> &cancel);
    static QVariantMap parsePresentMon(const QByteArray &csv);
    static double processPercent(quint64 previousCreation,quint64 previousCpu,
                                 quint64 currentCreation,quint64 currentCpu,
                                 double milliseconds,int logicalProcessors);
    static bool openTaskManager();
private:
    struct State;
    std::unique_ptr<State> m_state;
};

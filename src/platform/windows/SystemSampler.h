#pragma once
#include <QVariantMap>
#include <QElapsedTimer>
#include <QHash>
#include <windows.h>
#include <pdh.h>
class SystemSampler {
public:
    enum Source {Gpu=1,Network=2,Battery=4,Happ=8};
    ~SystemSampler();
    QVariantMap sample(int sources,const QString &selectedInterface={});
    static double bytesPerSecond(quint64 previous,quint64 current,double seconds);
    static QString codexExecutable();
    static QString happExecutable();
private:
    QVariantMap gpu(); QVariantMap battery();
    void closeGpu();
    PDH_HQUERY m_query=nullptr;
    PDH_HCOUNTER m_engines=nullptr,m_dedicated=nullptr,m_shared=nullptr;
    QString m_adapter,m_luid; quint64 m_dedicatedTotal=0,m_sharedTotal=0; unsigned m_vendor=0;
    bool m_sampled=false;
    int m_attempts=0;
    struct Traffic {quint64 received=0,sent=0; qint64 time=0;};
    QHash<quint64,Traffic> m_traffic; QElapsedTimer m_clock;
};

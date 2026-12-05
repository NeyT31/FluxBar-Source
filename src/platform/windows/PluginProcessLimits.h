#pragma once
#include <QString>
#include <QtGlobal>

// Resource and child-process limits, NOT a filesystem/network security sandbox.
// The manager must attach its fixed bundled host before sending initialize.
class PluginProcessLimits {
public:
    PluginProcessLimits()=default;
    ~PluginProcessLimits();
    PluginProcessLimits(const PluginProcessLimits &)=delete;
    PluginProcessLimits &operator=(const PluginProcessLimits &)=delete;
    bool attach(qint64 processId);
    void close();
    bool active() const {return m_job!=0;}
    QString errorDetails() const {return m_error;}
private:
    quintptr m_job=0;
    QString m_error;
};

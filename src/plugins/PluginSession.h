#pragma once
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QElapsedTimer>
#include "PluginProtocol.h"
#include "platform/windows/PluginProcessLimits.h"
class PluginSession final:public QObject {
    Q_OBJECT
public:
    explicit PluginSession(QJsonObject manifest,QObject *parent=nullptr);
    ~PluginSession() override;
    void setRequested(bool requested,int interval=1000);
    void retry();
    QVariantMap reading() const{return m_reading;}
    qint64 processId() const{return m_process.processId();}
signals:void changed();
private:
    void start();void stop();void request(const QString &op);void receive();void fail(const QString &why,bool restart);
    QJsonObject m_manifest;QProcess m_process;PluginProcessLimits m_limits;PluginProtocol::FrameDecoder m_decoder;
    QTimer m_poll,m_deadline,m_restart;QElapsedTimer m_budget;int m_restarts=0,m_serial=0,m_pending=0;QString m_operation;
    bool m_requested=false,m_stopping=false,m_failed=false;int m_interval=1000;
    QVariantMap m_reading{{"state","disabled"}};
};

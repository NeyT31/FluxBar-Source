#pragma once
#include <QObject>
#include <QProcess>
#include <QTimer>
#include "storage/SettingsManager.h"
// Isolate cross-process UI Automation from the GUI and bound its lifetime.
class ShellIntegration:public QObject {
    Q_OBJECT
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
public:
    explicit ShellIntegration(SettingsManager *settings,QObject *parent=nullptr);
    ~ShellIntegration() override;
    bool busy() const {return m_busy;}
    QString status() const {return m_settings->language()=="ru"?m_status.section(" / ",-1):m_status.section(" / ",0,0);}
    Q_INVOKABLE void openTray();
    Q_INVOKABLE void prepareReplacement();
    void endReplacement();
signals: void changed(); void replacementPrepared();
private:
    SettingsManager *m_settings;
    QProcess m_process;QTimer m_timeout;QString m_status;
    QByteArray m_buffer;
    bool m_busy=false,m_server=false,m_preparing=false,m_stopping=false;
    void readResponses();void finishPreparation();
};

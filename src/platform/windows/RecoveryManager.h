#pragma once
#include <QObject>
#include <QProcess>
#include <QJsonArray>
#include <QTimer>
#include <QSet>
#include <QHash>
#include <QDeadlineTimer>
#include <windows.h>
class RecoveryManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(bool validated READ validated NOTIFY changed)
    Q_PROPERTY(QString status READ status NOTIFY changed)
    Q_PROPERTY(bool safeMode READ safeMode CONSTANT)
public:
    explicit RecoveryManager(QString journal,QObject *p=nullptr);
    ~RecoveryManager() override;
    bool active() const {return m_active;} bool busy() const {return m_pending || m_check.state()!=QProcess::NotRunning;}
    bool validated() const {return m_validated;}
    QString status() const {return m_language=="ru"?m_status.section(" / ",-1):m_status.section(" / ",0,0);}
    void setLanguage(const QString &value) {if(m_language!=value) {m_language=value; emit changed();}}
    bool safeMode() const {return m_safe;}
    qint64 watchdogPid() const {return m_watchdog.processId();}
    void setSafeMode(bool value) {m_safe=value;}
    Q_INVOKABLE void validate();
    void requestReplacement();
    Q_INVOKABLE void enableReplacement();
    Q_INVOKABLE void restore();
    void checkExplorer();
    bool arm(const QJsonArray &records); // Internal protocol entry for the process recovery harness.
    static bool restoreJournal(const QString &path);
signals: void changed(); void replacementReady();
private:
    static void CALLBACK visibilityEvent(HWINEVENTHOOK,DWORD,HWND,LONG,LONG,DWORD,DWORD);
    void stopVisibilityGuard();
    HWINEVENTHOOK m_visibilityHook=nullptr,m_locationHook=nullptr;
    static RecoveryManager *s_guard;
    QTimer m_guardDispatch,m_guardVerification;
    QSet<quintptr> m_pendingHides,m_verifyHides;
    QHash<quintptr,QDeadlineTimer> m_hideDeadlines;
    void poll(); void fail(const QString &);
    QString m_journal,m_status; QJsonArray m_records;
    QString m_language="ru";
    QProcess m_watchdog,m_check; QTimer m_poll;
    HANDLE m_ready=nullptr,m_restore=nullptr;
    bool m_active=false,m_pending=false,m_validated=false,m_safe=false;
    bool m_replaceAfterValidation=false;
    int m_ticks=0;
};

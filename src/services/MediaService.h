#pragma once
#include <QObject>
#include <QFutureWatcher>
#include <QTimer>
#include <QQueue>
#include <QStringList>
#include <functional>
#include <atomic>
#include <memory>
#include <QVariantMap>
class MediaService : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap data READ data NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(QString selectedSession READ selectedSession WRITE setSelectedSession NOTIFY changed)
public:
    void setPollInterval(int ms) {if(m_timer.interval()!=ms)m_timer.setInterval(ms);}
    using Reader = std::function<QVariantMap(const QString &, const QString &, const QString &)>;
    explicit MediaService(QObject *p=nullptr);
    explicit MediaService(Reader reader, QObject *p=nullptr);
    ~MediaService() override;
    void configure(bool);
    QVariantMap data() const {return m_data;}
    bool active() const {return m_enabled;}
    QString selectedSession() const {return m_selected;}
    void setSelectedSession(const QString &value);
    void configureSessions(const QStringList &sessions);
    Q_INVOKABLE QVariantMap sessionData(const QString &id) const;
    Q_INVOKABLE void commandForSession(const QString &id,const QString &command);
    Q_INVOKABLE void command(const QString &command);
    Q_INVOKABLE void refresh();
signals: void changed();
private:
    bool m_enabled=false, m_busy=false;
    int m_generation=0,m_requestGeneration=0;
    Reader m_reader;
    QTimer m_timer; QFutureWatcher<QVariantMap> m_watcher;
    std::shared_ptr<std::atomic_bool> m_cancel;
    QVariantMap m_data{{"state","disabled"}};
    QVariantMap m_sessionData;
    QStringList m_sessions{QString{}};
    struct PendingCommand { QString name, session, view; };
    static constexpr int MaxPendingCommands = 16;
    static constexpr int MaxSessionViews = 8;
    static constexpr int MaxConfiguredViews = 64;
    QString m_selected;
    QQueue<PendingCommand> m_pending;
};

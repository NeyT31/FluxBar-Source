#pragma once
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QElapsedTimer>
#include <QVariantMap>
#include <functional>

// Shared, demand-driven source. Blocking Windows providers live in a bounded
// child process; this object never performs COM/DDC calls on the GUI thread.
class NativeControlsService : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap snapshot READ snapshot NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    using Transport=std::function<QVariantMap(const QVariantMap &)>;
    explicit NativeControlsService(QObject *parent=nullptr);
    // Explicit deterministic transport for tests. Never used by the app.
    explicit NativeControlsService(Transport,QObject *parent=nullptr);
    ~NativeControlsService() override;
    void configure(const QVariantList &instances);
    QVariantMap snapshot() const {return m_snapshot;}
    bool active() const {return !m_instances.isEmpty();}
    bool busy() const {return m_busy;}
    QString error() const {return m_error;}
    Q_INVOKABLE QVariantMap dataFor(const QString &type,const QVariantMap &options={},const QString &id={}) const;
    Q_INVOKABLE bool setVolume(const QString &id,bool input,double percent);
    Q_INVOKABLE bool setMuted(const QString &id,bool input,bool muted);
    Q_INVOKABLE bool setSessionVolume(const QString &id,const QString &session,double percent);
    Q_INVOKABLE bool setSessionMuted(const QString &id,const QString &session,bool muted);
    Q_INVOKABLE bool setBrightness(const QString &id,double percent);
    Q_INVOKABLE bool activateScheme(const QString &id,const QString &scheme);
    Q_INVOKABLE bool openSettings(const QString &id);
    Q_INVOKABLE void refresh();
signals:
    void changed();
    void commandFinished(QString instanceId,bool success);
private:
    bool enqueue(const QString &id,const QString &type,QVariantMap);
    void send(QVariantMap);
    void accept(const QVariantMap &);
    void failed(const QString &);
    void stop();
    QVariantMap request(bool force=false);
    QVariantMap m_instances,m_snapshot,m_request;
    QList<QVariantMap> m_commands;
    QProcess m_process;
    QTimer m_poll,m_timeout;
    QElapsedTimer m_clock;
    QMap<QString,int> m_intervals;
    QMap<QString,qint64> m_lastRead;
    QByteArray m_buffer;
    Transport m_transport;
    QString m_error;
    quint64 m_generation=0,m_sentGeneration=0;
    bool m_busy=false,m_stopping=false;
};

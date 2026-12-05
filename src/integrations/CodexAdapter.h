#pragma once
#include <QObject>
#include <QProcess>
#include <QTimer>
#include <QJsonObject>
class CodexAdapter : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString state READ state NOTIFY changed)
    Q_PROPERTY(double primaryRemaining READ primaryRemaining NOTIFY changed)
    Q_PROPERTY(double secondaryRemaining READ secondaryRemaining NOTIFY changed)
    Q_PROPERTY(double primaryReset READ primaryReset NOTIFY changed)
    Q_PROPERTY(double secondaryReset READ secondaryReset NOTIFY changed)
    Q_PROPERTY(int primaryMinutes READ primaryMinutes NOTIFY changed)
    Q_PROPERTY(int secondaryMinutes READ secondaryMinutes NOTIFY changed)
    Q_PROPERTY(QString executable READ executable NOTIFY changed)
    Q_PROPERTY(double lastUpdated READ lastUpdated NOTIFY changed)
public:
    explicit CodexAdapter(QObject *p=nullptr); ~CodexAdapter() override;
    void configure(bool enabled,const QString &path={});
    void setPollInterval(int ms) {const auto interval=qBound(60000,ms,3600000);if(m_timer.interval()!=interval)m_timer.setInterval(interval);}
    QString state() const {return m_state;} QString executable() const {return m_executable;}
    double primaryRemaining() const {return m_primary;} double secondaryRemaining() const {return m_secondary;}
    double primaryReset() const {return m_primaryReset;} double secondaryReset() const {return m_secondaryReset;}
    int primaryMinutes() const {return m_primaryMinutes;} int secondaryMinutes() const {return m_secondaryMinutes;}
    double lastUpdated() const {return m_updated;}
    Q_INVOKABLE void refresh();
    static QJsonObject bucket(const QJsonObject &result);
    static double remaining(const QJsonObject &window);
signals: void changed();
private:
    void receive(); void send(const QJsonObject &); void apply(const QJsonObject &);
    void fail(const QString &); void stop();
    QProcess m_process; QTimer m_timer,m_timeout; QByteArray m_buffer;
    bool m_enabled=false; QString m_state="disabled",m_executable,m_configuredPath;
    double m_primary=-1,m_secondary=-1,m_primaryReset=0,m_secondaryReset=0,m_updated=0;
    int m_primaryMinutes=0,m_secondaryMinutes=0;
};

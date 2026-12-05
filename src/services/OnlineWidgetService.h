#pragma once
#include <QObject>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QPointer>
#include <QQueue>
#include <QTimer>
#include <QVariantMap>
#include <functional>

class OnlineWidgetService : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap snapshot READ snapshot NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(bool hasToken READ hasToken NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    explicit OnlineWidgetService(QString directory={},bool systemCredentials=true,QObject *parent=nullptr);
    ~OnlineWidgetService() override;
    void configure(const QVariantList &instances);
    QVariantMap snapshot() const;
    bool active() const {return !m_entries.isEmpty();}
    bool hasToken() const {return !m_token.isEmpty();}
    QString error() const {return m_error;}
    Q_INVOKABLE QVariantMap dataFor(const QString &type,const QVariantMap &options={},const QString &id={}) const;
    Q_INVOKABLE bool setGitHubToken(const QString &token);
    Q_INVOKABLE bool clearGitHubToken();
    Q_INVOKABLE void refresh(const QString &type);
    Q_INVOKABLE bool openLink(const QString &link);
    static QVariantMap parseEcb(const QByteArray &xml);
    static QVariantMap parseCbr(const QByteArray &xml);
    static QVariantMap currencyView(const QVariantMap &series,const QString &base,const QStringList &currencies);
    static bool validRepository(const QString &repository);
    static QVariantList githubItems(const QByteArray &json,const QString &kind);
signals:
    void changed();
private:
    friend class OnlineTests;
    struct Job {QString key,kind;QUrl url;bool authenticated=false;};
    void refreshGithub();void refreshCurrency();void pump();void finish(QNetworkReply *,Job);
    void enqueue(Job);void cancel();void loadCurrency();void saveCurrency();
    void resetCredentialPolicy();
    bool requested(const QString &) const;
    static QStringList strings(const QVariant &);
    QVariantList m_entries;
    QHash<QString,QVariantMap> m_github,m_currency;
    QHash<QString,QByteArray> m_etags,m_modified;
    QQueue<Job> m_jobs;
    QNetworkAccessManager m_network;QPointer<QNetworkReply> m_reply,m_currencyReply;
    QTimer m_githubTimer,m_currencyTimer;
    QByteArray m_token;
    QString m_directory,m_error;
    bool m_systemCredentials;
    qint64 m_rateReset=0,m_notificationAfter=0,m_lastGithub=0,m_lastCurrency=0;
    int m_pollSeconds=60;
    int m_rateRemaining=-1,m_rateLimit=-1;
};

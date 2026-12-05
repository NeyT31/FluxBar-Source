#pragma once
#include <QObject>
#include <QElapsedTimer>
#include <QJsonObject>
#include <QTimer>
#include <QUrl>
#include <QVariantList>

class SettingsManager;
class WidgetEngine;

// Profiles own presentation configuration only. Shell recovery, credentials,
// installed plugins and integration paths remain global and are never imported.
class SmartProfileManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList profiles READ profiles NOTIFY changed)
    Q_PROPERTY(QVariantList rules READ rules NOTIFY changed)
    Q_PROPERTY(QString activeProfileId READ activeProfileId NOTIFY changed)
    Q_PROPERTY(bool modified READ modified NOTIFY changed)
    Q_PROPERTY(bool automaticEnabled READ automaticEnabled WRITE setAutomaticEnabled NOTIFY changed)
    Q_PROPERTY(QString fallbackProfileId READ fallbackProfileId WRITE setFallbackProfileId NOTIFY changed)
    Q_PROPERTY(bool manualOverride READ manualOverride NOTIFY changed)
    Q_PROPERTY(bool automationPaused READ automationPaused NOTIFY changed)
    Q_PROPERTY(qint64 pausedUntil READ pausedUntil NOTIFY changed)
    Q_PROPERTY(QString pendingProfileId READ pendingProfileId NOTIFY changed)
    Q_PROPERTY(bool requiresBattery READ requiresBattery NOTIFY changed)
    Q_PROPERTY(bool requiresProcesses READ requiresProcesses NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString errorDetails READ errorDetails NOTIFY errorChanged)
public:
    static constexpr int MaximumProfiles=32;
    static constexpr int MaximumRules=64;
    static constexpr qint64 MaximumPayloadBytes=512*1024;
    static constexpr qint64 MaximumSectionBytes=2*1024*1024;
    static constexpr qint64 MaximumImportBytes=768*1024;
    explicit SmartProfileManager(SettingsManager *,WidgetEngine *,QObject *parent=nullptr);
    ~SmartProfileManager() override=default;

    QVariantList profiles() const;
    QVariantList rules() const;
    QString activeProfileId() const;
    bool modified() const;
    bool automaticEnabled() const;
    QString fallbackProfileId() const;
    bool manualOverride() const {return m_manual;}
    bool automationPaused() const;
    qint64 pausedUntil() const {return m_pausedUntil;}
    QString pendingProfileId() const {return m_pending;}
    bool requiresBattery() const;
    bool requiresProcesses() const;
    QString error() const;
    QString errorDetails() const {return m_error;}

    Q_INVOKABLE QString createProfile(const QString &name);
    Q_INVOKABLE bool saveCurrent(const QString &id);
    Q_INVOKABLE bool renameProfile(const QString &id,const QString &name);
    Q_INVOKABLE QString duplicateProfile(const QString &id,const QString &name={});
    Q_INVOKABLE bool removeProfile(const QString &id);
    Q_INVOKABLE bool applyProfile(const QString &id,bool manual=true);
    Q_INVOKABLE QString exportProfile(const QString &id);
    Q_INVOKABLE QString importProfile(const QString &json);
    Q_INVOKABLE bool exportFile(const QString &id,const QUrl &file);
    Q_INVOKABLE QString importFile(const QUrl &file);
    Q_INVOKABLE QString upsertRule(const QVariantMap &rule);
    Q_INVOKABLE bool removeRule(const QString &id);
    Q_INVOKABLE void setAutomaticEnabled(bool enabled);
    Q_INVOKABLE void setFallbackProfileId(const QString &id);
    Q_INVOKABLE void pauseAutomation(int minutes=30);
    Q_INVOKABLE void resumeAutomatic();
    Q_INVOKABLE void setContext(const QVariantMap &context);
    Q_INVOKABLE void setEditorActive(bool active);
    static bool matches(const QVariantMap &conditions,const QVariantMap &context);

signals:
    void changed();
    void errorChanged();

private:
    QJsonObject section() const;
    QJsonObject capture() const;
    QJsonObject profile(const QString &id) const;
    bool initialize();
    bool commitSection(QJsonObject candidate);
    bool commitDocument(const QJsonObject &candidate);
    static bool validPayload(const QJsonObject &,QString *error=nullptr);
    static bool validSection(const QJsonObject &,QString *error=nullptr);
    static bool validConditions(const QJsonObject &,QString *error=nullptr);
    static bool bounded(const QJsonValue &,int depth=0,int *nodes=nullptr);
    static QString cleanName(const QString &);
    bool fail(const QString &);
    void clearError();
    void observe();
    void evaluate();
    void clearPending();
    void updatePause();
    bool inhibited() const;

    SettingsManager *m_settings;
    WidgetEngine *m_engine;
    QVariantMap m_context;
    QTimer m_debounce,m_cooldown,m_pause,m_minute;
    QElapsedTimer m_sinceSwitch;
    QString m_pending,m_error;
    qint64 m_pausedUntil=-1; // -1: not paused; 0: paused until Resume.
    bool m_manual=false,m_editor=false,m_applying=false,m_valid=false;
};

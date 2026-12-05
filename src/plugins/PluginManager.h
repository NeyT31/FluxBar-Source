#pragma once
#include <QObject>
#include <QPointer>
#include <QUrl>
#include <QJsonObject>
#include <QHash>
#include "widgets/WidgetEngine.h"
#include "PluginSession.h"
class PluginManager final:public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList plugins READ plugins NOTIFY changed)
    Q_PROPERTY(QVariantMap snapshot READ snapshot NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(QString errorDetails READ errorDetails NOTIFY changed)
public:
    explicit PluginManager(SettingsManager *,QString directory={},QObject *parent=nullptr);
    ~PluginManager() override;
    void attachEngine(WidgetEngine *);
    void configure(const QVariantList &);
    QVariantList plugins() const;QVariantMap snapshot() const;
    QString error() const;QString errorDetails() const{return m_error;}
    Q_INVOKABLE bool installFile(const QUrl &);
    Q_INVOKABLE bool installDemo();
    Q_INVOKABLE bool setEnabled(const QString &,bool,const QStringList &grants={});
    Q_INVOKABLE bool uninstall(const QString &);
    Q_INVOKABLE void retry(const QString &);
    Q_INVOKABLE QVariantMap dataFor(const QString &,const QVariantMap &options={},const QString &instanceId={}) const;
signals:void changed();
private:
    void load();void registerDefinitions();void sync();bool install(const QJsonObject &);bool fail(const QString &);
    bool safeDirectory(bool create=false) const;QString path(const QString &) const;
    SettingsManager *m_settings;QString m_directory,m_error;QPointer<WidgetEngine> m_engine;
    QJsonObject m_section;bool m_loading=false,m_loaded=false;
    QHash<QString,QJsonObject> m_records;QHash<QString,PluginSession *> m_sessions;
    QVariantList m_instances;
};

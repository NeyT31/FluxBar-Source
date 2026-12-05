#pragma once
#include <QObject>
#include <QFutureWatcher>
#include "storage/SettingsManager.h"
class LauncherService : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList applications READ applications NOTIFY changed)
    Q_PROPERTY(QVariantList pinned READ pinned NOTIFY changed)
    Q_PROPERTY(bool loading READ loading NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
public:
    explicit LauncherService(SettingsManager *,QObject *parent=nullptr);
    ~LauncherService() override;
    QVariantList applications() const {return m_apps;}
    QVariantList pinned() const;
    bool loading() const {return m_watcher.isRunning();}
    QString error() const {return m_settings->language()=="ru"?m_error.section(" / ",-1):m_error.section(" / ",0,0);}
    Q_INVOKABLE void refresh();
    Q_INVOKABLE bool launch(const QString &path);
    Q_INVOKABLE void togglePin(const QString &path,const QString &name);
    Q_INVOKABLE bool isPinned(const QString &path) const;
signals: void changed(); void errorChanged();
private:
    static QVariantList scan(const QStringList &roots);
    SettingsManager *m_settings;
    QFutureWatcher<QVariantList> m_watcher;
    QVariantList m_apps;
    QString m_error;
};

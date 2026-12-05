#pragma once
#include <QObject>
#include <QJsonObject>
#include <QVariantList>
#include <QSet>
#include "storage/SettingsManager.h"

// Owns instance configuration. Data sources remain shared, owned by the application.
class WidgetEngine : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList catalog READ catalog NOTIFY catalogChanged)
    Q_PROPERTY(QVariantList instances READ instances NOTIFY instancesChanged)
    Q_PROPERTY(QVariantList demands READ demands NOTIFY demandsChanged)
    Q_PROPERTY(bool editMode READ editMode WRITE setEditMode NOTIFY editModeChanged)
    Q_PROPERTY(bool interactiveChange READ interactiveChange NOTIFY interactiveChangeChanged)
    Q_PROPERTY(QString interactiveInstanceId READ interactiveInstanceId NOTIFY interactiveChangeChanged)
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY historyChanged)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY historyChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString errorDetails READ errorDetails NOTIFY errorChanged)
public:
    explicit WidgetEngine(SettingsManager *settings,QObject *parent=nullptr);
    QVariantList catalog() const;
    void refreshCatalog();
    QVariantList instances() const;
    QVariantList demands() const;
    Q_INVOKABLE QVariantList zoneInstances(const QString &zone) const;
    Q_INVOKABLE QVariantMap instance(const QString &id) const;
    Q_INVOKABLE QString add(const QString &type,const QString &zone);
    Q_INVOKABLE QString duplicate(const QString &id);
    Q_INVOKABLE bool remove(const QString &id);
    Q_INVOKABLE bool updateInstance(const QString &id,const QVariantMap &patch);
    Q_INVOKABLE bool move(const QString &id,const QString &zone,const QString &before={});
    Q_INVOKABLE bool beginInteractiveChange(const QString &instanceId);
    Q_INVOKABLE bool beginEditorChange(const QString &instanceId);
    Q_INVOKABLE bool previewInstance(const QString &id,const QVariantMap &patch);
    Q_INVOKABLE bool commitInteractiveChange();
    Q_INVOKABLE bool cancelInteractiveChange();
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();
    Q_INVOKABLE bool resetLayout();
    Q_INVOKABLE void checkpoint();
    Q_INVOKABLE bool rollback();
    Q_INVOKABLE bool requested(const QString &type) const;
    Q_INVOKABLE bool instanceRequested(const QString &id) const {return effective(instance(id));}
    Q_INVOKABLE int interval(const QString &type) const;
    Q_INVOKABLE void setSurfaceActive(const QString &zone,bool active);
    Q_INVOKABLE bool setInstanceViewActive(const QString &id,bool active);
    // Coordinator-owned leases are independent of Details view leases. All
    // surface/consumer changes publish one runtime demand update, never a save.
    void setRuntimeConsumers(const QVariantMap &consumers,const QVariantMap &surfaces={});
    bool editMode() const {return m_editMode;}
    bool interactiveChange() const {return !m_interactiveId.isEmpty();}
    QString interactiveInstanceId() const {return m_interactiveId;}
    void setEditMode(bool value);
    bool canUndo() const {return !m_undo.isEmpty();}
    bool canRedo() const {return !m_redo.isEmpty();}
    QString error() const {return m_error.isEmpty()?QString{}:m_settings->language()=="ru"?QStringLiteral("Не удалось изменить виджет. Проверьте параметры и доступ к файлу настроек."):m_error;}
    QString errorDetails() const {return m_error;}
    QJsonObject configuration() const;
    bool applyConfiguration(const QJsonObject &value,bool remember=true);
    static bool validate(const QJsonObject &config,QString *error=nullptr);
    static QJsonObject createInstance(const QString &type,const QString &zone,int order,const QString &id={});
    static QJsonObject normalizeLegacyIslandGeometry(QJsonObject config);
signals:
    void changed();void editModeChanged();void historyChanged();void errorChanged();
    void interactiveChangeChanged();
    void catalogChanged();void instancesChanged();void demandsChanged();void policyChanged();
private:
    QVariantMap policySnapshot() const;
    void publishChange(bool notify=true);
    bool beginChange(const QString &id,bool requireEditMode);
    bool clearInteractiveChange(bool notifyViews);
    QJsonObject viewConfiguration() const;
    static bool patchedConfiguration(const QJsonObject &base,const QString &id,const QVariantMap &patch,QJsonObject *result,QString *error);
    bool migrate();
    bool migrateIslandLayout();
    QJsonObject defaults(bool legacy=true) const;
    bool effective(const QVariantMap &entry) const;
    bool fail(const QString &message);
    SettingsManager *m_settings;
    QList<QJsonObject> m_undo,m_redo;
    QJsonObject m_checkpoint;
    QJsonObject m_interactiveBase,m_preview;
    QString m_interactiveId;
    QSet<QString> m_inactiveSurfaces;
    QSet<QString> m_viewLeases;
    QVariantMap m_runtimeConsumers;
    bool m_editMode=false,m_migrating=false;
    bool m_interactiveSurfaceRequired=false;
    QString m_error;
    mutable bool m_instanceCacheValid=false,m_demandCacheValid=false;
    mutable QJsonObject m_cachedInstanceConfig,m_cachedDemandConfig;
    mutable QString m_cachedInstanceLanguage;
    mutable QVariantMap m_cachedDemandPolicy;
    mutable QVariantList m_instanceCache,m_demandCache;
    QJsonObject m_validatedConfig;
    bool m_validationCached=false,m_validationResult=false;
    QString m_publishedLanguage;
    QVariantMap m_publishedPolicy;
    QVariantList m_publishedInstances,m_publishedDemands;
};

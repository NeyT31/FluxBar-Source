#pragma once
#include <QObject>
#include <QJsonObject>
#include <QList>
#include <QPointer>
#include "storage/SettingsManager.h"

// Process-local history of committed documents shared by all configuration UIs.
// It never exports, logs or independently persists a settings snapshot.
class ConfigurationHistory : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool canUndo READ canUndo NOTIFY changed)
    Q_PROPERTY(bool canRedo READ canRedo NOTIFY changed)
    Q_PROPERTY(bool dirty READ dirty NOTIFY changed)
    Q_PROPERTY(bool groupActive READ groupActive NOTIFY changed)
    Q_PROPERTY(int undoCount READ undoCount NOTIFY changed)
    Q_PROPERTY(int redoCount READ redoCount NOTIFY changed)
    Q_PROPERTY(qint64 retainedBytes READ retainedBytes NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString errorDetails READ errorDetails NOTIFY errorChanged)
public:
    static constexpr int MaximumActions=50;
    static constexpr qint64 MaximumSnapshotBytes=8*1024*1024;
    explicit ConfigurationHistory(SettingsManager *,QObject *parent=nullptr);
    bool canUndo() const {return m_settings&&(!m_undo.isEmpty()||(m_groupActive&&m_current!=m_groupBase));}
    bool canRedo() const {return m_settings&&!m_groupActive&&!m_redo.isEmpty();}
    bool dirty() const {return m_current!=m_checkpoint;}
    bool groupActive() const {return m_groupActive;}
    int undoCount() const {return int(m_undo.size());}
    int redoCount() const {return int(m_redo.size());}
    qint64 retainedBytes() const {return m_retainedBytes;}
    QString error() const;
    QString errorDetails() const;
    Q_INVOKABLE bool undo();
    Q_INVOKABLE bool redo();
    Q_INVOKABLE void checkpoint();
    Q_INVOKABLE bool rollback();
    Q_INVOKABLE bool beginGroup();
    Q_INVOKABLE bool endGroup();
    Q_INVOKABLE bool cancelGroup();
signals:
    void changed();
    void errorChanged();
private:
    struct Snapshot {QJsonObject document;qint64 bytes;};
    static QJsonObject canonical(QJsonObject document);
    static qint64 cost(const QJsonObject &document);
    void observe();
    bool apply(const QJsonObject &target);
    void remember(QList<Snapshot> &stack,const QJsonObject &document);
    void clear(QList<Snapshot> &stack);
    Snapshot takeLast(QList<Snapshot> &stack);
    void trim();
    bool fail(const QString &details);
    void clearError();
    QPointer<SettingsManager> m_settings;
    QJsonObject m_current,m_checkpoint,m_groupBase;
    QList<Snapshot> m_undo,m_redo;
    qint64 m_retainedBytes=0;
    bool m_groupActive=false,m_applying=false;
    QString m_error;
};

#pragma once
#include <QObject>
#include <QTimer>
#include <QElapsedTimer>
#include <QJsonArray>
#include <QHash>
#include <QVariantMap>
#include <functional>
#include "storage/PersonalDataStore.h"
#include "platform/windows/ClipboardSystem.h"

class ProductivityService:public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap snapshot READ snapshot NOTIFY changed)
    Q_PROPERTY(bool active READ active NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    explicit ProductivityService(QString storagePath={},QObject *parent=nullptr,bool nativeClipboard=true);
    ~ProductivityService() override;
    void configure(QVariantList enabledInstances);
    QVariantMap snapshot() const;
    bool active() const;
    QString error() const {return m_error;}
    Q_INVOKABLE QVariantMap dataFor(QString type,QVariantMap options={},QString instanceId={}) const;
    Q_INVOKABLE bool setClipboardPaused(bool paused);
    Q_INVOKABLE bool pinClipboard(QString id,bool pinned);
    Q_INVOKABLE bool copyClipboard(QString id);
    Q_INVOKABLE bool removeClipboard(QString id);
    Q_INVOKABLE bool clearClipboard();
    Q_INVOKABLE bool startFocus(QString instanceId,QString mode);
    Q_INVOKABLE bool pauseFocus(QString instanceId);
    Q_INVOKABLE bool resetFocus(QString instanceId);
    Q_INVOKABLE QString createNote(QString text={});
    Q_INVOKABLE bool updateNote(QString id,QString text);
    Q_INVOKABLE bool pinNote(QString id,bool pinned);
    Q_INVOKABLE bool removeNote(QString id);
    Q_INVOKABLE bool flushNotes();
    Q_INVOKABLE QString addTask(QString title,QString dueIso={},int priority=1,QString recurrence="none");
    Q_INVOKABLE bool updateTask(QString id,QVariantMap fields);
    Q_INVOKABLE bool removeTask(QString id);
    Q_INVOKABLE bool completeTask(QString id,bool completed=true);
    Q_INVOKABLE QString exportPlanner() const;
    Q_INVOKABLE bool importPlanner(QString json);
    // Testable ingestion and scheduler entry points; never exposed to QML.
    bool ingestClipboard(const QVariantMap &entry);
    void processTime();
signals:
    void changed();
    void eventReady(QVariantMap event);
private:
    bool commit(QJsonObject candidate);
    bool fail(const QString &message);
    void publish();
    void schedule();
    void pruneClipboard();
    bool requested(const QString &type) const;
    QVariantMap focusData(const QString &id) const;
    qint64 elapsed(const QString &id,const QJsonObject &timer) const;
    QJsonArray visibleNotes() const;
    bool mutateArray(const QString &key,const QString &id,const std::function<void(QJsonObject &)> &mutation,bool remove=false);
    PersonalDataStore m_store;
    ClipboardSystem m_clipboard;
    QJsonObject m_document;
    QVariantList m_instances;
    QHash<QString,QVariantMap> m_focusInstances;
    QHash<QString,qint64> m_started;
    QHash<QString,QString> m_noteDrafts;
    QElapsedTimer m_monotonic;
    QTimer m_tick,m_autosave;
    QString m_error;
    quint64 m_revision=0;
    int m_retentionDays=7,m_maxEntries=100;
    bool m_nativeClipboard=true,m_clipboardRequested=false,m_clipboardPaused=false;
};

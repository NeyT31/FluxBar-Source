#pragma once

#include <QObject>
#include <QHash>
#include <QPointer>
#include <QPointF>
#include <QRect>
#include <QSet>
#include <QVariantMap>

class SettingsManager;
class WidgetEngine;
class QQuickWindow;
class QScreen;

// Owns placement and gestures, while QML owns one persistent window per instance.
// Desktop windows never reserve workspace or become children of Explorer.
class DesktopWidgetController : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool gestureActive READ gestureActive NOTIFY gestureChanged)
    Q_PROPERTY(QString gestureInstanceId READ gestureInstanceId NOTIFY gestureChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString errorDetails READ errorDetails NOTIFY errorChanged)
    Q_PROPERTY(QVariantList screens READ screens NOTIFY screensChanged)
public:
    explicit DesktopWidgetController(SettingsManager *, WidgetEngine *, QObject *parent=nullptr);
    ~DesktopWidgetController() override;

    Q_INVOKABLE void sync();
    Q_INVOKABLE bool attach(const QString &id, QObject *window);
    Q_INVOKABLE void detach(const QString &id);
    Q_INVOKABLE bool beginMove(const QString &id, QPointF globalPoint);
    Q_INVOKABLE bool beginResize(const QString &id, int edges, QPointF globalPoint);
    Q_INVOKABLE bool updateGesture(QPointF globalPoint);
    Q_INVOKABLE bool endGesture(bool commit=true);
    Q_INVOKABLE void cancelGesture();
    // Test/safe mode still exercises Qt placement and gesture persistence.
    Q_INVOKABLE void setSafeMode(bool enabled);
    bool gestureActive() const { return !m_gesture.id.isEmpty(); }
    QString gestureInstanceId() const { return m_gesture.id; }
    QString error() const;
    QString errorDetails() const { return m_error; }
    QVariantList screens() const;

    // Pure DIP geometry, also used to verify screen changes without changing
    // the user's monitor configuration. Grid snapping is followed by clamping.
    static QRect constrainedRect(QRect requested, QRect available, QSize minimum,
                                 QSize maximum, bool snap, Qt::Edges edges={});

public slots:
    void relayer();

signals:
    void createRequested(QString id);
    void removeRequested(QString id);
    void gestureChanged();
    void errorChanged();
    void screensChanged();

protected:
    bool eventFilter(QObject *, QEvent *) override;

private:
    struct Gesture {
        QString id;
        QPointF pointer;
        QRect geometry;
        Qt::Edges edges;
    };
    QVariantMap desktopEntry(const QString &) const;
    QScreen *screenFor(const QVariantMap &) const;
    bool place(const QString &, const QVariantMap &);
    bool beginGesture(const QString &, Qt::Edges, QPointF);
    bool fail(const QString &);
    void clearError();
    void reconnectScreens();
    void queueRelayer();
    void updateSurfaceActive();

    SettingsManager *m_settings;
    WidgetEngine *m_engine;
    QHash<QString, QPointer<QQuickWindow>> m_windows;
    QHash<QString, QList<QMetaObject::Connection>> m_windowConnections;
    QList<QMetaObject::Connection> m_screenConnections;
    QSet<QString> m_pending;
    QStringList m_order;
    Gesture m_gesture;
    QString m_error;
    bool m_ready=false, m_syncing=false, m_syncAgain=false;
    bool m_safe=false, m_relayerQueued=false, m_destroying=false;
};

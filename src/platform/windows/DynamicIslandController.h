#pragma once
#include <QObject>
#include <windows.h>
#include <QPointer>
#include <QQuickWindow>
#include <QTimer>
#include <QCursor>
#include <QAbstractNativeEventFilter>
#include "storage/SettingsManager.h"
class DynamicIslandController:public QObject,public QAbstractNativeEventFilter {
    Q_OBJECT
    Q_PROPERTY(bool expanded READ expanded WRITE setExpanded NOTIFY changed)
    Q_PROPERTY(bool suppressed READ suppressed NOTIFY changed)
    Q_PROPERTY(int maximumWidth READ maximumWidth NOTIFY changed)
    Q_PROPERTY(int maximumHeight READ maximumHeight NOTIFY changed)
    Q_PROPERTY(bool reservationActive READ reservationActive NOTIFY changed)
    Q_PROPERTY(bool pointerWithin READ pointerWithin NOTIFY pointerChanged)
    Q_PROPERTY(QVariantMap event READ event NOTIFY changed)
    Q_PROPERTY(int compactReservationHeight READ compactReservationHeight NOTIFY changed)
public:
    explicit DynamicIslandController(SettingsManager *,QObject *parent=nullptr);
    ~DynamicIslandController() override;
    bool expanded() const {return m_expanded;}
    bool suppressed() const {return (m_fullscreen&&m_settings->islandHideFullscreen())||(m_settings->visual()["islandBehavior"].toInt()==1&&!m_desktop);}
    bool reservationActive() const {return m_registered;}
    bool pointerWithin() const {return m_pointerWithin;}
    int maximumWidth() const;int maximumHeight() const;
    QVariantMap event() const {return m_event;}
    Q_INVOKABLE void attach(QObject *);
    Q_INVOKABLE void setExpanded(bool);
    Q_INVOKABLE void toggle() {setExpanded(!m_expanded);}
    Q_INVOKABLE bool pointerInside() const;
    Q_INVOKABLE void refreshPointer() {updatePointer();}
    // Future adapters can publish supported, real events here. No producers yet.
    Q_INVOKABLE void presentEvent(const QVariantMap &event);
    Q_INVOKABLE void registerTransient(QObject *object);
    Q_INVOKABLE void unregisterTransient(QObject *object);
    Q_INVOKABLE void setCompactReservationHeight(int logicalHeight);
    int compactReservationHeight() const;
    void setFullscreen(bool value);
    void setDesktop(bool value);
    void setSafeMode(bool value) {m_safe=value;}
    // Synthetic UI fixtures use the existing in-process event filter instead
    // of reacting to unrelated clicks in other desktop applications.
    void setExternalMouseMonitoring(bool value) {Q_ASSERT(!m_expanded);m_externalMouse=value;}
    void release();
    bool eventFilter(QObject *,QEvent *) override;
    bool nativeEventFilter(const QByteArray &,void *,qintptr *) override;
signals: void changed();void pointerChanged();
private:
    static LRESULT CALLBACK mouseHook(int,WPARAM,LPARAM);
    static DynamicIslandController *s_owner;
    HHOOK m_hook=nullptr;quintptr m_handle=0;
    void position();void outsideClick();void unregisterBar();
    SettingsManager *m_settings;QPointer<QQuickWindow> m_window;
    QWindow *m_proxy=nullptr;quintptr m_proxyHandle=0;
    QTimer m_mouse,m_retry,m_eventTimer;
    bool m_expanded=false,m_fullscreen=false,m_down=false,m_registered=false,m_positioning=false,m_released=false,m_safe=false;
    bool m_desktop=true;
    bool m_externalMouse=true;
    bool m_pointerWithin=false,m_pointerPending=false;
    int m_compactReservationHeight=-1;
    void updatePointer();
    unsigned int m_callback=0,m_taskbarCreated=0;
    QList<QMetaObject::Connection> m_screenConnections;
    QVariantMap m_event;
    QList<QVariantMap> m_queue;
    QHash<QString,qint64> m_recent;
    QHash<QString,QString> m_recentKinds;
    QList<QPointer<QObject>> m_transients;
    bool ownsWindow(QWindow *) const;
    bool containsNativePoint(POINT) const;
    bool eventAllowed(const QVariantMap &) const;
    QVariantMap configuredEvent(QVariantMap) const;
    void filterEvents();
    QString m_reserveKey;
    void nextEvent();
};

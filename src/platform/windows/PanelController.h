#pragma once
#include <QObject>
#include <QQuickWindow>
#include <QPointer>
#include <QAbstractNativeEventFilter>
#include <QQuickItem>
#include <QTimer>
#include "storage/SettingsManager.h"
class PanelController : public QObject, public QAbstractNativeEventFilter {
    Q_OBJECT
    Q_PROPERTY(QStringList monitors READ monitors NOTIFY monitorsChanged)
    Q_PROPERTY(bool appBarActive READ appBarActive NOTIFY monitorsChanged)
    Q_PROPERTY(bool backdropAvailable READ backdropAvailable NOTIFY monitorsChanged)
    Q_PROPERTY(int availableWidth READ availableWidth NOTIFY monitorsChanged)
    Q_PROPERTY(int availableHeight READ availableHeight NOTIFY monitorsChanged)
public:
    explicit PanelController(SettingsManager *,QObject *p=nullptr);
    ~PanelController() override;
    void attach(QQuickWindow *);
    Q_INVOKABLE void setContentWidth(int value);
    Q_INVOKABLE void setGroupRects(const QVariantList &rects);
    Q_INVOKABLE void styleWindow(QObject *window);
    int availableWidth() const;
    int availableHeight() const;
    Q_INVOKABLE QPointF popupPosition(int width,int height) const;
    Q_INVOKABLE QVariantMap nativeGeometry() const;
    Q_INVOKABLE QPointF tooltipPosition(QQuickItem *anchor,int width,int height) const;
    void release() {m_released=true; unregisterBar();}
    void setReplacementActive(bool value) {if(m_replacement!=value) {m_replacement=value; position();}}
    void setSafeMode(bool value) {m_safe=value;}
    bool appBarActive() const {return m_registered;}
    bool backdropAvailable() const {return m_backdrop;}
    bool nativeEventFilter(const QByteArray &,void *,qintptr *) override;
    QStringList monitors() const;
signals: void monitorsChanged();
private:
    void reconnectScreens(); void position();
    SettingsManager *m_settings;
    QPointer<QQuickWindow> m_window;
    QList<QMetaObject::Connection> m_connections;
    void unregisterBar();
    int m_contentWidth=900;
    bool m_registered=false,m_positioning=false,m_safe=false,m_backdrop=false;
    unsigned int m_callback=0,m_taskbarCreated=0;
    quintptr m_handle=0;
    quintptr m_appBarHandle=0;
    QWindow *m_reservationWindow=nullptr;
    QTimer m_reposition;
    bool m_replacement=false,m_released=false;
    QVariantList m_groupRects;
    QSize m_lastAvailable;
};

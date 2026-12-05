#pragma once
#include <QObject>
#include <QTimer>
#include <QSet>
#include <windows.h>
#include "services/LauncherService.h"
class WindowManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList applications READ applications NOTIFY changed)
    Q_PROPERTY(bool fullscreen READ fullscreen NOTIFY changed)
    Q_PROPERTY(bool startMenuOpen READ startMenuOpen NOTIFY changed)
    Q_PROPERTY(bool desktop READ desktop NOTIFY changed)
    Q_PROPERTY(bool maximized READ maximized NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    explicit WindowManager(LauncherService *,SettingsManager *,QObject *parent=nullptr);
    ~WindowManager() override;
    QVariantList applications() const {return m_groups;}
    bool fullscreen() const {return m_fullscreen;}
    bool startMenuOpen() const {return m_startMenuOpen;}
    bool desktop() const {return m_desktop;}
    bool maximized() const {return m_maximized;}
    QString error() const {return m_settings->language()=="ru"?m_error.section(" / ",-1):m_error.section(" / ",0,0);}
    Q_INVOKABLE void refresh();
    Q_INVOKABLE void moveApplication(const QString &from,const QString &before);
    Q_INVOKABLE void trigger(const QString &key);
    Q_INVOKABLE void activateWindow(const QString &handle);
    Q_INVOKABLE void minimizeWindow(const QString &handle);
    Q_INVOKABLE void closeWindow(const QString &handle);
    Q_INVOKABLE void openStartMenu();
    Q_INVOKABLE void showDesktop();
    void setAllowShellInput(bool enabled) {m_allowShellInput=enabled;}
signals: void changed(); void startMenuRequested(); void showDesktopRequested();
private:
    static void CALLBACK event(HWINEVENTHOOK,DWORD,HWND,LONG,LONG,DWORD,DWORD);
    QTimer m_debounce,m_fallback;
    HWINEVENTHOOK m_foreground=nullptr,m_objects=nullptr;
    HWINEVENTHOOK m_alert=nullptr;
    QSet<quintptr> m_attention;
    QVariantList m_groups; LauncherService *m_launcher;
    SettingsManager *m_settings;
    bool m_fullscreen=false; QString m_error;
    bool m_comInitialized=false;
    bool m_allowShellInput=true;
    bool m_startMenuOpen=false;
    bool m_desktop=true,m_maximized=false;
    static WindowManager *s_instance;
};

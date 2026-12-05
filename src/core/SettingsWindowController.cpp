#include "SettingsWindowController.h"
#include "platform/windows/WindowSystem.h"
#include <QGuiApplication>
void SettingsWindowController::attach(QObject *object) {
    auto window=qobject_cast<QWindow *>(object);
    if(!window || window==m_window || m_window) return;
    m_window=window;
    connect(window,&QWindow::windowStateChanged,this,[this](Qt::WindowState state){if(state!=Qt::WindowMinimized) m_restoreState=state;});
    connect(window,&QObject::destroyed,this,[this]{m_window=nullptr;emit changed();});
    emit changed();
}
void SettingsWindowController::open() {
    emit opening();
    if(!m_window) emit createRequested(); // QML factory attaches synchronously.
    if(!m_window) return;
    const auto state=m_window->windowState()==Qt::WindowMinimized?m_restoreState:m_window->windowState();
    if(!m_window->isVisible() || m_window->windowState()==Qt::WindowMinimized) {
        if(state==Qt::WindowMaximized) m_window->showMaximized();
        else if(state==Qt::WindowFullScreen) m_window->showFullScreen();
        else m_window->showNormal();
    }
    m_window->raise();m_window->requestActivate();
    if(QGuiApplication::platformName()=="windows") WindowSystem::activate(quintptr(m_window->winId()));
}

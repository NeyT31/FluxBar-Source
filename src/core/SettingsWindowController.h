#pragma once
#include <QObject>
#include <QPointer>
#include <QWindow>
class SettingsWindowController : public QObject {
    Q_OBJECT
    Q_PROPERTY(QObject *window READ window NOTIFY changed)
public:
    explicit SettingsWindowController(QObject *parent=nullptr):QObject(parent) {}
    QObject *window() const {return m_window;}
    Q_INVOKABLE void attach(QObject *object);
    Q_INVOKABLE void open();
signals:
    void opening();
    void createRequested();
    void changed();
private:
    QPointer<QWindow> m_window;
    Qt::WindowState m_restoreState=Qt::WindowNoState;
};

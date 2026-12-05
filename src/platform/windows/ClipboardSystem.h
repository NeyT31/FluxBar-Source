#pragma once
#include <QObject>
#include <QVariantMap>
#include <QStringList>

class ClipboardSystem:public QObject {
    Q_OBJECT
public:
    explicit ClipboardSystem(QObject *parent=nullptr);
    ~ClipboardSystem() override;
    bool active() const {return m_listening;}
    void configure(bool enabled,const QStringList &excludedApps={});
    bool copy(const QVariantMap &entry);
    static bool permitted(const QVariantMap &flags,const QString &owner,const QStringList &excludedApps);
signals:
    void captured(QVariantMap entry);
private:
    static qintptr windowProcedure(quintptr,quint32,quintptr,qintptr);
    void capture();
    quintptr m_window=0;
    bool m_listening=false;
    QStringList m_excluded;
};

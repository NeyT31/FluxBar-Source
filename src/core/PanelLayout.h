#pragma once
#include <QObject>
#include <QVariantMap>
#include <QVariantList>
class PanelLayout:public QObject {
    Q_OBJECT
public:
    using QObject::QObject;
    Q_INVOKABLE qreal textWidth(const QString &text) const;
    Q_INVOKABLE QVariantMap plan(qreal width,const QVariantList &left,const QVariantList &right,int apps,int spacing=2,int actionsWidth=0) const;
    Q_INVOKABLE QVariantMap planWithCenter(qreal width,const QVariantList &left,const QVariantList &center,const QVariantList &right,int apps,int spacing=2,int actionsWidth=0) const;
};

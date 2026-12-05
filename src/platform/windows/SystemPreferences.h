#pragma once
#include <QObject>
#include <QAbstractNativeEventFilter>
class SystemPreferences:public QObject,public QAbstractNativeEventFilter {
    Q_OBJECT
public:
    explicit SystemPreferences(QObject *parent=nullptr);
    ~SystemPreferences() override;
    bool reducedMotion=false,onBattery=false;
    bool nativeEventFilter(const QByteArray &,void *,qintptr *) override;
signals:void changed();
private:void refresh();
};

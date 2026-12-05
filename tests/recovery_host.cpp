#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QTimer>
#include <QDebug>
#include "platform/windows/RecoveryManager.h"
#include "platform/windows/WindowSystem.h"
int main(int argc,char **argv) {
    qputenv("QT_FORCE_STDERR_LOGGING","1");QCoreApplication app(argc,argv); auto a=app.arguments(); if(a.size()!=5) return 2;
    RecoveryManager recovery(a[2]); bool started=false;
    QObject::connect(&recovery,&RecoveryManager::changed,&app,[&]{
        qInfo()<<"RECOVERY_HOST_STATE"<<recovery.active()<<recovery.status();
        if(recovery.active()&&!started) {
            started=true; QFile f(a[3]); if(f.open(QIODevice::WriteOnly)) f.write(QJsonDocument(QJsonObject{{"pid",double(recovery.watchdogPid())}}).toJson());
            if(a[4]=="normal" || a[4]=="manual") QTimer::singleShot(600,[&]{recovery.restore(); app.quit();});
        } else if(started&&!recovery.active()) app.quit();
    });
    QTimer::singleShot(8000,&app,[&]{app.exit(9);});
    if(!recovery.arm(WindowSystem::capture({a[1].toULongLong()}))) return 3;
    return app.exec();
}

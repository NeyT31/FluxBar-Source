#pragma once
#include <QFileIconProvider>
#include <QQuickImageProvider>
#include <QFileInfo>
#include <QUrl>
#include "WindowSystem.h"
class AppIcons : public QQuickImageProvider {
public:
    AppIcons():QQuickImageProvider(Pixmap) {}
    QPixmap requestPixmap(const QString &id,QSize *size,const QSize &requested) override {
        QFileIconProvider provider;
        const auto path=QUrl::fromPercentEncoding(id.toUtf8());
        auto icon=provider.icon(QFileInfo(path));
        if(icon.isNull()) icon=provider.icon(QFileIconProvider::File);
        const QSize target=requested.isValid()?requested:QSize(32,32);
        if(size) *size=target;
        if(path.startsWith("shell:AppsFolder\\")) {const auto native=WindowSystem::applicationIcon(path); if(!native.isNull()) return QPixmap::fromImage(native).scaled(target,Qt::KeepAspectRatio,Qt::SmoothTransformation);}
        return icon.pixmap(target);
    }
};
class WindowIcons : public QQuickImageProvider {
public:
    WindowIcons():QQuickImageProvider(Pixmap) {}
    QPixmap requestPixmap(const QString &id,QSize *size,const QSize &requested) override {
        const auto handle=id.toULongLong(); auto native=WindowSystem::icon(handle);
        const auto target=requested.isValid()?requested:QSize(24,24); if(size) *size=target;
        if(native.isNull()) {const auto appid=WindowSystem::applicationId(handle); if(appid.contains('!')) native=WindowSystem::applicationIcon("shell:AppsFolder\\"+appid);}
        if(!native.isNull()) return QPixmap::fromImage(native).scaled(target,Qt::KeepAspectRatio,Qt::SmoothTransformation);
        QFileIconProvider provider; auto icon=provider.icon(QFileInfo(WindowSystem::executable(handle))); if(icon.isNull()) icon=provider.icon(QFileIconProvider::File); return icon.pixmap(target);
    }
};


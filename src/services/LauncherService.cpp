#include "LauncherService.h"
#include <QtConcurrent>
#include <QDirIterator>
#include <QFileInfo>
#include <QStandardPaths>
#include <QDir>
#include "platform/windows/WindowSystem.h"
LauncherService::LauncherService(SettingsManager *s,QObject *p):QObject(p),m_settings(s) {
    connect(s,&SettingsManager::changed,this,&LauncherService::changed);
    connect(s,&SettingsManager::changed,this,&LauncherService::errorChanged);
    connect(&m_watcher,&QFutureWatcher<QVariantList>::finished,this,[this]{m_apps=m_watcher.result(); emit changed();});
}
LauncherService::~LauncherService() {m_watcher.waitForFinished();}
QVariantList LauncherService::pinned() const {
    const auto pins=m_settings->pins();
    if(m_settings->hasPinSettings()) return pins;
    const QString windows=qEnvironmentVariable("WINDIR","C:/Windows");
    const bool ru=m_settings->language()=="ru";
    return {QVariantMap{{"name",ru?QStringLiteral("Проводник"):QStringLiteral("Explorer")},{"path",windows+"/explorer.exe"}},
            QVariantMap{{"name",ru?QStringLiteral("Блокнот"):QStringLiteral("Notepad")},{"path",windows+"/system32/notepad.exe"}}};
}
bool LauncherService::isPinned(const QString &path) const {
    for(const auto &p:pinned()) if(p.toMap()["path"].toString().compare(path,Qt::CaseInsensitive)==0) return true;
    return false;
}
void LauncherService::togglePin(const QString &path,const QString &name) {
    if(!QFileInfo::exists(path) && !WindowSystem::knownPackagedApplication(path)) return;
    auto pins=pinned(); bool removed=false;
    for(int i=0;i<pins.size();++i) if(pins[i].toMap()["path"].toString().compare(path,Qt::CaseInsensitive)==0) {pins.removeAt(i); removed=true; break;}
    if(!removed) pins.append(QVariantMap{{"name",name},{"path",path}});
    m_settings->setPins(pins);
}
void LauncherService::refresh() {
    if(m_watcher.isRunning()) return;
    QStringList roots=QStandardPaths::standardLocations(QStandardPaths::ApplicationsLocation);
    roots << qEnvironmentVariable("ProgramData")+"/Microsoft/Windows/Start Menu/Programs";
    m_watcher.setFuture(QtConcurrent::run(&LauncherService::scan,roots)); emit changed();
}
QVariantList LauncherService::scan(const QStringList &roots) {
    QVariantList result; QSet<QString> seen;
    for(const auto &root:roots) {
        QDirIterator it(root,{"*.lnk","*.exe"},QDir::Files,QDirIterator::Subdirectories);
        while(it.hasNext()) {
            const QString path=it.next(); const QString key=QDir::cleanPath(path).toLower();
            if(seen.contains(key)) continue;
            seen.insert(key);
            result.append(QVariantMap{{"path",path},{"name",QFileInfo(path).completeBaseName()}});
        }
    }
    for(const auto &v:WindowSystem::packagedApplications()) {
        const auto entry=v.toMap(); bool duplicate=false;
        for(const auto &existing:result) if(existing.toMap()["name"].toString().compare(entry["name"].toString(),Qt::CaseInsensitive)==0) {duplicate=true; break;}
        if(!duplicate) result.append(v);
    }
    std::sort(result.begin(),result.end(),[](const QVariant &a,const QVariant &b){
        return QString::localeAwareCompare(a.toMap()["name"].toString(),b.toMap()["name"].toString())<0;
    });
    return result;
}
bool LauncherService::launch(const QString &path) {
    if(path.startsWith("shell:AppsFolder\\")) {
        const bool ok=WindowSystem::launchPackagedApplication(path);
        m_error=ok?QString{}:QStringLiteral("Packaged application unavailable / Пакетное приложение недоступно"); emit errorChanged(); return ok;
    }
    QFileInfo file(path);
    if(!file.isAbsolute() || !file.isFile() || !QStringList{"exe","lnk"}.contains(file.suffix().toLower())) {
        m_error=QStringLiteral("Application path is missing or unsupported / Путь приложения отсутствует или не поддерживается"); emit errorChanged(); return false;
    }
#ifdef Q_OS_WIN
    const auto code=WindowSystem::launchFile(path);
    if(code<=32) {m_error=QStringLiteral("Windows could not launch this application (%1) / Windows не удалось запустить приложение (%1)").arg(code); emit errorChanged(); return false;}
    m_error.clear(); emit errorChanged(); return true;
#else
    m_error="Windows launcher unavailable"; emit errorChanged(); return false;
#endif
}

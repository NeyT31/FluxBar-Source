#include "RecoveryManager.h"
#include "WindowSystem.h"
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QUuid>
#include <shellapi.h>
RecoveryManager *RecoveryManager::s_guard=nullptr;
void CALLBACK RecoveryManager::visibilityEvent(HWINEVENTHOOK,DWORD event,HWND window,LONG object,LONG child,DWORD,DWORD) {
    auto guard=s_guard;if(!guard||!guard->m_active||object!=OBJID_WINDOW||child!=0) return;
    for(const auto &v:guard->m_records) if(v.toObject()["handle"].toString().toULongLong()==quintptr(window)) {
        const auto handle=quintptr(window);
        // A real HIDE confirms progress even during a continuous reveal burst.
        // Only a hide that never completes exhausts the failure deadline.
        if(event==EVENT_OBJECT_HIDE){if(guard->m_hideDeadlines.contains(handle))guard->m_hideDeadlines[handle]=QDeadlineTimer(1500);break;}
        if(!IsWindowVisible(window))break;
        if(!guard->m_hideDeadlines.contains(handle))guard->m_hideDeadlines.insert(handle,QDeadlineTimer(1500));
        guard->m_pendingHides.insert(handle);if(!guard->m_guardDispatch.isActive())guard->m_guardDispatch.start();break;
    }
}
void RecoveryManager::stopVisibilityGuard() {m_guardDispatch.stop();m_guardVerification.stop();m_pendingHides.clear();m_verifyHides.clear();m_hideDeadlines.clear();if(m_visibilityHook) {UnhookWinEvent(m_visibilityHook);m_visibilityHook=nullptr;}if(m_locationHook) {UnhookWinEvent(m_locationHook);m_locationHook=nullptr;}if(s_guard==this) s_guard=nullptr;}
RecoveryManager::RecoveryManager(QString journal,QObject *p):QObject(p),m_journal(std::move(journal)) {
    // Let Explorer finish the native show/move transaction before hiding again.
    // One bounded dispatch per event burst; no periodic visibility polling.
    m_guardDispatch.setSingleShot(true);m_guardDispatch.setInterval(16);
    m_guardVerification.setSingleShot(true);m_guardVerification.setInterval(80);
    connect(&m_guardDispatch,&QTimer::timeout,this,[this]{
        auto pending=std::exchange(m_pendingHides,{});if(!m_active)return;
        for(auto handle:pending){
            if((m_hideDeadlines.value(handle).hasExpired()&&WindowSystem::visible(handle))||!WindowSystem::hideReappeared(m_records,handle)){
                fail("Taskbar guard failed; restored / Ошибка защиты: панель восстановлена");return;
            }
            m_verifyHides.insert(handle);
        }
        if(!m_verifyHides.isEmpty())m_guardVerification.start();
    });
    connect(&m_guardVerification,&QTimer::timeout,this,[this]{
        if(!m_active)return;
        if(m_guardDispatch.isActive()||!m_pendingHides.isEmpty()){m_guardVerification.start();return;}
        auto pending=std::exchange(m_verifyHides,{});
        for(auto handle:pending){
            if(!WindowSystem::visible(handle)){m_hideDeadlines.remove(handle);continue;}
            if(m_hideDeadlines.value(handle).hasExpired()){
                fail("Taskbar remained visible; restored / Панель осталась видимой: выполнено восстановление");return;
            }
            // A remote shell transaction may still be in flight after one frame.
            // Retry this event episode only, within the original 1.5-second budget.
            m_pendingHides.insert(handle);
        }
        if(!m_pendingHides.isEmpty())m_guardDispatch.start();
    });
    m_poll.setInterval(50); connect(&m_poll,&QTimer::timeout,this,&RecoveryManager::poll);
    m_watchdog.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *a){a->flags|=CREATE_NO_WINDOW|CREATE_NEW_PROCESS_GROUP;});
    connect(&m_watchdog,&QProcess::finished,this,[this]{if(m_active||m_pending) {restore(); m_status="Watchdog stopped; Windows restored / Watchdog завершён, панель восстановлена"; emit changed();}});
    connect(&m_watchdog,&QProcess::errorOccurred,this,[this]{if(m_pending) fail("Watchdog failed / Ошибка запуска Watchdog");});
    connect(&m_check,&QProcess::finished,this,[this](int code,QProcess::ExitStatus exit){
        const bool requested=std::exchange(m_replaceAfterValidation,false);
        m_validated=exit==QProcess::NormalExit && code==0 && m_check.readAllStandardOutput().contains("RECOVERY_CHECKS_OK");
        m_status=m_validated?"Recovery checks passed (isolated windows) / Проверки восстановления пройдены (изолированные окна)":"Recovery checks failed / Проверки восстановления не пройдены";
        emit changed();
        if(requested&&m_validated&&!m_safe) emit replacementReady();
    });
    connect(&m_check,&QProcess::errorOccurred,this,[this]{m_replaceAfterValidation=false;m_status="Recovery test executable unavailable / Тест восстановления недоступен"; emit changed();});
}
RecoveryManager::~RecoveryManager() {
    // Let the watchdog finish its bounded Explorer-restart restoration before
    // QProcess destruction could otherwise terminate the recovery child.
    restore(); if(m_watchdog.state()!=QProcess::NotRunning) m_watchdog.waitForFinished(9000);
    if(m_check.state()!=QProcess::NotRunning) {m_check.kill(); m_check.waitForFinished(1000);}
    if(m_ready) CloseHandle(m_ready); if(m_restore) CloseHandle(m_restore);
}
bool RecoveryManager::restoreJournal(const QString &path) {
    QFile file(path); if(!file.exists()) return true; if(!file.open(QIODevice::ReadOnly)) return false;
    auto doc=QJsonDocument::fromJson(file.readAll()); file.close();
    if(!doc.isArray()) return false;
    const bool ok=WindowSystem::restoreCapturedStable(doc.array()); if(ok) QFile::remove(path); return ok;
}
void RecoveryManager::validate() {
    if(busy()||m_active) return;
    const auto dir=QCoreApplication::applicationDirPath();
    m_check.start(dir+"/FluxBarRecoveryCheck.exe",{dir+"/FluxBarRecoveryHost.exe",dir+"/FluxBarWatchdog.exe"});
    m_status="Testing recovery without hiding Windows / Проверка без скрытия панели Windows"; emit changed();
}
void RecoveryManager::requestReplacement() {
    if(m_safe||busy()||m_active)return;
    m_replaceAfterValidation=true;
    validate(); // Always run fresh checks; validation is never persisted.
}
void RecoveryManager::enableReplacement() {
    if(m_safe || !m_validated || busy() || m_active) return;
    auto records=WindowSystem::taskbars(); bool any=false;
    for(const auto &v:records) if(v.toObject()["visible"].toBool()) any=true;
    if(!any) {fail("No visible Windows taskbar / Видимая панель Windows не найдена"); return;}
    arm(records);
}
bool RecoveryManager::arm(const QJsonArray &records) {
    if(m_active||busy()||records.isEmpty()) return false;
    if(!restoreJournal(m_journal)) {fail("Previous recovery journal cannot be restored / Ошибка восстановления прошлого сеанса"); return false;}
    if(!QDir().mkpath(QFileInfo(m_journal).absolutePath())) return false;
    QSaveFile file(m_journal);
    const auto bytes=QJsonDocument(records).toJson(QJsonDocument::Compact);
    if(!file.open(QIODevice::WriteOnly)||file.write(bytes)!=bytes.size()||!file.commit()) {fail("Cannot save recovery journal / Невозможно сохранить журнал восстановления"); return false;}
    m_records=records;
    if(m_ready) CloseHandle(m_ready); if(m_restore) CloseHandle(m_restore);
    const QString token="Local\\FluxBar-"+QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_ready=CreateEventW(nullptr,TRUE,FALSE,reinterpret_cast<LPCWSTR>((token+"-ready").utf16()));
    m_restore=CreateEventW(nullptr,TRUE,FALSE,reinterpret_cast<LPCWSTR>((token+"-restore").utf16()));
    if(!m_ready||!m_restore) {fail("Cannot create recovery events / Ошибка событий восстановления"); return false;}
    m_pending=true; m_ticks=0;
    m_watchdog.start(QCoreApplication::applicationDirPath()+"/FluxBarWatchdog.exe",{QString::number(GetCurrentProcessId()),m_journal,token,"--recovery-protocol=3"});
    m_poll.start(); m_status="Arming Watchdog / Подготовка Watchdog"; emit changed(); return true;
}
void RecoveryManager::poll() {
    if(!m_pending) {m_poll.stop(); return;}
    if(++m_ticks>100) {fail("Watchdog handshake timeout / Watchdog не подтвердил готовность"); return;}
    if(WaitForSingleObject(m_ready,0)!=WAIT_OBJECT_0 || m_watchdog.state()!=QProcess::Running) return;
    m_pending=false; m_poll.stop();
    if(!WindowSystem::hideCaptured(m_records)) {fail("Hide failed; restored / Скрытие не удалось, выполнено восстановление"); return;}
    s_guard=this;m_visibilityHook=SetWinEventHook(EVENT_OBJECT_SHOW,EVENT_OBJECT_HIDE,nullptr,visibilityEvent,0,0,WINEVENT_OUTOFCONTEXT);
    // Explorer's auto-hide edge animation can move an already-visible HWND
    // without another SHOW. Observe that path too; never poll-hide the shell.
    m_locationHook=SetWinEventHook(EVENT_OBJECT_LOCATIONCHANGE,EVENT_OBJECT_LOCATIONCHANGE,nullptr,visibilityEvent,0,0,WINEVENT_OUTOFCONTEXT);
    if(!m_visibilityHook||!m_locationHook) {fail("Visibility guard unavailable; restored / Защита видимости недоступна: панель восстановлена");return;}
    m_active=true; m_status="Experimental replacement active / Экспериментальная замена включена"; emit changed();
}
void RecoveryManager::restore() {
    m_replaceAfterValidation=false;
    m_validated=false; // A late tray-preparation reply cannot re-enable a cancelled lease.
    stopVisibilityGuard();
    m_poll.stop(); m_pending=false;
    const bool ok=QFile::exists(m_journal)?restoreJournal(m_journal):WindowSystem::restoreCapturedStable(m_records);
    if(m_restore) SetEvent(m_restore);
    if(ok)m_records={};
    m_active=false; m_status=ok?"Windows taskbar restored / Панель Windows восстановлена":"Restore failed; use --restore-taskbar / Ошибка восстановления: --restore-taskbar";
    emit changed();
}
void RecoveryManager::fail(const QString &message) {restore(); m_status=message; emit changed();}
void RecoveryManager::checkExplorer() {
    if(!m_active) return;
    auto identities=[](const QJsonArray &records){QStringList ids; for(const auto &v:records) {auto r=v.toObject(); ids<<r["handle"].toString()+":"+r["pid"].toString()+":"+r["class"].toString();} ids.sort(); return ids;};
    auto now=WindowSystem::taskbars();
    // Shell flyouts/third-party taskbar integrations can change auto-hide without
    // replacing Explorer. Preserve the journaled original mode for exit, but do
    // not mistake that mode change for a new shell or fight it with a timer.
    if(identities(now)!=identities(m_records)) {restore(); m_validated=false; m_status="Explorer changed; replacement stopped / Explorer изменился: замена выключена"; emit changed();}
}

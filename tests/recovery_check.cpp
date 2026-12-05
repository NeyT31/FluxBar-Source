#include <QCoreApplication>
#include <QProcess>
#include <QTemporaryDir>
#include <QElapsedTimer>
#include <QThread>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <cstdio>
#include "platform/windows/WindowSystem.h"
#include "platform/windows/RecoveryManager.h"
static bool until(const std::function<bool()> &fn,int timeout=6000) {
    QElapsedTimer timer; timer.start(); while(timer.elapsed()<timeout) {QCoreApplication::processEvents(); if(fn()) return true; QThread::msleep(10);} return false;
}
int main(int argc,char **argv) {
    QCoreApplication app(argc,argv); auto a=app.arguments(); if(a.size()!=3) return 2;
    // The host finds the sibling watchdog; require this layout explicitly.
    if(!QFile::exists(a[2])) return 3;
    for(const QString mode:{"normal","crash","manual","watchdog-loss"}) {
        QTemporaryDir dir; const auto w=WindowSystem::createProbeWindow(); if(!w) return 4;
        QProcess host; const auto journal=dir.filePath("lease.json"),ready=dir.filePath("ready.json");
        host.start(a[1],{QString::number(w),journal,ready,mode});
        bool ok=until([&]{return QFile::exists(ready);}) && !WindowSystem::visible(w);
        if(ok && mode=="crash") {
            ShowWindow(HWND(w),SW_SHOWNOACTIVATE);
            // Hold the window owner's queue longer than the old 50 ms verdict.
            // Async hide must wait for this transaction instead of ending the lease.
            QThread::msleep(250);
            ok=until([&]{return !WindowSystem::visible(w);});
            std::fprintf(stderr,"GUARD_SHOW hidden=%d hostRunning=%d\n",int(ok),int(host.state()!=QProcess::NotRunning));
            // Repeat a native move/reveal, as used by an edge animation.
            SetWindowPos(HWND(w),nullptr,-29990,-29990,10,10,SWP_NOACTIVATE|SWP_NOZORDER|SWP_SHOWWINDOW);
            NotifyWinEvent(EVENT_OBJECT_LOCATIONCHANGE,HWND(w),OBJID_WINDOW,CHILDID_SELF);
            ok=ok&&until([&]{return !WindowSystem::visible(w);});
            std::fprintf(stderr,"GUARD_MOVE hidden=%d hostRunning=%d\n",int(!WindowSystem::visible(w)),int(host.state()!=QProcess::NotRunning));
            host.kill();
        }
        if(ok && mode=="watchdog-loss") {
            QFile f(ready); f.open(QIODevice::ReadOnly); auto pid=QJsonDocument::fromJson(f.readAll()).object()["pid"].toDouble();
            HANDLE p=OpenProcess(PROCESS_TERMINATE,FALSE,DWORD(pid)); if(p) {TerminateProcess(p,91); CloseHandle(p);} else ok=false;
        }
        ok=ok && until([&]{return host.state()==QProcess::NotRunning;}) && until([&]{return WindowSystem::visible(w) && !QFile::exists(journal);});
        if(!ok)std::fprintf(stderr,"RECOVERY_STATE host=%d exit=%d visible=%d journal=%d\n",int(host.state()),host.exitCode(),int(WindowSystem::visible(w)),int(QFile::exists(journal)));
        if(host.state()!=QProcess::NotRunning) {host.kill(); host.waitForFinished(2000);}
        if(!ok)std::fprintf(stderr,"HOST_LOG %s\n",host.readAllStandardError().constData());
        RecoveryManager::restoreJournal(journal); WindowSystem::destroyProbeWindow(w);
        if(!ok) {std::fprintf(stderr,"Recovery scenario failed: %s\n",qPrintable(mode)); return 5;}
        std::printf("Recovery scenario passed: %s\n",qPrintable(mode));
    }
    std::puts("RECOVERY_CHECKS_OK"); return 0;
}

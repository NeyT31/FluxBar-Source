#include <QCoreApplication>
#include <QFile>
#include <QJsonDocument>
#include <QElapsedTimer>
#include "WindowSystem.h"
#include <windows.h>
int main(int argc,char **argv) {
    QCoreApplication app(argc,argv); auto args=app.arguments();
    // Protocol 3 requires stable visibility/autohide verification before the
    // journal is removed. Old helpers must not acknowledge the new lease.
    if(args.size()!=5 || args[4]!="--recovery-protocol=3") return 2;
    HANDLE parent=OpenProcess(SYNCHRONIZE,FALSE,args[1].toULong());
    const auto journal=args[2], token=args[3];
    auto restore=[&]{QFile f(journal); if(!f.exists()) return true; if(!f.open(QIODevice::ReadOnly)) return false; auto d=QJsonDocument::fromJson(f.readAll()); f.close(); if(!d.isArray()) return false;
        const bool ok=WindowSystem::restoreCapturedStable(d.array());
        if(ok) QFile::remove(journal); return ok;};
    if(!parent) return restore()?0:3;
    HANDLE ready=OpenEventW(EVENT_MODIFY_STATE,FALSE,reinterpret_cast<LPCWSTR>((token+"-ready").utf16()));
    HANDLE request=OpenEventW(SYNCHRONIZE,FALSE,reinterpret_cast<LPCWSTR>((token+"-restore").utf16()));
    if(!ready||!request) {restore(); CloseHandle(parent); if(ready) CloseHandle(ready); if(request) CloseHandle(request); return 4;}
    // Open parent and validate the journal before acknowledging readiness.
    QFile check(journal); if(!check.open(QIODevice::ReadOnly) || !QJsonDocument::fromJson(check.readAll()).isArray()) {restore(); CloseHandle(parent); CloseHandle(ready); CloseHandle(request); return 5;} check.close();
    SetEvent(ready); HANDLE handles[]{parent,request};
    const auto result=WaitForMultipleObjects(2,handles,FALSE,INFINITE);
    const bool ok=restore(); CloseHandle(parent); CloseHandle(ready); CloseHandle(request);
    return result!=WAIT_FAILED && ok?0:6;
}

#include "NativeControlsSystem.h"
#include <QCoreApplication>
#include <QJsonDocument>
#include <QFile>
#include <cstdio>
#include <windows.h>

namespace {
DWORD WINAPI watchParent(void *parameter){
    const HANDLE parent=static_cast<HANDLE>(parameter);
    const DWORD result=WaitForSingleObject(parent,INFINITE);
    CloseHandle(parent);
    // This guard only terminates this dedicated helper, including when a
    // provider is stuck and cannot return to its stdin loop to observe EOF.
    TerminateProcess(GetCurrentProcess(),result==WAIT_OBJECT_0?0:ERROR_PROCESS_ABORTED);
    return 0;
}
bool guardParent(const QStringList &arguments){
    const int flag=arguments.indexOf("--parent-pid");bool valid=false;
    const auto pid=flag>=0?arguments.value(flag+1).toULongLong(&valid):0;
    if(!valid||pid==0||pid>MAXDWORD||pid==GetCurrentProcessId())return false;
    const HANDLE parent=OpenProcess(SYNCHRONIZE,FALSE,DWORD(pid));if(!parent)return false;
    if(WaitForSingleObject(parent,0)!=WAIT_TIMEOUT){CloseHandle(parent);return false;}
    const HANDLE thread=CreateThread(nullptr,0,watchParent,parent,0,nullptr);
    if(!thread){CloseHandle(parent);return false;}
    // Parent handle remains owned by the waiting thread. Windows closes it on
    // ordinary process exit; it is never closed underneath an active wait.
    CloseHandle(thread);return true;
}
}

int main(int argc,char **argv){
    QCoreApplication app(argc,argv);if(!guardParent(app.arguments()))return 7;QFile input,output;
    if(!input.open(stdin,QIODevice::ReadOnly)||!output.open(stdout,QIODevice::WriteOnly))return 2;
    for(;;){const auto line=input.readLine(131073);if(line.isEmpty())break;if(line.size()>131072||!line.endsWith('\n'))return 3;
        QJsonParseError error;const auto document=QJsonDocument::fromJson(line,&error);if(error.error!=QJsonParseError::NoError||!document.isObject())return 4;
        const auto result=NativeControlsSystem::execute(document.toVariant().toMap());
        const auto bytes=QJsonDocument::fromVariant(result).toJson(QJsonDocument::Compact);if(bytes.size()>2*1024*1024)return 5;
        if(output.write(bytes+'\n')<0||!output.flush())return 6;
    }return 0;
}

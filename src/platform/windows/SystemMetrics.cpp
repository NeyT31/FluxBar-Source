#include "SystemMetrics.h"
#include <QString>
#ifdef Q_OS_WIN
#include <windows.h>
#endif
namespace SystemMetrics {
std::optional<bool> recentlyInteractive() {
#ifdef Q_OS_WIN
    LASTINPUTINFO input{sizeof(input)};if(!GetLastInputInfo(&input))return {};
    if(DWORD(GetTickCount()-input.dwTime)>=60000)return false;
    HDESK desktop=OpenInputDesktop(0,FALSE,DESKTOP_READOBJECTS);if(!desktop)return false;
    wchar_t name[128]{};DWORD needed=0;const bool ok=GetUserObjectInformationW(desktop,UOI_NAME,name,sizeof(name),&needed)!=FALSE;CloseDesktop(desktop);
    return ok&&QString::fromWCharArray(name).compare("Default",Qt::CaseInsensitive)==0;
#else
    return {};
#endif
}
std::optional<CpuTimes> cpuTimes() {
#ifdef Q_OS_WIN
    FILETIME idle{},kernel{},user{};
    if (!GetSystemTimes(&idle,&kernel,&user)) return {};
    auto value=[](FILETIME t){return (quint64(t.dwHighDateTime)<<32)|t.dwLowDateTime;};
    return CpuTimes{value(idle),value(kernel),value(user)};
#else
    return {};
#endif
}
std::optional<Memory> memory() {
#ifdef Q_OS_WIN
    MEMORYSTATUSEX s{}; s.dwLength=sizeof(s);
    if(!GlobalMemoryStatusEx(&s)) return {};
    return Memory{s.ullTotalPhys-s.ullAvailPhys,s.ullTotalPhys};
#else
    return {};
#endif
}
std::optional<double> cpuPercent(CpuTimes a,CpuTimes b) {
    if(b.idle<a.idle || b.kernel<a.kernel || b.user<a.user) return {};
    const quint64 total=(b.kernel-a.kernel)+(b.user-a.user), idle=b.idle-a.idle;
    if(!total || idle>total) return {};
    return 100.0*double(total-idle)/double(total);
}
}

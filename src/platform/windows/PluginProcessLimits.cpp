#include "PluginProcessLimits.h"
#include <windows.h>
PluginProcessLimits::~PluginProcessLimits(){close();}
void PluginProcessLimits::close(){if(m_job){CloseHandle(reinterpret_cast<HANDLE>(m_job));m_job=0;}}
bool PluginProcessLimits::attach(qint64 pid){
    close();m_error.clear();HANDLE job=CreateJobObjectW(nullptr,nullptr);HANDLE process=OpenProcess(PROCESS_SET_QUOTA|PROCESS_TERMINATE,FALSE,DWORD(pid));
    bool ok=job&&process;
    JOBOBJECT_EXTENDED_LIMIT_INFORMATION limits{};limits.BasicLimitInformation.LimitFlags=JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE|JOB_OBJECT_LIMIT_ACTIVE_PROCESS|JOB_OBJECT_LIMIT_PROCESS_MEMORY;
    limits.BasicLimitInformation.ActiveProcessLimit=1;limits.ProcessMemoryLimit=128*1024*1024;
    if(ok)ok=SetInformationJobObject(job,JobObjectExtendedLimitInformation,&limits,sizeof(limits))!=FALSE;
    JOBOBJECT_CPU_RATE_CONTROL_INFORMATION cpu{};cpu.ControlFlags=JOB_OBJECT_CPU_RATE_CONTROL_ENABLE|JOB_OBJECT_CPU_RATE_CONTROL_HARD_CAP;cpu.CpuRate=1000;
    if(ok)ok=SetInformationJobObject(job,JobObjectCpuRateControlInformation,&cpu,sizeof(cpu))!=FALSE;
    if(ok)ok=AssignProcessToJobObject(job,process)!=FALSE;
    if(process)CloseHandle(process);
    if(!ok){m_error=QString("Plugin resource limits unavailable (%1)").arg(GetLastError());if(job)CloseHandle(job);return false;}
    m_job=reinterpret_cast<quintptr>(job);return true;
}

#include "HardwareMonitor.h"
HardwareMonitor::HardwareMonitor(QObject *p):QObject(p) {
    m_timer.setInterval(2000); m_timer.setTimerType(Qt::CoarseTimer);
    connect(&m_timer,&QTimer::timeout,this,&HardwareMonitor::sample);
}
void HardwareMonitor::configure(bool cpu,bool ram) {
    if(cpu==m_cpuEnabled && ram==m_ramEnabled) return;
    if(cpu!=m_cpuEnabled) {m_previous.reset(); m_cpuHistory.clear(); m_cpu=0; m_cpuState=cpu?"loading":"disabled";}
    if(ram!=m_ramEnabled) {m_ramHistory.clear(); m_used=0; m_total=0; m_ramState=ram?"loading":"disabled";}
    m_cpuEnabled=cpu; m_ramEnabled=ram;
    if(cpu||ram) {sample(); m_timer.start();} else m_timer.stop();
    emit changed();
}
void HardwareMonitor::sample() {
    if(m_cpuEnabled) {
        const auto current=SystemMetrics::cpuTimes();
        if(!current) {m_cpuState="unavailable"; m_previous.reset();}
        else {
            const auto usage=m_previous?SystemMetrics::cpuPercent(*m_previous,*current):std::optional<double>{};
            m_cpuState=usage?"ready":"loading";
            if(usage) {m_cpu=*usage; m_cpuHistory.append(m_cpu); if(m_cpuHistory.size()>90) m_cpuHistory.removeFirst();}
            m_previous=current;
        }
    }
    if(m_ramEnabled) {
        const auto memory=SystemMetrics::memory();
        m_ramState=memory?"ready":"unavailable";
        if(memory) {m_used=double(memory->used); m_total=double(memory->total); m_ramHistory.append(ramPercent()); if(m_ramHistory.size()>90) m_ramHistory.removeFirst();}
    }
    emit changed();
}

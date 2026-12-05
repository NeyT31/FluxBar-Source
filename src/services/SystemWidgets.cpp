#include "SystemWidgets.h"
#include "platform/windows/WindowSystem.h"
#include <QtConcurrent>
SystemWidgets::SystemWidgets(QObject *p):QObject(p),m_sampler(std::make_shared<SystemSampler>()) {
    m_timer.setInterval(2000); connect(&m_timer,&QTimer::timeout,this,&SystemWidgets::refresh);
    connect(&m_watcher,&QFutureWatcher<QVariantMap>::finished,this,[this]{
        auto result=m_watcher.result();
        if(m_sources==m_requested && m_selected==m_requestedInterface) {
            if(m_sources&SystemSampler::Gpu) m_gpu=result["gpu"].toMap();
            if(m_sources&SystemSampler::Network) m_network=result["network"].toMap();
            if(m_sources&SystemSampler::Battery) m_battery=result["battery"].toMap();
            if(m_sources&SystemSampler::Happ) m_happ=result["happ"].toMap();
            auto append=[](QVariantList &list,const QVariant &v){list.append(v.isValid()?v:QVariant(-1));if(list.size()>90)list.removeFirst();};
            if(m_sources&SystemSampler::Gpu)append(m_gpuHistory,m_gpu["usage"]);
            if(m_sources&SystemSampler::Network) {
                append(m_downloadHistory,m_network["receivedBps"]);append(m_uploadHistory,m_network["sentBps"]);
                QVariantMap histories;
                const auto views=m_network.value("byInterface").toMap();
                for(auto it=views.cbegin();it!=views.cend();++it) {
                    const auto previous=m_interfaceHistories.value(it.key()).toMap();
                    auto download=previous.value("download").toList(),upload=previous.value("upload").toList();
                    const auto view=it.value().toMap();
                    append(download,view.value("receivedBps"));append(upload,view.value("sentBps"));
                    histories.insert(it.key(),QVariantMap{{"download",download},{"upload",upload}});
                }
                // A disconnected adapter loses its graph; unrelated view selection does not.
                m_interfaceHistories=histories;
            }
            emit changed();
        } else refresh();
    });
}
SystemWidgets::~SystemWidgets() {m_timer.stop(); m_watcher.waitForFinished();}
QVariantMap SystemWidgets::networkFor(const QString &id) const {
    if(id.isEmpty() && !m_network.contains("byInterface")) return m_network;
    const auto selected=id.isEmpty()?m_network.value("automaticId").toString():id;
    const auto interfaces=m_network.value("byInterface").toMap();
    const auto found=interfaces.constFind(selected);
    if(found!=interfaces.cend()) {
        auto view=found->toMap();
        view.insert("interfaces",m_network.value("interfaces"));
        return view;
    }
    const auto state=m_network.value("state").toString();
    return {{"state",state!="unavailable" && m_network.contains("byInterface") ? "offline" : state},
        {"id",selected},{"receivedBps",-1},{"sentBps",-1},{"interfaces",m_network.value("interfaces")}};
}
void SystemWidgets::configure(int sources,const QString &selected) {
    if(sources==m_sources && selected==m_selected) return;
    if(!(sources&SystemSampler::Gpu))m_gpuHistory.clear();
    if(!(sources&SystemSampler::Network)||selected!=m_selected){m_downloadHistory.clear();m_uploadHistory.clear();}
    if(!(sources&SystemSampler::Network))m_interfaceHistories.clear();
    m_sources=sources; m_selected=selected;
    auto state=[&](int flag,QVariantMap &data){data={{"state",(sources&flag)?"loading":"disabled"}};};
    state(SystemSampler::Gpu,m_gpu); state(SystemSampler::Network,m_network); state(SystemSampler::Battery,m_battery); state(SystemSampler::Happ,m_happ);
    if(sources) m_timer.start(); else m_timer.stop();
    refresh(); emit changed();
}
void SystemWidgets::refresh() {
    if(m_watcher.isRunning()) return;
    m_requested=m_sources; m_requestedInterface=m_selected;
    auto sampler=m_sampler; const auto sources=m_sources; const auto selected=m_selected;
    m_watcher.setFuture(QtConcurrent::run([sampler,sources,selected]{return sampler->sample(sources,selected);}));
}
bool SystemWidgets::openHapp() {const auto path=SystemSampler::happExecutable(); return !path.isEmpty() && WindowSystem::launchFile(path)>32;}

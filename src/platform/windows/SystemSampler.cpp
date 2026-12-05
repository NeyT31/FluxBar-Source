#include <winsock2.h>
#include <ws2tcpip.h>
#include "SystemSampler.h"
#include <pdhmsg.h>
#include <QDir>
#include <QFileInfo>
#include <QStandardPaths>
#include <QRegularExpression>
#include <QSet>
#include <dxgi1_4.h>
#include <iphlpapi.h>
#include <netioapi.h>
#include <tlhelp32.h>
#include <algorithm>
#include <cmath>
#include <appmodel.h>
#include <vector>
namespace {
QVariantMap unavailable() {return {{"state","unavailable"}};}
QList<QPair<QString,double>> counter(PDH_HCOUNTER handle) {
    QList<QPair<QString,double>> result; if(!handle) return result;
    DWORD size=0,count=0;
    if(PdhGetFormattedCounterArrayW(handle,PDH_FMT_DOUBLE,&size,&count,nullptr)!=PDH_MORE_DATA || size>16*1024*1024) return result;
    std::vector<unsigned char> bytes(size);
    auto items=reinterpret_cast<PDH_FMT_COUNTERVALUE_ITEM_W *>(bytes.data());
    if(PdhGetFormattedCounterArrayW(handle,PDH_FMT_DOUBLE,&size,&count,items)!=ERROR_SUCCESS) return result;
    for(DWORD i=0;i<count;++i) if((items[i].FmtValue.CStatus==PDH_CSTATUS_VALID_DATA || items[i].FmtValue.CStatus==PDH_CSTATUS_NEW_DATA) && std::isfinite(items[i].FmtValue.doubleValue))
        result.append({QString::fromWCharArray(items[i].szName).toLower(),items[i].FmtValue.doubleValue});
    return result;
}
bool processAt(const QString &path) {
    if(path.isEmpty()) return false;
    HANDLE snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0); if(snapshot==INVALID_HANDLE_VALUE) return false;
    PROCESSENTRY32W entry{}; entry.dwSize=sizeof(entry); bool running=false;
    if(Process32FirstW(snapshot,&entry)) do {
        if(QString::fromWCharArray(entry.szExeFile).compare(QFileInfo(path).fileName(),Qt::CaseInsensitive)) continue;
        HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,entry.th32ProcessID); if(!process) continue;
        wchar_t buffer[32768]; DWORD count=32768;
        if(QueryFullProcessImageNameW(process,0,buffer,&count) && QDir::fromNativeSeparators(QString::fromWCharArray(buffer,int(count))).compare(QDir::fromNativeSeparators(path),Qt::CaseInsensitive)==0) running=true;
        CloseHandle(process);
    } while(!running && Process32NextW(snapshot,&entry));
    CloseHandle(snapshot); return running;
}
double nvidiaTemperature(const QString &adapter,unsigned vendor) {
    if(vendor!=0x10de) return -1;
    wchar_t system[32768]{}; GetSystemDirectoryW(system,32768);
    const auto path=QString::fromWCharArray(system)+"/nvml.dll"; if(!QFileInfo::exists(path)) return -1;
    HMODULE library=LoadLibraryExW(reinterpret_cast<LPCWSTR>(QDir::toNativeSeparators(path).utf16()),nullptr,LOAD_LIBRARY_SEARCH_SYSTEM32); if(!library) return -1;
    auto init=reinterpret_cast<int(*)()>(GetProcAddress(library,"nvmlInit_v2"));
    auto shutdown=reinterpret_cast<int(*)()>(GetProcAddress(library,"nvmlShutdown"));
    auto countFn=reinterpret_cast<int(*)(unsigned *)>(GetProcAddress(library,"nvmlDeviceGetCount_v2"));
    auto handleFn=reinterpret_cast<int(*)(unsigned,void **)>(GetProcAddress(library,"nvmlDeviceGetHandleByIndex_v2"));
    auto nameFn=reinterpret_cast<int(*)(void *,char *,unsigned)>(GetProcAddress(library,"nvmlDeviceGetName"));
    auto tempFn=reinterpret_cast<int(*)(void *,unsigned,unsigned *)>(GetProcAddress(library,"nvmlDeviceGetTemperature"));
    double result=-1;
    if(init && shutdown && countFn && handleFn && nameFn && tempFn && init()==0) {
        unsigned count=0,temperature=0; void *device=nullptr; char name[256]{};
        if(countFn(&count)==0 && count==1 && handleFn(0,&device)==0 && nameFn(device,name,256)==0 && adapter.compare(QString::fromUtf8(name),Qt::CaseInsensitive)==0 && tempFn(device,0,&temperature)==0 && temperature<=150) result=temperature;
        shutdown();
    }
    FreeLibrary(library); return result;
}
}
SystemSampler::~SystemSampler() {closeGpu();}
void SystemSampler::closeGpu() {if(m_query) PdhCloseQuery(m_query); m_query=nullptr; m_engines=nullptr; m_dedicated=nullptr; m_shared=nullptr; m_sampled=false; m_attempts=0; m_adapter.clear();}
double SystemSampler::bytesPerSecond(quint64 previous,quint64 current,double seconds) {return current>=previous && std::isfinite(seconds) && seconds>0 ? double(current-previous)/seconds : -1;}
QString SystemSampler::happExecutable() {const auto path=qEnvironmentVariable("ProgramFiles","C:/Program Files")+"/FlyFrogLLC/Happ/Happ.exe"; return QFileInfo::exists(path)?path:QString{};}
QString SystemSampler::codexExecutable() {
    auto executable=QStandardPaths::findExecutable("codex.exe"); if(!executable.isEmpty()) return executable;
    UINT32 count=0,length=0;
    if(GetPackagesByPackageFamily(L"OpenAI.Codex_2p2nqsd0c76g0",&count,nullptr,&length,nullptr)==ERROR_INSUFFICIENT_BUFFER && count<64 && length<1024*1024) {
        std::vector<PWSTR> names(count); std::vector<wchar_t> buffer(length);
        if(GetPackagesByPackageFamily(L"OpenAI.Codex_2p2nqsd0c76g0",&count,names.data(),&length,buffer.data())==ERROR_SUCCESS)
            for(UINT32 i=0;i<count;++i) {wchar_t root[32768]{}; UINT32 size=32768;
                if(GetPackagePathByFullName(names[i],&size,root)==ERROR_SUCCESS) {auto path=QString::fromWCharArray(root)+"/app/resources/codex.exe"; if(QFileInfo::exists(path)) return path;}
            }
    }
    QDir packages(qEnvironmentVariable("ProgramFiles","C:/Program Files")+"/WindowsApps");
    const auto entries=packages.entryList({"OpenAI.Codex_*_x64__*"},QDir::Dirs|QDir::NoDotAndDotDot,QDir::Name|QDir::Reversed);
    for(const auto &entry:entries) {auto path=packages.filePath(entry+"/app/resources/codex.exe"); if(QFileInfo::exists(path)) return path;}
    return {};
}
QVariantMap SystemSampler::gpu() {
    if(!m_query) {
        IDXGIFactory1 *factory=nullptr;
        if(SUCCEEDED(CreateDXGIFactory1(IID_PPV_ARGS(&factory)))) {
            IDXGIAdapter1 *adapter=nullptr;
            for(UINT index=0;SUCCEEDED(factory->EnumAdapters1(index,&adapter));++index) {
                DXGI_ADAPTER_DESC1 d{}; adapter->GetDesc1(&d); adapter->Release();
                if(d.Flags&DXGI_ADAPTER_FLAG_SOFTWARE) continue;
                m_adapter=QString::fromWCharArray(d.Description); m_vendor=d.VendorId;
                m_dedicatedTotal=d.DedicatedVideoMemory; m_sharedTotal=d.SharedSystemMemory;
                m_luid=QString("luid_0x%1_0x%2_").arg(quint32(d.AdapterLuid.HighPart),8,16,QChar('0')).arg(d.AdapterLuid.LowPart,8,16,QChar('0')); break;
            } factory->Release();
        }
        if(m_adapter.isEmpty()) return unavailable();
        if(PdhOpenQueryW(nullptr,0,&m_query)!=ERROR_SUCCESS) return unavailable();
        PdhAddEnglishCounterW(m_query,L"\\GPU Engine(*)\\Utilization Percentage",0,&m_engines);
        PdhAddEnglishCounterW(m_query,L"\\GPU Adapter Memory(*)\\Dedicated Usage",0,&m_dedicated);
        PdhAddEnglishCounterW(m_query,L"\\GPU Adapter Memory(*)\\Shared Usage",0,&m_shared);
    }
    ++m_attempts; const bool collected=PdhCollectQueryData(m_query)==ERROR_SUCCESS;
    QHash<QString,double> engines;
    if(collected && m_sampled) for(const auto &v:counter(m_engines)) if(v.first.contains(m_luid)) {
        const auto start=v.first.indexOf("luid_"); engines[v.first.mid(start)]+=v.second;
    }
    double usage=-1; for(auto value:engines) usage=qMax(usage,qBound(0.0,value,100.0));
    double dedicated=-1,shared=-1;
    if(collected) {
        for(const auto &v:counter(m_dedicated)) if(v.first.contains(m_luid)) dedicated=qMax(0.0,dedicated)+v.second;
        for(const auto &v:counter(m_shared)) if(v.first.contains(m_luid)) shared=qMax(0.0,shared)+v.second;
    }
    const QString state=usage>=0 || dedicated>=0 || shared>=0 ? "ready" : m_attempts>1?"unavailable":"loading"; m_sampled=collected;
    return {{"state",state},{"name",m_adapter},{"usage",usage},{"dedicatedUsed",dedicated},{"dedicatedTotal",double(m_dedicatedTotal)},
        {"sharedUsed",shared},{"sharedTotal",double(m_sharedTotal)},{"temperature",nvidiaTemperature(m_adapter,m_vendor)}};
}
QVariantMap SystemSampler::battery() {
    SYSTEM_POWER_STATUS s{}; if(!GetSystemPowerStatus(&s)) return unavailable();
    const bool present=s.BatteryFlag!=255 && !(s.BatteryFlag&128);
    return {{"state",s.BatteryFlag==255?"unavailable":present?"ready":"notPresent"},{"present",present},{"percent",present && s.BatteryLifePercent!=255?int(s.BatteryLifePercent):-1},
        {"charging",present && bool(s.BatteryFlag&8)},{"ac",s.ACLineStatus==255?-1:int(s.ACLineStatus)},
        {"seconds",s.BatteryLifeTime==DWORD(-1)?-1.0:double(s.BatteryLifeTime)}};
}
QVariantMap SystemSampler::sample(int sources,const QString &selectedInterface) {
    QVariantMap result;
    if(sources&Gpu) result["gpu"]=gpu(); else closeGpu();
    if(sources&Battery) result["battery"]=battery();
    if(!(sources&(Network|Happ))) {m_traffic.clear(); return result;}
    if(!m_clock.isValid()) m_clock.start(); const qint64 now=m_clock.elapsed();
    PMIB_IF_TABLE2 table=nullptr;
    if(GetIfTable2(&table)!=NO_ERROR) {
        m_traffic.clear();
        if(sources&Network) result["network"]=QVariantMap{{"state","unavailable"},{"interfaces",QVariantList{}},{"byInterface",QVariantMap{}},{"automaticId",QString{}}};
        if(sources&Happ) result["happ"]=unavailable(); return result;
    }
    NET_LUID route{}; MIB_IPFORWARD_TABLE2 *routes=nullptr; ULONG lowest=ULONG(-1);
    if(GetIpForwardTable2(AF_UNSPEC,&routes)==NO_ERROR) {
        for(ULONG i=0;i<routes->NumEntries;++i) {const auto &r=routes->Table[i]; if(r.DestinationPrefix.PrefixLength==0 && r.Metric<lowest) {lowest=r.Metric; route=r.InterfaceLuid;}}
        FreeMibTable(routes);
    }
    QVariantList interfaces; QVariantMap byInterface;
    QHash<quint64,Traffic> nextTraffic;
    const MIB_IF_ROW2 *active=nullptr,*automatic=nullptr; bool tunnel=false;
    for(ULONG i=0;i<table->NumEntries;++i) {
        const auto &row=table->Table[i]; const auto id=QString::number(row.InterfaceLuid.Value);
        if(row.Type==IF_TYPE_SOFTWARE_LOOPBACK || row.InterfaceAndOperStatusFlags.FilterInterface || row.InterfaceAndOperStatusFlags.EndPointInterface) continue;
        const auto name=QString::fromWCharArray(row.Alias);
        if(name.startsWith("happ",Qt::CaseInsensitive) && row.OperStatus==IfOperStatusUp) tunnel=true;
        if(row.OperStatus!=IfOperStatusUp) continue;
        interfaces.append(QVariantMap{{"id",id},{"name",name}});
        if(id==selectedInterface) active=&row;
        if(row.InterfaceLuid.Value==route.Value) automatic=&row;
        if(!automatic) automatic=&row;
        if(sources&Network) {
            double incoming=-1,outgoing=-1;
            const auto previous=m_traffic.constFind(row.InterfaceLuid.Value);
            if(previous!=m_traffic.cend()) {
                const double seconds=double(now-previous->time)/1000;
                incoming=bytesPerSecond(previous->received,row.InOctets,seconds);
                outgoing=bytesPerSecond(previous->sent,row.OutOctets,seconds);
            }
            nextTraffic.insert(row.InterfaceLuid.Value,Traffic{row.InOctets,row.OutOctets,now});
            byInterface.insert(id,QVariantMap{{"state",incoming>=0 && outgoing>=0?"ready":"loading"},
                {"receivedBps",incoming},{"sentBps",outgoing},{"name",name},{"id",id}});
        }
    }
    if(sources&Network) {
        if(selectedInterface.isEmpty()) active=automatic;
        auto network=active ? byInterface.value(QString::number(active->InterfaceLuid.Value)).toMap()
                            : QVariantMap{{"state","offline"},{"receivedBps",-1},{"sentBps",-1}};
        network.insert("interfaces",interfaces);
        network.insert("byInterface",byInterface);
        network.insert("automaticId",automatic?QString::number(automatic->InterfaceLuid.Value):QString{});
        result["network"]=network;
        // Keep every active adapter's baseline, independently of the selected view.
        // Replacing the map also removes disconnected adapters, so reconnects warm up.
        m_traffic=std::move(nextTraffic);
    } else m_traffic.clear();
    if(sources&Happ) {const auto path=happExecutable(); result["happ"]=QVariantMap{{"state",path.isEmpty()?"notInstalled":"unverified"},{"running",processAt(path)},{"tunnelUp",tunnel},{"controlAvailable",false},{"connectionVerified",false}};}
    FreeMibTable(table); return result;
}


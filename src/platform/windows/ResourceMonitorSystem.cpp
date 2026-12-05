#include "ResourceMonitorSystem.h"
#include <QDateTime>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QRegularExpression>
#include <QSet>
#include <windows.h>
#include <tlhelp32.h>
#include <psapi.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <shellapi.h>
#include <algorithm>
#include <cmath>

namespace {
quint64 ticks(FILETIME value){return (quint64(value.dwHighDateTime)<<32)|value.dwLowDateTime;}
QVariantMap unavailable(const QString &reason){return {{"state","unavailable"},{"reason",reason}};}
QString driveName(QString value){value=value.trimmed().toUpper();return QRegularExpression("^[A-Z]:[\\\\/]?$").match(value).hasMatch()?value.left(2):QString{};}
QString systemDrive(){wchar_t path[32768]{};return GetWindowsDirectoryW(path,32768)?QString::fromWCharArray(path).left(2).toUpper():QString{};}
QStringList csvFields(const QByteArray &line,bool *valid){
    QStringList fields;QByteArray value;bool quote=false;
    for(qsizetype i=0;i<line.size();++i){const auto c=line[i];if(c=='"'){if(quote&&i+1<line.size()&&line[i+1]=='"'){value+='"';++i;}else quote=!quote;}
        else if(c==','&&!quote){fields.append(QString::fromUtf8(value));value.clear();}else if(c!='\r')value+=c;}
    fields.append(QString::fromUtf8(value));*valid=!quote;return fields;
}
double pdhValue(PDH_HCOUNTER counter){PDH_FMT_COUNTERVALUE value{};return counter&&PdhGetFormattedCounterValue(counter,PDH_FMT_DOUBLE,nullptr,&value)==ERROR_SUCCESS
    &&(value.CStatus==PDH_CSTATUS_VALID_DATA||value.CStatus==PDH_CSTATUS_NEW_DATA)&&std::isfinite(value.doubleValue)&&value.doubleValue>=0?value.doubleValue:-1;}
}

struct ResourceMonitorSystem::State {
    struct Process{quint64 creation=0,cpu=0;};
    QHash<quint32,Process> processes;
    QElapsedTimer clock;
    qint64 processTime=-1;
    struct Disk {PDH_HCOUNTER read=nullptr,write=nullptr;};
    PDH_HQUERY query=nullptr;
    QHash<QString,Disk> disks;
    bool diskWarm=false;
    ~State(){if(query)PdhCloseQuery(query);}
    void clearDisks(){if(query)PdhCloseQuery(query);query=nullptr;disks.clear();diskWarm=false;}
};
ResourceMonitorSystem::ResourceMonitorSystem():m_state(std::make_unique<State>()){m_state->clock.start();}
ResourceMonitorSystem::~ResourceMonitorSystem()=default;

double ResourceMonitorSystem::processPercent(quint64 previousCreation,quint64 previousCpu,
    quint64 currentCreation,quint64 currentCpu,double milliseconds,int logicalProcessors){
    if(previousCreation!=currentCreation||currentCpu<previousCpu||!std::isfinite(milliseconds)||milliseconds<=0||logicalProcessors<=0)return -1;
    return qBound(0.0,double(currentCpu-previousCpu)/(milliseconds*10000.0*logicalProcessors)*100.0,100.0);
}

QVariantMap ResourceMonitorSystem::sample(const QVariantMap &request,const std::shared_ptr<std::atomic_bool> &cancel){
    QVariantMap result;
    auto stopped=[&]{return cancel&&cancel->load(std::memory_order_relaxed);};
    if(stopped())return result;
    const auto drives=request["drives"].toStringList();
    if(!request["storageEnabled"].toBool())m_state->clearDisks();
    else if(request["storageDue"].toBool()) {
        QStringList selected;
        for(const auto &value:drives){const auto name=value.isEmpty()?systemDrive():driveName(value);if(!name.isEmpty()&&!selected.contains(name))selected.append(name);}
        selected.sort();auto current=m_state->disks.keys();current.sort();
        if(selected!=current){
            m_state->clearDisks();
            if(PdhOpenQueryW(nullptr,0,&m_state->query)==ERROR_SUCCESS)for(const auto &drive:selected){
                State::Disk counters;
                const auto read=QStringLiteral("\\LogicalDisk(%1)\\Disk Read Bytes/sec").arg(drive).toStdWString();
                const auto write=QStringLiteral("\\LogicalDisk(%1)\\Disk Write Bytes/sec").arg(drive).toStdWString();
                PdhAddEnglishCounterW(m_state->query,read.c_str(),0,&counters.read);
                PdhAddEnglishCounterW(m_state->query,write.c_str(),0,&counters.write);
                m_state->disks.insert(drive,counters);
            }
        }
        const bool collected=m_state->query&&PdhCollectQueryData(m_state->query)==ERROR_SUCCESS;
        QVariantList rows;
        for(const auto &drive:selected){
            if(stopped())return {};
            const auto root=drive+"\\";const auto path=root.toStdWString();
            const auto type=GetDriveTypeW(path.c_str());
            if(type!=DRIVE_FIXED && type!=DRIVE_REMOVABLE){rows.append(QVariantMap{{"id",drive},{"state","unavailable"},{"reason","Only accessible local volumes are supported"}});continue;}
            ULARGE_INTEGER available{},total{},free{};
            if(!GetDiskFreeSpaceExW(path.c_str(),&available,&total,&free)||!total.QuadPart){rows.append(QVariantMap{{"id",drive},{"state","unavailable"},{"reason","Volume space is unavailable"}});continue;}
            const auto counters=m_state->disks.value(drive);
            const double read=collected&&m_state->diskWarm?pdhValue(counters.read):-1,write=collected&&m_state->diskWarm?pdhValue(counters.write):-1;
            rows.append(QVariantMap{{"id",drive},{"path",drive+"/"},{"state","ready"},
                {"totalBytes",double(total.QuadPart)},{"freeBytes",double(free.QuadPart)},{"availableBytes",double(available.QuadPart)},
                {"usedPercent",100.0*(1.0-double(available.QuadPart)/double(total.QuadPart))},
                {"readBps",read},{"writeBps",write},{"ioState",read>=0||write>=0?"ready":m_state->diskWarm?"unavailable":"loading"},
                {"temperature",-1},{"temperatureState","unavailable"}});
        }
        m_state->diskWarm=collected;
        result["storage"]=QVariantMap{{"state",rows.isEmpty()?"unavailable":"ready"},{"systemDrive",systemDrive()},{"drives",rows}};
    }
    if(stopped())return {};
    if(!request["processEnabled"].toBool()){m_state->processes.clear();m_state->processTime=-1;}
    else if(request["process"].toBool()) {
        const auto snapshot=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
        if(snapshot==INVALID_HANDLE_VALUE){m_state->processes.clear();result["process"]=unavailable("Windows process snapshot is unavailable");}
        else {
            const auto now=m_state->clock.elapsed();const auto elapsed=double(now-m_state->processTime);
            const int processors=int(GetActiveProcessorCount(ALL_PROCESSOR_GROUPS));
            QHash<quint32,State::Process> next;QVariantList rows;QStringList runningNames,runningPaths;int inaccessible=0,count=0;
            PROCESSENTRY32W entry{};entry.dwSize=sizeof(entry);
            const bool enumerated=Process32FirstW(snapshot,&entry)!=FALSE;
            if(enumerated)do {
                if(stopped()||++count>8192)break;
                if(!entry.th32ProcessID)continue;
                runningNames.append(QString::fromWCharArray(entry.szExeFile));
                const auto process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,entry.th32ProcessID);
                if(!process){++inaccessible;continue;}
                FILETIME created{},exited{},kernel{},user{};PROCESS_MEMORY_COUNTERS_EX memory{};memory.cb=sizeof(memory);
                const bool times=GetProcessTimes(process,&created,&exited,&kernel,&user)!=FALSE;
                const bool ram=GetProcessMemoryInfo(process,reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&memory),sizeof(memory))!=FALSE;
                wchar_t imagePath[32768]{};DWORD pathLength=32768;
                if(QueryFullProcessImageNameW(process,0,imagePath,&pathLength))runningPaths.append(QString::fromWCharArray(imagePath,int(pathLength)));
                CloseHandle(process);
                double cpu=-1;const auto pid=entry.th32ProcessID;
                if(times){const State::Process sample{ticks(created),ticks(kernel)+ticks(user)};
                    if(m_state->processTime>=0 && m_state->processes.contains(pid)){const auto previous=m_state->processes[pid];cpu=processPercent(previous.creation,previous.cpu,sample.creation,sample.cpu,elapsed,processors);}
                    next.insert(pid,sample);}
                if(!times&&!ram){++inaccessible;continue;}
                rows.append(QVariantMap{{"pid",qulonglong(pid)},{"name",QString::fromWCharArray(entry.szExeFile)},
                    {"cpu",cpu},{"cpuState",cpu>=0?"ready":times?"loading":"unavailable"},
                    {"ramBytes",ram?double(memory.WorkingSetSize):-1},{"privateBytes",ram?double(memory.PrivateUsage):-1}});
            }while(Process32NextW(snapshot,&entry));
            CloseHandle(snapshot);
            if(stopped())return {};
            m_state->processes=next;m_state->processTime=now;
            runningNames.removeDuplicates();runningPaths.removeDuplicates();
            std::sort(runningNames.begin(),runningNames.end());std::sort(runningPaths.begin(),runningPaths.end());
            result["process"]=QVariantMap{{"state",rows.isEmpty()?"unavailable":"ready"},{"rows",rows},
                {"runningNames",runningNames},{"runningPaths",runningPaths},{"metadataComplete",enumerated&&count<=8192},
                {"logicalProcessors",processors},{"inaccessible",inaccessible},{"partial",inaccessible>0||count>8192}};
        }
    }
    if(stopped())return {};
    QVariantMap captures;
    for(const auto &path:request["fpsFiles"].toStringList()){
        if(stopped())return {};
        const QFileInfo info(path);
        if(!info.isAbsolute()||path.startsWith("\\\\")||path.startsWith("//")||info.suffix().compare("csv",Qt::CaseInsensitive)||!info.isFile()){
            captures[path]=unavailable("Choose a local PresentMon CSV capture");continue;}
        QFile file(path);
        if(!file.open(QIODevice::ReadOnly)){captures[path]=unavailable("CSV capture cannot be opened");continue;}
        const auto header=file.readLine(65536);
        if(!header.endsWith('\n')){captures[path]=unavailable("CSV header is missing or too large");continue;}
        constexpr qint64 tailLimit=1024*1024;
        QByteArray payload;
        if(file.size()>tailLimit+header.size()){file.seek(file.size()-tailLimit);file.readLine();payload=header+file.read(tailLimit);}
        else payload=header+file.read(tailLimit);
        auto capture=parsePresentMon(payload);
        capture["capturedAt"]=info.lastModified().toUTC().toString(Qt::ISODate);
        capture["captureAgeSeconds"]=info.lastModified().secsTo(QDateTime::currentDateTime());
        if(capture["state"]=="ready" && (capture["captureAgeSeconds"].toLongLong()>10 || capture["captureAgeSeconds"].toLongLong() < -60))capture["state"]="stale";
        captures[path]=capture;
    }
    if(!captures.isEmpty())result["fps"]=QVariantMap{{"state","ready"},{"files",captures}};
    return result;
}

QVariantMap ResourceMonitorSystem::parsePresentMon(const QByteArray &csv){
    if(csv.size()>2*1024*1024)return unavailable("CSV sample exceeds the bounded import size");
    const auto lines=csv.split('\n');if(lines.size()<2)return unavailable("CSV capture has no complete frames");
    auto header=lines.first();if(header.startsWith("\xEF\xBB\xBF"))header.remove(0,3);
    bool valid=false;const auto columns=csvFields(header,&valid);
    const int pidColumn=columns.indexOf("ProcessID"),swapColumn=columns.indexOf("SwapChainAddress"),nameColumn=columns.indexOf("Application");
    int intervalColumn=columns.indexOf("MsBetweenPresents"),timeColumn=columns.indexOf("TimeInMs");double timeScale=1;
    QString profile="PresentMon 2.x";
    if(intervalColumn<0){intervalColumn=columns.indexOf("msBetweenPresents");timeColumn=columns.indexOf("TimeInSeconds");timeScale=1000;profile="PresentMon 1.x";}
    if(intervalColumn<0){intervalColumn=columns.indexOf("FrameTime");timeColumn=columns.indexOf("CPUStartTime");profile="PresentMon 2.x frame time";}
    if(!valid||pidColumn<0||swapColumn<0||intervalColumn<0||timeColumn<0||nameColumn<0)return unavailable("Unsupported PresentMon CSV header; use documented millisecond or second metrics");
    struct Stream{quint64 pid=0;QString name,swap;double total=0,last=-1;int count=0;};
    QHash<QString,Stream> streams;double latest=-1;int accepted=0;
    for(qsizetype line=1;line<lines.size() && line<20000;++line){
        // Last unterminated line may be a writer's partial record.
        if(line==lines.size()-1&&!csv.endsWith('\n'))break;
        if(lines[line].isEmpty())continue;
        const auto fields=csvFields(lines[line],&valid);if(!valid||fields.size()!=columns.size())continue;
        bool pidOk=false,intervalOk=false,timeOk=false;const auto pid=fields[pidColumn].toULongLong(&pidOk);
        const double interval=fields[intervalColumn].toDouble(&intervalOk),time=fields[timeColumn].toDouble(&timeOk)*timeScale;
        const auto swap=fields[swapColumn].trimmed();
        if(!pidOk||!pid||pid>2147483647||!intervalOk||!std::isfinite(interval)||interval<=0||interval>10000
           ||!timeOk||!std::isfinite(time)||time<0||swap.isEmpty())continue;
        const auto key=QString::number(pid)+":"+swap;if(!streams.contains(key)&&streams.size()>=256)continue;
        auto &stream=streams[key];stream.pid=pid;stream.name=fields[nameColumn].left(260);stream.swap=swap.left(100);
        if(stream.last>=0&&time<=stream.last)continue;
        stream.total+=interval;stream.last=time;++stream.count;++accepted;latest=qMax(latest,time);
    }
    QVariantList rows;
    for(const auto &stream:streams)if(stream.count>=2&&stream.total>0)rows.append(QVariantMap{
        {"pid",qulonglong(stream.pid)},{"name",stream.name},{"swapChain",stream.swap},{"frames",stream.count},
        {"frameTimeMs",stream.total/stream.count},{"fps",1000.0*stream.count/stream.total},
        {"staleStream",latest-stream.last>10000},{"metric","presented"}});
    return {{"state",rows.isEmpty()?"unavailable":"ready"},{"streams",rows},{"framesRead",accepted},
        {"provider","PresentMon CSV"},{"profile",profile},{"capture",true},
        {"reason",rows.isEmpty()?"Not enough valid frames in the selected capture":""}};
}

bool ResourceMonitorSystem::openTaskManager(){wchar_t system[32768]{};if(!GetSystemDirectoryW(system,32768))return false;
    const auto path=(QString::fromWCharArray(system)+"\\Taskmgr.exe").toStdWString();
    return reinterpret_cast<qintptr>(ShellExecuteW(nullptr,L"open",path.c_str(),nullptr,nullptr,SW_SHOWNORMAL))>32;
}

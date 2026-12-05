#include "NativeControlsSystem.h"
#include <windows.h>
#include <mmdeviceapi.h>
#include <endpointvolume.h>
#include <audiopolicy.h>
#include <functiondiscoverykeys_devpkey.h>
#include <powrprof.h>
#include <highlevelmonitorconfigurationapi.h>
#include <physicalmonitorenumerationapi.h>
#include <wbemidl.h>
#include <wrl/client.h>
#include <QVariantList>
#include <QUuid>
#include <cmath>
#include <cwchar>

using Microsoft::WRL::ComPtr;
namespace {
struct Apartment {HRESULT hr=CoInitializeEx(nullptr,COINIT_MULTITHREADED);~Apartment(){if(SUCCEEDED(hr))CoUninitialize();}};
struct Bstr {BSTR value;explicit Bstr(const QString&s):value(SysAllocString(reinterpret_cast<const OLECHAR *>(s.utf16()))){}~Bstr(){SysFreeString(value);}operator BSTR()const{return value;}};
QString wide(const wchar_t *s){return s?QString::fromWCharArray(s,int(wcsnlen_s(s,4096))):QString{};}
QVariantMap unavailable(){return {{"state","unavailable"}};}
bool percentage(const QVariant &v){bool ok=false;const double n=v.toDouble(&ok);return ok&&std::isfinite(n)&&n>=0&&n<=100;}
QString deviceId(IMMDevice *d){LPWSTR id=nullptr;if(FAILED(d->GetId(&id)))return {};const auto result=wide(id);CoTaskMemFree(id);return result;}
QString friendly(IMMDevice *device){ComPtr<IPropertyStore> store;PROPVARIANT value;PropVariantInit(&value);QString result;
    if(SUCCEEDED(device->OpenPropertyStore(STGM_READ,&store))&&SUCCEEDED(store->GetValue(PKEY_Device_FriendlyName,&value))&&value.vt==VT_LPWSTR)result=wide(value.pwszVal);PropVariantClear(&value);return result;}
ComPtr<IMMDeviceEnumerator> enumerator(){ComPtr<IMMDeviceEnumerator> result;CoCreateInstance(__uuidof(MMDeviceEnumerator),nullptr,CLSCTX_ALL,IID_PPV_ARGS(&result));return result;}
QVariantMap endpoint(IMMDevice *device,bool meter){
    QVariantMap result{{"id",deviceId(device)},{"name",friendly(device)},{"state","ready"},{"canVolume",false},{"volume",-1},{"peak",-1}};
    ComPtr<IAudioEndpointVolume> volume;float level=0;BOOL muted=FALSE;
    if(SUCCEEDED(device->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_ALL,nullptr,&volume))&&SUCCEEDED(volume->GetMasterVolumeLevelScalar(&level))&&SUCCEEDED(volume->GetMute(&muted))){result["volume"]=level*100.0;result["muted"]=bool(muted);result["canVolume"]=true;}
    if(meter){ComPtr<IAudioMeterInformation> peak;float value=0;if(SUCCEEDED(device->Activate(__uuidof(IAudioMeterInformation),CLSCTX_ALL,nullptr,&peak))&&SUCCEEDED(peak->GetPeakValue(&value)))result["peak"]=double(value);}
    return result;
}
QVariantList sessions(IMMDevice *device){
    QVariantList result;ComPtr<IAudioSessionManager2> manager;ComPtr<IAudioSessionEnumerator> list;
    if(FAILED(device->Activate(__uuidof(IAudioSessionManager2),CLSCTX_ALL,nullptr,&manager))||FAILED(manager->GetSessionEnumerator(&list)))return result;
    int count=0;if(FAILED(list->GetCount(&count)))return result;
    for(int i=0;i<qMin(64,count);++i){ComPtr<IAudioSessionControl> control;ComPtr<IAudioSessionControl2> info;ComPtr<ISimpleAudioVolume> volume;
        if(FAILED(list->GetSession(i,&control))||FAILED(control.As(&info))||FAILED(control.As(&volume)))continue;
        AudioSessionState sessionState;if(FAILED(control->GetState(&sessionState))||sessionState==AudioSessionStateExpired)continue;
        LPWSTR id=nullptr,name=nullptr;float level=0;BOOL muted=FALSE;DWORD pid=0;
        if(FAILED(info->GetSessionInstanceIdentifier(&id)))continue;control->GetDisplayName(&name);info->GetProcessId(&pid);
        QString label=wide(name);if(label.isEmpty())label=pid?QString("PID %1").arg(pid):QStringLiteral("Windows");
        if(SUCCEEDED(volume->GetMasterVolume(&level))&&SUCCEEDED(volume->GetMute(&muted)))result.append(QVariantMap{{"id",wide(id)},{"name",label},{"endpoint",deviceId(device)},{"volume",level*100.0},{"muted",bool(muted)},{"pid",quint64(pid)}});
        CoTaskMemFree(id);CoTaskMemFree(name);
    }return result;
}
QVariantMap audio(bool meter){
    auto devices=enumerator();if(!devices)return unavailable();QVariantMap result{{"state","ready"}};QVariantList allSessions;
    for(const auto direction:{eRender,eCapture}){const QString key=direction==eRender?"output":"input";ComPtr<IMMDevice> primary;
        if(SUCCEEDED(devices->GetDefaultAudioEndpoint(direction,eMultimedia,&primary)))result[key+"Default"]=deviceId(primary.Get());
        ComPtr<IMMDeviceCollection> collection;QVariantList rows;UINT count=0;
        if(SUCCEEDED(devices->EnumAudioEndpoints(direction,DEVICE_STATE_ACTIVE,&collection))&&SUCCEEDED(collection->GetCount(&count)))for(UINT i=0;i<qMin(32u,count);++i){ComPtr<IMMDevice> d;if(SUCCEEDED(collection->Item(i,&d))){rows.append(endpoint(d.Get(),meter&&direction==eCapture));if(direction==eRender){const auto list=sessions(d.Get());for(const auto &s:list)if(allSessions.size()<128)allSessions.append(s);}}}
        result[key+"s"]=rows;
    }result["sessions"]=allSessions;if(result["outputs"].toList().isEmpty()&&result["inputs"].toList().isEmpty())result["state"]="unavailable";return result;
}
bool audioCommand(const QVariantMap &r){
    auto devices=enumerator();if(!devices)return false;const auto id=r["endpoint"].toString();if(id.isEmpty()||id.size()>4096)return false;ComPtr<IMMDevice> device;
    if(FAILED(devices->GetDevice(reinterpret_cast<const wchar_t *>(id.utf16()),&device)))return false;DWORD state=0;if(FAILED(device->GetState(&state))||state!=DEVICE_STATE_ACTIVE)return false;
    const auto action=r["action"].toString();
    if(action=="volume"||action=="mute"){
        ComPtr<IAudioEndpointVolume> volume;if(FAILED(device->Activate(__uuidof(IAudioEndpointVolume),CLSCTX_ALL,nullptr,&volume)))return false;
        return action=="volume"?percentage(r["value"])&&SUCCEEDED(volume->SetMasterVolumeLevelScalar(float(r["value"].toDouble()/100),nullptr)):SUCCEEDED(volume->SetMute(r["value"].toBool(),nullptr));
    }
    ComPtr<IAudioSessionManager2> manager;ComPtr<IAudioSessionEnumerator> list;int count=0;
    if(FAILED(device->Activate(__uuidof(IAudioSessionManager2),CLSCTX_ALL,nullptr,&manager))||FAILED(manager->GetSessionEnumerator(&list))||FAILED(list->GetCount(&count)))return false;
    for(int i=0;i<qMin(64,count);++i){ComPtr<IAudioSessionControl> control;ComPtr<IAudioSessionControl2> info;ComPtr<ISimpleAudioVolume> volume;LPWSTR value=nullptr;
        if(FAILED(list->GetSession(i,&control))||FAILED(control.As(&info))||FAILED(control.As(&volume))||FAILED(info->GetSessionInstanceIdentifier(&value)))continue;
        const bool match=wide(value)==r["session"].toString();CoTaskMemFree(value);if(!match)continue;
        AudioSessionState sessionState;if(FAILED(control->GetState(&sessionState))||sessionState==AudioSessionStateExpired)return false;
        if(action=="sessionVolume")return percentage(r["value"])&&SUCCEEDED(volume->SetMasterVolume(float(r["value"].toDouble()/100),nullptr));
        if(action=="sessionMute")return SUCCEEDED(volume->SetMute(r["value"].toBool(),nullptr));
    }return false;
}
QVariantMap power(){
    QVariantList rows;GUID *active=nullptr;QString current;if(PowerGetActiveScheme(nullptr,&active)==ERROR_SUCCESS&&active){current=QUuid(*active).toString();LocalFree(active);}
    for(ULONG i=0;i<128;++i){GUID guid;DWORD length=sizeof guid;if(PowerEnumerate(nullptr,nullptr,nullptr,ACCESS_SCHEME,i,reinterpret_cast<UCHAR *>(&guid),&length)!=ERROR_SUCCESS)break;
        DWORD size=0;QString name;const auto status=PowerReadFriendlyName(nullptr,&guid,nullptr,nullptr,nullptr,&size);if((status==ERROR_SUCCESS||status==ERROR_MORE_DATA)&&size>0&&size<=65536){QByteArray bytes(int(size),0);if(PowerReadFriendlyName(nullptr,&guid,nullptr,nullptr,reinterpret_cast<UCHAR *>(bytes.data()),&size)==ERROR_SUCCESS)name=wide(reinterpret_cast<const wchar_t *>(bytes.constData()));}
        const auto id=QUuid(guid).toString();rows.append(QVariantMap{{"id",id},{"name",name.isEmpty()?id:name}});
    }return {{"state",current.isEmpty()?"unavailable":"ready"},{"activeId",current},{"schemes",rows}};
}
struct Wmi {
    ComPtr<IWbemLocator> locator;ComPtr<IWbemServices> service;
    Wmi(){if(FAILED(CoCreateInstance(CLSID_WbemLocator,nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&locator))))return;
        if(FAILED(locator->ConnectServer(Bstr("ROOT\\WMI"),nullptr,nullptr,nullptr,0,nullptr,nullptr,&service))){service.Reset();return;}
        CoSetProxyBlanket(service.Get(),RPC_C_AUTHN_WINNT,RPC_C_AUTHZ_NONE,nullptr,RPC_C_AUTHN_LEVEL_CALL,RPC_C_IMP_LEVEL_IMPERSONATE,nullptr,EOAC_NONE);}
    QList<ComPtr<IWbemClassObject>> query(const QString &name){QList<ComPtr<IWbemClassObject>> rows;if(!service)return rows;ComPtr<IEnumWbemClassObject> list;
        if(FAILED(service->ExecQuery(Bstr("WQL"),Bstr("SELECT * FROM "+name),WBEM_FLAG_FORWARD_ONLY|WBEM_FLAG_RETURN_IMMEDIATELY,nullptr,&list)))return rows;
        for(int i=0;i<16;++i){ComPtr<IWbemClassObject> row;ULONG returned=0;const auto hr=list->Next(200,1,row.GetAddressOf(),&returned);if(FAILED(hr)||!returned)break;rows.append(row);}return rows;}
};
QVariant value(IWbemClassObject *row,const wchar_t *key){VARIANT v;VariantInit(&v);QVariant result;if(SUCCEEDED(row->Get(key,0,&v,nullptr,nullptr))){if(v.vt==VT_BSTR)result=wide(v.bstrVal);else if(v.vt==VT_UI1)result=int(v.bVal);else if(v.vt==VT_I4)result=qint64(v.lVal);else if(v.vt==VT_UI4)result=quint64(v.ulVal);else if(v.vt==VT_BOOL)result=v.boolVal!=VARIANT_FALSE;}VariantClear(&v);return result;}
QVariantList wmiDisplays(){Wmi wmi;QVariantList rows;for(const auto &r:wmi.query("WmiMonitorBrightness")){if(!value(r.Get(),L"Active").toBool())continue;const auto id=value(r.Get(),L"InstanceName").toString();const auto n=value(r.Get(),L"CurrentBrightness");if(id.isEmpty()||!n.isValid())continue;
        rows.append(QVariantMap{{"id","wmi:"+id},{"name",id},{"state","ready"},{"brightness",n},{"canSet",true},{"method","WMI"}});}return rows;}
bool wmiSet(const QString &id,int brightness){Wmi wmi;if(!wmi.service)return false;for(const auto &row:wmi.query("WmiMonitorBrightnessMethods")){
        if(value(row.Get(),L"InstanceName").toString()!=id||!value(row.Get(),L"Active").toBool())continue;
        ComPtr<IWbemClassObject> cls,definition,input,output;if(FAILED(wmi.service->GetObject(Bstr("WmiMonitorBrightnessMethods"),0,nullptr,&cls,nullptr))||FAILED(cls->GetMethod(L"WmiSetBrightness",0,&definition,nullptr))||FAILED(definition->SpawnInstance(0,&input)))return false;
        VARIANT v;VariantInit(&v);v.vt=VT_UI1;v.bVal=BYTE(brightness);if(FAILED(input->Put(L"Brightness",0,&v,0)))return false;v.vt=VT_I4;v.lVal=0;if(FAILED(input->Put(L"Timeout",0,&v,0)))return false;
        if(FAILED(wmi.service->ExecMethod(Bstr(value(row.Get(),L"__PATH").toString()),Bstr("WmiSetBrightness"),0,nullptr,input.Get(),&output,nullptr))||!output)return false;const auto status=value(output.Get(),L"ReturnValue");return status.isValid()&&status.toUInt()==0;
    }return false;}
struct Displays {QVariantList rows;QString target;int wanted=-1;bool applied=false;};
BOOL CALLBACK displayCallback(HMONITOR monitor,HDC,LPRECT,LPARAM data){auto &out=*reinterpret_cast<Displays *>(data);if(out.rows.size()>=16)return FALSE;MONITORINFOEXW info{};info.cbSize=sizeof info;if(!GetMonitorInfoW(monitor,&info))return TRUE;
    DWORD count=0;if(!GetNumberOfPhysicalMonitorsFromHMONITOR(monitor,&count)||count==0||count>16)return TRUE;QList<PHYSICAL_MONITOR> physical;physical.resize(count);
    if(!GetPhysicalMonitorsFromHMONITOR(monitor,count,physical.data()))return TRUE;
    for(DWORD i=0;i<count;++i){const auto id="ddc:"+wide(info.szDevice)+":"+QString::number(i);DWORD min=0,current=0,max=0,caps=0,temperatures=0;const auto handle=physical[int(i)].hPhysicalMonitor;
        if(!out.target.isEmpty()&&out.target!=id)continue;
        const bool supported=GetMonitorCapabilities(handle,&caps,&temperatures)&&(caps&MC_CAPS_BRIGHTNESS)&&GetMonitorBrightness(handle,&min,&current,&max)&&max>min;
        QVariantMap row{{"id",id},{"name",wide(physical[int(i)].szPhysicalMonitorDescription)},{"state",supported?"ready":"unavailable"},{"canSet",supported},{"brightness",supported?(current-min)*100.0/(max-min):-1},{"method","DDC/CI"}};
        if(supported&&out.target==id&&out.wanted>=0){out.applied=SetMonitorBrightness(handle,min+DWORD(std::lround((max-min)*out.wanted/100.0)));}
        out.rows.append(row);
        if(!out.target.isEmpty())break;
    }DestroyPhysicalMonitors(count,physical.data());return out.target.isEmpty()||out.rows.isEmpty()?TRUE:FALSE;
}
QVariantMap display(){auto rows=wmiDisplays();Displays d;EnumDisplayMonitors(nullptr,nullptr,displayCallback,reinterpret_cast<LPARAM>(&d));for(const auto &r:d.rows)rows.append(r);
    QString primary;for(const auto &v:rows)if(v.toMap()["state"]=="ready"){primary=v.toMap()["id"].toString();break;}if(primary.isEmpty()&&!rows.isEmpty())primary=rows.first().toMap()["id"].toString();
    return {{"state",rows.isEmpty()?"unavailable":"ready"},{"defaultId",primary},{"monitors",rows}};
}
}
QVariantMap NativeControlsSystem::execute(const QVariantMap &r){
    Apartment apartment;if(FAILED(apartment.hr))return {{"success",false}};
    if(r["op"]=="read"){QVariantMap result;if(r.value("audio").toBool())result["audio"]=audio(r.value("meter").toBool());if(r.value("power").toBool())result["power"]=power();if(r.value("display").toBool())result["display"]=display();return result;}
    if(r["op"]!="command")return {{"success",false}};const auto action=r["action"].toString();bool success=false;
    if(action=="volume"||action=="mute"||action=="sessionVolume"||action=="sessionMute")success=audioCommand(r);
    else if(action=="scheme"){const QUuid id(r["scheme"].toString());if(!id.isNull()){const GUID guid=id;success=PowerSetActiveScheme(nullptr,&guid)==ERROR_SUCCESS;}}
    else if(action=="brightness"&&percentage(r["value"])){
        const auto id=r["monitor"].toString();const int brightness=qRound(r["value"].toDouble());if(id.startsWith("wmi:"))success=wmiSet(id.mid(4),brightness);
        else if(id.startsWith("ddc:")){Displays d;d.target=id;d.wanted=brightness;EnumDisplayMonitors(nullptr,nullptr,displayCallback,reinterpret_cast<LPARAM>(&d));success=d.applied;}
    }return {{"success",success}};
}

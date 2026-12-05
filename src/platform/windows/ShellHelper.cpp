#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QFile>
#include <windows.h>
#include <dwmapi.h>
#include <UIAutomation.h>
#include <wrl/client.h>
using Microsoft::WRL::ComPtr;
namespace {
QString stringProperty(IUIAutomationElement *element,PROPERTYID id) {
    VARIANT value{};VariantInit(&value);QString result;
    if(SUCCEEDED(element->GetCurrentPropertyValue(id,&value))&&value.vt==VT_BSTR)result=QString::fromWCharArray(value.bstrVal);
    VariantClear(&value);return result;
}
bool overflowVisible(){HWND window=FindWindowW(L"TopLevelWindowForOverflowXamlIsland",nullptr);DWORD cloaked=0;return window&&IsWindowVisible(window)&&SUCCEEDED(DwmGetWindowAttribute(window,DWMWA_CLOAKED,&cloaked,sizeof(cloaked)))&&!cloaked;}
class TrayBridge {
public:
    ComPtr<IUIAutomation> automation;
    ComPtr<IUIAutomationElement> element;
    ComPtr<IUIAutomationInvokePattern> action;
    HWND taskbar=nullptr;DWORD pid=0;QJsonArray diagnostic;
    TrayBridge(){if(SUCCEEDED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,IID_PPV_ARGS(&automation)))){ComPtr<IUIAutomation2> timeouts;if(SUCCEEDED(automation.As(&timeouts))){timeouts->put_ConnectionTimeout(1000);timeouts->put_TransactionTimeout(1500);}}}
    bool refresh(bool inspect=false){
        element.Reset();action.Reset();diagnostic={};taskbar=FindWindowW(L"Shell_TrayWnd",nullptr);pid=0;
        if(!automation||!taskbar)return false;GetWindowThreadProcessId(taskbar,&pid);
        ComPtr<IUIAutomationElement> root;if(FAILED(automation->ElementFromHandle(taskbar,&root)))return false;
        VARIANT type{};type.vt=VT_I4;type.lVal=UIA_ButtonControlTypeId;ComPtr<IUIAutomationCondition> condition;
        automation->CreatePropertyCondition(UIA_ControlTypePropertyId,type,&condition);ComPtr<IUIAutomationElementArray> entries;
        if(!condition||FAILED(root->FindAll(TreeScope_Descendants,condition.Get(),&entries)))return false;
        int count=0;entries->get_Length(&count);
        for(int i=0;i<qMin(count,128);++i){ComPtr<IUIAutomationElement> candidate;entries->GetElement(i,&candidate);if(!candidate)continue;
            const auto id=stringProperty(candidate.Get(),UIA_AutomationIdPropertyId),name=stringProperty(candidate.Get(),UIA_NamePropertyId),cls=stringProperty(candidate.Get(),UIA_ClassNamePropertyId),label=name.toLower();
            const bool overflow=id=="OverflowButton"||cls=="SystemTray.OverflowButton"||label.contains("hidden icons")||(label.contains(QString::fromUtf8("скрыт"))&&label.contains(QString::fromUtf8("знач")));
            ComPtr<IUIAutomationInvokePattern> pattern;if(overflow)candidate->GetCurrentPatternAs(UIA_InvokePatternId,IID_PPV_ARGS(&pattern));
            if(inspect)diagnostic.append(QJsonObject{{"id",id},{"name",name},{"class",cls},{"overflow",overflow},{"invokeAvailable",bool(pattern)}});
            if(pattern){element=candidate;action=pattern;if(!inspect)break;}
        }return bool(action);
    }
    QJsonObject open(){
        HWND current=FindWindowW(L"Shell_TrayWnd",nullptr);DWORD currentPid=0;if(current)GetWindowThreadProcessId(current,&currentPid);
        if(!action||current!=taskbar||currentPid!=pid)refresh();
        const bool wasOpen=overflowVisible();const bool invoked=action&&SUCCEEDED(action->Invoke());
        bool opened=false;if(invoked){for(int attempt=0;attempt<20;++attempt){if(overflowVisible()){Sleep(150);opened=overflowVisible();break;}Sleep(40);}}
        return {{"opened",opened},{"closed",invoked&&wasOpen&&!opened}};
    }
};
void writeResponse(QFile &output,const QJsonObject &response){output.write(QJsonDocument(response).toJson(QJsonDocument::Compact));output.write("\n");output.flush();}
}
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);const auto mode=app.arguments().value(1);
    if(mode!="--tray-open"&&mode!="--tray-server"&&mode!="--tray-inspect")return 2;
    const auto initialized=CoInitializeEx(nullptr,COINIT_MULTITHREADED);int result=0;
    {
        TrayBridge bridge;const bool available=bridge.refresh(mode=="--tray-inspect");QFile output;output.open(stdout,QIODevice::WriteOnly);
        if(mode=="--tray-server"){
            // Retain the supported InvokePattern before Explorer hides its UIA
            // subtree. Idle is a blocking pipe read, not a discovery/poll loop.
            writeResponse(output,{{"ready",true},{"available",available}});QFile input;input.open(stdin,QIODevice::ReadOnly);
            while(true){const auto line=input.readLine();if(line.isEmpty())break;const auto command=line.trimmed();if(command=="quit")break;if(command=="open")writeResponse(output,bridge.open());}
        }else if(mode=="--tray-inspect")writeResponse(output,{{"buttons",bridge.diagnostic},{"available",available}});
        else {const auto response=bridge.open();writeResponse(output,response);if(!response["opened"].toBool()&&!response["closed"].toBool())result=2;}
    }
    if(SUCCEEDED(initialized))CoUninitialize();return result;
}

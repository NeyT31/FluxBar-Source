#include "WidgetCredentials.h"
#include <windows.h>
#include <wincred.h>
namespace {
constexpr auto target=L"FluxBar/v007/GitHub";
}
QByteArray WidgetCredentials::githubToken(){
    PCREDENTIALW credential=nullptr;
    if(!CredReadW(target,CRED_TYPE_GENERIC,0,&credential))return {};
    QByteArray result;
    if(credential->CredentialBlobSize<=1024)result=QByteArray(reinterpret_cast<const char *>(credential->CredentialBlob),int(credential->CredentialBlobSize));
    CredFree(credential);return result;
}
bool WidgetCredentials::saveGithubToken(const QByteArray &token){
    if(token.isEmpty()||token.size()>1024)return false;
    CREDENTIALW credential{};credential.Type=CRED_TYPE_GENERIC;credential.TargetName=const_cast<LPWSTR>(target);
    credential.CredentialBlobSize=DWORD(token.size());credential.CredentialBlob=reinterpret_cast<LPBYTE>(const_cast<char *>(token.constData()));
    credential.Persist=CRED_PERSIST_LOCAL_MACHINE;credential.UserName=const_cast<LPWSTR>(L"FluxBar");
    return CredWriteW(&credential,0)!=FALSE;
}
bool WidgetCredentials::removeGithubToken(){return CredDeleteW(target,CRED_TYPE_GENERIC,0)!=FALSE||GetLastError()==ERROR_NOT_FOUND;}

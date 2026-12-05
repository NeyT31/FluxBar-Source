#include "XmlEncoding.h"
#include <QString>
#include <windows.h>
QByteArray XmlEncoding::cbrUtf8(const QByteArray &xml){
    if(xml.size()>2*1024*1024)return {};
    if(!xml.left(160).toLower().contains("windows-1251"))return xml;
    const auto length=MultiByteToWideChar(1251,MB_ERR_INVALID_CHARS,xml.constData(),int(xml.size()),nullptr,0);
    if(!length)return {};
    QString result(length,Qt::Uninitialized);
    if(!MultiByteToWideChar(1251,MB_ERR_INVALID_CHARS,xml.constData(),int(xml.size()),reinterpret_cast<wchar_t *>(result.data()),length))return {};
    auto utf8=result.toUtf8();utf8.replace("windows-1251","UTF-8");utf8.replace("WINDOWS-1251","UTF-8");return utf8;
}

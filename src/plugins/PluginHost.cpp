#include "PluginProtocol.h"
#include <QCoreApplication>
#include <QDateTime>
#include <QJsonArray>
#include <cstdio>
int main(int argc,char **argv){
    QCoreApplication app(argc,argv);PluginProtocol::FrameDecoder decoder;bool initialized=false;int previous=0;
    char buffer[65538];
    while(std::fgets(buffer,sizeof(buffer),stdin)){
        QString error;const auto frames=decoder.feed(QByteArray(buffer),&error);if(decoder.failed())return 6;
        for(const auto &request:frames){if(!PluginProtocol::validateRequest(request)||request["id"].toInt()<=previous)return 6;previous=request["id"].toInt();
            const auto op=request["op"].toString();QJsonObject data;
            if(op=="initialize"&&!initialized){initialized=true;data={{"ready",true},{"apiVersion",1}};}
            else if(op=="sample"&&initialized){const auto now=QDateTime::currentDateTime();data={{"state","ready"},{"timestamp",now.toString(Qt::ISODateWithMs)},{"unixMs",double(now.toMSecsSinceEpoch())},{"time",now.toString("HH:mm:ss")},{"date",now.toString("yyyy-MM-dd")}};}
            else if(op=="shutdown"&&initialized)data={{"stopped",true}};
            else return 6;
            const auto reply=PluginProtocol::encodeFrame({{"protocol",1},{"id",previous},{"ok",true},{"data",data}});
            if(reply.isEmpty()||std::fwrite(reply.constData(),1,size_t(reply.size()),stdout)!=size_t(reply.size())||std::fflush(stdout)!=0)return 7;
            if(op=="shutdown")return 0;
        }
    }
    return decoder.finish()?0:6;
}

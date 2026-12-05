#include "ShellIntegration.h"
#include <QCoreApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <windows.h>
ShellIntegration::ShellIntegration(SettingsManager *settings,QObject *parent):QObject(parent),m_settings(settings){
    m_timeout.setSingleShot(true);m_timeout.setInterval(4000);
    m_process.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments *args){args->flags|=CREATE_NO_WINDOW;});
    connect(&m_process,&QProcess::readyReadStandardOutput,this,&ShellIntegration::readResponses);
    connect(&m_timeout,&QTimer::timeout,this,[this]{m_status="Windows tray timed out / Панель значков Windows не ответила";m_busy=false;m_process.kill();finishPreparation();emit changed();});
    connect(&m_process,&QProcess::errorOccurred,this,[this]{if(m_stopping)return;m_timeout.stop();m_busy=false;m_status="Windows tray helper unavailable / Помощник системного трея недоступен";finishPreparation();emit changed();});
    connect(&m_process,&QProcess::finished,this,[this](int,QProcess::ExitStatus){readResponses();m_timeout.stop();m_busy=false;m_server=false;if(!m_stopping)finishPreparation();emit changed();});
    connect(settings,&SettingsManager::changed,this,[this]{if(!m_settings->visual()["trayEnabled"].toBool()){const bool preparing=m_preparing;endReplacement();if(preparing)emit replacementPrepared();}});
}
ShellIntegration::~ShellIntegration(){endReplacement();}
void ShellIntegration::finishPreparation(){if(!m_preparing)return;m_preparing=false;emit replacementPrepared();}
void ShellIntegration::readResponses(){
    m_buffer+=m_process.readAllStandardOutput();int end=0;
    while((end=m_buffer.indexOf('\n'))>=0){const auto line=m_buffer.left(end);m_buffer.remove(0,end+1);const auto response=QJsonDocument::fromJson(line).object();if(response.isEmpty()||m_stopping)continue;
        if(!response.contains("ready")&&!response.contains("opened"))continue;
        if(m_preparing&&!response.contains("ready"))continue;
        m_timeout.stop();m_busy=false;
        if(response.contains("ready")){m_status=response["available"].toBool()?QString{}:"Windows hidden-icons button unavailable / Кнопка скрытых значков Windows недоступна";finishPreparation();}
        else if(response.contains("opened"))m_status=response["opened"].toBool()?"Windows hidden icons opened / Открыты скрытые значки Windows":response["closed"].toBool()?"Windows hidden icons closed / Скрытые значки Windows закрыты":"Windows does not expose an invokable hidden-icons button / Windows не предоставляет доступную кнопку скрытых значков";
        emit changed();
    }
}
void ShellIntegration::prepareReplacement(){
    if(m_preparing||m_busy)return;
    if(!m_settings->visual()["trayEnabled"].toBool()){emit replacementPrepared();return;}
    endReplacement();m_preparing=true;m_server=true;m_busy=true;m_buffer.clear();m_status="Preparing Windows hidden icons / Подготовка скрытых значков Windows";
    m_process.start(QCoreApplication::applicationDirPath()+"/FluxBarShellHelper.exe",{"--tray-server"});m_timeout.start();emit changed();
}
void ShellIntegration::openTray(){
    if(m_busy||!m_settings->visual()["trayEnabled"].toBool())return;
    if(m_process.state()!=QProcess::NotRunning&&!m_server)return;
    m_busy=true;m_status="Opening Windows hidden icons / Открытие скрытых значков Windows";
    if(m_server&&m_process.state()==QProcess::Running)m_process.write("open\n");
    else {m_server=false;m_buffer.clear();m_process.start(QCoreApplication::applicationDirPath()+"/FluxBarShellHelper.exe",{"--tray-open"});}
    m_timeout.start();emit changed();
}
void ShellIntegration::endReplacement(){
    m_stopping=true;m_preparing=false;m_timeout.stop();
    if(m_process.state()!=QProcess::NotRunning){m_process.write("quit\n");m_process.closeWriteChannel();if(!m_process.waitForFinished(200)){m_process.kill();m_process.waitForFinished(500);}}
    m_buffer.clear();m_server=false;m_busy=false;m_stopping=false;emit changed();
}

#include "WindowManager.h"
#include "WindowSystem.h"
#include <QFileInfo>
#include <QDir>
#include <algorithm>
#include <objbase.h>
#include <QGuiApplication>
#include <QScreen>
WindowManager *WindowManager::s_instance=nullptr;
WindowManager::WindowManager(LauncherService *l,SettingsManager *s,QObject *p):QObject(p),m_launcher(l),m_settings(s) {
    m_comInitialized=SUCCEEDED(CoInitializeEx(nullptr,COINIT_APARTMENTTHREADED));
    s_instance=this; m_debounce.setSingleShot(true); m_debounce.setInterval(150);
    connect(&m_debounce,&QTimer::timeout,this,&WindowManager::refresh);
    connect(l,&LauncherService::changed,this,[this]{m_debounce.start();});
    connect(s,&SettingsManager::changed,this,[this]{m_debounce.start();});
    m_foreground=SetWinEventHook(EVENT_SYSTEM_FOREGROUND,EVENT_SYSTEM_FOREGROUND,nullptr,event,0,0,WINEVENT_OUTOFCONTEXT|WINEVENT_SKIPOWNPROCESS);
    m_objects=SetWinEventHook(EVENT_OBJECT_CREATE,EVENT_OBJECT_NAMECHANGE,nullptr,event,0,0,WINEVENT_OUTOFCONTEXT|WINEVENT_SKIPOWNPROCESS);
    m_alert=SetWinEventHook(EVENT_SYSTEM_ALERT,EVENT_SYSTEM_ALERT,nullptr,event,0,0,WINEVENT_OUTOFCONTEXT);
    m_fallback.setInterval(4000); connect(&m_fallback,&QTimer::timeout,this,&WindowManager::refresh); m_fallback.start(); refresh();
}
WindowManager::~WindowManager() {if(m_alert)UnhookWinEvent(m_alert);if(m_foreground) UnhookWinEvent(m_foreground); if(m_objects) UnhookWinEvent(m_objects); s_instance=nullptr; if(m_comInitialized) CoUninitialize();}
void CALLBACK WindowManager::event(HWINEVENTHOOK,DWORD type,HWND window,LONG object,LONG child,DWORD,DWORD) {
    if(s_instance&&type==EVENT_SYSTEM_ALERT&&IsWindow(window)){s_instance->m_attention.insert(quintptr(window));s_instance->m_debounce.start();return;}
    if(s_instance && object==OBJID_WINDOW && child==0 && !s_instance->m_debounce.isActive()) s_instance->m_debounce.start();
}
void WindowManager::refresh() {
    QVariantList groups; QHash<QString,int> indices;
    auto key=[](QString p){return QDir::cleanPath(p).toLower();};
    for(const auto &v:m_launcher->pinned()) {
        const auto pin=v.toMap(); const auto path=pin["path"].toString(); const QString k=key(WindowSystem::resolveShortcut(path));
        if(indices.contains(k)) continue;
        indices[k]=int(groups.size());
        groups.append(QVariantMap{{"key",k},{"path",path},{"name",pin["name"]},{"pinned",true},{"active",false},{"running",false},{"windows",QVariantList{}},{"iconHandle",""}});
    }
    for(const auto &v:WindowSystem::windows()) {
        const auto w=v.toMap(); const auto path=w["path"].toString(); QString k=path.isEmpty()?"window:"+w["handle"].toString():key(path);
        if(!indices.contains(k)) {
            indices[k]=int(groups.size()); groups.append(QVariantMap{{"key",k},{"path",path},{"name",QFileInfo(path).completeBaseName()},{"pinned",false},{"active",false},{"running",false},{"windows",QVariantList{}},{"iconHandle",""}});
        }
        auto g=groups[indices[k]].toMap(); auto ws=g["windows"].toList(); ws.append(w); g["windows"]=ws;
        g["running"]=true; g["active"]=g["active"].toBool()||w["active"].toBool();
        if(w["active"].toBool())m_attention.remove(w["handle"].toString().toULongLong());
        g["minimized"]=std::all_of(ws.begin(),ws.end(),[](const auto &v){return v.toMap()["minimized"].toBool();});
        g["attention"]=std::any_of(ws.begin(),ws.end(),[&](const auto &v){return m_attention.contains(v.toMap()["handle"].toString().toULongLong());});
        if(g["name"].toString().isEmpty()) g["name"]=w["title"];
        g["iconHandle"]=ws.first().toMap()["handle"]; groups[indices[k]]=g;
    }
    const auto order=m_settings->applicationOrder();
    std::stable_sort(groups.begin(),groups.end(),[&](const QVariant &a,const QVariant &b){
        auto index=[&](const QVariant &v){int i=int(order.indexOf(v.toMap()["key"])); return i<0?int(order.size()):i;}; return index(a)<index(b);
    });
    auto screen=QGuiApplication::screens().value(m_settings->monitor(),QGuiApplication::primaryScreen());
    bool full=screen && WindowSystem::fullscreenMonitor()==screen->name();
    const bool start=WindowSystem::startMenuVisible();
    const auto context=WindowSystem::workspaceContext(screen?screen->name():QString{});
    const bool desktop=context["desktop"].toBool(),maximized=context["maximized"].toBool();
    if(groups!=m_groups || full!=m_fullscreen||start!=m_startMenuOpen||desktop!=m_desktop||maximized!=m_maximized) {m_groups=groups;m_startMenuOpen=start;m_desktop=desktop;m_maximized=maximized; m_fullscreen=full; emit changed();}
}
void WindowManager::trigger(const QString &key) {
    for(const auto &v:m_groups) {auto g=v.toMap(); if(g["key"]!=key) continue;
        auto ws=g["windows"].toList(); if(ws.isEmpty()) {m_launcher->launch(g["path"].toString()); return;}
        int next=0; for(int i=0;i<ws.size();++i) if(ws[i].toMap()["active"].toBool()) next=(i+1)%int(ws.size());
        activateWindow(ws[next].toMap()["handle"].toString()); return;
    }
}
void WindowManager::openStartMenu() {
    emit startMenuRequested();if(!m_allowShellInput) return;
    m_error=WindowSystem::openStartMenu()?QString{}:QStringLiteral("Windows declined Start input; release modifier keys / Windows отклонила открытие Пуск; отпустите клавиши-модификаторы");emit changed();
}
void WindowManager::showDesktop() {
    emit showDesktopRequested();if(!m_allowShellInput)return;
    m_error=WindowSystem::toggleDesktop()?QString{}:QStringLiteral("Windows declined Show Desktop / Windows отклонила показ рабочего стола");emit changed();m_debounce.start();
}
void WindowManager::activateWindow(const QString &h) {m_error=WindowSystem::activate(h.toULongLong())?QString{}:QStringLiteral("Windows declined activation / Windows отклонила активацию"); emit changed(); m_debounce.start();}
void WindowManager::moveApplication(const QString &from,const QString &before) {
    QVariantList order; for(const auto &g:m_groups) order.append(g.toMap()["key"]);
    int i=int(order.indexOf(from)),j=int(order.indexOf(before)); if(i<0||j<0||i==j) return;
    auto value=order.takeAt(i); order.insert(j,value); m_settings->setApplicationOrder(order); refresh();
}
void WindowManager::minimizeWindow(const QString &h) {m_error=WindowSystem::minimize(h.toULongLong())?QString{}:QStringLiteral("Windows declined minimize / Windows отклонила сворачивание"); emit changed(); m_debounce.start();}
void WindowManager::closeWindow(const QString &h) {m_error=WindowSystem::close(h.toULongLong())?QString{}:QStringLiteral("Windows declined close / Windows отклонила закрытие"); emit changed(); m_debounce.start();}

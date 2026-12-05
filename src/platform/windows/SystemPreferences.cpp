#include "SystemPreferences.h"
#include <QGuiApplication>
#include <windows.h>
SystemPreferences::SystemPreferences(QObject *p):QObject(p) {if(qGuiApp) qGuiApp->installNativeEventFilter(this);refresh();}
SystemPreferences::~SystemPreferences(){if(qGuiApp) qGuiApp->removeNativeEventFilter(this);}
void SystemPreferences::refresh(){BOOL enabled=TRUE;SystemParametersInfoW(SPI_GETCLIENTAREAANIMATION,0,&enabled,0);SYSTEM_POWER_STATUS power{};GetSystemPowerStatus(&power);const bool reduced=!enabled,battery=power.ACLineStatus==0;if(reduced!=reducedMotion||battery!=onBattery){reducedMotion=reduced;onBattery=battery;emit changed();}}
bool SystemPreferences::nativeEventFilter(const QByteArray &,void *message,qintptr *){auto m=static_cast<MSG *>(message);if(m->message==WM_SETTINGCHANGE||m->message==WM_POWERBROADCAST)refresh();return false;}

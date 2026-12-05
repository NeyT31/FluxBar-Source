#pragma once
#include <QVariantList>
#include <QImage>
#include <QJsonArray>
namespace WindowSystem {
QVariantList windows();
bool activate(quintptr handle);
bool minimize(quintptr handle);
bool close(quintptr handle);
qintptr launchFile(const QString &path);
QString executable(quintptr handle);
QString resolveShortcut(const QString &path);
QImage icon(quintptr handle);
QVariantList packagedApplications();
bool knownPackagedApplication(const QString &path);
bool launchPackagedApplication(const QString &path);
QImage applicationIcon(const QString &path);
QString applicationId(quintptr handle);
bool fullscreenForeground();
QString fullscreenMonitor();
QVariantMap desktopSnapshot();
QJsonArray taskbars();
QJsonArray capture(const QList<quintptr> &handles);
bool hideCaptured(const QJsonArray &);
bool hideReappeared(const QJsonArray &,quintptr handle); // accepted request; cross-thread visibility settles asynchronously
bool openStartMenu();
bool toggleDesktop();
bool modifiersReleased();
QVariantMap workspaceContext(const QString &monitor);
bool startMenuVisible();
bool restoreCaptured(const QJsonArray &);
bool capturedRestored(const QJsonArray &);
bool restoreCapturedStable(const QJsonArray &,int timeoutMs=8000);
quintptr createProbeWindow();
bool visible(quintptr); void destroyProbeWindow(quintptr);
void unregisterAppBar(quintptr handle);
}

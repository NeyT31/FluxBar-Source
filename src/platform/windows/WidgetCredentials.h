#pragma once
#include <QByteArray>
namespace WidgetCredentials {
QByteArray githubToken();
bool saveGithubToken(const QByteArray &token);
bool removeGithubToken();
}

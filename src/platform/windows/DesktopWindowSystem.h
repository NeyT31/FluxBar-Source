#pragma once
#include <QList>
#include <QSet>
#include <QtGlobal>

namespace DesktopWindowSystem {
// Own normal windows (Studio/Settings) are deliberately eligible too.
bool ordinaryWindow(quintptr handle, const QSet<quintptr> &excluded={});
// Changes only the supplied FluxBar windows. Does not activate any window,
// reparent into Explorer, or use undocumented shell messages.
bool placeBehindApplications(const QList<quintptr> &handles);
}

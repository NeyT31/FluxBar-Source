#pragma once
#include <QVariantMap>
namespace NativeControlsSystem {
// Used only by the helper executable, never from QML or the main GUI thread.
QVariantMap execute(const QVariantMap &request);
}

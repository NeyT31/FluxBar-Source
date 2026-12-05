#pragma once

#include <QStringList>
#include <QVariantList>
#include <QVariantMap>

// Metadata only: a catalog entry never starts a collector or invents a reading.
// Runtime availability belongs to the source broker and is independent of this
// list, so hardware, authorization and permission failures remain explicit.
namespace WidgetCatalog {
QVariantList definitions(bool ru);
QVariantMap definition(const QString &typeId, bool ru);
QStringList typeIds();
bool known(const QString &typeId);
// Only the trusted manifest broker supplies these normalized definitions.
void setExternalDefinitions(const QVariantList &russian,const QVariantList &english);
}

#pragma once
#include <QByteArray>
#include <QJsonObject>
#include <QList>
#include <QString>

namespace PluginProtocol {
inline constexpr int Version=1;
inline constexpr qsizetype MaximumFrameBytes=65536;
inline constexpr qsizetype MaximumManifestBytes=32768;
inline constexpr int MaximumWidgets=16;

// Only the built-in declarative local-clock provider is supported. Manifest
// normalization never resolves files, URLs, QML, scripts or executable paths.
QJsonObject normalizeManifest(const QJsonObject &,QString *error=nullptr);
bool validateRequest(const QJsonObject &,QString *error=nullptr);
bool validateReply(const QJsonObject &,QString *error=nullptr);
QByteArray encodeFrame(const QJsonObject &);

class FrameDecoder {
public:
    QList<QJsonObject> feed(const QByteArray &,QString *error=nullptr);
    bool finish(QString *error=nullptr);
    void reset();
    bool failed() const {return m_failed;}
private:
    bool fail(const QString &,QString *);
    QByteArray m_buffer;
    bool m_failed=false;
};
}

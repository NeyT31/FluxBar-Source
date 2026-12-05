#pragma once
#include <QJsonObject>
#include <QString>

// Private user content. Deliberately separate from SettingsManager and profiles.
class PersonalDataStore {
public:
    static constexpr qint64 MaximumBytes=32*1024*1024;
    explicit PersonalDataStore(QString path={});
    QJsonObject document() const {return m_document;}
    QString error() const {return m_error;}
    QString path() const {return m_path;}
    bool writable() const {return m_writable;}
    bool commit(QJsonObject candidate);
    static bool validate(const QJsonObject &,QString *error=nullptr);
private:
    QString m_path,m_error;
    QJsonObject m_document;
    bool m_writable=true;
};

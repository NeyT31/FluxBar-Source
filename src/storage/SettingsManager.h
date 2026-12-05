#pragma once
#include <QObject>
#include <cmath>
#include <QJsonObject>
#include <QJsonArray>
#include <QVariantList>

class SettingsManager : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString theme READ theme WRITE setTheme NOTIFY changed)
    Q_PROPERTY(QVariantMap visual READ visual NOTIFY changed)
    Q_PROPERTY(QString language READ language WRITE setLanguage NOTIFY changed)
    Q_PROPERTY(int panelHeight READ panelHeight WRITE setPanelHeight NOTIFY changed)
    Q_PROPERTY(int radius READ radius WRITE setRadius NOTIFY changed)
    Q_PROPERTY(double opacity READ opacity WRITE setOpacity NOTIFY changed)
    Q_PROPERTY(int monitor READ monitor WRITE setMonitor NOTIFY changed)
    Q_PROPERTY(bool appBar READ appBar WRITE setAppBar NOTIFY changed)
    Q_PROPERTY(bool replaceOnLaunch READ replaceOnLaunch WRITE setReplaceOnLaunch NOTIFY changed)
    Q_PROPERTY(int bottomMargin READ bottomMargin WRITE setBottomMargin NOTIFY changed)
    Q_PROPERTY(int iconSize READ iconSize WRITE setIconSize NOTIFY changed)
    Q_PROPERTY(QString codexPath READ codexPath WRITE setCodexPath NOTIFY changed)
    Q_PROPERTY(QString networkInterface READ networkInterface WRITE setNetworkInterface NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(QString errorDetails READ errorDetails NOTIFY errorChanged)
    Q_PROPERTY(QString configPath READ configPath CONSTANT)
    Q_PROPERTY(bool islandEnabled READ islandEnabled WRITE setIslandEnabled NOTIFY changed)
    Q_PROPERTY(QVariantMap islandWidgets READ islandWidgets NOTIFY changed)
    Q_PROPERTY(QVariantMap islandEventPolicies READ islandEventPolicies NOTIFY changed)
    Q_PROPERTY(QVariantList islandEventKinds READ islandEventKinds NOTIFY changed)
    Q_PROPERTY(QVariantMap weatherPlace READ weatherPlace NOTIFY changed)
    Q_PROPERTY(bool weatherOnboardingDone READ weatherOnboardingDone WRITE setWeatherOnboardingDone NOTIFY changed)
    Q_PROPERTY(bool islandMusic READ islandMusic WRITE setIslandMusic NOTIFY changed)
    Q_PROPERTY(bool islandClock READ islandClock WRITE setIslandClock NOTIFY changed)
    Q_PROPERTY(bool islandCalendar READ islandCalendar WRITE setIslandCalendar NOTIFY changed)
    Q_PROPERTY(bool islandReserve READ islandReserve WRITE setIslandReserve NOTIFY changed)
    Q_PROPERTY(bool islandHideFullscreen READ islandHideFullscreen WRITE setIslandHideFullscreen NOTIFY changed)
    Q_PROPERTY(bool islandReturnWidgets READ islandReturnWidgets WRITE setIslandReturnWidgets NOTIFY changed)
    Q_PROPERTY(int islandTopMargin READ islandTopMargin WRITE setIslandTopMargin NOTIFY changed)
    Q_PROPERTY(int islandSize READ islandSize WRITE setIslandSize NOTIFY changed)
    Q_PROPERTY(int islandAnimation READ islandAnimation WRITE setIslandAnimation NOTIFY changed)
    Q_PROPERTY(double islandOpacity READ islandOpacity WRITE setIslandOpacity NOTIFY changed)
public:
    bool weatherOnboardingDone() const {return m_data["weatherOnboardingDone"].toBool(false);}
    void setWeatherOnboardingDone(bool value){update("weatherOnboardingDone",value);}
    QVariantMap islandWidgets() const;
    QVariantMap islandEventPolicies() const;
    QVariantList islandEventKinds() const;
    Q_INVOKABLE QVariantMap islandEventPolicy(const QString &kind) const;
    Q_INVOKABLE bool setIslandEventPolicy(const QString &kind,const QVariantMap &patch);
    bool islandEventAllowed(const QString &kind) const;
    static QVariantMap defaultIslandEventPolicies();
    static bool validIslandEventPolicies(const QJsonObject &value);
    Q_INVOKABLE void setIslandWidget(const QString &id,bool enabled);
    QVariantMap weatherPlace() const {return m_data["weatherPlace"].toObject().toVariantMap();}
    Q_INVOKABLE void setWeatherPlace(const QVariantMap &place) {const double lat=place.value("latitude",999).toDouble(),lon=place.value("longitude",999).toDouble();if(!std::isfinite(lat)||!std::isfinite(lon)||qAbs(lat)>90||qAbs(lon)>180||place.value("name").toString().isEmpty())return;update("weatherPlace",QJsonObject{{"name",place["name"].toString().left(160)},{"latitude",lat},{"longitude",lon}});}
    QVariantMap visual() const;
    Q_INVOKABLE void setVisual(const QString &key,const QVariant &value);
    Q_INVOKABLE void applyProfile(const QString &profile);
    explicit SettingsManager(QString path = {}, QObject *parent = nullptr);
    bool islandEnabled() const {return m_data.value("islandEnabled").toBool(true);}
    void setIslandEnabled(bool value) {update("islandEnabled",value);}
    bool islandMusic() const {return islandTypeEnabled("music",m_data.value("islandMusic").toBool(true));}
    void setIslandMusic(bool value) {setIslandTypeEnabled("music",value,"islandMusic");}
    bool islandClock() const {return islandTypeEnabled("clock",m_data.value("islandClock").toBool(true));}
    void setIslandClock(bool value) {setIslandTypeEnabled("clock",value,"islandClock");}
    bool islandCalendar() const {return m_data.value("islandCalendar").toBool(true);}
    void setIslandCalendar(bool value) {update("islandCalendar",value);}
    bool islandReserve() const {return m_data.value("islandReserve").toBool(false);}
    void setIslandReserve(bool value) {update("islandReserve",value);}
    bool islandHideFullscreen() const {return m_data.value("islandHideFullscreen").toBool(true);}
    void setIslandHideFullscreen(bool value) {update("islandHideFullscreen",value);}
    bool islandReturnWidgets() const {return m_data.value("islandReturnWidgets").toBool(true);}
    void setIslandReturnWidgets(bool value) {update("islandReturnWidgets",value);}
    int islandTopMargin() const {return qBound(0, m_data.value("islandTopMargin").toInt(0), 100);}
    void setIslandTopMargin(int value) {update("islandTopMargin",qBound(0,value,100));}
    int islandSize() const {return qBound(80, m_data.value("islandSize").toInt(100), 130);}
    void setIslandSize(int value) {update("islandSize",qBound(80,value,130));}
    int islandAnimation() const {return qBound(100, m_data.value("islandAnimation").toInt(240), 600);}
    void setIslandAnimation(int value) {update("islandAnimation",qBound(100,value,600));}
    double islandOpacity() const {return qBound(0.45, m_data.value("islandOpacity").toDouble(0.95), 1.0);}
    void setIslandOpacity(double value) {if(std::isfinite(value)) update("islandOpacity",qBound(0.45,value,1.0));}
    QString theme() const; QString language() const;
    int panelHeight() const; int radius() const; double opacity() const; int monitor() const;
    QString error() const;
    QString errorDetails() const {return m_error;}
    QString configPath() const { return m_path; }
    void setTheme(const QString &); void setLanguage(const QString &);
    bool appBar() const { return m_data.value("appBar").toBool(true); }
    bool replaceOnLaunch() const {return m_data.value("replaceOnLaunch").toBool(false);}
    void setReplaceOnLaunch(bool value) {update("replaceOnLaunch",value);}
    void setAppBar(bool value) { update("appBar",value); }
    int bottomMargin() const {return qBound(0,m_data.value("bottomMargin").toInt(3),40);}
    void setBottomMargin(int value) {update("bottomMargin",qBound(0,value,40));}
    int iconSize() const {return qBound(18,m_data.value("iconSize").toInt(24),32);}
    void setIconSize(int value) {update("iconSize",qBound(18,value,32));}
    QString codexPath() const {return m_data.value("codexPath").toString();}
    void setCodexPath(const QString &s) {update("codexPath",s);}
    QString networkInterface() const {return m_data.value("networkInterface").toString();}
    void setNetworkInterface(const QString &s) {update("networkInterface",s);}
    void setPanelHeight(int); void setRadius(int); void setOpacity(double); void setMonitor(int);
    QJsonObject widget(const QString &id) const;
    void migrateLayoutV4();
    void setWidget(const QString &id, const QJsonObject &value);
    QJsonObject document() const { return m_data; }
    bool commitDocument(QJsonObject candidate);
    bool setSection(const QString &key,const QJsonValue &value);
    QVariantList pins() const;
    bool hasPinSettings() const { return m_data.contains("pins"); }
    void setPins(const QVariantList &);
    QVariantList applicationOrder() const {return m_data.value("applicationOrder").toArray().toVariantList();}
    void setApplicationOrder(const QVariantList &value);
    Q_INVOKABLE void reset();
signals:
    void changed(); void errorChanged();
private:
    void update(const QString &, const QJsonValue &);
    void fail(const QString &);
    bool islandTypeEnabled(const QString &,bool fallback) const;
    void setIslandTypeEnabled(const QString &,bool,const QString &key);
    QString m_path, m_error;
    QJsonObject m_data;
};

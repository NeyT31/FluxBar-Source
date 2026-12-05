#include "WidgetCatalog.h"
#include <QHash>

namespace {
QVariantList externalRussian,externalEnglish;
struct Entry {
    const char *id;
    const char *ruName;
    const char *enName;
    const char *ruDescription;
    const char *enDescription;
    const char *icon;
    const char *category;
    const char *source;
    const char *channel;
    int width;
    int refresh;
    int minimumRefresh;
};

constexpr Entry entries[] = {
    {"network", "Интернет", "Internet", "Скорость выбранного сетевого интерфейса.", "Traffic speed of the selected network interface.", "network", "system", "network", "network", 120, 2000, 1000},
    {"codex", "Лимиты Codex", "Codex limits", "Реальные лимиты и время восстановления через Codex App Server.", "Actual limits and reset times from Codex App Server.", "codex", "development", "codex", "limits", 76, 300000, 60000},
    {"happ", "Happ VPN", "Happ VPN", "Состояние клиента Happ. Соединение VPN требует подтверждённого API.", "Happ client status. VPN connectivity requires a verified API.", "happ", "connectivity", "happ", "client", 68, 2000, 1000},
    {"launcher", "Пуск Windows", "Windows Start", "Открывает системное меню «Пуск», сохраняя его точное положение по центру.", "Opens the system Start menu while retaining its exact centered position.", "grid", "system", "launcher", "start", 38, 0, 0},
    {"ram", "Оперативная память", "Memory", "Использование оперативной памяти и история нагрузки.", "Memory usage and load history.", "ram", "system", "hardware", "ram", 72, 2000, 1000},
    {"cpu", "Процессор", "Processor", "Загрузка процессора и история измерений.", "Processor usage and sample history.", "cpu", "system", "hardware", "cpu", 72, 2000, 1000},
    {"gpu", "Видеокарта", "Graphics", "Нагрузка GPU, видеопамять и доступные аппаратные показатели.", "GPU load, video memory and available hardware readings.", "gpu", "system", "gpu", "gpu", 72, 2000, 1000},
    {"battery", "Батарея", "Battery", "Заряд, питание и оставшееся время по данным Windows.", "Charge, power state and remaining time reported by Windows.", "battery", "system", "battery", "battery", 72, 2000, 1000},
    {"clock", "Часы", "Clock", "Локальное время, день недели и дата.", "Local time, weekday and date.", "clock", "personal", "clock", "time", 100, 1000, 1000},
    {"music", "Музыка", "Music", "Медиасессии Windows, обложка и управление воспроизведением.", "Windows media sessions, artwork and playback controls.", "music", "media", "music", "session", 112, 2000, 1000},
    {"calendar", "Календарь", "Calendar", "Локальный календарь и переход между месяцами.", "Local calendar and month navigation.", "clock", "personal", "clock", "calendar", 80, 1000, 1000},
    {"weather", "Погода", "Weather", "Прогноз Open-Meteo для выбранного вручную города.", "Open-Meteo forecast for a manually selected city.", "ambient-cloud", "personal", "ambient", "weather", 80, 900000, 300000},
    {"screen", "Экранное время", "Screen time", "Активное использование за текущий запуск без длительного простоя.", "Active use during this run, excluding extended idle periods.", "clock", "personal", "ambient", "screen", 80, 5000, 5000},
    {"clipboard", "Буфер обмена", "Clipboard", "Локальная история текста и изображений с управлением конфиденциальностью.", "Local text and image history with privacy controls.", "window", "productivity", "clipboard", "history", 80, 0, 0},
    {"thermal", "Температуры", "Thermal monitor", "Доступные аппаратные температуры, история и пороги предупреждений.", "Available hardware temperatures, history and warning thresholds.", "cpu", "system", "thermal", "sensors", 80, 3000, 1000},
    {"storage", "Накопители", "Storage monitor", "Свободное место, активность накопителей и доступные датчики.", "Free space, drive activity and available sensors.", "ram", "system", "storage", "drives", 96, 3000, 1000},
    {"focus", "Фокус", "Focus", "Pomodoro, обратный отсчёт и секундомер.", "Pomodoro, countdown and stopwatch.", "clock", "productivity", "focus", "timer", 90, 1000, 1000},
    {"notes", "Быстрые заметки", "Quick notes", "Локальные заметки с поиском, закреплением и автосохранением.", "Local notes with search, pinning and automatic saving.", "window", "productivity", "notes", "notes", 80, 0, 0},
    {"planner", "Задачи", "Planner", "Сроки, приоритеты, напоминания и повторяющиеся задачи.", "Deadlines, priorities, reminders and recurring tasks.", "clock", "productivity", "planner", "tasks", 80, 1000, 1000},
    {"audio", "Звук и микрофон", "Audio control", "Громкость, устройства и доступные аудиосессии Windows.", "Volume, devices and available Windows audio sessions.", "music", "media", "audio", "endpoints", 80, 1000, 250},
    {"display", "Яркость", "Display control", "Аппаратная яркость поддерживаемых встроенных и внешних дисплеев.", "Hardware brightness on supported internal and external displays.", "ambient-day", "system", "display", "brightness", 80, 5000, 1000},
    {"notifications", "Уведомления", "Notification center", "Доступные уведомления Windows или переход к системному центру.", "Accessible Windows notifications or a shortcut to the native center.", "window", "system", "notifications", "notifications", 80, 5000, 1000},
    {"power", "Управление питанием", "Power manager", "Режим энергопотребления, зарядка и системные параметры питания.", "Power mode, charging and Windows power settings.", "battery", "system", "power", "power", 80, 5000, 1000},
    {"github", "GitHub", "GitHub", "Репозитории, запросы на слияние, задачи, Actions и уведомления через официальный API.", "Repositories, pull requests, issues, Actions and notifications through the official API.", "grid", "development", "github", "repositories", 96, 60000, 60000},
    {"currency", "Курсы валют", "Currency", "Курсы выбранных валют с отметкой времени и явным состоянием кэша.", "Selected currency rates with timestamps and explicit cache status.", "network", "personal", "currency", "rates", 96, 3600000, 900000},
    {"process", "Процессы", "Process monitor", "Процессы с наибольшей нагрузкой CPU и RAM без автоматического завершения.", "Processes using the most CPU and RAM, without automatic termination.", "cpu", "system", "process", "processes", 96, 2000, 1000},
    {"fps", "FPS", "FPS monitor", "Подтверждённые кадры приложения через совместимый безопасный источник.", "Verified application frames from a compatible safe provider.", "gpu", "system", "fps", "frames", 80, 1000, 250}
};

QString text(bool ru, const char *russian, const char *english) {
    return QString::fromUtf8(ru ? russian : english);
}

QVariantMap field(const QString &key, const QString &type, const QVariant &value,
                  bool ru, const char *russian, const char *english,
                  const QVariant &minimum = {}, const QVariant &maximum = {}) {
    QVariantMap result{{"key", key}, {"type", type}, {"default", value},
                       {"label", text(ru, russian, english)}};
    if (minimum.isValid()) result["min"] = minimum;
    if (maximum.isValid()) result["max"] = maximum;
    return result;
}

QVariantList schema(const QString &id, bool ru) {
    if (id == "network")
        return {field("interface", "string", "", ru, "Сетевой интерфейс · пусто: автоматически", "Network interface · blank: automatic")};
    if (id == "clock")
        return {field("seconds", "bool", false, ru, "Показывать секунды", "Show seconds"),
                field("date", "bool", true, ru, "Показывать дату", "Show date")};
    if (id == "calendar")
        return {field("weekNumbers", "bool", false, ru, "Номера недель", "Week numbers")};
    if (id == "music")
        return {field("session", "string", "", ru, "Медиасессия · пусто: автоматически", "Media session · blank: automatic"),
                field("artwork", "bool", true, ru, "Обложка", "Artwork")};
    if (id == "clipboard")
        return {field("paused", "bool", false, ru, "Приостановить запись", "Pause recording"),
                field("retentionDays", "int", 7, ru, "Хранить дней", "Retention days", 1, 90),
                field("maxEntries", "int", 100, ru, "Максимум записей", "Maximum entries", 10, 500),
                field("excludedApps", "stringList", QStringList{}, ru, "Исключённые приложения", "Excluded applications")};
    if (id == "thermal")
        return {field("cpuWarning", "int", 90, ru, "Порог CPU, °C", "CPU threshold, °C", 40, 110),
                field("gpuWarning", "int", 85, ru, "Порог GPU, °C", "GPU threshold, °C", 40, 110)};
    if (id == "storage")
        return {field("drive", "string", "", ru, "Накопитель · пусто: системный", "Drive · blank: system drive"),
                field("lowSpacePercent", "int", 10, ru, "Предупреждение при остатке, %", "Low-space warning, %", 1, 50)};
    if (id == "focus")
        return {field("workMinutes", "int", 25, ru, "Рабочий интервал, мин", "Work interval, min", 1, 240),
                field("breakMinutes", "int", 5, ru, "Перерыв, мин", "Break interval, min", 1, 120),
                field("durationSeconds", "int", 1500, ru, "Обратный отсчёт, с", "Countdown, s", 1, 86400)};
    if (id == "notes")
        return {field("noteId", "string", "", ru, "Выбранная заметка", "Selected note"),
                field("pinnedOnly", "bool", false, ru, "Только закреплённые", "Pinned only")};
    if (id == "planner")
        return {field("showCompleted", "bool", false, ru, "Показывать выполненные", "Show completed"),
                field("reminderMinutes", "int", 10, ru, "Напоминать заранее, мин", "Remind before, min", 0, 10080)};
    if (id == "audio")
        return {field("outputDevice", "string", "", ru, "Устройство вывода · пусто: системное", "Output device · blank: system default"),
                field("inputDevice", "string", "", ru, "Микрофон · пусто: системный", "Input device · blank: system default"),
                field("showInputMeter", "bool", true, ru, "Индикатор микрофона", "Microphone meter")};
    if (id == "display")
        return {field("monitor", "string", "", ru, "Дисплей · пусто: автоматически", "Display · blank: automatic"),
                field("presets", "intList", QVariantList{25, 50, 75, 100}, ru, "Предустановки яркости, %", "Brightness presets, %")};
    if (id == "notifications")
        return {field("groupByApp", "bool", true, ru, "Группировать по приложениям", "Group by application")};
    if (id == "github")
        return {field("repositories", "stringList", QStringList{}, ru, "Репозитории owner/name", "Repositories owner/name"),
                field("includeNotifications", "bool", false, ru, "Личные уведомления · требуется авторизация", "Personal notifications · authorization required")};
    if (id == "currency")
        return {field("base", "string", "EUR", ru, "Базовая валюта", "Base currency"),
                field("currencies", "stringList", QStringList{"USD", "GBP"}, ru, "Валюты", "Currencies")};
    if (id == "process")
        return {field("limit", "int", 8, ru, "Число процессов", "Process count", 1, 50),
                field("sort", "string", "cpu", ru, "Сортировать: cpu или ram", "Sort by: cpu or ram")};
    if (id == "fps")
        return {field("processId", "int", 0, ru, "Идентификатор приложения", "Application process ID", 0, 2147483647),
                field("provider", "string", "", ru, "Файл захвата PresentMon .csv", "PresentMon capture .csv file")};
    return {};
}

QVariantMap makeDefinition(const Entry &entry, bool ru) {
    const QString id = QString::fromLatin1(entry.id);
    const bool launcher = id == "launcher";
    const QStringList zones = launcher ? QStringList{"bottom.center"} : QStringList{
        "bottom.left", "bottom.center", "bottom.right", "island.compact",
        "island.hover", "island.expanded", "desktop"};
    QVariantMap result{
        {"typeId", id}, {"name", text(ru, entry.ruName, entry.enName)},
        {"description", text(ru, entry.ruDescription, entry.enDescription)},
        {"icon", QString::fromLatin1(entry.icon)}, {"category", QString::fromLatin1(entry.category)},
        {"source", QString::fromLatin1(entry.source)},
        {"sources", QStringList{QString::fromLatin1(entry.source)}},
        {"channels", QStringList{QString::fromLatin1(entry.channel)}},
        {"allowedZones", zones},
        {"formats", launcher ? QStringList{"compact"} : QStringList{"compact", "expanded", "custom"}},
        {"minWidth", 38}, {"maxWidth", launcher ? 60 : 720},
        {"minHeight", 32}, {"maxHeight", launcher ? 60 : 720},
        {"defaultWidth", entry.width}, {"defaultHeight", 40},
        {"expandedWidth", 320}, {"expandedHeight", 240},
        {"minExpandedWidth", 160}, {"minExpandedHeight", 100},
        {"refreshMs", entry.refresh}, {"minRefreshMs", entry.minimumRefresh},
        {"maxRefreshMs", id=="screen"?10000:3600000},
        {"settingsSchema", schema(id, ru)}, {"maxInstances", launcher ? 1 : 64},
        {"requiresSetup", false}, {"requirements", QStringList{}},
        {"capabilityNote", QString{}}, {"apiVersion", 1}};

    auto capability = [&](bool setup, const QStringList &requirements,
                          const char *russian, const char *english) {
        result["requiresSetup"] = setup;
        result["requirements"] = requirements;
        result["capabilityNote"] = text(ru, russian, english);
    };
    if (id == "codex")
        capability(true, {"codex-app-server"}, "Нужны установленный Codex и его авторизация.", "Installed Codex and its own authorization are required.");
    else if (id == "happ")
        capability(true, {"happ-client"}, "Доступность клиента не подтверждает VPN-соединение.", "Client availability does not verify VPN connectivity.");
    else if (id == "weather")
        capability(true, {"manual-city", "network"}, "Сначала выберите город. Геолокация автоматически не определяется.", "Choose a city first. Location is not detected automatically.");
    else if (id == "music")
        capability(false, {"windows-media-session"}, "Нужна активная медиасессия совместимого приложения.", "An active media session from a compatible application is required.");
    else if (id == "thermal")
        capability(false, {"supported-temperature-sensor"}, "Без доступного датчика температура недоступна.", "Temperature is unavailable when no supported sensor is accessible.");
    else if (id == "storage")
        capability(false, {"windows-drive-access"}, "Температура накопителя доступна только при поддержке датчика.", "Drive temperature requires a supported sensor.");
    else if (id == "display")
        capability(false, {"hardware-brightness-interface"}, "Устройство должно поддерживать аппаратную регулировку яркости.", "The device must expose a hardware brightness interface.");
    else if (id == "notifications")
        capability(true, {"windows-notification-access"}, "История недоступна в этой упаковке. Win+N открывает центр Windows, кнопка — его настройки.", "History is unavailable in this package. Win+N opens Windows notifications; the button opens its settings.");
    else if (id == "github")
        capability(true, {"repositories", "network"}, "Личные данные требуют авторизации; токен не хранится в настройках виджета.", "Private data requires authorization; tokens are not stored in widget settings.");
    else if (id == "currency")
        capability(false, {"network"}, "Показатели зависят от покрытия источника; кэш и устаревшие данные обозначаются явно.", "Coverage depends on the provider; cached and stale data are identified explicitly.");
    else if (id == "fps")
        capability(true, {"compatible-frame-provider", "selected-process"}, "Читается совместимый CSV захвата PresentMon, отдельно от live-мониторинга. Частота монитора не используется вместо FPS.", "Reads compatible PresentMon capture CSV, separately from live monitoring. Display refresh rate is never substituted for FPS.");
    else if (id == "clipboard")
        capability(false, {"clipboard-privacy-filter"}, "Запись выполняется только при включённом источнике с учётом исключений и меток конфиденциальности.", "Recording runs only while its source is enabled and respects exclusions and confidentiality flags.");
    return result;
}
}

namespace {
struct CatalogCache {
    QVariantList definitions;
    QHash<QString,QVariantMap> byType;
    explicit CatalogCache(bool ru) {
        for(const auto &entry:entries){auto value=makeDefinition(entry,ru);definitions.append(value);byType.insert(value["typeId"].toString(),value);}
    }
};
const CatalogCache &cachedCatalog(bool ru) {
    static const CatalogCache russian(true),english(false);
    return ru?russian:english;
}
}
QVariantList WidgetCatalog::definitions(bool ru) {
    auto result=cachedCatalog(ru).definitions;result+=ru?externalRussian:externalEnglish;return result;
}

QVariantMap WidgetCatalog::definition(const QString &typeId, bool ru) {
    const auto builtin=cachedCatalog(ru).byType.value(typeId);if(!builtin.isEmpty())return builtin;
    for(const auto &value:ru?externalRussian:externalEnglish)if(value.toMap()["typeId"]==typeId)return value.toMap();return {};
}

QStringList WidgetCatalog::typeIds() {
    static const QStringList result=[] {QStringList values;for(const auto &entry:entries)values.append(QString::fromLatin1(entry.id));return values;}();
    auto values=result;for(const auto &row:externalEnglish)values.append(row.toMap()["typeId"].toString());return values;
}

bool WidgetCatalog::known(const QString &typeId) {
    return !definition(typeId,false).isEmpty();
}
void WidgetCatalog::setExternalDefinitions(const QVariantList &ru,const QVariantList &en){externalRussian=ru;externalEnglish=en;}

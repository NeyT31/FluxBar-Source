# Встроенные виджеты v0.0.7 / Built-in widgets

Экземпляры добавляются в каталоге Studio, параметры — в общем Inspector.
Новые типы не добавляются автоматически к существующей компоновке. Несколько
экземпляров используют общие службы. Выключение последнего потребителя прекращает
соответствующий сбор; просмотр каталога и отключённых preview его не запускает.

| Тип | Реализовано | Условия и ограничения |
| --- | --- | --- |
| clipboard | Текст/изображения, поиск, pin, повторное копирование, удаление, очистка, срок, пауза, исключения | Только будущие изменения после включения. Windows privacy formats и владелец, unknown owner пропускается. BI_RGB DIB 24/32; строгие PNG/memory bounds. Не детектор паролей. |
| thermal | Общий реальный GPU-датчик, история, пороги | GPU temperature при поддержке существующего датчика; CPU без подтверждённого провайдера недоступна. ACPI zone не подменяет CPU. |
| storage | Локальный том, доступное место, read/write PDH, история и low-space | Доступное место учитывает права/квоты. Первый I/O sample loading. Температура диска без датчика недоступна; UNC не опрашивается. |
| focus | Pomodoro work/break, countdown, stopwatch, pause/reset, дедлайны и события | По instanceId. Запущенный включённый таймер продолжается при скрытии панели; отключение экземпляра приостанавливает его. |
| notes | Локальные заметки, поиск, pin, CRUD, debounce autosave | При отказе записи черновик остаётся в RAM со статусом ошибки. Desktop-карточка открывает отдельный редактор для ввода. |
| planner | Сроки/приоритет, календарь, completion, напоминания, recurrence, JSON import/export | none/daily/weekly/monthly, bounded catch-up; собственный JSON v1, не полная реализация iCalendar. |
| audio | Core Audio: endpoints, volume/mute, per-app sessions, input meter | Выбор endpoint управляет этим устройством, не глобальным default. Для системного выбора есть Sound Settings. Meter не записывает аудио. |
| display | Реальная WMI/DDC яркость, пресеты, readback | Только поддерживаемые интерфейсы; без затемняющих overlays. Auto — первый поддерживаемый интерфейс. WMI/DDC одного дисплея могут отображаться раздельно. |
| notifications | Честная недоступность Windows history и системный fallback | В unpackaged сборке нет разрешённого listener. Win+N открывает центр, кнопка — настройки; фиктивной истории/нулевых unread нет. |
| power | Список/переключение доступных Windows schemes, реальная батарея | Схемы питания, не имитация современных power overlays. Системные параметры меняются по действию пользователя. |
| github | REST: repositories, PR, issues, Actions, personal notifications | До 8 repositories на общую службу; списки 20, Actions 5, продолжение помечено. Private API требует токена. Notifications: classic PAT с notifications/repo scope. |
| currency | ECB / Банк России, base/cross rates, изменения, история, cache/stale | Дневные справочные фиксации, не realtime quote. ECB до 90 дней; CBR history накапливается в локальном кэше. Nominal/Windows-1251 учитываются. |
| process | Общий top CPU/working set, поиск/сортировка, Task Manager | Первый CPU sample warming, PID + creation time, protected процессы дают partial coverage. Завершение процессов не реализовано. |
| fps | PresentMon CSV с PID/swap chain, history/stale | Запись/захват, не заявленный непрерывный ETW monitor. provider: абсолютный .csv или presentmon-csv:C:/... . EXE не запускается, частота монитора не подменяет FPS. |

## Хранение / Storage

Clipboard, notes, tasks и timer state — отдельный атомарный PersonalDataStore
в AppLocalDataLocation, не Settings/history/profiles. Локальное хранение без
шифрования. Ограничены размер, записи, текст, изображения и decoded memory.
Повреждённый/неподдерживаемый store автоматически не перезаписывается.
Буфер не сохраняет HTML/RTF/file lists. Повторная копия публикует privacy marker
до payload, при ошибке — fail closed. GetClipboardData может ожидать delayed
rendering внешнего приложения: payload bounds не гарантируют предел ожидания API.

Токен GitHub — только Windows Credential Manager, не config/profiles/URL.
Котировки — отдельный QSaveFile cache с fixing date и fetch time; неудачный запрос
не обновляет timestamp старых данных. GitHub и currency имеют независимые запросы.
GitHub соблюдает rate-limit reset/Retry-After/ETag/X-Poll-Interval.

Core Audio/WMI/DDC/power выполняет фиксированный FluxBarNativeControlsHost:
bounded JSON, timeout 8 с, остановка по смерти родителя. Это защита времени жизни
и GUI от зависания провайдера, не sandbox для стороннего кода.

## API references

- [GitHub REST versioning](https://docs.github.com/en/rest/about-the-rest-api/api-versions), [notifications](https://docs.github.com/en/rest/activity/notifications).
- [Банк России XML](https://cbr.ru/development/sxml/), [ECB reference rates](https://www.ecb.europa.eu/stats/policy_and_exchange_rates/euro_reference_exchange_rates/html/index.en.html).
- Остальные первичные контракты: [исследование API](research/v007-widget-apis.md).

# v0.0.7 — проверка интерфейсов новых виджетов / API feasibility

Проверено 3 декабря 2026 года. Это исследование и рекомендации для реализации,
а не отчёт о готовности виджетов. Исполняемый код, настройки пользователя,
состояние панели Windows и оборудование в ходе исследования не изменялись.

## Наблюдения на текущем компьютере

- Windows 11 Pro, `10.0.26300`, build `26300`. Это не проверка Windows 11 25H2.
- Intel Arc Graphics, версия драйвера `31.0.101.5382`.
- WMI `root/WMI:WmiMonitorBrightness`: активный экран и 101 поддерживаемый уровень
  яркости доступны для чтения. Запись яркости не проверялась.
- Чтение `MSAcpi_ThermalZoneTemperature` без повышения прав вернуло «Отказано
  в доступе». Ни повышение прав, ни установка драйверов не выполнялись.
- `PresentMon.exe` не найден в `PATH`. Это не доказывает отсутствие всех
  возможных установок PresentMon или совместимого уже работающего сервиса.

Не включать личные города, имена репозиториев, данные буфера, токены или списки
задач в этот документ и тестовые эталоны.

## 1. Clipboard

Получение: `QClipboard::dataChanged` и текст/изображение через Qt, проверка
Windows-форматов **до чтения и сохранения содержимого** в адаптере Windows.
Зарегистрированные форматы:

- `ExcludeClipboardContentFromMonitorProcessing`: наличие запрещает сохранение.
- `CanIncludeInClipboardHistory`: DWORD 0 запрещает локальную историю.
- `CanUploadToCloudClipboard`: DWORD 0 запрещает облачную синхронизацию;
  FluxBar не должен передавать историю в сеть вообще. Консервативная политика
  также может исключать такой элемент из собственной истории.

Это документированные сигналы производителя содержимого, а не универсальный
детектор паролей. Не обещать, что все приложения размечают секреты.
[Microsoft: Clipboard Formats](https://learn.microsoft.com/en-us/windows/win32/dataxchg/clipboard-formats).

Рекомендуется: ограничение длины текста, размера/разрешения изображений,
количества и общего объёма записей; атомарное сохранение в AppLocalData;
отдельная пауза и срок хранения; закреплённые записи с явной политикой срока.
Исключения приложений сопоставлять с владельцем буфера (`GetClipboardOwner` и
PID), не считать произвольное foreground-окно достоверным источником.
Неизвестный владелец должен иметь явную политику исключения. При отключении
последнего экземпляра отписываться от изменений. Не сохранять исходный буфер
автоматически при включении, если пользователь не инициировал новое копирование.

## 2. Thermal Monitor

У Windows нет универсального подтверждённого Win32-интерфейса температуры ядер
CPU. `Win32_TemperatureProbe.CurrentReading` не заполняется современными
реализациями WMI; нельзя использовать его как рабочий источник температуры.
ACPI thermal zone, даже если доступна, обозначает зону, а не обязательно CPU.
[Microsoft: Win32_TemperatureProbe](https://learn.microsoft.com/en-us/windows/win32/cimwin32prov/win32-temperatureprobe).

Существующий `SystemSampler` уже использует NVML для NVIDIA при точном
сопоставлении поддерживаемого адаптера. На текущем Intel GPU этот источник
неприменим. Возможный отдельный поддерживаемый провайдер для Intel:
Level Zero Sysman `zesDeviceEnumTemperatureSensors` →
`zesTemperatureGetProperties` → `zesTemperatureGetState`; результат в °C,
ошибки insufficient permissions/unsupported/dependency unavailable допустимы.
Наличие Intel GPU само по себе не подтверждает наличие Sysman-провайдера.
[oneAPI Level Zero: Temperature](https://oneapi-src.github.io/level-zero-spec/level-zero/1.21.26/sysman/api/apis/temperature.html).

Не загружать случайную DLL из рабочего каталога, не устанавливать драйвер,
не читать MSR и не запрашивать elevation. Для отсутствующего провайдера —
«Датчик недоступен / Sensor unavailable», без нулевых температур и графика
из придуманных точек. Порог — настройка уведомления FluxBar, а не изменение
аппаратного thermal limit.

## 3. Storage Monitor

Ёмкость/свободное место: `QStorageInfo` поверх штатного Windows API; исключать
невалидные/неготовые тома. Скорости: общий PDH sampler с
`PdhAddEnglishCounterW`, `LogicalDisk(*)\\Disk Read Bytes/sec` и
`LogicalDisk(*)\\Disk Write Bytes/sec`; первый sample — loading, не 0.
Проверять статус каждого counter и ограничивать входные размеры.
[Microsoft: PdhAddEnglishCounterW](https://learn.microsoft.com/en-us/windows/win32/api/pdh/nf-pdh-pdhaddenglishcounterw).

Температура: опциональный read-only `IOCTL_STORAGE_QUERY_PROPERTY` с
`StorageDeviceTemperatureProperty` / `StorageAdapterTemperatureProperty`,
`STORAGE_TEMPERATURE_DATA_DESCRIPTOR`. Проверять Version/Size/InfoCount и
фактический размер ответа; unsupported/access denied не подменять цифрой.
Не использовать IOCTL, изменяющие пороги/состояние устройства.
[Microsoft: NVMe temperature queries](https://learn.microsoft.com/en-us/windows/win32/fileio/working-with-nvme-devices),
[temperature descriptor](https://learn.microsoft.com/en-us/windows/win32/api/winioctl/ns-winioctl-storage_temperature_data_descriptor).

## 4. Focus

Pomodoro/countdown/stopwatch реализуемы локально без внешних API. Один сервис
таймеров, независимые timer ID, состояния running/paused/finished, атомарное
сохранение пользовательских интервалов. Рассчитывать время по дедлайну или
монотонным меткам, не вычитать по секунде из счётчика QTimer. UI timer только
перерисовывает представление. Дедупликация завершения после сна/повторного
открытия. При запуске таймера он имеет осознанную фоновую активность, которую
следует явно показывать пользователю; удаление/отключение требует определённой
политики остановки, не оставлять скрытую бесконечную работу.

## 5. Quick Notes

Локальный CRUD без системных разрешений: UUID, текст, даты, pinned, bounded
size, debounce autosave и `QSaveFile` в каталоге данных пользователя.
Поиск по тексту; экземпляр desktop хранит note ID, не вторую копию заметки.
Тексты не являются конфигурацией профиля и не должны утекать через экспорт
профилей/диагностику. Это локальное хранение, не обещание шифрования или
синхронизации, если они отдельно не реализованы.

## 6. Planner

Локальные задачи с UUID, due timestamp/time zone, priority, completed,
reminder timestamp и явно ограниченными recurrence правилами.
Безопасный начальный импорт/экспорт — документированный JSON-формат FluxBar
с версией и строгой проверкой; iCalendar только для реально поддержанного
поднабора VTODO/VEVENT, UID/DTSTART/DUE/RRULE, без заявления полной
совместимости. Внешние URL/вложения не открывать при импорте автоматически.
[IETF: RFC 5545](https://www.rfc-editor.org/rfc/rfc5545).

Один scheduler по ближайшему дедлайну, а не отдельный polling timer на задачу.
Отключение напоминаний прекращает соответствующее планирование. Просроченное
напоминание после сна/смены часового пояса срабатывает один раз; recurrence
должна иметь защиту от неограниченного разворачивания.

## 7. Audio Control

Документированный Core Audio COM: `IMMDeviceEnumerator` (render/capture
endpoints), `IAudioEndpointVolume` (master/mic volume и mute),
`IAudioSessionManager2`/session enumerator + `ISimpleAudioVolume` (сеансы),
`IAudioMeterInformation` (input peak 0…1), callbacks для изменения устройств
и громкости. Не записывать PCM и не сохранять микрофонный звук ради meter.
При отсутствии hardware meter exclusive-mode данные могут быть недоступны.
[Microsoft: Endpoint volume](https://learn.microsoft.com/en-us/windows/win32/coreaudio/endpoint-volume-controls),
[peak meter](https://learn.microsoft.com/en-us/windows/win32/api/endpointvolume/nn-endpointvolume-iaudiometerinformation).

Важно: `IMMDeviceEnumerator` позволяет перечислять/получать endpoints,
но не содержит поддерживаемого setter системного default endpoint.
Выбор устройства для **собственных** потоков не меняет вывод всех приложений.
Не использовать неофициальный `IPolicyConfig` как якобы поддерживаемый API.
Для выбора системного default output/input открыть штатные Sound Settings;
это честное частичное выполнение соответствующей функции.
[Microsoft: IMMDeviceEnumerator](https://learn.microsoft.com/en-us/windows/win32/api/mmdeviceapi/nn-mmdeviceapi-immdeviceenumerator),
[Sound Settings URIs](https://learn.microsoft.com/en-us/windows/apps/develop/launch/launch-settings-app).

## 8. Display Control

Встроенный дисплей: WMI `root/WMI:WmiMonitorBrightness` и
`WmiMonitorBrightnessMethods.WmiSetBrightness`, значения из поддерживаемого
Level массива, соединение на worker/MTA. Доступность чтения на этом ПК
подтверждена, запись пока не тестировалась.
[Microsoft: WmiMonitorBrightness](https://learn.microsoft.com/en-us/windows/win32/wmicoreprov/wmimonitorbrightness),
[brightness methods](https://learn.microsoft.com/en-us/windows/win32/wmicoreprov/wmimonitorbrightnessmethods-methods).

Внешний: physical monitor handles, capabilities и
`GetMonitorBrightness`/`SetMonitorBrightness` (`Dxva2.lib`), только если
монитор/драйвер поддерживают DDC/CI. Обязательно освобождать handles,
ограничивать частоту записи slider, не выполнять запросы на UI-потоке.
Microsoft предупреждает о неполной реализации MCCS у части мониторов:
unsupported — статус, не программный тёмный overlay.
[Microsoft: SetMonitorBrightness](https://learn.microsoft.com/en-us/windows/win32/api/highlevelmonitorconfigurationapi/nf-highlevelmonitorconfigurationapi-setmonitorbrightness).

## 9. Notification Center

Разрешённый listener:
`Windows.UI.Notifications.Management.UserNotificationListener`, capability
User Notification Listener в package manifest, `RequestAccessAsync` с UI
thread по явному действию, `GetAccessStatus`/`GetNotificationsAsync`,
`NotificationChanged`, remove/clear только по действию пользователя.
Документация не даёт разрешения обойти capability/consent для unpackaged EXE.
[Microsoft: Notification listener](https://learn.microsoft.com/en-us/windows/apps/develop/notifications/app-notifications/notification-listener).

Текущий FluxBar — unpackaged Win32 deployment. Пока package identity,
manifest и фактический доступ не подтверждены, корректный fallback —
оригинальный центр уведомлений Windows через существующую shell integration;
счётчик «недоступен», не нулевое количество уведомлений. Не читать приватную
базу Explorer, не скрейпить конфиденциальный текст UI. Произвольные действия
toast не равны поддерживаемому публичному API произвольного replay.

## 10. Power Manager

Текущая схема: `PowerGetActiveScheme`, список реально существующих схем:
`PowerEnumerate(ACCESS_SCHEME)` + friendly names, переключение по явному
выбору `PowerSetActiveScheme`. Линковка `PowrProf.lib`; память API освобождать
`LocalFree`. Не создавать и не восстанавливать отсутствующие схемы.
Схема питания и современный Windows Power mode/overlay — разные понятия;
не называть переключение схемы управлением overlay, если его нет.
[Microsoft: Power functions](https://learn.microsoft.com/en-us/windows/win32/power/power-management-functions).

Существующий `SystemSampler::battery` уже даёт `GetSystemPowerStatus`
AC/charging/percentage/estimated seconds. Unknown (-1/255) остаётся
неизвестным, не рассчитывать собственное фиктивное время до разряда.
`ms-settings:powersleep` — документированный переход в настройки.

## 11. GitHub

REST `https://api.github.com`: repo metadata,
`/repos/{owner}/{repo}/pulls`, `/issues` (содержит также PR; фильтровать),
`/actions/runs`; отдельные states для каждого запроса, pagination и bounded
pages. Только GET/открытие ссылок для начальной реализации.
[GitHub: workflow runs](https://docs.github.com/en/rest/actions/workflow-runs).

Unauth public requests имеют низкий общий лимит на IP; учитывать ответные
`X-RateLimit-Remaining`, `X-RateLimit-Reset`, `Retry-After`, 403/429; cache,
ETag/conditional GET, последовательные запросы и backoff.
[GitHub: rate limits](https://docs.github.com/en/rest/using-the-rest-api/rate-limits-for-the-rest-api).

Уведомления `/notifications` требуют classic PAT с нужным scope; текущая
документация исключает fine-grained PAT и GitHub App tokens для этого
endpoint. Уважать `X-Poll-Interval` и `Last-Modified`; токен, подходящий
репозиториям, не обязательно подходит уведомлениям.
[GitHub: notifications](https://docs.github.com/en/rest/activity/notifications).

Токен: `CredWriteW`/`CredReadW`/`CredDeleteW`, generic target с отдельным
FluxBar namespace, никаких токенов в JSON/profiles/logs/command line.
Credential Manager — защита хранения, не изоляция от всех процессов того же
пользователя. Не забирать личные токены из окружения/других клиентов молча.
[Microsoft: CredWriteW](https://learn.microsoft.com/en-us/windows/win32/api/wincred/nf-wincred-credwritew).

## 12. Currency

Без ключа доступны официальные XML daily/history ECB. EUR — base,
история 90 дней; показывать дату fixing, источник, время загрузки и stale/
cached status. Это справочный дневной курс, не биржевая котировка realtime.
ECB приостановил RUB reference rate, поэтому отсутствие RUB в этой модели
нельзя подменять последним значением 2022 года.
[ECB: reference rates and XML downloads](https://www.ecb.europa.eu/stats/policy_and_exchange_rates/euro_reference_exchange_rates/html/index.en.html).

Для RUB-пар возможен отдельный официальный источник Банк России:
`https://www.cbr.ru/scripts/XML_daily.asp` и
`XML_dynamic.asp?date_req1=...&date_req2=...&VAL_NM_RQ=...`.
Учитывать `Nominal`, десятичную запятую, XML encoding и дату действия,
получать ID из справочника; не смешивать fixing разных источников без подписи.
[Банк России: XML interfaces](https://cbr.ru/development/sxml/).

Рекомендуется один ограниченный async-request с timeout и TLS, парсер без
внешних сущностей, QSaveFile cache с provenance; изменение — относительно
предыдущего реально загруженного fixing. При ошибке старый cache показывать
явно устаревшим, не менять его timestamp на время неудачного запроса.

## 13. Process Monitor

`CreateToolhelp32Snapshot`/Process32 enumeration,
`OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION)`, `GetProcessTimes` и
`GetProcessMemoryInfo` для доступных процессов. CPU — delta kernel+user / wall
elapsed / logical processors ×100; память подписать конкретно working set
или private usage. PID сопоставлять вместе с creation time, чтобы не смешать
два разных процесса после повторного использования PID.
[Microsoft: GetProcessTimes](https://learn.microsoft.com/en-us/windows/win32/api/processthreadsapi/nf-processthreadsapi-getprocesstimes),
[GetProcessMemoryInfo](https://learn.microsoft.com/en-us/windows/win32/api/psapi/nf-psapi-getprocessmemoryinfo).

Protected/access-denied processes показывать без метрик или пропускать с
явным указанием неполноты; не повышать права. Общий worker sampler раз в
2–5 секунд только при спросе, bounded history. Первый CPU sample loading,
не фальшивый 0. `taskmgr.exe` — штатный переход; termination можно вовсе
не реализовывать. Если добавить — отдельное подтверждение и защита собственных
процессов FluxBar/Watchdog/Explorer, не действие по клику на строку.

## 14. FPS Monitor

Поддерживаемый маршрут — официальный Intel PresentMon console/SDK,
ETW-анализ present events, без DLL injection. Console имеет выбор PID,
вывод CSV/stdout и v1/v2 metrics. Не запрашивать `--restart_as_admin` в
FluxBar. При недоступных ETW permissions — unavailable и объяснение,
не обход ограничений. Не останавливать чужую ETW session.
[PresentMon: official console interface](https://github.com/GameTechDev/PresentMon/blob/main/README-ConsoleApplication.md).

Надёжная первоначальная интеграция: пользователь указывает уже установленный
совместимый provider или CSV собственного захвата; формат определяется
проверенным header, parse ограничен размером/частотой, строки отбираются по
PID **и swap chain**. Не считать разные swap chains одной суммой FPS.
FrameTime из поддерживаемого header — реальные интервалы представления,
средний FPS = 1000 / mean(valid frame times), окно и тип FPS подписаны.
Generated/displayed/application FPS — разные метрики. Ошибки/пустой stream/
остановившийся target дают no data/stale. Частота монитора не источник FPS.

На этом ПК автоматическое получение FPS пока не подтверждено; отсутствие
exe в PATH и отсутствие нужных разрешений не оправдывают запуск elevation
или установку служб. Импорт реального совместимого CSV допустим как
ограниченный режим, но не следует называть его непрерывным live monitor.

## Общий договор источников

Один shared source на тип данных и проверенную конфигурацию источника;
несколько view instances имеют собственные presentation settings. UI не
вызывает COM/WMI/Win32. Ошибка одной метрики не должна очищать независимые
источники. Состояния `disabled`, `loading`, `ready`, `unavailable`, `error`,
`stale` различаются; время observation и fetch не смешивается.

Нельзя обоснованно обещать полноценную sandbox только на основании отдельного
процесса Plugin Host. Manifest permissions должны проверяться главным
процессом, IPC имеет bounded frames/schema/timeout, никакого произвольного
shell execution по сообщению плагина. Производительность этих новых источников
ещё не измерялась; настоящий CPU/GPU/energy/FPS отчёт нужен после реализации.

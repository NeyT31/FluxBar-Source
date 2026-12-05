# FluxBar Widget API v1 / API виджетов

## Реестр / Registry

`WidgetCatalog` содержит метаданные 27 встроенных типов. Запись каталога не
запускает сбор данных. `typeId` выбирает реализацию и источник; `instanceId`
идентифицирует отдельную конфигурацию представления.

PluginManager добавляет валидированные внешние определения через
setExternalDefinitions(ru,en) и refreshCatalog(), не изменяя встроенный кэш.
Тип plugin:PLUGIN_ID/WIDGET_ID использует общий renderer и один источник на
плагин. Наличие записи каталога не предоставляет разрешения и не запускает Host.
Контракт v1 и реальные ограничения: PLUGIN_ARCHITECTURE.md.

`WidgetEngine` хранит `widgetEngine.version = 1` внутри существующего файла
настроек schema 1. Миграция сохраняет исходный файл в `.v006.backup`, переносит
старые размеры, порядок и включение. Старые разделы, pins и прочие настройки
не удаляются. Новые экземпляры получают UUID, перенесённые — стабильные ID.

## Экземпляр / Instance

```json
{
  "instanceId": "example-instance",
  "typeId": "cpu",
  "zone": "desktop",
  "enabled": true,
  "order": 0,
  "format": "expanded",
  "width": 320,
  "height": 240,
  "refreshMs": 2000,
  "settings": {},
  "desktop": {"screen": "", "x": 24, "y": 96, "locked": true, "snap": true}
}
```

Все координаты и размеры — логические пиксели / all geometry is in DIPs.
Зоны: `bottom.left`, `bottom.center`, `bottom.right`, `island.compact`,
`island.hover`, `island.expanded`, `desktop`. Каталог ограничивает доступные
зоны, форматы, размеры и частоту. `launcher` допускает один экземпляр в центре.

## Изменения / Transactions

- `add(typeId, zone)`, `duplicate(instanceId)`, `remove(instanceId)`.
- `updateInstance(instanceId, patch)` принимает только документированные поля.
- `move(instanceId, zone, beforeInstanceId)` перемещает одним изменением файла.
- `undo()`, `redo()`, `checkpoint()`, `rollback()`, `resetLayout()`.
- `editMode` — единое состояние редактирования поверхностей.

Проверка выполняется до записи. QSaveFile сначала записывает новый документ,
затем заменяет активную конфигурацию. Ошибка записи не меняет живое состояние
или историю undo/redo. История ограничена 50 операциями и живёт в текущем процессе.

Unknown disabled types survive import; invalid persisted instances are isolated
from active demand. Unsupported configurations are reported rather than silently
rewritten. Отдельная ошибка не должна подменяться демонстрационными показателями.

## Источники / Shared sources

`requested(typeId)` учитывает включённые экземпляры и активность поверхностей.
`demands` объединяет ссылки, каналы и интервалы по источнику. Для общего источника
интервалы каналов сохраняются раздельно: экранное время не ускоряет погоду.
`setSurfaceActive(zone, false)` исключает скрытую поверхность из спроса.
Сервисы принадлежат приложению, экземпляры не создают собственные процессы.

Встроенный каталог и конфигурация не предоставляют право исполнять сторонний
QML, DLL или EXE. Контракт внешних плагинов описывается отдельно.

## Island views and events / Представления и события островка

Три зоны island.compact, island.hover, island.expanded используют общие
WidgetPresentation и экземпляры движка. Геометрия зависит от сохранённого размера
и доступной ширины, а не от частоты обновления показателей. Переполнение открывает
подробности исходного instanceId. Перемещение и изменение размера используют
те же транзакции, что панель и Studio.

WidgetManager.setIslandViewState(visible, hover, expanded, calendarOnly,
ambientClock) обновляет runtime-demand без записи конфигурации и undo. Музыка
для автоматического режима, счётчик экранного времени и разрешённые события
имеют отдельные semantic consumers. setInstanceViewActive(id, active) удерживает
данные открытого окна подробностей; такой lease не включает отключённый виджет.
Удаление последнего потребителя прекращает соответствующий сбор.

islandEventPolicies хранит enabled и priority (0–10) отдельно для каждого типа.
setIslandEventPolicy(kind, patch) проверяет поля и сохраняет их атомарно.
Политика применяется перед dedup/queue; отключение удаляет актуальное событие
и ожидающие события этого типа. Очередь ограничена восемью событиями, TTL —
1.5–6 секунд; приоритет из политики имеет преимущество перед producer.

Реальные producers: codex-reset/codex-low, happ-client-started/stopped,
timer-finished, task-reminder, thermal-high, disk-low, battery-low,
power-change, github-notification, music-track. Событие Happ относится к процессу
клиента; подтверждённое VPN-соединение не выдумывается. GitHub notifications
требуют отдельного разрешённого источника и авторизации: первая порция становится
baseline, новые unread IDs вызывают событие. Unknown/stale samples не создают
переходы через температурный или дисковый порог.

Однократная миграция islandEngineLayoutVersion=1 уменьшает только нетронутые
legacy-карточки 320×240, включая payload сохранённых профилей. Пользовательские
размеры сохраняются; исходный документ копируется в .island-engine-v1.backup.

## Интерактивный размер / Transient resize

`beginInteractiveChange(id)` требует режима редактирования поверхности.
`beginEditorChange(id)` используется явным редактором без включения drag на панели.
`previewInstance(id, patch)` обновляет видимую модель в RAM, не файл и не undo.
`commitInteractiveChange()` сохраняет одно действие; `cancelInteractiveChange()`
откатывает его. `configuration()` всегда возвращает зафиксированную конфигурацию.
Внешнее изменение или скрытие целевой поверхности отменяет незавершённый жест.

Уведомления `catalogChanged`, `instancesChanged`, `demandsChanged`, `policyChanged`
отражают только соответствующие изменения. Общий `changed` сохранён для настройки
сервисов. Одно изменение внешнего вида не должно сбрасывать каталог или экземпляры.

Панель использует `planWithCenter`: центральные строки и переполнение имеют
симметричный резерв, приложения получают оставшуюся ширину, «Пуск» остаётся точно
в центре окна полного монитора. Открытое меню и Inspector редактируют тот же ID.

## Studio и общая история / Studio and configuration history

`ConfigurationHistory` наблюдает за подтверждённым документом SettingsManager.
Studio, обычные настройки и прямое редактирование используют одну конфигурацию.
`undo/redo` восстанавливают весь документ, включая оформление; перед ними UI
отменяет незавершённый RAM-preview движка. `beginGroup/endGroup/cancelGroup`
объединяют жест, `checkpoint/rollback` возвращают состояние на момент открытия
Studio. Отказ записи не сдвигает историю. Успешная синхронная запись другого
редактора сохраняется и сообщается как конфликт, а не перезаписывается.

История живёт только в процессе: максимум 50 действий и консервативный бюджет
снимков 8 МиБ. Содержимое буфера обмена, заметок, секреты и телеметрия не должны
добавляться в документ конфигурации. Это не журнал личных данных.

Studio загружает страницы по требованию. Предпросмотр использует уже существующие
сервисы, не создаёт собственных сборщиков и не запускает приложения кнопкой «Пуск».
Создание нового экземпляра в каталоге, в отличие от просмотра карточек, изменяет
реальный спрос его источника. Disabled entries never display another instance's
live value. Arbitrary Island rendering remains a separate implementation stage.

## Рабочий стол / Desktop surface

`DesktopWidgetController` управляет геометрией, маской, demand и жестами отдельных
`DesktopWidgetWindow`; фабрика сохраняет окно по instanceId при обновлении данных.
`sync/createRequested/removeRequested/attach/detach` согласуют их жизненный цикл.
`beginMove/beginResize/updateGesture/endGesture/cancelGesture` используют тот же
RAM-preview и один commit движка. В QML нет расчётов Win32/DPI или отдельного сбора.

`desktop.screen` — имя QScreen (пустое означает выбранный монитор панели),
`x/y` — DIP относительно полной геометрии этого монитора. Отображение ограничено
availableGeometry; fallback отсутствующего монитора не сохраняется автоматически.
Snap: сетка 8 DIP и близкие края, затем обязательное ограничение координат.
Обычные окна, включая Settings/Studio того же процесса, располагаются выше
виджетов через документированный SetWindowPos без активации. No WorkerW embedding,
Explorer replacement, additional AppBar or permanent topmost flag is used.

## Дополнительные источники / Additional sources

ProductivityService, ResourceMonitorService, NativeControlsService и
OnlineWidgetService получают нормализованные enabled/effective instances из
общего reducer main.cpp. Геометрия/metadata не перезапускают источники.
dataFor(type, options, instanceId) выбирает представление общего snapshot.
QML сначала читает NOTIFY-свойство snapshot, затем invokable, чтобы сохранялась
реактивность. Команды проверяют экземпляр, цель, диапазон и generation.

Clipboard применяет объединение privacy-политик всех включённых потребителей,
пока есть хотя бы один активный; выключенные экземпляры не получают payload.
Пользовательские включённые focus timers могут продолжаться в фоне. Остальные
скрытые поверхности исключаются из новых запросов. CPU/GPU/battery services
используются совместно: thermal запрашивает существующий GPU, power — battery.
Содержимое PersonalDataStore не попадает в configuration history/profile export.
Поддержка и ограничения каждого типа: docs/WIDGETS.md.

## Smart Profiles

SmartProfileManager применяет allowlisted presentation payload поверх текущего
документа SettingsManager одним commit. Глобальные shell/integration/credential/
install поля исключены. Import создаёт новый ID без применения; export использует
QSaveFile. Undo Studio наблюдает тот же документ.

setContext принимает applications[{key,path,running,active}], fullscreen,
power(ac/battery/unknown), batteryPercent, наблюдаемый batteryPresent,
minuteOfDay, additionalMonitor, processesKnown. Windows API остаются в platform.
requiresBattery/requiresProcesses включают дополнительных потребителей общих
служб; отключённая/paused/manual/редактируемая автоматизация их не требует.
Пустые/неизвестные данные не превращаются в совпадение. Правила AND, priority
0..1000, стабильный порядок при равенстве; debounce1500мс/cooldown10000мс.
setEditorActive объединяет активные окна обоих редакторов; profile apply не
должен происходить посреди transient gesture.

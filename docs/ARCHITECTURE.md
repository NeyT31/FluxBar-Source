# Архитектура FluxBar v0.0.7

WidgetCatalog/WidgetEngine разделяют metadata, instance configuration и runtime
demand. SettingsManager сохраняет атомарно; ConfigurationHistory объединяет
редакторы. Studio, desktop и Island используют WidgetPresentation. Четыре новых
общих семейства источников описаны в WIDGETS.md, профили — в PROGRESS.md.
Внешний registry и allowlisted Host: ../PLUGIN_ARCHITECTURE.md; полный контракт
экземпляров/транзакций: ../WIDGET_API.md.

## Flux Island 4.0 — Smart Ambient

DynamicIsland.qml coordinates Idle/Hover/Expanded and the existing media path.
AmbientHeader owns atmosphere/time/date; IslandDashboard/IslandWidgetZone compose
shared WidgetPresentation instances with the existing CalendarPanel.
Shared ClockService exposes local hour/full date; SVG atmosphere and bounded
transforms reuse theme/reduced-motion settings. A 240 ms hit test runs only while
Hover is open, preventing native window-resize leave events from collapsing it.
No periodic pointer polling runs in Idle. Expanded keeps the existing outside-click
controller. Optional AppBar uses the committed compact target (header and custom
compact widgets plus gap), never animated/expanded height.

AmbientService uses asynchronous Qt Network for Open-Meteo geocoding/current
weather, only after explicit city selection. Requests have 12 s timeouts and are
aborted/cleared when the final weather view is disabled. Local screen activity is
sampled every 5 s via platform SystemMetrics and retained in memory for this run.
Codex/Happ consumers are ORed with bottom-panel consumers; no duplicate adapters.
islandWidgets and weatherPlace are persisted through the existing atomic store.
Onboarding opens city settings until selection or explicit deferral. No personal
city or coordinates are embedded in defaults.

Сохранены слои Presentation, Application Core, Widget System, Windows Platform,
System Services и Storage. Добавлен отдельный адаптер Codex App Server.

## Presentation

`qml/Main.qml` компонует компактные самостоятельные группы. AppDock показывает
группы окон; BarWidget — компактные показатели. IconButton и SVG используют
единый линейный стиль. Системные иконки приложений сохраняют оригинальный вид.
HistoryChart рисует историю CPU/RAM; пустые интервалы не заполняются фиктивно.
Обработчики drop откладывают изменение моделей через Qt.callLater, чтобы не
уничтожать источник во время завершения drag. Настройки сохраняют область,
порядок и включение виджетов; Drag/drop приложений сохраняет applicationOrder.

## Application Core и службы

main.cpp соединяет QObject-службы, контекст QML, single-instance lock и tray.
SettingsManager сохраняет schema 1 через QSaveFile; новые ключи совместимы с
профилем v0.0.1. ThemeManager сохраняет три темы и общий мятный акцент.
WidgetManager содержит реестр встроенных виджетов. HardwareMonitor запрашивает
только включённые показатели, хранит максимум 90 отсчётов каждого в RAM.
ClockService и MediaService работают, пока есть хотя бы один включённый потребитель: островок либо нижний виджет.

SystemWidgets объединяет независимые маски GPU/Network/Battery/Happ и запускает
один worker QtConcurrent; устаревшие результаты после перенастройки отбрасываются.
SystemSampler содержит все PDH/DXGI/IP Helper/Power Win32 вызовы, MediaSystem —
C++/WinRT GSMTC, MediaService управляет периодичностью/кэшем обложки/командами.
CodexAdapter из integrations — отдельный ограниченный QProcess JSON-RPC client;
обнаружение установленного Windows-клиента остаётся в platform/windows.
Codex/Happ входят в левую группу новых профилей; ранее сохранённое отключение уважается. [Контракты](INTEGRATIONS.md).

WidgetManager сохраняет width, region, order, enabled в прежнем schema 1.
PanelLayout (pure Qt Core/Gui) получает реальные измерения QFontMetrics, preferred
и compact widths. Он выделяет симметричный бюджет вокруг Start, размещает только
целые элементы, возвращает видимые/overflow списки. AdaptiveGroup отображает
эти размеры без отложенной анимации implicitWidth. AppDock оставляет нативный Start ровно
в центре, AppButton переиспользуется в dock и OverflowWindow. Music/Clock
исключены из нижних областей при включённом островке; launcher не перемещается.
Расположение мигрируется один раз через layoutVersion=4 и QSaveFile с backup.
Корневое окно полноширинное у screen.geometry().bottom; физический HWND дополнительно
привязывается к rcMonitor.bottom, устраняя seam при дробном DPR.
Маска объединяет только фактически видимые группы.

DynamicIsland.qml — независимое прозрачное окно; DynamicIslandController в
platform/windows управляет геометрией, округлой маской, внешними кликами,
fullscreen и отдельным необязательным верхним AppBar. Раскрытие не меняет
стабильный компактный резерв. При скрытии/отключении/выходе резерв освобождается;
после Explorer restart регистрация повторяется. Music/Clock/CalendarPanel общие,
дублирующих системных служб нет. presentEvent — точка расширения без новых
источников событий; системные уведомления пока не собираются.

Расширенные окна ограничиваются рабочей областью выбранного монитора. Settings
сохраняет нативную рамку Windows, платформенный слой включает тёмный заголовок.
SettingsWindowController держит QPointer одного окна; QML factory создаёт его
лениво. Контроллер восстанавливает WindowState, закрывает перекрывающие popup
через сигнал opening и запрашивает активацию без постоянного AlwaysOnTop.
FluxTooltip — отдельный Qt.ToolTip Window с NoFocus/TransparentForInput. Его
позицию вычисляет платформенный контроллер по mapToGlobal и геометрии экрана.
FluxButton/Switch/Combo/Slider/Field/Progress/Dialog задают общий QML-стиль.

LauncherService индексирует Start Menu и пакетный AppsFolder в QtConcurrent.
COM и Windows shell вызовы сосредоточены в WindowSystem. Классические программы
запускаются по проверенному абсолютному .exe/.lnk пути; пакетные — по проверенному
AUMID через IApplicationActivationManager. Обложки/иконки предоставляет платформа.

## Windows Platform

WindowSystem оборачивает EnumWindows, DWM cloaked filtering, оригинальные иконки,
Shell shortcuts, AppsFolder, активацию/сворачивание/WM_CLOSE и снимки taskbar.
WindowManager подписывается на out-of-context WinEvent hooks (без DLL injection),
дебаунсит события на 150 мс и имеет контрольный опрос каждые 4 с. Группировка:
packaged AUMID, иначе executable path; неизвестный процесс остаётся отдельным HWND.
Особые desktop AppUserModelID, профили браузеров и legacy host-окна могут требовать
дальнейшей детализации. Закрытие использует WM_CLOSE; несохранённые документы
обрабатывает само приложение. Отказ Windows в активации виден как ошибка.

PanelController отслеживает экран/геометрию/DPI. AppBar использует ABM_NEW,
ABM_QUERYPOS, ABM_SETPOS, ABM_WINDOWPOSCHANGED, ABM_ACTIVATE и ABM_REMOVE,
реагирует на ABN_POSCHANGED/ABN_FULLSCREENAPP и TaskbarCreated. Координаты AppBar
передаются в физических пикселях выбранного монитора; обычная панель — в Qt DIPs.
Общий DWM backdrop отключён, поверхность задаётся каждой QML-группе. Нативная
маска QRegion объединяет только видимые скруглённые группы: фон и hit testing
между ними отсутствуют. Резерв AppBar включает высоту панели и нижний отступ, за вычетом уже занятой
другими полосы. Отдельный скрытый QWindow владеет AppBar; видимая панель
позиционируется независимо по полной геометрии. availableGeometry применяется
только для обычных всплывающих окон, не для позиционирования/повторного резерва.
После отказа ABM_NEW во время запуска Explorer повтор — через 250 мс.
При полноэкранном переднем приложении на выбранном мониторе панель скрывает окно.

## Восстановление

RecoveryManager сохраняет список HWND/PID/class/visible в локальный атомарный
журнал, включая исходный taskbarState. Перед скрытием документированный
ABM_SETSTATE временно включает ABS_AUTOHIDE, освобождая полосу Explorer.
Запускает отдельный FluxBarWatchdog, который открывает process handle
родителя и события ready/restore. До ready ничего не скрывается. Watchdog ждёт
смерти родителя или restore-event, возвращает только ранее видимые совпадающие
окна. PID/class проверяются, Explorer не перезапускается. Основной процесс также
восстанавливает при штатном выходе, ошибке handshake и потере Watchdog.

Изменение/перезапуск Explorer прекращает текущую замену; новые taskbar-окна не
скрываются автоматически. `--restore-taskbar` работает отдельным процессом и
читает журнал даже при занятом single-instance lock. `--safe-mode` запрещает
AppBar и замену. Полный crash matrix и ограничения описаны в SECURITY/PROGRESS.

## Проверки и границы

Qt Test проверяет хранение, реальные данные и native windows/AppBar. Отдельные
процессы RecoveryCheck/RecoveryHost проверяют протокол Watchdog на изолированных
живых окнах. Они поставляются как средство самопроверки, не являются интеграцией
со сторонним сервисом. Общие icon providers переиспользуются приложением и GUI QA.

Одна панель на выбранном мониторе. Индексация не обещает все приложения, которые
не зарегистрированы Windows/Start Menu. Shell-иконки и EnumWindows пока собираются
на GUI thread с таймаутом WM_GETICON; следующий шаг — профилирование и кэш. SQLite,
ActivityTracker, SDK, полноценный tray host и автозапуск не
входят в этот этап. Qt signal/slot остаётся шиной событий, без пустого EventBus.



## v0.0.5: Liquid Motion и Native Start

ThemeManager расширен до дизайн-системы: цвета, типографика/spacing/radii,
quality, motion presets и системное reduced motion через SystemPreferences.
Нативные запросы системных параметров/питания находятся в platform/windows.
SettingsManager.visual сохраняется атомарно; профили меняют визуальные параметры
одной записью. FluxGlassSurface — облегчённые слои без desktop capture/blur.
[Материал и токены](DESIGN.md).

Main больше не создаёт LauncherWindow. WindowManager.openStartMenu делегирует
WindowSystem документированное Ctrl+Esc. Видимость StartMenuExperienceHost
наблюдается без внедрения кода; клавиатурные hook не устанавливаются.
RecoveryManager различает повторный показ захваченного taskbar HWND и смену
Explorer. EVENT_OBJECT_SHOW observer действует только внутри ready Watchdog lease,
проверяет HWND/PID/class и скрывает с NOACTIVATE без изменения AppBar/ABS_AUTOHIDE.
Observer снимается перед restore. [Разбор](NATIVE-WINDOWS.md).

AdaptiveGroup синхронизирует постоянный ListModel по ID, обновляя только изменённые
роли. Телеметрия не пересоздаёт делегаты и не сбрасывает hover/drag/tooltip.
AppButton оставляет исходные Shell/window иконки и добавляет ограниченные zoom/lift,
neighbor response и запусковую пружину; индикаторы различают active/minimized/
reported alert. EVENT_SYSTEM_ALERT не считается полным контрактом всех taskbar flash.

SystemWidgets хранит отдельные ограниченные истории GPU/download/upload. Память
очищается при отключении источника; CPU/RAM используют прежний HardwareMonitor.
Новые FluxMetric/BentoCard/ProgressRing/Sparkline/Battery переиспользуют службы.
Media worker нормализует MIME обложки по содержимому, вычисляет слабый цветовой
акцент, кэш MediaService переиспользует результат между обновлениями.

DynamicIslandController имеет ограниченную очередь с приоритетами, dedup 30 с и
возвратом предыдущего представления. Main публикует только переходы из существующих
достоверных источников; Happ connection не синтезируется из процесса/TUN.
QML различает media/calendar/notification/transition состояния. Top AppBar кэширует
compact reservation key; анимированные width/height не меняют его footprint.

Экономичный режим меняет интервалы SystemWidgets/MediaService на 5 с, quality на
Performance, не создавая дублирующих timers/services. Исходное отключение источника
продолжает останавливать сбор. В runtime нет постоянных декоративных анимаций.
Снимки smoke дополнительно содержат frameSwapped интервалы активной трансформации;
это диагностическая cadence, не сертификация FPS всех приложений/мониторов.

## v0.0.6 — Unified Glass

PanelLayout includes tray/action widths in its budgets. Main draws one full-width
surface for Unified/Seamless, including the bottom margin, and changes the native
input mask to the same full rectangle. Floating keeps per-group rounded masks;
the Show Desktop edge has a rectangular target. AppBar still owns a separate
invisible HWND and uses full monitor geometry/ABM_QUERYPOS/ABM_SETPOS.
AdaptiveMaterial stabilizes WindowManager desktop/maximized context for 240 ms;
alpha transitions for 250 ms, without desktop pixel sampling or new polling.
Profiles merge design keys so panel/island behavior preferences are preserved.

DynamicIsland stays an independent no-focus tool window. Compact footprint is
300x58 Ambient Idle / 380x134 Hover / content-bounded media around 220–300x42. Top attachment adds square
top corners to the native mask and QML surface. Expanded media/calendar keep the
same top/center; top reservation uses a fixed 60 DIP scaled footprint, not animated
height. RoundedArtwork masks only its own image using Qt Quick MultiEffect;
there is no desktop blur. Existing services/queues remain shared. Pause idle uses
one single-shot timer. Island behavior supports desktop-only/compact/always plus
independent fullscreen suppression and optional reserve.

ShellIntegration owns a QProcess, not cross-process UIA on the GUI thread.
Independent mode uses a one-shot helper. Before replacement, the MTA helper caches
the real overflow InvokePattern while Explorer's taskbar is still visible: the
hidden taskbar exposes an empty UIA tree on this installation. The cached worker
blocks on stdin without polling. Startup/commands have 4-second deadlines; disable,
restore or parent-pipe EOF stops the worker. Explorer identity changes invalidate
the cache. Native availability/error is reported to settings. The original Windows
overflow popup owns positioning, icons and menus; it is not anchored to FluxBar.

Replacement startup (2026-12-02): SettingsManager exposes replaceOnLaunch,
default false. Main honors --safe-mode / --independent first. A startup request
uses RecoveryManager.requestReplacement, which runs fresh validation and emits
replacementReady only on success. ShellIntegration then prepares the tray before
enableReplacement arms Watchdog and hides the taskbar. restore cancels this
request and invalidates validation. Preference and active lease are distinct.
Remote reveal handling uses ShowWindowAsync and bounded verification retries;
actual HIDE events confirm progress during continuing SHOW/LOCATION bursts.

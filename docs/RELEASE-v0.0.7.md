# FluxBar v0.0.7 — Widget Engine & Studio

Локальный выпуск: 5 декабря 2026. Существующий проект продолжен без пересоздания.
Исполняемый файл: `dist/FluxBar/FluxBar.exe` в корне проекта. Обновляется вся
папка пакета с Qt/MSVC runtime и шестью помощниками; настройки остаются в
AppLocalData. Новая установка по умолчанию использует независимую панель.
Рабочая копия запущена с --independent --studio; после запуска процесс жив,
QML/error log пуст. Перед запуском существующая конфигурация скопирована в
AppLocalData/FluxBar/Backups. Start11 и Windows autostart сохранены.

## Реализовано

- Widget Engine:27 встроенных типов, независимые экземпляры и параметры,7зон,
  атомарное сохранение, миграция с backup, ограниченная история undo/redo.
- Общие источники и runtime demand: скрытые представления освобождают данные;
  отдельные разрешённые потребители обслуживают музыку, таймеры, screen time
  и события. Disabled экземпляр не включается через Details lease.
- Адаптивная нижняя панель: Start точно в центре, размеры/overflow, контекстные
  меню, редактирование и DnD внутри поверхности. Между допустимыми зонами можно
  перемещать через Inspector; физический cross-window drag отдельно не сертифицирован.
- Studio: каталог, поиск/категории, общий живой preview/Inspector, редакторы
  панели/Island/desktop, история, reset/rollback, адаптивное окно,3темы,RU/EN.
- Desktop: свободное положение/размер, сетка/привязка, lock, выбор монитора,
  сохранение DIP, размещение под обычными приложениями.
- Smart Profiles:5шаблонов, CRUD/import/export, snapshot, AND-правила с
  priority/debounce/cooldown, manual override/pause и отсрочка при редактировании.
- Island:3зоны, сохранённый музыкальный режим, общий renderer, overflow,
  runtime leases, выбор типов/приоритетов событий и стабильный compact AppBar.
- Plugin API1 foundation: JSON manifests, явные grants, Studio management,
  fixed Qt Core Host, bounded IPC/timeouts/restarts, Windows Job limits и
  реальный local-clock demo. Произвольные QML/DLL/EXE не исполняются.

## Новые виджеты — все14 доступны в каталоге

| Виджет | Реализовано | Ограничение |
|---|---|---|
| Буфер обмена | История текста/изображений, поиск, pin, copy/delete/clear, срок/пауза/исключения | Только будущие изменения после включения; privacy marks/unknown owner фильтруются; native clipboard не менялся тестами |
| Температуры | Доступный GPU sensor, история/пороги/события | CPU без подтверждённого провайдера недоступна |
| Накопители | Место/квоты, PDH read/write, история, low-space | Disk temperature без датчика недоступна; только локальные тома |
| Фокус | Pomodoro/countdown/stopwatch, pause/reset, deadline/event | Enabled timer продолжается в фоне; disable приостанавливает |
| Заметки | CRUD, поиск/pin, debounce/autosave | Локальное отдельное хранилище; ошибка записи сохраняет черновик RAM |
| Задачи | Сроки/приоритет, календарь, completion, reminders/recurrence/import/export | Собственный JSONv1, не полный iCalendar |
| Аудио | Core Audio volume/mute/devices/sessions/input meter | Выбор управляет endpoint, не меняет default через неподдерживаемый API |
| Яркость | WMI/DDC, presets/readback | Только поддерживаемые аппаратные интерфейсы; нет overlays |
| Уведомления | Честный unavailable и Windows fallback | История listener недоступна в этой unpackaged сборке; нет фиктивного unread |
| Питание | Реальные schemes/батарея и переключение | Schemes, не эмуляция современных power overlays |
| GitHub | Repos/PR/issues/Actions/personal notifications, rate limits/cache | Private требует авторизации; токен в Credential Manager; private live не проверялся |
| Валюты | ECB/CBR reference rates, cross base, cache/stale/history | Дневные фиксации, не биржевые live quotes; coverage источника |
| Процессы | CPU/RAM/top/search/sort, Task Manager | Нет kill; защищённые процессы дают partial/unavailable |
| FPS | Совместимый PresentMon CSV capture | Continuous ETW/live FPS не реализован; не подменён частотой монитора |

Подробные API/privacy/пределы: [WIDGETS](WIDGETS.md).

## Архитектура

WidgetCatalog хранит metadata; WidgetEngine — versioned instance configuration
и runtime consumers. SettingsManager делает write-before-swap через QSaveFile;
ConfigurationHistory хранит общий ограниченный сеанс отмены. Представления
WidgetPresentation/WidgetValues используют существующие службы; источники
Productivity/ResourceMonitor/NativeControls/Online разделяются экземплярами.
Windows API остаются в platform/windows. Секреты и пользовательские данные не
включены в Git или экспорт профилей. Plugins не получают credentials/clipboard.

[Widget API](../WIDGET_API.md), [Plugin architecture](../PLUGIN_ARCHITECTURE.md),
история фактических этапов A–K (https://github.com/NeyT31/FluxBar-Releases/releases/tag/v0.0.7-rc3).

## Проверки

- MSVC x64 Release, C++20, Qt6.8.3, Windows11Pro build26300x64.
- Все25CTest-наборов прошли на финальном коде, по полному прогону и повтору
  одного GUI-набора. Первый прогон:24/25 и внешний длительный GUI timeout;
  rerun без изменения кода:1/1passed12.62с. Это не один непрерывный25/25 run.
- Полное приложение normal exit/crash:2/2. Taskbar/work area/autohide восстановлены;
  maximized fixture заканчивается над панелью; top Island reservation очищен.
- Packaged main smoke без Qt SDK PATH: clean QML/ready metrics. Packaged Host:
  real initialize/sample/EOF в UTF-8. EXE hash совпадает с проверенной сборкой.
- Ранее в G проверены публичные GitHub/ECB/CBR через настоящую сеть. Private
  GitHub, аппаратные write-команды яркости/громкости/питания не провоцировались.

## Измерения

Обычный desktop, independent mode, отдельные настройки без Codex,18 logical CPUs.
4с warmup и21.5–29.5с измерения/режим; память — снимок, не длительный leak test.

| Режим | CPU всей системы | CPU одного логического ядра | Working set,МиБ | Private,МиБ |
|---|---:|---:|---:|---:|
| Ultra |0.147%|2.644%|356.17|375.38|
| Balanced |0.173%|3.111%|360.61|378.73|
| Performance |0.105%|1.886%|348.92|349.40|

GPU:4дискретных CIM samples/режим; среднее самого занятого движка FluxBar0%.
Дискретные целые отсчёты не доказывают отсутствие коротких всплесков. Smoke
раскрытия:86frames,52 active intervals(1–100мс), median11.278мс,p9545.195мс.
Это не подтверждение стабильных60FPS. Автономность/ватты не измерялись.

## Известные ограничения и дальнейшая работа

- Windows11 25H2 отдельно не сертифицирована: доступная машина — build26300.
- DPI2проверен в реальном capture; другие размеры/DIP/negative coordinates —
  автоматизированными тестами. Физический mixed-DPI/multimonitor, desktop Win+D/
  virtual desktops и outward native resize не сертифицированы.
- Explorer restart в финальном прогоне не выполнялся. Старый synthetic
  autohide/двойнойWin+D stress с удержанной Win не повторялся и не считается
  исправленным. Обычные recovery exit/crash прошли. Start11 сохранён.
- Первый Clock/Music компактной зоны использует специальный header и общий
  islandSize. Другие экземпляры используют собственные размеры. Большое
  содержимое прокручивается внутри выбранной карточки.
- Подключение Happ не подтверждается процессом/TUN. CPU/disk sensors, Windows
  notification history и continuous FPS остаются частичными возможностями.
- Plugin Host — собственный allowlisted код с Job limits, не полноценная sandbox.
  Публичный SDK, store и произвольный сторонний native-код оставлены на будущее.

## Снимки

Контрольные окна без личных данных; часть источников намеренно отключена или
не настроена. Показатели не заменены демонстрационными.

- `build/ascii/studio-checks/studio-glass-ru.png`
- `build/ascii/studio-checks/studio-fluent-en.png`
- `build/ascii/release-capture/island.png`
- `build/ascii/release-capture/panel.png`

Сохранённые копии: [Studio](screenshots/studio.png), [Island](screenshots/island.png).

Логи и raw measurements находятся в build/ascii (исключены из Git). Проверенные
исполняемые файлы перечислены с SHA256 в dist/FluxBar/HASHES.sha256.

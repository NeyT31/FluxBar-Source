# Сборка Windows x64

Проверенное локальное окружение описывается в PROGRESS.md.

Нужны Visual Studio 2022 Build Tools с Desktop development with C++, MSVC v143,
Windows SDK, CMake >=3.24 и Qt >=6.8 для MSVC2022 x64. В Qt нужны Core, Gui,
Widgets (только tray/menu и file icon provider), Quick, QuickControls2,
Concurrent, Network и Test. Quick Dialogs поставляется из Qt Quick для FileDialog.
Не используются Qt WebEngine и Qt Widgets для основной UI.

На этой машине зависимости установлены в `C:/BuildTools` и
`C:/Qt/6.8.3/msvc2022_64`. CMake дополнительно установлен Python-пакетом,
исполняемые файлы находятся в `%APPDATA%/Python/Python312/Scripts`.

```powershell
./scripts/build.ps1
./scripts/deploy.ps1
```

`build.ps1` создаёт при кириллице в пути виртуальный диск F: (subst) и собирает
в `build/ascii`. Если F: занят, передайте `-Drive H` в build и deploy. Исходники
не копируются. Alias остаётся до его удаления или перезапуска Windows; перед
повторной сборкой повторите build.ps1. Прямой preset предусмотрен для ASCII-пути,
а qmlimportscanner Qt 6.8.3 в исходном пути с кириллицей здесь не прошёл настройку.

MSVC environment для Visual Studio generator CMake определяет самостоятельно.
Для Ninja нужно предварительно вызвать VsDevCmd.bat с `-arch=x64`.
Предупреждение о ненайденных Vulkan headers допустимо: Vulkan не используется.

`scripts/deploy.ps1` копирует Release EXE в dist/FluxBar, запускает windeployqt
с qml-dir и копирует MSVC runtime DLL из установленного redist. Для другого
расположения Build Tools задайте `-MsvcCrtDir` с x64/Microsoft.VC143.CRT.
Используется стандартный D3D11 backend Qt; D3D12 DXC не поставляется.
Не удаляет существующую папку. Qt Test-программы
остаются в build и требуют Qt bin в PATH.

Автоматические наборы CTest:

В v0.0.7 их25: дополнительно Engine/shared views/layout/history/Studio/desktop,
productivity/resources/native controls/online/all new panels, profiles/UI,
Island Engine/events/UI и plugins. [Фактические результаты](RELEASE-v0.0.7.md).
Plugin tests запускают собственный фиксированный Host, проверяют IPC/Job/EOF/
crash/last consumer и UI; hardware write и чужие процессы не затрагиваются.

- `fluxbar_core`: Qt Test, настройки, ошибки, порядок, реальные CPU/RAM и остановка истории.
- `fluxbar_system_widgets`: математика скоростей/неизвестных лимитов, настоящие
  GPU/сеть/питание, отключение сбора, GSMTC idle и отдельная реальная тестовая
  Windows Media Session (обложка, pause/play/next/previous). Тестовый fixture
  не связан с пользовательским плеером и не поставляется с приложением.
- `fluxbar_windows_platform`: Qt Test, drag/drop настоящих QML-компонентов, реальные
  окна тестовых процессов, группировка, иконки, активация, закрытие, AppBar reserve/
  release и очистка после принудительного завершения процесса AppBar.
  Также проверяет маску прозрачных промежутков, отступ и fullscreen fixture.
- `fluxbar_qml_smoke`: загрузка всей UI, открытие окон, реальные метрики, offscreen.
- `fluxbar_native_smoke`: тот же сценарий с обычным Windows backend и штатным выходом.
- `fluxbar_recovery`: отдельные процессы Watchdog/host и четыре сценария восстановления
  изолированных окон. Стандартная панель Windows не скрывается тестами.

Native-тесты временно создают собственные окна и резервируют AppBar-полосу,
затем освобождают её. Запускайте в интерактивной сессии Windows. Qt Test EXE и
оконные fixtures остаются в build. Самопроверка восстановления (RecoveryCheck,
RecoveryHost и Watchdog) также копируется в dist, поскольку используется UI.

Обычный запуск нужен для проверки D3D/отрисовки. Offscreen не подтверждает
качество анимаций, полноэкранные сценарии и физические multi-DPI мониторы.
`FluxBar.exe --settings` сразу открывает настройки.
Специальный `--smoke-test` завершает приложение автоматически и предназначен
для тестов; передавайте отдельный --config, чтобы не изменять рабочий профиль.
`--capture-dir F:/build/ascii/captures` вместе со smoke сохраняет снимки Qt Quick
панели, настроек и деталей для визуальной QA. Снимок Qt не включает внешнюю
композицию DWM; по нему нельзя сертифицировать вид blur поверх обоев.

Официальные справочники:
- https://doc.qt.io/qt-6.8/windows.html
- https://doc.qt.io/qt-6.8/windows-deployment.html


Дополнительные проверки v0.0.3 (PowerShell 7):

```powershell
# Qt bin должен быть в PATH для test EXE
$env:FLUXBAR_TEST_CODEX='1'
./build/ascii/Release/fluxbar_system_tests.exe liveCodexRead
Remove-Item Env:FLUXBAR_TEST_CODEX
./scripts/test-layout.ps1
# Закройте FluxBar, окна папок и операции Explorer перед этим opt-in тестом:
./scripts/test-shell-recovery.ps1 -RestartExplorer
```

Последний скрипт временно скрывает настоящую панель, аварийно завершает свой
FluxBar и, только с -RestartExplorer, перезапускает Explorer текущей сессии.
Обычный CTest использует изолированные окна, настоящую панель не скрывает.
Результаты скриптов сохраняются в build/ascii; они не изменяют рабочий профиль.
--desktop-state сохраняет native snapshot рабочей области/taskbar для диагностики.
--smoke-kind gpu|network|battery|music|clock|codex|happ|cpu|ram выбирает окно деталей;
--smoke-scroll проверяет конец переполненной панели. Эти flags — только QA.

Для сборки WinRT GSMTC нужны штатные C++/WinRT headers Windows SDK и windowsapp.lib.
Системные библиотеки pdh/dxgi/iphlpapi/ws2_32 не поставляются отдельными DLL.
NVML опциональна и не включается в dist. Codex/Happ устанавливаются пользователем
отдельно, FluxBar их не скачивает и не устанавливает.

Исправление v0.0.3.1 добавляет `fluxbar_ui_regressions`: настоящий SettingsButton
с маской, один экземпляр настроек, hidden/minimized/maximized, закрытие popup,
точный центр AppDock даже с центральным виджетом, отсутствие пересечений зон,
400 мс tooltip delay, отсутствие фокуса, экранные границы и тёмный pixel sample.
Снимок подсказки: build/ascii/tooltip-v0031.png.

AppBar имеет отдельный невидимый HWND. Реальный shell-тест дополнительно сравнивает
work-area bottom и top панели и запускает собственное maximized Win32 окно;
его DWM frame bottom должен совпасть с top FluxBar. Также проверяется возврат
исходного ABS_AUTOHIDE после normal/crash/Explorer restart. Root bottom gap = 0,
видимая поверхность имеет default margin 3 DIPs внутри корневой области.

v0.0.4 добавляет `fluxbar_adaptive_layout`: 3 861 комбинация ширины, числа
виджетов и приложений; миграция без потери pins/enable/width; отдельный верхний
AppBar, стабильный резерв при раскрытии и release в fullscreen/disable.
`fluxbar_ui_regressions` теперь проверяет новый overflow, фактический центр
кнопки Start, QML-медиакнопки через отдельную настоящую Windows Media Session,
обложку и сворачивание до часов. Fixture не входит в dist.
Снимки: build/ascii/island-media-v004.png и island-clock-v004.png.
`--smoke-scroll` теперь открывает меню переполнения, а не прокручивает viewport.
`--smoke-island-expanded` раскрывает островок; capture сохраняет также island.png
и overflow.png. test-layout содержит 15 native сценариев, включая узкий экран
при 450%, expanded при 300%, fallback без островка, три темы и RU/EN.
Shell crash probe включает одновременно верхний и нижний резерв и проверяет
возврат рабочей области к исходной после принудительного завершения.

v0.0.5: дополнительные проверки профилей, ограничений визуальных параметров,
отключения движения, очереди/приоритетов/dedup уведомлений и сохранения экземпляра
виджета при реальном обновлении CPU. GUI QA проверяет отдельное открытие календаря.
RecoveryCheck повторно показывает захваченное тестовое окно и требует событийного
скрытия до аварийного завершения host.

Контролируемое сравнение при закрытом FluxBar и доступном Qt bin в PATH:

```powershell
./scripts/test-performance.ps1 -Baseline F:/build/ascii/baseline-v004/FluxBar.exe -Candidate F:/build/ascii/Release/FluxBar.exe
```

Скрипт запускает версии по очереди: 4 с прогрева + 20 с измерения CPU/working set/
private bytes; профиль одинаковый, AppBar/Codex выключены. Третий запуск — low power.
Результат — наблюдение одного сценария на этой машине, не гарантия RAM/FPS.
Native --capture-dir сохраняет activeFrameMedianMs/P95Ms (интервалы 1–100 мс,
без idle gaps) и число кадров островка. Нельзя сравнивать эту cadence с длительным
средним FPS, включающим простой. Физические Win/Win shortcuts требуют клавиатуры.

v0.0.6: deploy включает FluxBarShellHelper и recovery protocol 3 helpers;
обновляется вся папка dist/FluxBar. Финальный пакет проверен с PATH только
Windows/System32: smoke exit 0 и recovery normal/crash/manual/watchdog-loss 4/4.
Native shell matrix дополнена изменением autohide при активном lease и
двойным Show Desktop; DPI matrix содержит 24 случая. Фактические результаты
и ограничения приведены в PROGRESS.md, не являются гарантией для всех Windows.

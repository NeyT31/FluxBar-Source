# Файлы проекта v0.0.7

Исходники и документация; build/dist/личные конфигурации исключены.

Новые основные группы: src/widgets/WidgetEngine и WidgetCatalog;
src/core/ConfigurationHistory, SmartProfileManager, IslandEventRouter;
src/services/ProductivityService, ResourceMonitorService, NativeControlsService,
OnlineWidgetService; src/storage/PersonalDataStore; src/plugins/*;
platform/windows DesktopWidgetController/DesktopWindowSystem, ClipboardSystem,
ResourceMonitorSystem, NativeControlsHost/System, PluginProcessLimits,
WidgetCredentials/XmlEncoding; qml/studio/*, qml/desktop/*, qml/widgets/*,
IslandWidgetZone/Tile/Layout/EventSettings; plugins/demo-clock/manifest.json.
Соответствующие tst_* находятся в tests; API и итог: WIDGET_API.md,
PLUGIN_ARCHITECTURE.md, docs/RELEASE-v0.0.7.md.

Smart Ambient: `src/services/AmbientService.h/.cpp`, `qml/components/AmbientHeader.qml`,
`IslandDashboard.qml`, `IslandTile.qml`, `IslandValues.js`, `assets/icons/ambient-*.svg`.

- `.gitignore`
- `AGENTS.md`
- `assets/fluxbar.svg`
- `assets/icons/battery.svg`
- `assets/icons/clock.svg`
- `assets/icons/close.svg`
- `assets/icons/codex.svg`
- `assets/icons/cpu.svg`
- `assets/icons/down.svg`
- `assets/icons/gpu.svg`
- `assets/icons/grid.svg`
- `assets/icons/grip.svg`
- `assets/icons/happ.svg`
- `assets/icons/left.svg`
- `assets/icons/minimize.svg`
- `assets/icons/more.svg`
- `assets/icons/music.svg`
- `assets/icons/network.svg`
- `assets/icons/next.svg`
- `assets/icons/pause.svg`
- `assets/icons/pin.svg`
- `assets/icons/play.svg`
- `assets/icons/previous.svg`
- `assets/icons/ram.svg`
- `assets/icons/right.svg`
- `assets/icons/search.svg`
- `assets/icons/settings.svg`
- `assets/icons/start.svg`
- `assets/icons/up.svg`
- `assets/icons/window.svg`
- `CHANGELOG.md`
- `CMakeLists.txt`
- `CMakePresets.json`
- `docs/ARCHITECTURE.md`
- `docs/BUILD.md`
- `docs/DEPENDENCIES.md`
- `docs/DESIGN.md`
- `docs/FILES.md`
- `docs/INTEGRATIONS.md`
- `docs/NATIVE-WINDOWS.md`
- `docs/PROGRESS.md`
- `docs/ROADMAP.md`
- `docs/SECURITY.md`
- `installer/README.md`
- `qml/components/AdaptiveGroup.qml`
- `qml/components/AdaptiveMaterial.qml`
- `qml/components/AppButton.qml`
- `qml/components/AppDock.qml`
- `qml/components/BarWidget.qml`
- `qml/components/DataRow.qml`
- `qml/components/FluxBattery.qml`
- `qml/components/FluxBentoCard.qml`
- `qml/components/FluxButton.qml`
- `qml/components/FluxCombo.qml`
- `qml/components/FluxDialog.qml`
- `qml/components/FluxField.qml`
- `qml/components/FluxGlassSurface.qml`
- `qml/components/FluxMetric.qml`
- `qml/components/FluxPopup.qml`
- `qml/components/FluxProgress.qml`
- `qml/components/FluxProgressRing.qml`
- `qml/components/FluxSlider.qml`
- `qml/components/FluxSparkline.qml`
- `qml/components/FluxSwitch.qml`
- `qml/components/FluxTooltip.qml`
- `qml/components/Format.js`
- `qml/components/HistoryChart.qml`
- `qml/components/IconButton.qml`
- `qml/components/RoundedArtwork.qml`
- `qml/components/ShowDesktopButton.qml`
- `qml/components/SpringBehavior.qml`
- `qml/components/ThemePreview.qml`
- `qml/components/WidgetGroup.qml`
- `qml/components/WidgetValues.js`
- `qml/DynamicIsland.qml`
- `qml/Main.qml`
- `qml/panels/README.md`
- `qml/popups/CalendarPanel.qml`
- `qml/popups/DetailsWindow.qml`
- `qml/popups/LauncherWindow.qml`
- `qml/popups/OverflowWindow.qml`
- `qml/settings/SettingsWindow.qml`
- `README.md`
- `scripts/build.ps1`
- `scripts/deploy.ps1`
- `scripts/source-path.ps1`
- `scripts/test-layout.ps1`
- `scripts/test-performance.ps1`
- `scripts/test-shell-recovery.ps1`
- `src/core/PanelLayout.cpp`
- `src/core/PanelLayout.h`
- `src/core/SettingsWindowController.cpp`
- `src/core/SettingsWindowController.h`
- `src/core/ThemeManager.h`
- `src/integrations/CodexAdapter.cpp`
- `src/integrations/CodexAdapter.h`
- `src/integrations/README.md`
- `src/main.cpp`
- `src/platform/windows/DynamicIslandController.cpp`
- `src/platform/windows/DynamicIslandController.h`
- `src/platform/windows/IconProviders.h`
- `src/platform/windows/MediaSystem.cpp`
- `src/platform/windows/MediaSystem.h`
- `src/platform/windows/PanelController.cpp`
- `src/platform/windows/PanelController.h`
- `src/platform/windows/RecoveryManager.cpp`
- `src/platform/windows/RecoveryManager.h`
- `src/platform/windows/ShellHelper.cpp`
- `src/platform/windows/ShellIntegration.cpp`
- `src/platform/windows/ShellIntegration.h`
- `src/platform/windows/SystemMetrics.cpp`
- `src/platform/windows/SystemMetrics.h`
- `src/platform/windows/SystemPreferences.cpp`
- `src/platform/windows/SystemPreferences.h`
- `src/platform/windows/SystemSampler.cpp`
- `src/platform/windows/SystemSampler.h`
- `src/platform/windows/Watchdog.cpp`
- `src/platform/windows/WindowManager.cpp`
- `src/platform/windows/WindowManager.h`
- `src/platform/windows/WindowSystem.cpp`
- `src/platform/windows/WindowSystem.h`
- `src/services/ClockService.cpp`
- `src/services/ClockService.h`
- `src/services/HardwareMonitor.cpp`
- `src/services/HardwareMonitor.h`
- `src/services/LauncherService.cpp`
- `src/services/LauncherService.h`
- `src/services/MediaService.cpp`
- `src/services/MediaService.h`
- `src/services/SystemWidgets.cpp`
- `src/services/SystemWidgets.h`
- `src/storage/SettingsManager.cpp`
- `src/storage/SettingsManager.h`
- `src/widgets/WidgetManager.cpp`
- `src/widgets/WidgetManager.h`
- `tests/media_fixture.cpp`
- `tests/recovery_check.cpp`
- `tests/recovery_host.cpp`
- `tests/tst_core.cpp`
- `tests/tst_layout.cpp`
- `tests/tst_platform.cpp`
- `tests/tst_smoke.cpp`
- `tests/tst_system.cpp`
- `tests/tst_ui.cpp`
- `tests/window_fixture.cpp`
- `themes/README.md`
- `translations/README.md`

cmake_minimum_required(VERSION 3.24)
project(FluxBar VERSION 0.0.7 LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
find_package(Qt6 6.8 REQUIRED COMPONENTS Core Gui Widgets Quick QuickControls2 Concurrent Network Test)
qt_standard_project_setup(REQUIRES 6.8)
if(MSVC)
    add_compile_options(/W4 /permissive- /utf-8)
endif()
add_library(fluxbar_core STATIC
    src/plugins/PluginManager.h src/plugins/PluginManager.cpp src/plugins/PluginSession.h src/plugins/PluginSession.cpp
    src/plugins/PluginProtocol.h src/plugins/PluginProtocol.cpp
    src/platform/windows/PluginProcessLimits.h src/platform/windows/PluginProcessLimits.cpp
    src/core/IslandEventRouter.h src/core/IslandEventRouter.cpp
    src/core/SmartProfileManager.h src/core/SmartProfileManager.cpp
    src/services/ProductivityService.h src/services/ProductivityService.cpp
    src/storage/PersonalDataStore.h src/storage/PersonalDataStore.cpp
    src/platform/windows/ClipboardSystem.h src/platform/windows/ClipboardSystem.cpp
    src/services/ResourceMonitorService.h src/services/ResourceMonitorService.cpp
    src/platform/windows/ResourceMonitorSystem.h src/platform/windows/ResourceMonitorSystem.cpp
    src/services/NativeControlsService.h src/services/NativeControlsService.cpp
    src/services/OnlineWidgetService.h src/services/OnlineWidgetService.cpp
    src/platform/windows/WidgetCredentials.h src/platform/windows/WidgetCredentials.cpp
    src/platform/windows/XmlEncoding.h src/platform/windows/XmlEncoding.cpp
    src/platform/windows/DesktopWidgetController.h src/platform/windows/DesktopWidgetController.cpp
    src/platform/windows/DesktopWindowSystem.h src/platform/windows/DesktopWindowSystem.cpp
    src/core/ConfigurationHistory.h src/core/ConfigurationHistory.cpp
    src/widgets/WidgetCatalog.h src/widgets/WidgetCatalog.cpp
    src/widgets/WidgetEngine.h src/widgets/WidgetEngine.cpp
    src/services/AmbientService.h src/services/AmbientService.cpp
    src/platform/windows/ShellIntegration.h src/platform/windows/ShellIntegration.cpp
    src/storage/SettingsManager.cpp src/storage/SettingsManager.h
    src/widgets/WidgetManager.cpp src/widgets/WidgetManager.h
    src/services/HardwareMonitor.cpp src/services/HardwareMonitor.h
    src/services/ClockService.cpp src/services/ClockService.h
    src/services/LauncherService.cpp src/services/LauncherService.h
    src/services/SystemWidgets.cpp src/services/SystemWidgets.h
    src/services/MediaService.cpp src/services/MediaService.h
    src/platform/windows/SystemSampler.cpp src/platform/windows/SystemSampler.h
    src/platform/windows/MediaSystem.cpp src/platform/windows/MediaSystem.h
    src/integrations/CodexAdapter.cpp src/integrations/CodexAdapter.h
    src/platform/windows/SystemMetrics.cpp src/platform/windows/SystemMetrics.h
    src/platform/windows/PanelController.cpp src/platform/windows/PanelController.h
    src/platform/windows/WindowSystem.cpp src/platform/windows/WindowSystem.h
    src/platform/windows/WindowManager.cpp src/platform/windows/WindowManager.h
    src/platform/windows/RecoveryManager.cpp src/platform/windows/RecoveryManager.h
    src/core/PanelLayout.h src/core/PanelLayout.cpp src/platform/windows/DynamicIslandController.h src/platform/windows/DynamicIslandController.cpp
    src/platform/windows/SystemPreferences.h src/platform/windows/SystemPreferences.cpp src/core/ThemeManager.h src/core/SettingsWindowController.h src/core/SettingsWindowController.cpp)
target_include_directories(fluxbar_core PUBLIC src)
target_link_libraries(fluxbar_core PUBLIC Qt6::Core Qt6::Gui Qt6::Quick Qt6::Concurrent Qt6::Network)
if(WIN32)
    target_compile_definitions(fluxbar_core PUBLIC WIN32_LEAN_AND_MEAN NOMINMAX)
    target_link_libraries(fluxbar_core PRIVATE shell32 dwmapi ole32 uuid user32 gdi32 pdh dxgi iphlpapi ws2_32 windowsapp psapi advapi32)
endif()
qt_add_executable(FluxBar WIN32 src/main.cpp)
qt_add_executable(FluxBarPluginHost WIN32 src/plugins/PluginHost.cpp src/plugins/PluginProtocol.h src/plugins/PluginProtocol.cpp)
target_link_libraries(FluxBarPluginHost PRIVATE Qt6::Core)
add_dependencies(FluxBar FluxBarPluginHost)
qt_add_executable(FluxBarNativeControlsHost WIN32 src/platform/windows/NativeControlsHost.cpp src/platform/windows/NativeControlsSystem.cpp src/platform/windows/NativeControlsSystem.h)
target_link_libraries(FluxBarNativeControlsHost PRIVATE Qt6::Core ole32 oleaut32 uuid user32 powrprof dxva2 wbemuuid propsys)
add_dependencies(FluxBar FluxBarNativeControlsHost)
qt_add_executable(FluxBarShellHelper src/platform/windows/ShellHelper.cpp)
target_link_libraries(FluxBarShellHelper PRIVATE Qt6::Core ole32 oleaut32 uuid user32 dwmapi)
add_dependencies(FluxBar FluxBarShellHelper)
qt_add_executable(FluxBarWatchdog WIN32 src/platform/windows/Watchdog.cpp)
target_link_libraries(FluxBarWatchdog PRIVATE fluxbar_core)
qt_add_executable(FluxBarRecoveryHost WIN32 tests/recovery_host.cpp)
target_link_libraries(FluxBarRecoveryHost PRIVATE fluxbar_core)
qt_add_executable(FluxBarRecoveryCheck tests/recovery_check.cpp)
target_link_libraries(FluxBarRecoveryCheck PRIVATE fluxbar_core)
file(GLOB FLUXBAR_ICONS RELATIVE "${CMAKE_CURRENT_SOURCE_DIR}" CONFIGURE_DEPENDS assets/icons/*.svg)
set_source_files_properties(qml/components/WidgetValues.js qml/components/IslandValues.js qml/components/IslandLayout.js PROPERTIES QT_QML_SKIP_QMLDIR_ENTRY TRUE)
qt_add_qml_module(FluxBar URI FluxBar VERSION 1.0
    QML_FILES qml/studio/PluginEditor.qml
    QML_FILES qml/components/IslandEventSettings.qml
    QML_FILES qml/components/IslandWidgetTile.qml qml/components/IslandWidgetZone.qml qml/components/IslandLayout.js
    QML_FILES qml/studio/ProfileEditor.qml
    QML_FILES qml/widgets/NewWidgetContent.qml qml/widgets/ProductivityWidget.qml qml/widgets/ResourceMonitorWidget.qml qml/widgets/NativeControlsWidget.qml qml/widgets/OnlineWidget.qml
    QML_FILES qml/desktop/DesktopWidgetWindow.qml
    QML_FILES qml/studio/StudioWindow.qml qml/studio/StudioPreview.qml qml/studio/StudioZone.qml qml/studio/StudioInstanceTile.qml
    QML_FILES qml/components/WidgetEditMenu.qml qml/components/WidgetEditMenuItem.qml qml/components/WidgetEditToolbar.qml qml/components/WidgetInspector.qml qml/components/WidgetStrip.qml qml/components/WidgetDropZone.qml qml/components/WidgetCatalog.qml qml/popups/WidgetCatalogWindow.qml
    QML_FILES qml/components/WidgetPresentation.qml
    QML_FILES qml/components/AmbientHeader.qml qml/components/IslandDashboard.qml qml/components/IslandTile.qml qml/components/IslandValues.js
    QML_FILES qml/components/AdaptiveMaterial.qml qml/components/ShowDesktopButton.qml qml/components/RoundedArtwork.qml
    QML_FILES qml/components/FluxBattery.qml qml/components/ThemePreview.qml qml/components/FluxSparkline.qml qml/components/FluxGlassSurface.qml qml/components/FluxBentoCard.qml qml/components/FluxMetric.qml qml/components/FluxProgressRing.qml qml/components/FluxPopup.qml qml/components/SpringBehavior.qml qml/DynamicIsland.qml qml/components/AdaptiveGroup.qml qml/components/AppButton.qml qml/components/WidgetValues.js qml/popups/OverflowWindow.qml qml/Main.qml qml/components/BarWidget.qml qml/settings/SettingsWindow.qml
    qml/popups/LauncherWindow.qml qml/popups/DetailsWindow.qml
    qml/components/IconButton.qml qml/components/AppDock.qml qml/components/WidgetGroup.qml qml/components/HistoryChart.qml
    qml/components/FluxButton.qml qml/components/FluxSwitch.qml qml/components/FluxCombo.qml qml/components/FluxSlider.qml
    qml/components/FluxField.qml qml/components/FluxDialog.qml qml/components/FluxProgress.qml qml/components/FluxTooltip.qml qml/components/DataRow.qml qml/components/Format.js qml/popups/CalendarPanel.qml
    RESOURCES assets/fluxbar.svg plugins/demo-clock/manifest.json ${FLUXBAR_ICONS})
target_link_libraries(FluxBar PRIVATE fluxbar_core Qt6::Widgets Qt6::QuickControls2)
include(CTest)
if(BUILD_TESTING)
    qt_add_executable(fluxbar_plugin_tests tests/tst_plugins.cpp)
    target_link_libraries(fluxbar_plugin_tests PRIVATE fluxbar_core Qt6::Widgets Qt6::Test Qt6::QuickControls2)
    target_compile_definitions(fluxbar_plugin_tests PRIVATE FLUXBAR_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    qt_add_resources(fluxbar_plugin_tests plugin_assets PREFIX "/qt/qml/FluxBar" BASE "${CMAKE_CURRENT_SOURCE_DIR}" FILES assets/fluxbar.svg plugins/demo-clock/manifest.json ${FLUXBAR_ICONS})
    add_dependencies(fluxbar_plugin_tests FluxBarPluginHost)
    add_test(NAME fluxbar_plugins COMMAND fluxbar_plugin_tests)
    set_tests_properties(fluxbar_plugins PROPERTIES TIMEOUT 65 RUN_SERIAL TRUE ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    qt_add_executable(fluxbar_island_engine_tests tests/tst_island_engine.cpp)
    target_link_libraries(fluxbar_island_engine_tests PRIVATE fluxbar_core Qt6::Widgets Qt6::Test Qt6::QuickControls2)
    add_test(NAME fluxbar_island_engine COMMAND fluxbar_island_engine_tests)
    set_tests_properties(fluxbar_island_engine PROPERTIES TIMEOUT 45 RUN_SERIAL TRUE ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    qt_add_executable(fluxbar_island_event_tests tests/tst_island_events.cpp src/core/IslandEventRouter.h src/core/IslandEventRouter.cpp)
    target_include_directories(fluxbar_island_event_tests PRIVATE src)
    target_link_libraries(fluxbar_island_event_tests PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME fluxbar_island_events COMMAND fluxbar_island_event_tests)
    qt_add_executable(fluxbar_island_ui_tests tests/tst_island_ui.cpp)
    target_link_libraries(fluxbar_island_ui_tests PRIVATE fluxbar_core Qt6::Widgets Qt6::Test Qt6::QuickControls2)
    target_compile_definitions(fluxbar_island_ui_tests PRIVATE FLUXBAR_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    qt_add_resources(fluxbar_island_ui_tests island_icons PREFIX "/qt/qml/FluxBar" BASE "${CMAKE_CURRENT_SOURCE_DIR}" FILES assets/fluxbar.svg ${FLUXBAR_ICONS})
    add_test(NAME fluxbar_island_ui COMMAND fluxbar_island_ui_tests)
    set_tests_properties(fluxbar_island_ui PROPERTIES TIMEOUT 100 RUN_SERIAL TRUE ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    qt_add_executable(fluxbar_profile_tests tests/tst_profiles.cpp)
    target_link_libraries(fluxbar_profile_tests PRIVATE fluxbar_core Qt6::Test)
    add_test(NAME fluxbar_profiles COMMAND fluxbar_profile_tests)
    set_tests_properties(fluxbar_profiles PROPERTIES TIMEOUT 90 ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    qt_add_executable(fluxbar_profile_ui_tests tests/tst_profiles_ui.cpp)
    target_link_libraries(fluxbar_profile_ui_tests PRIVATE fluxbar_core Qt6::Widgets Qt6::Test Qt6::QuickControls2)
    target_compile_definitions(fluxbar_profile_ui_tests PRIVATE FLUXBAR_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    qt_add_resources(fluxbar_profile_ui_tests profile_icons PREFIX "/qt/qml/FluxBar" BASE "${CMAKE_CURRENT_SOURCE_DIR}" FILES assets/fluxbar.svg ${FLUXBAR_ICONS})
    add_test(NAME fluxbar_profile_ui COMMAND fluxbar_profile_ui_tests)
    set_tests_properties(fluxbar_profile_ui PROPERTIES TIMEOUT 65 RUN_SERIAL TRUE ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    qt_add_executable(fluxbar_productivity_tests tests/tst_productivity.cpp)
    target_link_libraries(fluxbar_productivity_tests PRIVATE fluxbar_core Qt6::Widgets Qt6::Test)
    add_test(NAME fluxbar_productivity COMMAND fluxbar_productivity_tests)
    set_tests_properties(fluxbar_productivity PROPERTIES TIMEOUT 45 RUN_SERIAL TRUE ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    qt_add_executable(fluxbar_resource_monitor_tests tests/tst_resource_monitor.cpp)
    target_link_libraries(fluxbar_resource_monitor_tests PRIVATE fluxbar_core Qt6::Test)
    add_test(NAME fluxbar_resource_monitor COMMAND fluxbar_resource_monitor_tests)
    set_tests_properties(fluxbar_resource_monitor PROPERTIES TIMEOUT 45 ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    qt_add_executable(fluxbar_native_controls_tests tests/tst_native_controls.cpp)
    target_link_libraries(fluxbar_native_controls_tests PRIVATE fluxbar_core Qt6::Test)
    add_dependencies(fluxbar_native_controls_tests FluxBarNativeControlsHost)
    add_test(NAME fluxbar_native_controls COMMAND fluxbar_native_controls_tests)
    set_tests_properties(fluxbar_native_controls PROPERTIES TIMEOUT 45 ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    qt_add_executable(fluxbar_online_tests tests/tst_online.cpp)
    target_link_libraries(fluxbar_online_tests PRIVATE fluxbar_core Qt6::Test)
    add_test(NAME fluxbar_online COMMAND fluxbar_online_tests)
    set_tests_properties(fluxbar_online PROPERTIES TIMEOUT 45 ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    qt_add_executable(fluxbar_widget_panel_tests tests/tst_widget_panels.cpp)
    target_link_libraries(fluxbar_widget_panel_tests PRIVATE fluxbar_core Qt6::Widgets Qt6::Test Qt6::QuickControls2)
    target_compile_definitions(fluxbar_widget_panel_tests PRIVATE FLUXBAR_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    qt_add_resources(fluxbar_widget_panel_tests panel_icons PREFIX "/qt/qml/FluxBar" BASE "${CMAKE_CURRENT_SOURCE_DIR}" FILES assets/fluxbar.svg ${FLUXBAR_ICONS})
    add_test(NAME fluxbar_widget_panels COMMAND fluxbar_widget_panel_tests)
    set_tests_properties(fluxbar_widget_panels PROPERTIES TIMEOUT 90 RUN_SERIAL TRUE ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    qt_add_executable(fluxbar_desktop_tests tests/tst_desktop.cpp)
    target_link_libraries(fluxbar_desktop_tests PRIVATE fluxbar_core Qt6::Widgets Qt6::Test)
    add_test(NAME fluxbar_desktop COMMAND fluxbar_desktop_tests)
    set_tests_properties(fluxbar_desktop PROPERTIES TIMEOUT 45 RUN_SERIAL TRUE ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    qt_add_executable(fluxbar_desktop_ui_tests tests/tst_desktop_ui.cpp)
    target_link_libraries(fluxbar_desktop_ui_tests PRIVATE fluxbar_core Qt6::Widgets Qt6::Test Qt6::QuickControls2)
    target_compile_definitions(fluxbar_desktop_ui_tests PRIVATE FLUXBAR_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    qt_add_resources(fluxbar_desktop_ui_tests desktop_icons PREFIX "/qt/qml/FluxBar" BASE "${CMAKE_CURRENT_SOURCE_DIR}" FILES assets/fluxbar.svg ${FLUXBAR_ICONS})
    add_test(NAME fluxbar_desktop_ui COMMAND fluxbar_desktop_ui_tests)
    set_tests_properties(fluxbar_desktop_ui PROPERTIES TIMEOUT 60 RUN_SERIAL TRUE ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    qt_add_executable(fluxbar_configuration_history_tests tests/tst_configuration_history.cpp)
    target_link_libraries(fluxbar_configuration_history_tests PRIVATE fluxbar_core Qt6::Test)
    add_test(NAME fluxbar_configuration_history COMMAND fluxbar_configuration_history_tests)
    qt_add_executable(fluxbar_studio_tests tests/tst_studio.cpp)
    target_link_libraries(fluxbar_studio_tests PRIVATE fluxbar_core Qt6::Widgets Qt6::Test Qt6::QuickControls2)
    target_compile_definitions(fluxbar_studio_tests PRIVATE FLUXBAR_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    qt_add_resources(fluxbar_studio_tests studio_icons PREFIX "/qt/qml/FluxBar" BASE "${CMAKE_CURRENT_SOURCE_DIR}" FILES assets/fluxbar.svg ${FLUXBAR_ICONS})
    add_test(NAME fluxbar_studio COMMAND fluxbar_studio_tests)
    set_tests_properties(fluxbar_studio PROPERTIES TIMEOUT 75 RUN_SERIAL TRUE ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    qt_add_executable(fluxbar_source_view_tests tests/tst_source_views.cpp)
    target_link_libraries(fluxbar_source_view_tests PRIVATE fluxbar_core Qt6::Test)
    add_test(NAME fluxbar_shared_source_views COMMAND fluxbar_source_view_tests)
    set_tests_properties(fluxbar_shared_source_views PROPERTIES TIMEOUT 30)
    qt_add_executable(fluxbar_widget_engine_tests tests/tst_widget_engine.cpp)
    target_link_libraries(fluxbar_widget_engine_tests PRIVATE fluxbar_core Qt6::Test)
    add_test(NAME fluxbar_widget_engine COMMAND fluxbar_widget_engine_tests)
    qt_add_executable(fluxbar_tests tests/tst_core.cpp)
    target_link_libraries(fluxbar_tests PRIVATE fluxbar_core Qt6::Test)
    add_test(NAME fluxbar_core COMMAND fluxbar_tests)
    qt_add_executable(fluxbar_system_tests tests/tst_system.cpp)
    target_link_libraries(fluxbar_system_tests PRIVATE fluxbar_core Qt6::Test)
    add_test(NAME fluxbar_system_widgets COMMAND fluxbar_system_tests)
    set_tests_properties(fluxbar_system_widgets PROPERTIES TIMEOUT 45 ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    qt_add_executable(FluxBarWindowFixture WIN32 tests/window_fixture.cpp)
    target_link_libraries(FluxBarWindowFixture PRIVATE Qt6::Core user32 shell32 dwmapi)
    qt_add_executable(FluxBarMediaFixture WIN32 tests/media_fixture.cpp)
    target_link_libraries(FluxBarMediaFixture PRIVATE Qt6::Core windowsapp user32)
    add_dependencies(fluxbar_system_tests FluxBarMediaFixture)
    qt_add_executable(fluxbar_platform_tests tests/tst_platform.cpp)
    add_dependencies(fluxbar_platform_tests FluxBarShellHelper)
    target_link_libraries(fluxbar_platform_tests PRIVATE fluxbar_core Qt6::Widgets Qt6::Test Qt6::QuickControls2)
    target_compile_definitions(fluxbar_platform_tests PRIVATE FLUXBAR_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    qt_add_resources(fluxbar_platform_tests test_icons PREFIX "/qt/qml/FluxBar" BASE "${CMAKE_CURRENT_SOURCE_DIR}" FILES ${FLUXBAR_ICONS})
    add_test(NAME fluxbar_windows_platform COMMAND fluxbar_platform_tests)
    qt_add_executable(fluxbar_ui_tests tests/tst_ui.cpp)
    target_link_libraries(fluxbar_ui_tests PRIVATE fluxbar_core Qt6::Widgets Qt6::Test Qt6::QuickControls2)
    target_compile_definitions(fluxbar_ui_tests PRIVATE FLUXBAR_SOURCE_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
    qt_add_resources(fluxbar_ui_tests ui_icons PREFIX "/qt/qml/FluxBar" BASE "${CMAKE_CURRENT_SOURCE_DIR}" FILES assets/fluxbar.svg ${FLUXBAR_ICONS})
    add_test(NAME fluxbar_ui_regressions COMMAND fluxbar_ui_tests)
    qt_add_executable(fluxbar_layout_tests tests/tst_layout.cpp)
    target_link_libraries(fluxbar_layout_tests PRIVATE fluxbar_core Qt6::Widgets Qt6::Test)
    add_test(NAME fluxbar_adaptive_layout COMMAND fluxbar_layout_tests)
    set_tests_properties(fluxbar_adaptive_layout PROPERTIES TIMEOUT 45 RUN_SERIAL TRUE ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    # Native media, DPI/layout and lossless window captures share this UI suite.
    set_tests_properties(fluxbar_ui_regressions PROPERTIES TIMEOUT 150 RUN_SERIAL TRUE ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
    set_tests_properties(fluxbar_windows_platform PROPERTIES TIMEOUT 60 RUN_SERIAL TRUE)
    qt_add_executable(fluxbar_smoke tests/tst_smoke.cpp)
    target_link_libraries(fluxbar_smoke PRIVATE Qt6::Core Qt6::Test)
    add_test(NAME fluxbar_qml_smoke COMMAND fluxbar_smoke $<TARGET_FILE:FluxBar>)
    add_test(NAME fluxbar_native_smoke COMMAND fluxbar_smoke $<TARGET_FILE:FluxBar> --native)
    set_tests_properties(fluxbar_native_smoke PROPERTIES TIMEOUT 25 RUN_SERIAL TRUE)
    add_test(NAME fluxbar_recovery COMMAND FluxBarRecoveryCheck $<TARGET_FILE:FluxBarRecoveryHost> $<TARGET_FILE:FluxBarWatchdog>)
    set_tests_properties(fluxbar_recovery PROPERTIES TIMEOUT 45)
    set_tests_properties(fluxbar_core fluxbar_windows_platform PROPERTIES ENVIRONMENT "QT_FORCE_STDERR_LOGGING=1")
endif()
install(TARGETS FluxBar RUNTIME DESTINATION .)

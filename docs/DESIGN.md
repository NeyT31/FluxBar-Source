# FluxBar Design System — v0.0.6

ThemeManager — единственный источник палитры, токенов размеров/типографики,
радиусов, alpha, теней/бликов и пресетов движения. SettingsManager.visual хранит
параметры атомарно в прежнем schema 1; старые настройки/три темы сохраняются.

FluxGlassSurface рисует только собственные полупрозрачные слои. Это не настоящий
backdrop blur. Qt Quick/QRhi ускоряют scene graph; ShaderEffect может обработать
собственные текстуры, но сам не даёт безопасного источника пикселей рабочего
стола. Постоянный WGC/скриншот для материала не используется. DWM system backdrop
применяется ко всему HWND. Unified Glass допускает целую подложку, но
согласованный backdrop для Qt 6.8 alpha/tool HWND, трёх режимов и всех уровней
качества пока не сертифицирован. Windows Composition targets/QRhi не предоставляют
готовый источник чужого desktop backdrop для QML ShaderEffect. Здесь сохранён
облегчённый вариант без заявления о настоящем размытии/преломлении.

| Уровень | Материал |
| --- | --- |
| Ultra | Основа, градиент, граница, внутренняя грань, тень и локальный блик |
| Balanced | Основа, градиент, граница, тень и локальный блик |
| Performance | Минимальная поверхность/граница, без бликов и теней |

Минимальная плотность основы защищает контраст на светлых обоях; доступен
усиленный контраст. Анализа содержимого рабочего стола нет.

FluxMotion реализован пресетами ThemeManager.motionDuration и SpringBehavior.
Hover/Press/Release/Expand/Collapse/Enter/Exit/Reorder/Notification/
WindowTransition имеют общий темп; пружины учитывают скорость и damping.
Уровни Off/Minimal/Balanced/Expressive, zoom/neighbor и отдельные widget/island/
launch flags сохраняются. SystemPreferences читает SPI_GETCLIENTAREAANIMATION
и события изменения системных параметров/питания, без изменения настроек ОС.

Геометрические бюджеты остаются строгими. Иконка увеличивается/приподнимается
внутри доступной высоты; hover не меняет AppBar или ширину слота. AdaptiveGroup
синхронизирует постоянный ListModel по ID вместо пересоздания делегатов при
обновлении показателей. При нехватке места целые элементы переходят в overflow.

FluxBentoCard, FluxMetric, FluxProgressRing, FluxSparkline и FluxBattery
переиспользуются с прежними контролами и реальными службами. Canvas перерисовывает
график только при изменении данных/размера/темы. Пустые данные не становятся
нулём. FluxPopup анимирует собственное появление и явное закрытие; системные
окна и меню не стилизуются. FluxTooltip сохраняет screen clamp и no-input flags.

Dynamic Island имеет отдельные expanded media/calendar состояния. Декодирование
обложки и вычисление её акцента происходят в media worker. Данные/обложка остаются
локально, нет анализа аудио. Очередь ограничена восемью событиями, повтор ID
подавляется на 30 секунд; новое событие высокого приоритета может прервать старое.
Верхний AppBar использует стабильный compact footprint и кэширует его параметры.

Источники: [SpringAnimation](https://doc.qt.io/qt-6.8/qml-qtquick-springanimation.html),
[DWM backdrop](https://learn.microsoft.com/en-us/windows/win32/api/dwmapi/ne-dwmapi-dwm_systembackdrop_type).

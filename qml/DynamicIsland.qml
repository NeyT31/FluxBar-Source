import QtQuick
import QtQuick.Window
import QtQuick.Controls
import QtQuick.Layouts
import "components"
import "popups"
import "components/IslandLayout.js" as IslandLayout

Window {
    id: island
    objectName: "dynamicIslandWindow"
    title: "FluxBar · Dynamic Island"
    transientParent: null
    color: "transparent"
    flags: Qt.Tool | Qt.FramelessWindowHint | Qt.WindowStaysOnTopHint | Qt.WindowDoesNotAcceptFocus
    signal detailsRequested(string typeId, string instanceId)
    signal settingsRequested(string instanceId)
    signal catalogRequested(string zone)
    readonly property var engine: widgetManager.engine
    readonly property bool ru: settings.language === "ru"
    readonly property var islandEntries: engine.instances.filter(row => row.enabled && String(row.zone).startsWith("island.") && (row.typeId !== "calendar" || settings.islandCalendar))
    readonly property var compactEntries: islandEntries.filter(row => row.zone === "island.compact")
    readonly property var primaryClock: compactEntries.find(row => row.typeId === "clock") || null
    readonly property var primaryMusic: compactEntries.find(row => row.typeId === "music") || null
    readonly property var headerMusicEntry: {
        const demandRevision = engine.demands;
        return primaryMusic || islandEntries.find(row => row.typeId === "music" && engine.instanceRequested(row.instanceId)) || null;
    }
    readonly property var mediaData: {
        const revision = mediaService.data;
        return headerMusicEntry ? mediaService.sessionData((headerMusicEntry.settings || {}).session || "") : revision;
    }
    readonly property bool headerClockVisible: primaryClock !== null
    readonly property var clockOptions: primaryClock ? primaryClock.settings || ({}) : ({})
    readonly property var compactExtras: compactEntries.filter(row => (!primaryClock || row.instanceId !== primaryClock.instanceId) && (!primaryMusic || row.instanceId !== primaryMusic.instanceId))
    readonly property var hoverEntries: islandEntries.filter(row => row.zone === "island.hover")
    readonly property var expandedEntries: islandEntries.filter(row => row.zone === "island.expanded")
    property bool expanded: islandController.expanded
    property bool sessionReady: settings.islandMusic && headerMusicEntry !== null && mediaData.state === "ready"
    property bool pausedIdle: false
    property bool hasMedia: sessionReady && (!pausedIdle || expanded)
    property bool calendarOnly: false
    property bool dashboardOnly: false
    property bool hoverPreview: false
    readonly property bool ambientMode: !hasMedia || calendarOnly || dashboardOnly
    readonly property bool ambientNotification: !hasMedia && !!islandController.event.title && !expanded && !hoverPreview
    readonly property bool bodyVisible: expanded || hoverPreview || ambientNotification
    readonly property bool clockMode: !hasMedia && !islandController.event.title
    readonly property bool largeClock: expanded ? (!hasMedia || calendarOnly) : clockMode
    property string track: mediaData.title || (ru ? "Без названия" : "Untitled")
    property string artist: mediaData.artist || ""
    property color albumAccent: mediaData.artworkAccent || theme.accent
    property real factor: settings.islandSize / 100
    property bool attached: settings.visual.islandAttached && settings.islandTopMargin === 0
    property real mediaWidth: Math.max(220, Math.min(300, 126 + trackMetrics.advanceWidth)) * settings.visual.islandCompactness
    readonly property real headerHeight: expanded ? (ambientMode ? 64 : 88) * factor : (hasMedia ? 42 : 58) * factor
    readonly property real compactWidth: Math.max((hasMedia ? mediaWidth : 300) * factor, Math.min(640 * factor, IslandLayout.desiredLaneWidth(compactExtras, factor) + 32))
    property string islandState: widthSpring.running || heightSpring.running ? "Transition" : islandController.event.title ? "Notification" : expanded ? (calendarOnly ? "ExpandedCalendar" : ambientMode ? "ExpandedDashboard" : "ExpandedMedia") : hasMedia ? (mediaData.playing ? "MediaPlaying" : "MediaPaused") : hoverPreview ? "Hover" : "Idle"
    property real animatedWidth: expanded ? (ambientMode ? 400 : 340) * factor : hoverPreview ? Math.max(380 * factor, compactWidth) : compactWidth
    property real animatedHeight: headerHeight + (compactWidgets.visible ? compactWidgets.implicitHeight + 8 : 0) + (bodyVisible ? bodyColumn.implicitHeight + 18 : 0)
    property var headerMenu: null
    property int compactReservationTarget: 58

    function updateViewState() {
        widgetManager.setIslandViewState(visible, hoverPreview && !expanded, expanded && ambientMode && !calendarOnly, expanded && calendarOnly, ambientMode || headerClockVisible || expanded);
    }
    function updateReservation() {
        if (!engine.interactiveChange) {
            // Commit-only target, independent of telemetry, media and spring frames.
            const stableWidth = Math.max(300 * factor, Math.min(640 * factor, IslandLayout.desiredLaneWidth(compactExtras, factor) + 32));
            const planned = IslandLayout.arrange(compactExtras, Math.max(0, Math.min(islandController.maximumWidth, stableWidth) - 32), true, 0, factor);
            compactReservationTarget = Math.ceil(58 * factor + (compactExtras.length ? planned.height + 8 : 0));
            islandController.setCompactReservationHeight(compactReservationTarget);
        }
    }
    function openHeaderMenu() {
        if (!headerMenu)
            headerMenu = headerMenuFactory.createObject(header);
        if (headerMenu)
            headerMenu.open();
    }
    function openDashboard() {
        if (expanded && !calendarOnly && (dashboardOnly || !hasMedia)) {
            islandController.expanded = false;
            return;
        }
        calendarOnly = false;
        dashboardOnly = true;
        islandController.expanded = true;
        if (!expanded)
            dashboardOnly = false;
    }
    function openCalendar() {
        if (!settings.islandCalendar)
            return;
        if (expanded && calendarOnly) {
            islandController.expanded = false;
            return;
        }
        dashboardOnly = false;
        calendarOnly = true;
        islandController.expanded = true;
        if (!expanded)
            calendarOnly = false;
    }
    function openIslandSettings() {
        islandController.expanded = false;
        settingsWindowController.open();
        if (settingsWindowController.window)
            settingsWindowController.window.section = 3;
    }
    function mediaCommand(command) {
        mediaService.commandForSession(headerMusicEntry ? (headerMusicEntry.settings || {}).session || "" : "", command);
    }
    function updatePause() {
        if (!sessionReady || mediaData.playing) {
            pausedIdle = false;
            pauseTimer.stop();
        } else if (settings.visual.pauseIdle > 0 && !pauseTimer.running)
            pauseTimer.restart();
    }
    function duration(seconds) {
        return typeof seconds === "number" && seconds >= 0 ? Math.floor(seconds / 60) + ":" + String(Math.floor(seconds % 60)).padStart(2, "0") : "—";
    }
    onExpandedChanged: {
        viewStateTimer.restart();
        hoverEnter.stop();
        hoverPreview = false;
        if (!expanded) {
            calendarOnly = false;
            dashboardOnly = false;
        }
    }
    onVisibleChanged: viewStateTimer.restart()
    onHoverPreviewChanged: viewStateTimer.restart()
    onAmbientModeChanged: viewStateTimer.restart()
    onCalendarOnlyChanged: viewStateTimer.restart()
    onCompactExtrasChanged: viewStateTimer.restart()
    onFactorChanged: viewStateTimer.restart()
    onHasMediaChanged: if (hasMedia)
        hoverPreview = false
    onSessionReadyChanged: {
        pausedIdle = false;
        if (!sessionReady)
            islandController.expanded = false;
        updatePause();
    }
    Timer {
        id: viewStateTimer
        interval: 0
        onTriggered: {
            island.updateViewState();
            island.updateReservation();
        }
    }
    Connections {
        target: island.engine
        function onInstancesChanged() {
            viewStateTimer.restart();
        }
        function onInteractiveChangeChanged() {
            viewStateTimer.restart();
        }
    }
    Connections {
        target: mediaService
        function onChanged() {
            island.updatePause();
        }
    }
    Connections {
        target: settings
        function onChanged() {
            pauseTimer.stop();
            island.pausedIdle = false;
            island.updatePause();
            if (!settings.visual.islandHover)
                island.hoverPreview = false;
        }
    }
    Connections {
        target: islandController
        function onPointerChanged() {
            if (islandController.pointerWithin)
                hoverEnter.restart();
            else {
                hoverEnter.stop();
                if (!island.expanded)
                    island.hoverPreview = false;
            }
        }
    }
    Timer {
        id: hoverEnter
        interval: 180
        onTriggered: if (islandController.pointerWithin && !island.expanded && !island.hasMedia && settings.visual.islandHover)
            island.hoverPreview = true
    }
    Timer {
        id: hoverExit
        interval: 240
        repeat: true
        running: island.hoverPreview && !island.expanded
        onTriggered: {
            islandController.refreshPointer();
            if (!islandController.pointerWithin)
                island.hoverPreview = false;
        }
    }
    Timer {
        id: pauseTimer
        interval: Math.max(1, settings.visual.pauseIdle) * 1000
        onTriggered: if (!island.expanded)
            island.pausedIdle = true
    }
    TextMetrics {
        id: trackMetrics
        text: island.track
        font.pixelSize: 11
        font.weight: Font.DemiBold
    }
    SpringBehavior on animatedWidth {
        id: widthSpring
        strength: settings.visual.islandSpring
        speedFactor: 380 / settings.islandAnimation
        enabled: island.visible && !island.engine.editMode && theme.animations && settings.visual.islandMotion
    }
    SpringBehavior on animatedHeight {
        id: heightSpring
        strength: settings.visual.islandSpring
        speedFactor: 380 / settings.islandAnimation
        enabled: island.visible && !island.engine.editMode && theme.animations && settings.visual.islandMotion
    }
    visible: settings.islandEnabled && !islandController.suppressed && (islandEntries.length > 0 || engine.editMode || !!islandController.event.title)
    width: Math.max(110 * factor, Math.min(islandController.maximumWidth, animatedWidth))
    height: Math.max(28 * factor, Math.min(islandController.maximumHeight, animatedHeight))
    Component.onCompleted: {
        islandController.attach(island);
        updatePause();
        viewStateTimer.restart();
    }
    Component.onDestruction: widgetManager.setIslandViewState(false, false, false, false, false)
    AdaptiveMaterial {
        id: material
        mode: settings.visual.islandMaterial
        opacityScale: settings.islandOpacity
    }
    FluxGlassSurface {
        id: card
        anchors.fill: parent
        clip: true
        inset: 0
        edgeAttached: island.attached
        radius: island.expanded ? 22 : 18
        borderStrength: 0.25
        interactive: false
        tint: Qt.tint(material.color, Qt.rgba(island.albumAccent.r, island.albumAccent.g, island.albumAccent.b, island.hasMedia ? 0.035 : 0))
        accent: island.albumAccent
        Behavior on radius {
            NumberAnimation {
                duration: theme.duration(250)
            }
        }
        Item {
            id: header
            width: parent.width
            height: island.headerHeight
            readonly property var instance: (!island.ambientMode ? island.headerMusicEntry : island.primaryClock) || island.headerMusicEntry || island.compactEntries[0] || ({})
            readonly property string instanceId: String(instance.instanceId || "")
            MouseArea {
                anchors.fill: parent
                enabled: !island.engine.editMode
                onClicked: {
                    island.calendarOnly = false;
                    island.dashboardOnly = false;
                    islandController.toggle();
                }
            }
            RowLayout {
                visible: !island.ambientMode
                anchors.fill: parent
                anchors.leftMargin: 10 * island.factor
                anchors.rightMargin: (island.expanded ? 45 : 10) * island.factor
                anchors.topMargin: 5 * island.factor
                anchors.bottomMargin: 5 * island.factor
                spacing: 7 * island.factor
                RoundedArtwork {
                    objectName: "islandArtwork"
                    visible: island.hasMedia && (!island.headerMusicEntry || (island.headerMusicEntry.settings || {}).artwork !== false)
                    Layout.preferredWidth: (island.expanded ? 64 : settings.visual.islandCover) * island.factor
                    Layout.preferredHeight: Layout.preferredWidth
                    radius: island.expanded ? 13 : 7
                    source: island.mediaData.artwork || ""
                }
                ColumnLayout {
                    visible: !island.expanded
                    Layout.fillWidth: true
                    spacing: 1
                    Label {
                        text: islandController.event.title || island.track
                        textFormat: Text.PlainText
                        color: islandController.event.title ? theme.accent : theme.foreground
                        font.pixelSize: 11 * island.factor
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                    Label {
                        text: islandController.event.title ? "FluxBar" : island.artist
                        textFormat: Text.PlainText
                        color: theme.muted
                        font.pixelSize: 9 * island.factor
                        elide: Text.ElideRight
                        Layout.fillWidth: true
                    }
                }
                Image {
                    visible: !island.expanded
                    source: "qrc:/qt/qml/FluxBar/assets/icons/" + (island.mediaData.playing ? "play" : "pause") + ".svg"
                    Layout.preferredWidth: 11
                    Layout.preferredHeight: 11
                    opacity: island.mediaData.playing ? 1 : 0.45
                }
                ColumnLayout {
                    visible: island.headerClockVisible
                    Layout.fillWidth: island.expanded
                    spacing: 1
                    AbstractButton {
                        objectName: "musicClockButton"
                        Layout.fillWidth: true
                        implicitWidth: musicTime.implicitWidth
                        implicitHeight: musicTime.implicitHeight
                        Accessible.name: island.ru ? "Открыть панель островка" : "Open Island dashboard"
                        onClicked: island.openDashboard()
                        contentItem: Label {
                            id: musicTime
                            objectName: "musicTime"
                            text: island.clockOptions.seconds ? clockService.secondsTime : clockService.time
                            font.pixelSize: (island.expanded ? 20 : 14) * island.factor
                            font.weight: Font.DemiBold
                            color: theme.foreground
                            horizontalAlignment: Text.AlignHCenter
                        }
                    }
                    AbstractButton {
                        objectName: "musicDateButton"
                        visible: island.clockOptions.date !== false
                        Layout.fillWidth: true
                        implicitHeight: musicDate.implicitHeight
                        enabled: settings.islandCalendar
                        Accessible.name: island.ru ? "Открыть календарь" : "Open calendar"
                        onClicked: island.openCalendar()
                        contentItem: Label {
                            id: musicDate
                            objectName: "musicDate"
                            text: clockService.shortDate
                            font.pixelSize: 10 * island.factor
                            color: theme.muted
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideRight
                        }
                    }
                }
            }
            AmbientHeader {
                id: ambientHeader
                anchors.fill: parent
                visible: island.ambientMode
                factor: island.factor
                preview: false
                expanded: island.expanded
                clockVisible: island.headerClockVisible
                clockOptions: island.clockOptions
                showAtmosphere: !island.engine.editMode
                event: islandController.event
                onToggleRequested: island.openDashboard()
                onCalendarRequested: island.openCalendar()
            }
            IconButton {
                objectName: "islandResume"
                visible: island.pausedIdle && island.sessionReady && !island.expanded
                anchors.left: parent.left
                anchors.leftMargin: 72 * island.factor
                anchors.top: parent.top
                anchors.topMargin: 17 * island.factor
                glyph: "play"
                implicitWidth: 20 * island.factor
                implicitHeight: 24 * island.factor
                enabled: !!island.mediaData.canToggle
                Accessible.name: island.ru ? "Продолжить воспроизведение" : "Resume playback"
                onClicked: island.mediaCommand("toggle")
            }
            IconButton {
                visible: island.expanded
                anchors.right: parent.right
                anchors.rightMargin: 10 * island.factor
                anchors.verticalCenter: parent.verticalCenter
                glyph: "up"
                implicitWidth: 28 * island.factor
                Accessible.name: island.ru ? "Свернуть островок" : "Collapse island"
                onClicked: islandController.expanded = false
            }
            IconButton {
                visible: island.engine.editMode
                anchors.left: parent.left
                anchors.leftMargin: 10
                anchors.verticalCenter: parent.verticalCenter
                glyph: "grid"
                implicitWidth: 28
                Accessible.name: island.ru ? "Добавить виджет" : "Add widget"
                onClicked: island.catalogRequested(island.expanded ? "island.expanded" : island.hoverPreview ? "island.hover" : "island.compact")
            }
            TapHandler {
                acceptedButtons: Qt.RightButton
                onTapped: island.openHeaderMenu()
            }
            Item {
                id: headerGhost
                width: header.width
                height: header.height
                Drag.source: header
                Drag.keys: ["fluxbar-widget"]
                Drag.hotSpot.x: width / 2
                Drag.hotSpot.y: height / 2
                Rectangle {
                    anchors.fill: parent
                    visible: headerDrag.active
                    color: Qt.rgba(theme.accent.r, theme.accent.g, theme.accent.b, 0.2)
                    radius: 12
                }
            }
            DragHandler {
                id: headerDrag
                enabled: island.engine.editMode && header.instanceId.length > 0
                target: headerGhost
                onActiveChanged: {
                    if (active)
                        headerGhost.Drag.active = true;
                    else {
                        headerGhost.Drag.drop();
                        headerGhost.Drag.active = false;
                        headerGhost.x = 0;
                        headerGhost.y = 0;
                    }
                }
            }
            HoverHandler {
                id: headerHover
            }
            FluxTooltip {
                anchorItem: header
                wanted: headerHover.hovered && !island.expanded && !island.ambientMode
                heading: island.sessionReady ? island.track : "FluxBar"
                text: island.sessionReady ? island.artist : (island.ru ? "Нажмите, чтобы открыть панель" : "Click to open dashboard")
            }
        }
        IslandWidgetZone {
            id: compactWidgets
            zone: "island.compact"
            entries: island.compactExtras
            compactLane: true
            viewScale: island.factor
            active: island.visible
            visible: entries.length > 0 || island.engine.editMode
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            anchors.top: header.bottom
            anchors.topMargin: visible ? 4 : 0
            height: implicitHeight
            onDetailsRequested: (type, id) => island.detailsRequested(type, id)
            onSettingsRequested: id => island.settingsRequested(id)
            onCatalogRequested: zone => island.catalogRequested(zone)
        }
        Rectangle {
            visible: !island.hasMedia
            anchors.bottom: parent.bottom
            anchors.bottomMargin: 2
            anchors.horizontalCenter: parent.horizontalCenter
            width: (islandController.event.title ? 80 : codex.state === "loading" && settings.visual.islandIndicators ? 56 : 36) * island.factor
            height: 2
            radius: 1
            color: theme.accent
            opacity: 0.85
            Behavior on width {
                NumberAnimation {
                    duration: theme.motionDuration("Hover")
                }
            }
        }
        ScrollView {
            id: scroll
            visible: island.bodyVisible
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: compactWidgets.visible ? compactWidgets.bottom : header.bottom
            anchors.topMargin: 6
            anchors.bottom: parent.bottom
            anchors.leftMargin: 16
            anchors.rightMargin: 16
            anchors.bottomMargin: 12
            clip: true
            contentWidth: availableWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ColumnLayout {
                id: bodyColumn
                width: Math.max(0, scroll.availableWidth)
                spacing: 10
                opacity: island.bodyVisible ? 1 : 0
                Behavior on opacity {
                    NumberAnimation {
                        duration: theme.motionDuration("Enter")
                    }
                }
                Label {
                    objectName: "islandEventTitle"
                    visible: island.bodyVisible && !!islandController.event.title
                    text: islandController.event.title || ""
                    textFormat: Text.PlainText
                    wrapMode: Text.WordWrap
                    color: theme.accent
                    Layout.fillWidth: true
                }
                ColumnLayout {
                    visible: island.expanded && !island.ambientMode
                    Layout.fillWidth: true
                    spacing: 9
                    Label {
                        text: island.track
                        textFormat: Text.PlainText
                        wrapMode: Text.WordWrap
                        font.pixelSize: 17
                        font.weight: Font.DemiBold
                        color: theme.foreground
                        Layout.fillWidth: true
                    }
                    Label {
                        text: island.artist
                        textFormat: Text.PlainText
                        wrapMode: Text.WordWrap
                        color: theme.muted
                        Layout.fillWidth: true
                    }
                    FluxCombo {
                        Layout.fillWidth: true
                        visible: (island.mediaData.sessions || []).length > 1
                        model: island.mediaData.sessions || []
                        textRole: "name"
                        currentIndex: model.findIndex(s => s.id === island.mediaData.sessionId)
                        onActivated: {
                            const selected = model[currentIndex].id;
                            if (island.headerMusicEntry) {
                                const options = Object.assign({}, island.headerMusicEntry.settings || {});
                                options.session = selected;
                                island.engine.updateInstance(island.headerMusicEntry.instanceId, {
                                    settings: options
                                });
                            } else
                                mediaService.selectedSession = selected;
                        }
                    }
                    FluxProgress {
                        Layout.fillWidth: true
                        value: island.mediaData.duration > 0 ? Math.min(1, island.mediaData.position / island.mediaData.duration) : 0
                    }
                    RowLayout {
                        Layout.fillWidth: true
                        Label {
                            text: island.duration(island.mediaData.position)
                            color: theme.muted
                            font.pixelSize: 11
                        }
                        Item {
                            Layout.fillWidth: true
                        }
                        Label {
                            text: island.mediaData.duration > 0 ? island.duration(island.mediaData.duration) : "—"
                            color: theme.muted
                            font.pixelSize: 11
                        }
                    }
                    RowLayout {
                        Layout.alignment: Qt.AlignHCenter
                        spacing: 16
                        IconButton {
                            objectName: "islandPrevious"
                            glyph: "previous"
                            enabled: !!island.mediaData.canPrevious
                            Accessible.name: island.ru ? "Предыдущая композиция" : "Previous track"
                            onClicked: island.mediaCommand("previous")
                        }
                        IconButton {
                            objectName: "islandPlayPause"
                            glyph: island.mediaData.playing ? "pause" : "play"
                            enabled: !!island.mediaData.canToggle
                            Accessible.name: island.ru ? "Воспроизведение / пауза" : "Play / pause"
                            onClicked: island.mediaCommand("toggle")
                        }
                        IconButton {
                            objectName: "islandNext"
                            glyph: "next"
                            enabled: !!island.mediaData.canNext
                            Accessible.name: island.ru ? "Следующая композиция" : "Next track"
                            onClicked: island.mediaCommand("next")
                        }
                    }
                    Label {
                        text: clockService.date
                        color: theme.muted
                        font.pixelSize: 11
                        Layout.fillWidth: true
                        wrapMode: Text.WordWrap
                    }
                }
                Label {
                    visible: island.hoverPreview && !island.expanded
                    text: clockService.fullDate
                    color: theme.foreground
                    font.pixelSize: 12
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                }
                IslandWidgetZone {
                    zone: "island.hover"
                    entries: island.hoverEntries
                    viewScale: island.factor
                    active: island.visible && island.hoverPreview && !island.expanded
                    visible: active
                    maximumContentHeight: 160 * island.factor
                    Layout.fillWidth: true
                    Layout.preferredHeight: implicitHeight
                    onDetailsRequested: (type, id) => island.detailsRequested(type, id)
                    onSettingsRequested: id => island.settingsRequested(id)
                    onCatalogRequested: zone => island.catalogRequested(zone)
                }
                IslandDashboard {
                    entries: island.expandedEntries
                    viewScale: island.factor
                    active: island.visible && island.expanded && island.ambientMode && !island.calendarOnly
                    visible: active
                    Layout.fillWidth: true
                    onSetupRequested: island.openIslandSettings()
                    onDetailsRequested: (type, id) => island.detailsRequested(type, id)
                    onSettingsRequested: id => island.settingsRequested(id)
                    onCatalogRequested: zone => island.catalogRequested(zone)
                }
                CalendarPanel {
                    visible: island.expanded && settings.islandCalendar && island.calendarOnly
                    Layout.fillWidth: true
                    compact: true
                }
            }
        }
    }
    Component {
        id: headerMenuFactory
        WidgetEditMenu {
            entry: header.instance
            property var registeredWindow: null
            onOpened: {
                registeredWindow = contentItem.Window.window;
                islandController.registerTransient(registeredWindow);
            }
            onClosed: {
                if (registeredWindow)
                    islandController.unregisterTransient(registeredWindow);
                registeredWindow = null;
            }
            onSettingsRequested: id => island.settingsRequested(id)
        }
    }
}

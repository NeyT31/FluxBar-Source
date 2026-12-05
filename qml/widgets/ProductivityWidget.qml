import QtQuick
import QtQuick.Window
import QtQuick.Controls
import QtQuick.Layouts
import "../components"

Item {
    id: root
    property var entry: ({})
    property bool interactive: true
    property var inputWindow: Window.window
    property bool windowAcceptsText: true
    readonly property bool textInputEnabled: interactive && windowAcceptsText
    function refreshInputPolicy(){windowAcceptsText=!(inputWindow&&(inputWindow.flags&Qt.WindowDoesNotAcceptFocus))}
    onInputWindowChanged:refreshInputPolicy()
    Component.onCompleted:refreshInputPolicy()
    signal editorRequested
    readonly property bool ru: settings.language === "ru"
    readonly property string typeId: String(entry.typeId || "")
    readonly property string instanceId: String(entry.instanceId || "")
    property string query: ""
    property string selectedNoteId: String((entry.settings || {}).noteId || "")
    property int visibleCount: 20
    property bool calendarMode: false
    property string selectedDay: ""
    property int calendarMonth: new Date().getMonth()
    property int calendarYear: new Date().getFullYear()
    readonly property var view: {
        const revision = productivityService.snapshot;
        return productivityService.dataFor(typeId, Object.assign({}, entry.settings || {}, {
            query: query
        }), instanceId);
    }
    readonly property var items: view.items || []
    readonly property var selectedNote: {
        for (let i = 0; i < items.length; ++i)
            if (items[i].id === selectedNoteId)
                return items[i];
        return ({});
    }
    readonly property bool commands: interactive && view.state !== "disabled"
    implicitWidth: 320
    implicitHeight: typeId === "focus" ? 250 : 440

    function timerText(seconds) {
        const s = Math.max(0, Math.floor(Number(seconds) || 0));
        return (s >= 3600 ? Math.floor(s / 3600) + ":" : "") + String(Math.floor(s / 60) % 60).padStart(2, "0") + ":" + String(s % 60).padStart(2, "0");
    }
    function dayKey(value) {
        const d = new Date(value);
        return isNaN(d.getTime()) ? "" : d.getFullYear() + "-" + String(d.getMonth() + 1).padStart(2, "0") + "-" + String(d.getDate()).padStart(2, "0");
    }
    function taskDay(value) {
        return value && dayKey(value);
    }
    function hasTask(value) {
        const key = dayKey(value);
        for (let i = 0; i < items.length; ++i)
            if (taskDay(items[i].due) === key)
                return true;
        return false;
    }
    function addTask() {
        const raw = taskDue.text.trim();
        const parsed = raw.length ? new Date(raw.replace(" ", "T")) : null;
        if (raw.length && isNaN(parsed.getTime())) {
            dueError.visible = true;
            return;
        }
        const result = productivityService.addTask(taskTitle.text, parsed ? parsed.toISOString() : "", taskPriority.currentIndex, ["none", "daily", "weekly", "monthly"][taskRecurrence.currentIndex]);
        if (result.length) {
            taskTitle.clear();
            taskDue.clear();
            dueError.visible = false;
        }
    }
    Component.onDestruction: if (root.interactive && root.typeId === "notes")
        productivityService.flushNotes()

    ScrollView {
        anchors.fill: parent
        clip: true
        contentWidth: availableWidth
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ColumnLayout {
            width: parent.width
            spacing: 9
            FluxButton {
                visible: root.interactive && !root.textInputEnabled
                Layout.fillWidth: true
                text: root.ru ? "Открыть редактор" : "Open editor"
                onClicked: root.editorRequested()
            }
            Label {
                visible: productivityService.error.length > 0
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                textFormat: Text.PlainText
                text: root.ru ? "Не удалось сохранить данные. Изменения заметок остаются в памяти; проверьте доступ к локальному хранилищу." : "Could not save data. Note drafts remain in memory; check access to the local store."
                color: "#edb68c"
                font.pixelSize: 11
            }
            Label {
                visible: root.view.state === "disabled"
                Layout.fillWidth: true
                text: root.ru ? "Виджет отключён" : "Widget disabled"
                color: theme.muted
            }
            FluxField {
                visible: root.typeId !== "focus"
                Layout.fillWidth: true
                enabled: root.textInputEnabled
                placeholderText: root.ru ? "Поиск" : "Search"
                onTextChanged: {
                    root.query = text;
                    root.visibleCount = 20;
                }
                Accessible.name: placeholderText
            }

            ColumnLayout {
                visible: root.typeId === "clipboard"
                Layout.fillWidth: true
                spacing: 8
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    FluxButton {
                        text: root.view.paused ? (root.ru ? "Продолжить запись" : "Resume capture") : (root.ru ? "Пауза" : "Pause")
                        enabled: root.commands && !root.view.pausedByConfiguration
                        onClicked: productivityService.setClipboardPaused(!root.view.paused)
                    }
                    FluxButton {
                        text: root.ru ? "Очистить всё" : "Clear all"
                        enabled: root.commands && root.items.length > 0
                        onClicked: clearConfirmation.open()
                    }
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: theme.muted
                    font.pixelSize: 10
                    text: root.view.pausedByConfiguration ? (root.ru ? "Запись приостановлена в настройках экземпляра виджета." : "Capture is paused in the widget instance settings.") : root.ru ? "Только новые копирования. Конфиденциальные записи и неизвестные приложения пропускаются. История хранится локально без шифрования." : "New copies only. Confidential items and unknown owners are skipped. History is local and unencrypted."
                }
                Repeater {
                    model: root.typeId === "clipboard" ? root.items.slice(0, root.visibleCount) : []
                    delegate: ColumnLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        Image {
                            visible: modelData.kind === "image"
                            source: visible ? modelData.imageSource : ""
                            Layout.fillWidth: true
                            Layout.preferredHeight: visible ? 100 : 0
                            fillMode: Image.PreserveAspectFit
                            sourceSize.width: 400
                            sourceSize.height: 200
                        }
                        Label {
                            visible: modelData.kind === "text"
                            text: String(modelData.text || "").slice(0, 1000)
                            textFormat: Text.PlainText
                            Layout.fillWidth: true
                            wrapMode: Text.WrapAnywhere
                            maximumLineCount: 5
                            elide: Text.ElideRight
                            color: theme.foreground
                            font.pixelSize: 12
                        }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 5
                            FluxButton {
                                text: root.ru ? "Копировать" : "Copy"
                                enabled: root.commands
                                onClicked: productivityService.copyClipboard(modelData.id)
                            }
                            FluxButton {
                                text: modelData.pinned ? (root.ru ? "Открепить" : "Unpin") : (root.ru ? "Закрепить" : "Pin")
                                enabled: root.commands
                                onClicked: productivityService.pinClipboard(modelData.id, !modelData.pinned)
                            }
                            IconButton {
                                glyph: "close"
                                enabled: root.commands
                                Accessible.name: root.ru ? "Удалить запись" : "Delete item"
                                onClicked: productivityService.removeClipboard(modelData.id)
                            }
                        }
                        Rectangle {
                            Layout.fillWidth: true
                            height: 1
                            color: theme.muted
                            opacity: 0.12
                        }
                    }
                }
            }

            ColumnLayout {
                visible: root.typeId === "focus"
                Layout.fillWidth: true
                spacing: 10
                FluxCombo {
                    id: focusMode
                    Layout.fillWidth: true
                    enabled: root.commands && root.view.status !== "running"
                    model: root.ru ? ["Pomodoro", "Обратный отсчёт", "Секундомер"] : ["Pomodoro", "Countdown", "Stopwatch"]
                    currentIndex: root.view.mode === "pomodoro" ? 0 : root.view.mode === "stopwatch" ? 2 : 1
                    Accessible.name: root.ru ? "Режим таймера" : "Timer mode"
                }
                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    color: theme.accent
                    font.pixelSize: 38
                    font.weight: Font.DemiBold
                    text: root.view.state === "disabled" ? "—" : root.timerText(root.view.mode === "stopwatch" ? root.view.elapsedSeconds : root.view.remainingSeconds)
                }
                Label {
                    Layout.fillWidth: true
                    horizontalAlignment: Text.AlignHCenter
                    color: theme.muted
                    font.pixelSize: 12
                    text: root.view.state === "disabled" ? (root.ru ? "Отключено" : "Disabled") : root.view.status === "finished" ? (root.ru ? "Интервал завершён" : "Interval finished") : root.view.status === "paused" ? (root.ru ? "Приостановлен" : "Paused") : root.view.status === "running" ? (root.view.mode === "pomodoro" && root.view.phase === "break" ? (root.ru ? "Перерыв" : "Break") : (root.ru ? "Идёт отсчёт" : "Running")) : (root.ru ? "Готов к запуску" : "Ready to start")
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    FluxButton {
                        accent: true
                        text: root.view.status === "running" ? (root.ru ? "Пауза" : "Pause") : root.view.status === "finished" && root.view.mode === "pomodoro" ? (root.ru ? "Следующий интервал" : "Next interval") : (root.ru ? "Старт" : "Start")
                        enabled: root.commands
                        onClicked: root.view.status === "running" ? productivityService.pauseFocus(root.instanceId) : productivityService.startFocus(root.instanceId, ["pomodoro", "countdown", "stopwatch"][focusMode.currentIndex])
                    }
                    FluxButton {
                        text: root.ru ? "Сброс" : "Reset"
                        enabled: root.commands
                        onClicked: productivityService.resetFocus(root.instanceId)
                    }
                }
                Label {
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: theme.muted
                    font.pixelSize: 10
                    text: root.ru ? "Интервалы задаются в настройках экземпляра. При отключении виджета таймер останавливается." : "Intervals are configured per instance. Disabling the widget stops its timer."
                }
            }

            ColumnLayout {
                visible: root.typeId === "notes"
                Layout.fillWidth: true
                FluxButton {
                    text: root.ru ? "Новая заметка" : "New note"
                    enabled: root.commands
                    onClicked: {
                        if (root.textInputEnabled) {
                            const id = productivityService.createNote("");
                            if (id.length && (root.entry.settings || {}).pinnedOnly)
                                productivityService.pinNote(id, true);
                            root.selectedNoteId = id;
                        } else
                            root.editorRequested();
                    }
                }
                Repeater {
                    model: root.typeId === "notes" ? root.items.slice(0, root.visibleCount) : []
                    delegate: RowLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        FluxButton {
                            Layout.fillWidth: true
                            text: String(modelData.text || "").split("\n")[0].slice(0, 80) || (root.ru ? "Без названия" : "Untitled")
                            accent: root.selectedNoteId === modelData.id
                            enabled: root.interactive
                            onClicked: {
                                productivityService.flushNotes();
                                root.selectedNoteId = modelData.id;
                            }
                        }
                        IconButton {
                            glyph: "close"
                            enabled: root.commands
                            Accessible.name: root.ru ? "Удалить заметку" : "Delete note"
                            onClicked: productivityService.removeNote(modelData.id)
                        }
                    }
                }
                Label {
                    visible: root.selectedNote.id !== undefined
                    text: root.ru ? "Текст заметки" : "Note text"
                    color: theme.muted
                    font.pixelSize: 11
                }
                TextArea {
                    visible: root.selectedNote.id !== undefined
                    Layout.fillWidth: true
                    Layout.preferredHeight: visible ? 160 : 0
                    text: String(root.selectedNote.text || "")
                    textFormat: TextEdit.PlainText
                    wrapMode: TextEdit.WrapAtWordBoundaryOrAnywhere
                    readOnly: !root.textInputEnabled || !root.commands
                    color: theme.foreground
                    selectionColor: theme.accent
                    selectedTextColor: "#17251e"
                    font.pixelSize: 13
                    background: Rectangle {
                        radius: 10
                        color: theme.raised
                    }
                    onTextChanged: if (activeFocus && root.textInputEnabled && root.commands && root.selectedNote.id)
                        productivityService.updateNote(root.selectedNote.id, text)
                    onActiveFocusChanged: if (!activeFocus && root.interactive)
                        productivityService.flushNotes()
                    Accessible.name: root.ru ? "Текст заметки" : "Note text"
                }
                Flow {
                    visible: root.selectedNote.id !== undefined
                    Layout.fillWidth: true
                    spacing: 5
                    FluxButton {
                        text: root.selectedNote.pinned ? (root.ru ? "Открепить" : "Unpin") : (root.ru ? "Закрепить" : "Pin")
                        enabled: root.commands
                        onClicked: productivityService.pinNote(root.selectedNote.id, !root.selectedNote.pinned)
                    }
                    FluxButton {
                        text: root.ru ? "Сохранить" : "Save"
                        enabled: root.commands && root.view.pending
                        onClicked: productivityService.flushNotes()
                    }
                }
                Label {
                    Layout.fillWidth: true
                    color: theme.muted
                    font.pixelSize: 10
                    text: root.view.pending ? (root.ru ? "Изменения ещё не сохранены" : "Changes not saved yet") : (root.ru ? "Локальное сохранение" : "Saved locally")
                }
            }

            ColumnLayout {
                visible: root.typeId === "planner"
                Layout.fillWidth: true
                FluxField {
                    id: taskTitle
                    Layout.fillWidth: true
                    enabled: root.commands && root.textInputEnabled
                    maximumLength: 512
                    placeholderText: root.ru ? "Новая задача" : "New task"
                    onAccepted: root.addTask()
                }
                FluxField {
                    id: taskDue
                    Layout.fillWidth: true
                    enabled: root.commands && root.textInputEnabled
                    maximumLength: 40
                    placeholderText: root.ru ? "Срок: ГГГГ-ММ-ДД ЧЧ:ММ · необязательно" : "Due: YYYY-MM-DD HH:mm · optional"
                }
                Label {
                    id: dueError
                    visible: false
                    Layout.fillWidth: true
                    wrapMode: Text.WordWrap
                    color: "#edb68c"
                    text: root.ru ? "Проверьте дату и время" : "Check the date and time"
                }
                RowLayout {
                    Layout.fillWidth: true
                    FluxCombo {
                        id: taskPriority
                        Layout.fillWidth: true
                        enabled: root.commands
                        currentIndex: 1
                        model: root.ru ? ["Низкий", "Обычный", "Высокий"] : ["Low", "Normal", "High"]
                        Accessible.name: root.ru ? "Приоритет" : "Priority"
                    }
                    FluxCombo {
                        id: taskRecurrence
                        Layout.fillWidth: true
                        enabled: root.commands
                        model: root.ru ? ["Без повтора", "Ежедневно", "Еженедельно", "Ежемесячно"] : ["Once", "Daily", "Weekly", "Monthly"]
                        Accessible.name: root.ru ? "Повторение" : "Recurrence"
                    }
                }
                Flow {
                    Layout.fillWidth: true
                    spacing: 6
                    FluxButton {
                        text: root.ru ? "Добавить" : "Add"
                        accent: true
                        enabled: root.commands && taskTitle.text.trim().length > 0
                        onClicked: root.addTask()
                    }
                    FluxButton {
                        text: root.calendarMode ? (root.ru ? "Список" : "List") : (root.ru ? "Календарь" : "Calendar")
                        enabled: root.interactive
                        onClicked: {
                            root.calendarMode = !root.calendarMode;
                            root.selectedDay = "";
                        }
                    }
                }
                ColumnLayout {
                    visible: root.calendarMode
                    Layout.fillWidth: true
                    RowLayout {
                        Layout.fillWidth: true
                        IconButton {
                            glyph: "left"
                            enabled: root.interactive
                            onClicked: {
                                let d = new Date(root.calendarYear, root.calendarMonth - 1, 1);
                                root.calendarYear = d.getFullYear();
                                root.calendarMonth = d.getMonth();
                            }
                            Accessible.name: root.ru ? "Предыдущий месяц" : "Previous month"
                        }
                        Label {
                            Layout.fillWidth: true
                            horizontalAlignment: Text.AlignHCenter
                            text: new Date(root.calendarYear, root.calendarMonth, 1).toLocaleDateString(Qt.locale(root.ru ? "ru_RU" : "en_US"), "MMMM yyyy")
                            color: theme.foreground
                            font.pixelSize: 12
                        }
                        IconButton {
                            glyph: "right"
                            enabled: root.interactive
                            onClicked: {
                                let d = new Date(root.calendarYear, root.calendarMonth + 1, 1);
                                root.calendarYear = d.getFullYear();
                                root.calendarMonth = d.getMonth();
                            }
                            Accessible.name: root.ru ? "Следующий месяц" : "Next month"
                        }
                    }
                    DayOfWeekRow {
                        Layout.fillWidth: true
                        locale: Qt.locale(root.ru ? "ru_RU" : "en_US")
                        delegate: Text {
                            required property var model
                            text: model.shortName
                            color: theme.muted
                            horizontalAlignment: Text.AlignHCenter
                            font.pixelSize: 10
                        }
                    }
                    MonthGrid {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 180
                        month: root.calendarMonth
                        year: root.calendarYear
                        locale: Qt.locale(root.ru ? "ru_RU" : "en_US")
                        enabled: root.interactive
                        onClicked: date => root.selectedDay = root.dayKey(date)
                        delegate: Rectangle {
                            required property var model
                            radius: 8
                            color: root.dayKey(model.date) === root.selectedDay ? theme.accent : "transparent"
                            Text {
                                anchors.centerIn: parent
                                text: model.day
                                color: root.dayKey(model.date) === root.selectedDay ? "#17251e" : model.month === root.calendarMonth ? theme.foreground : theme.muted
                                font.pixelSize: 12
                            }
                            Rectangle {
                                width: 4
                                height: 4
                                radius: 2
                                anchors.bottom: parent.bottom
                                anchors.horizontalCenter: parent.horizontalCenter
                                color: theme.accent
                                visible: root.hasTask(model.date)
                            }
                        }
                    }
                    FluxButton {
                        visible: root.selectedDay.length > 0
                        text: root.ru ? "Все даты" : "All dates"
                        enabled: root.interactive
                        onClicked: root.selectedDay = ""
                    }
                }
                Repeater {
                    model: root.typeId === "planner" ? root.items.filter(task => !root.selectedDay.length || root.taskDay(task.due) === root.selectedDay).slice(0, root.visibleCount) : []
                    delegate: ColumnLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        Label {
                            Layout.fillWidth: true
                            text: modelData.title
                            textFormat: Text.PlainText
                            wrapMode: Text.WrapAnywhere
                            color: modelData.completed ? theme.muted : theme.foreground
                            font.strikeout: modelData.completed
                            font.pixelSize: 12
                        }
                        Label {
                            Layout.fillWidth: true
                            text: modelData.due ? new Date(modelData.due).toLocaleString(Qt.locale(root.ru ? "ru_RU" : "en_US")) : (root.ru ? "Без срока" : "No deadline")
                            color: modelData.priority === 2 ? theme.accent : theme.muted
                            font.pixelSize: 10
                        }
                        Flow {
                            Layout.fillWidth: true
                            spacing: 5
                            FluxButton {
                                text: modelData.completed ? (root.ru ? "Вернуть" : "Reopen") : (root.ru ? "Готово" : "Done")
                                enabled: root.commands
                                onClicked: productivityService.completeTask(modelData.id, !modelData.completed)
                            }
                            IconButton {
                                glyph: "close"
                                enabled: root.commands
                                Accessible.name: root.ru ? "Удалить задачу" : "Delete task"
                                onClicked: productivityService.removeTask(modelData.id)
                            }
                        }
                    }
                }
                FluxSwitch {
                    text: root.ru ? "Импорт и экспорт JSON" : "Import and export JSON"
                    enabled: root.interactive
                    onToggled: exchange.visible = checked
                    checked: exchange.visible
                }
                ColumnLayout {
                    id: exchange
                    visible: false
                    Layout.fillWidth: true
                    TextArea {
                        id: exchangeText
                        Layout.fillWidth: true
                        Layout.preferredHeight: 120
                        textFormat: TextEdit.PlainText
                        wrapMode: TextEdit.WrapAnywhere
                        readOnly: !root.commands || !root.textInputEnabled
                        selectByMouse: true
                        color: theme.foreground
                        background: Rectangle {
                            radius: 10
                            color: theme.raised
                        }
                        Accessible.name: root.ru ? "Данные JSON задач" : "Planner JSON data"
                    }
                    Flow {
                        Layout.fillWidth: true
                        spacing: 5
                        FluxButton {
                            text: root.ru ? "Экспортировать" : "Export"
                            enabled: root.commands
                            onClicked: exchangeText.text = productivityService.exportPlanner()
                        }
                        FluxButton {
                            text: root.ru ? "Импортировать" : "Import"
                            enabled: root.commands && root.textInputEnabled && exchangeText.text.length > 0
                            onClicked: productivityService.importPlanner(exchangeText.text)
                        }
                    }
                }
            }
            Label {
                visible: root.typeId !== "focus" && root.items.length === 0
                text: root.ru ? "Пока нет записей" : "No entries yet"
                color: theme.muted
                font.pixelSize: 12
                Layout.fillWidth: true
            }
            FluxButton {
                visible: root.items.length > root.visibleCount
                text: root.ru ? "Показать ещё" : "Show more"
                enabled: root.interactive
                onClicked: root.visibleCount += 20
            }
        }
    }
    Popup {
        id: clearConfirmation
        anchors.centerIn: parent
        width: Math.min(root.width, 290)
        padding: 12
        modal: true
        background: Rectangle {
            radius: 14
            color: theme.surface
        }
        contentItem: ColumnLayout {
            Label {
                Layout.fillWidth: true
                wrapMode: Text.WordWrap
                text: root.ru ? "Удалить всю историю, включая закреплённые записи?" : "Delete all history, including pinned entries?"
                color: theme.foreground
            }
            FluxButton {
                text: root.ru ? "Удалить" : "Delete"
                enabled: root.commands
                onClicked: {
                    productivityService.clearClipboard();
                    clearConfirmation.close();
                }
            }
            FluxButton {
                text: root.ru ? "Отмена" : "Cancel"
                onClicked: clearConfirmation.close()
            }
        }
    }
}

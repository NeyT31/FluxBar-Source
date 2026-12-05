import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"
import "../components/Format.js" as Format

Item {
    id: root
    property var entry: ({})
    property bool interactive: true
    property var inputWindow:Window.window
    property bool windowAcceptsText:true
    readonly property bool textInputEnabled:interactive&&windowAcceptsText
    function refreshInputPolicy(){windowAcceptsText=!(inputWindow&&(inputWindow.flags&Qt.WindowDoesNotAcceptFocus))}
    onInputWindowChanged:refreshInputPolicy()
    Component.onCompleted:refreshInputPolicy()
    signal editorRequested()
    readonly property bool ru: settings.language === "ru"
    readonly property string typeId: String(entry.typeId || entry.id || "")
    readonly property var options: Object.assign({}, entry.settings || {}, typeId === "process" ? {search: searchField.text} : {})
    readonly property var reading: {
        const observed = resourceMonitorService.snapshot
        return resourceMonitorService.dataFor(typeId, options, String(entry.instanceId || ""))
    }
    readonly property string state: String(reading.state || "unavailable")
    implicitWidth: 320
    implicitHeight: Math.min(640, body.implicitHeight + 24)

    function updateOption(key, value) {
        if (!interactive || typeof widgetManager === "undefined" || !entry.instanceId) return
        const next = Object.assign({}, entry.settings || {})
        next[key] = value
        widgetManager.engine.updateInstance(entry.instanceId, {settings: next})
    }
    function number(value, suffix) { return typeof value === "number" && value >= 0 ? value.toFixed(1) + (suffix || "") : "—" }
    function stateLabel(value) {
        return value === "stale" ? (ru ? "Сохранённые данные · запись устарела" : "Saved capture · stale")
             : value === "unconfigured" ? (ru ? "Настройте источник" : "Configure a source") : Format.status(value, ru)
    }
    ScrollView {
        id: scroll
        anchors.fill: parent
        clip: true
        contentWidth: availableWidth
        ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
        ColumnLayout {
            id: body
            FluxButton {visible:root.interactive&&!root.textInputEnabled;text:root.ru?"Открыть редактор":"Open editor";Layout.fillWidth:true;onClicked:root.editorRequested()}
            width: scroll.availableWidth
            spacing: 10
            Label {
                text: root.stateLabel(root.state)
                color: root.reading.warning ? "#efbc7c" : theme.muted
                wrapMode: Text.Wrap
                Layout.fillWidth: true
                font.pixelSize: 11
            }
            ColumnLayout {
                visible: root.typeId === "thermal"
                Layout.fillWidth: true
                spacing: 8
                Label {text: "GPU  " + root.number(root.reading.gpuTemperature, " °C");font.pixelSize: 26;font.weight: Font.DemiBold;color: root.reading.warning ? "#efbc7c" : theme.accent}
                Label {text: String(root.reading.gpuName || "GPU");color: theme.muted;wrapMode: Text.Wrap;Layout.fillWidth: true}
                FluxSparkline {Layout.fillWidth: true;Layout.preferredHeight: 55;values: (root.reading.history || {}).gpu || []}
                Label {text: root.ru ? "CPU · нет поддерживаемого датчика" : "CPU · no supported sensor";color: theme.muted;wrapMode: Text.Wrap;Layout.fillWidth: true;font.pixelSize: 11}
                Label {text: root.ru ? "Зона ACPI не подменяет температуру процессора." : "ACPI zones are not reported as CPU package temperatures.";color: theme.muted;wrapMode: Text.Wrap;Layout.fillWidth: true;font.pixelSize: 10}
            }
            ColumnLayout {
                visible: root.typeId === "storage"
                Layout.fillWidth: true
                spacing: 8
                Label {text: String(root.reading.id || "") + "  " + root.number(root.reading.usedPercent, "%");font.pixelSize: 25;font.weight: Font.DemiBold;color: root.reading.warning ? "#efbc7c" : theme.accent}
                Label {text: (root.ru ? "Доступно: " : "Available: ") + Format.bytes(root.reading.availableBytes, root.ru) + " / " + Format.bytes(root.reading.totalBytes, root.ru);color: theme.foreground;wrapMode: Text.Wrap;Layout.fillWidth: true}
                Label {text: (root.ru ? "Чтение " : "Read ") + Format.speed(root.reading.readBps, root.ru) + "  ·  " + (root.ru ? "Запись " : "Write ") + Format.speed(root.reading.writeBps, root.ru);color: theme.muted;wrapMode: Text.Wrap;Layout.fillWidth: true}
                FluxSparkline {Layout.fillWidth: true;Layout.preferredHeight: 55;values: (root.reading.history || {}).readBps || []}
                Label {text: root.ru ? "График: чтение · температура накопителя недоступна без датчика" : "Chart: read throughput · drive temperature requires a sensor";color: theme.muted;wrapMode: Text.Wrap;Layout.fillWidth: true;font.pixelSize: 10}
                FluxField {objectName: "resourceDriveField";Layout.fillWidth: true;enabled: root.textInputEnabled;text: String((root.entry.settings || {}).drive || "");placeholderText: root.ru ? "Том, например C: · пусто: системный" : "Volume, e.g. C: · blank: system";onEditingFinished: root.updateOption("drive", text.trimmed())}
            }
            ColumnLayout {
                visible: root.typeId === "process"
                Layout.fillWidth: true
                spacing: 8
                FluxField {id: searchField;objectName: "resourceProcessSearch";Layout.fillWidth: true;enabled: root.textInputEnabled;placeholderText: root.ru ? "Поиск по имени или PID" : "Search name or PID"}
                RowLayout {
                    Layout.fillWidth: true
                    FluxButton {text: "CPU";enabled: root.interactive;onClicked: root.updateOption("sort", "cpu")}
                    FluxButton {text: "RAM";enabled: root.interactive;onClicked: root.updateOption("sort", "ram")}
                    Item {Layout.fillWidth: true}
                }
                Repeater {
                    model: root.reading.rows || []
                    ColumnLayout {
                        required property var modelData
                        Layout.fillWidth: true
                        spacing: 2
                        Label {text: String(modelData.name || "") + " · " + modelData.pid;textFormat: Text.PlainText;color: theme.foreground;wrapMode: Text.Wrap;Layout.fillWidth: true;font.pixelSize: 11}
                        Label {text: "CPU " + root.number(modelData.cpu, "%") + "  ·  RAM " + Format.bytes(modelData.ramBytes, root.ru);color: theme.muted;wrapMode: Text.Wrap;Layout.fillWidth: true;font.pixelSize: 10}
                    }
                }
                Label {visible: !!root.reading.partial;text: (root.ru ? "Часть защищённых процессов недоступна: " : "Protected/inaccessible processes: ") + (root.reading.inaccessible || 0);color: theme.muted;wrapMode: Text.Wrap;Layout.fillWidth: true;font.pixelSize: 10}
                Label {text: root.ru ? "CPU: доля времени всех логических процессоров. RAM: рабочий набор." : "CPU: time across all logical processors. RAM: working set.";color: theme.muted;wrapMode: Text.Wrap;Layout.fillWidth: true;font.pixelSize: 10}
                FluxButton {objectName: "resourceTaskManagerButton";text: root.ru ? "Диспетчер задач Windows" : "Windows Task Manager";enabled: root.interactive;onClicked: resourceMonitorService.openTaskManager()}
            }
            ColumnLayout {
                visible: root.typeId === "fps"
                Layout.fillWidth: true
                spacing: 8
                Label {text: root.number(root.reading.fps, " FPS");font.pixelSize: 26;font.weight: Font.DemiBold;color: theme.accent}
                Label {text: root.ru ? "Запись PresentMon CSV · предъявленные кадры" : "PresentMon CSV capture · presented frames";color: theme.muted;wrapMode: Text.Wrap;Layout.fillWidth: true;font.pixelSize: 11}
                Label {visible: !!root.reading.swapChain;text: "PID " + root.reading.pid + " · " + root.reading.swapChain + "\n" + root.number(root.reading.frameTimeMs, " ms");color: theme.foreground;wrapMode: Text.Wrap;Layout.fillWidth: true;font.pixelSize: 11}
                FluxField {objectName: "resourceFpsProvider";Layout.fillWidth: true;enabled: root.textInputEnabled;text: String((root.entry.settings || {}).provider || "");placeholderText: root.ru ? "Путь к локальному файлу .csv" : "Local .csv file path";onEditingFinished: root.updateOption("provider", text.trimmed())}
                FluxField {objectName: "resourceFpsPid";Layout.fillWidth: true;enabled: root.textInputEnabled;text: String((root.entry.settings || {}).processId || 0);placeholderText: root.ru ? "PID приложения" : "Application PID";validator: IntValidator {bottom: 0;top: 2147483647} onEditingFinished: if (acceptableInput) root.updateOption("processId", Number(text))}
                Label {text: root.ru ? "Файл создаёт совместимый PresentMon. FluxBar читает запись и не запускает сборщик с повышенными правами. Частота монитора не используется как FPS." : "A compatible PresentMon creates the file. FluxBar reads the capture without launching an elevated collector. Display refresh rate is never substituted for FPS.";color: theme.muted;wrapMode: Text.Wrap;Layout.fillWidth: true;font.pixelSize: 10}
            }
        }
    }
}

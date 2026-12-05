import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../components"
ColumnLayout {
    id:calendar
    property bool ru:settings.language==="ru"
    property bool compact:false
    property bool weekNumbers:false
    property date selected:new Date()
    property int month:new Date().getMonth()
    property int year:new Date().getFullYear()
    function navigate(delta) {let d=new Date(year,month+delta,1);year=d.getFullYear();month=d.getMonth()}
    spacing:calendar.compact?6:12
    RowLayout {Layout.fillWidth:true
        Label {text:new Date(calendar.year,calendar.month,1).toLocaleDateString(Qt.locale(calendar.ru?"ru_RU":"en_US"),"MMMM yyyy");font.pixelSize:calendar.compact?14:18;color:theme.foreground;Layout.fillWidth:true}
        IconButton {implicitWidth:calendar.compact?28:34;implicitHeight:calendar.compact?28:34;glyph:"left";onClicked:calendar.navigate(-1);Accessible.name:calendar.ru?"Предыдущий месяц":"Previous month"}
        IconButton {implicitWidth:calendar.compact?28:34;implicitHeight:calendar.compact?28:34;glyph:"right";onClicked:calendar.navigate(1);Accessible.name:calendar.ru?"Следующий месяц":"Next month"}
    }
    DayOfWeekRow {locale:Qt.locale(calendar.ru?"ru_RU":"en_US");Layout.fillWidth:true;Layout.leftMargin:calendar.weekNumbers?28:0;delegate:Text {required property var model;text:model.shortName;color:theme.muted;horizontalAlignment:Text.AlignHCenter;font.pixelSize:11}}
    RowLayout {Layout.fillWidth:true;Layout.preferredHeight:calendar.compact?140:250;spacing:6
        WeekNumberColumn {objectName:"calendarWeekNumbers";visible:calendar.weekNumbers;month:calendar.month;year:calendar.year;locale:grid.locale;spacing:grid.spacing;padding:0;Layout.preferredWidth:22;Layout.fillHeight:true
            delegate:Text {required property int weekNumber;text:weekNumber;color:theme.muted;font.pixelSize:10;horizontalAlignment:Text.AlignHCenter;verticalAlignment:Text.AlignVCenter}
        }
        MonthGrid {
        id:grid;month:calendar.month;year:calendar.year;locale:Qt.locale(calendar.ru?"ru_RU":"en_US");Layout.fillWidth:true;Layout.fillHeight:true
        onClicked:date=>calendar.selected=date
        delegate:Rectangle {
            required property var model
            implicitWidth:38;implicitHeight:36;radius:10;color:model.today?theme.accent:"transparent"
            Text {anchors.centerIn:parent;text:model.day;color:model.today?"#16271e":model.month===calendar.month?theme.foreground:"#737b87";font.pixelSize:calendar.width<200?11:13}
        }
        }
    }
    Label {visible:!calendar.compact;text:calendar.selected.toLocaleDateString(Qt.locale(calendar.ru?"ru_RU":"en_US"),"dddd, d MMMM yyyy");color:theme.muted;Layout.fillWidth:true;wrapMode:Text.WordWrap}
    FluxButton {visible:!calendar.compact;text:calendar.ru?"Сегодня":"Today";onClicked:{calendar.selected=new Date();calendar.month=calendar.selected.getMonth();calendar.year=calendar.selected.getFullYear()}}
}

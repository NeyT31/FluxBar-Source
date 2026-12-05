import QtQuick
import QtQuick.Controls
ComboBox {
    id: control
    property string tooltipText: control.displayText
    FluxTooltip {anchorItem:control;wanted:control.hovered;text:control.tooltipText}
    implicitHeight: 38; leftPadding: 12; rightPadding: 34
    contentItem: Text { text: control.displayText; color: theme.foreground; font.pixelSize: 13; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight }
    indicator: Image { source: "qrc:/qt/qml/FluxBar/assets/icons/down.svg"; width: 16; height: 16; x: control.width-width-12; y: (control.height-height)/2 }
    background: Rectangle { radius: 10; color: control.hovered ? "#33373f" : "#282b32"; border.color: control.activeFocus ? theme.accent : "#42464f" }
    delegate: ItemDelegate { required property var model; required property int index; width: control.width; text: control.textRole ? model[control.textRole] : model.modelData; highlighted: control.highlightedIndex===index; palette.text: theme.foreground; palette.highlightedText: "#17251e"; palette.highlight: theme.accent }
    popup: Popup { y: control.height+5; width: control.width; padding: 5; implicitHeight: Math.min(contentItem.implicitHeight+10,260)
        background: Rectangle { radius: 12; color: "#252830"; border.color: "#474c56" }
        contentItem: ListView { clip: true; implicitHeight: contentHeight; model: control.popup.visible ? control.delegateModel : null; currentIndex: control.highlightedIndex; ScrollIndicator.vertical: ScrollIndicator {} }
    }
}

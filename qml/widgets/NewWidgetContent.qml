import QtQuick
Item {
    id:root
    property var entry:({})
    property bool interactive:true
    signal editorRequested()
    implicitHeight:loader.item?loader.item.implicitHeight:200
    implicitWidth:320
    Loader {
        id:loader;anchors.fill:parent
        sourceComponent:["clipboard","focus","notes","planner"].indexOf(root.entry.typeId)>=0?productivity:["thermal","storage","process","fps"].indexOf(root.entry.typeId)>=0?resources:["audio","display","power","notifications"].indexOf(root.entry.typeId)>=0?nativeControls:online
    }
    Component {id:productivity;ProductivityWidget {entry:root.entry;interactive:root.interactive;onEditorRequested:root.editorRequested()}}
    Component {id:resources;ResourceMonitorWidget {entry:root.entry;interactive:root.interactive;onEditorRequested:root.editorRequested()}}
    Component {id:nativeControls;NativeControlsWidget {entry:root.entry;interactive:root.interactive}}
    Component {id:online;OnlineWidget {entry:root.entry;interactive:root.interactive;onEditorRequested:root.editorRequested()}}
}

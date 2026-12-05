import QtQuick
Behavior {
    readonly property bool running:springTrack.running
    property real speedFactor:1
    property real strength:1
    enabled:theme.animations
    SpringAnimation {id:springTrack;spring:Math.min(5,theme.spring*speedFactor*strength);mass:(settings.visual.motion===1?0.35:1)/Math.max(0.1,speedFactor);damping:(settings.visual.motion===1?0.12:theme.damping)/Math.max(0.5,strength);epsilon:0.005}
}

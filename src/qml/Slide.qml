import QtQuick

// Controle deslizante fino, com bolinha.
Item {
    id: root
    property real from: 0
    property real to: 1
    property real value: 0
    property real step: 0
    signal moved(real value)
    implicitHeight: 18
    implicitWidth: 120
    readonly property real frac: to === from ? 0 : Math.max(0, Math.min(1, (value - from) / (to - from)))
    Rectangle { x: 0; width: parent.width; height: 4; radius: 2; y: (parent.height - 4) / 2; color: ui.c.bgActive }
    Rectangle { x: 0; width: parent.width * frac; height: 4; radius: 2; y: (parent.height - 4) / 2; color: ui.c.accent }
    Rectangle {
        x: (parent.width - 14) * frac; y: (parent.height - 14) / 2; width: 14; height: 14; radius: 7
        color: "#ffffff"; border.color: ui.c.borderStrong
    }
    MouseArea {
        anchors.fill: parent
        preventStealing: true
        function setFrom(mx) {
            let f = Math.max(0, Math.min(1, (mx - 7) / Math.max(1, width - 14)))
            let v = root.from + f * (root.to - root.from)
            if (root.step > 0) v = Math.round(v / root.step) * root.step
            root.moved(v)
        }
        onPressed: (m) => setFrom(m.x)
        onPositionChanged: (m) => { if (pressed) setFrom(m.x) }
    }
}

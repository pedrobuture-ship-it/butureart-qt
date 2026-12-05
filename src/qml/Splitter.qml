import QtQuick

// Divisor arrastável entre painéis (5 px de área, linha de 1 px). Emite o deslocamento acumulado desde o clique.
Item {
    id: root
    property bool vertical: true   // true = barra vertical (arrasta na horizontal)
    signal dragStarted()
    signal dragged(real delta)
    signal dragEnded()
    implicitWidth: vertical ? 5 : 10
    implicitHeight: vertical ? 10 : 5
    Rectangle { anchors.fill: parent; color: ma.pressed || ma.containsMouse ? ui.c.accentSoft : "transparent" }
    Rectangle {
        anchors.centerIn: parent
        width: root.vertical ? 1 : parent.width; height: root.vertical ? parent.height : 1
        color: ui.c.border
    }
    MouseArea {
        id: ma
        anchors.fill: parent
        hoverEnabled: true
        preventStealing: true
        cursorShape: root.vertical ? Qt.SplitHCursor : Qt.SplitVCursor
        property real start: 0
        function pos(m) { const p = mapToGlobal(m.x, m.y); return root.vertical ? p.x : p.y }
        onPressed: (m) => { start = pos(m); root.dragStarted() }
        onPositionChanged: (m) => { if (pressed) root.dragged(pos(m) - start) }
        onReleased: root.dragEnded()
    }
}

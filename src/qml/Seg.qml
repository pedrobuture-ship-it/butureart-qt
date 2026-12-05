import QtQuick

// Controle segmentado: `model` = lista de {id, label}; escolhe um.
Rectangle {
    id: root
    property var model: []
    property string current
    signal picked(string id)
    implicitHeight: 22
    implicitWidth: row.implicitWidth
    radius: 6
    color: ui.c.bgInput
    border.color: ui.c.border
    clip: true
    Row {
        id: row
        height: parent.height
        Repeater {
            model: root.model
            Rectangle {
                required property var modelData
                required property int index
                height: root.height
                width: lbl.implicitWidth + 18
                color: root.current === modelData.id ? ui.c.accent : (ma.containsMouse ? ui.c.bgHover : "transparent")
                Text { id: lbl; anchors.centerIn: parent; text: modelData.label; font.pixelSize: 12; color: root.current === modelData.id ? ui.c.onAccent : ui.c.text }
                Rectangle { visible: index < root.model.length - 1; anchors.right: parent.right; width: 1; height: parent.height; color: ui.c.border }
                MouseArea { id: ma; anchors.fill: parent; hoverEnabled: true; onClicked: root.picked(modelData.id) }
            }
        }
    }
}

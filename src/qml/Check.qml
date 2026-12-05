import QtQuick

Item {
    id: root
    property bool checked: false
    property string text
    signal toggled(bool value)
    implicitHeight: 22
    implicitWidth: row.implicitWidth
    Row {
        id: row
        spacing: 6
        anchors.verticalCenter: parent.verticalCenter
        Rectangle {
            width: 15; height: 15; radius: 4
            anchors.verticalCenter: parent.verticalCenter
            color: root.checked ? ui.c.accent : ui.c.bgInput
            border.color: root.checked ? ui.c.accent : ui.c.borderStrong
            Icon { anchors.centerIn: parent; name: "Check"; size: 11; color: ui.c.onAccent; strokeWidth: 3; visible: root.checked }
        }
        Text { visible: root.text !== ""; text: root.text; color: ui.c.text; font.pixelSize: 13; anchors.verticalCenter: parent.verticalCenter }
    }
    MouseArea { anchors.fill: parent; onClicked: root.toggled(!root.checked) }
}

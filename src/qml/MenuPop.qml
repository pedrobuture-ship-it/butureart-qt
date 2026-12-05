import QtQuick
import QtQuick.Controls

// Menu flutuante: itens {label, icon, kbd, checked, danger, disabled, sep, header, fn}.
Popup {
    id: pop
    property var items: []
    property var c: ui.c
    padding: 4
    margins: 8
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    focus: true

    function openFor(item, list) {
        items = list
        const p = item.mapToItem(Overlay.overlay, 0, item.height + 3)
        x = Math.min(p.x, Overlay.overlay.width - width - 8)
        y = p.y
        open()
    }
    function openAt(px, py, list) {
        items = list
        x = Math.min(px, Overlay.overlay.width - width - 8)
        y = Math.min(py, Overlay.overlay.height - 40)
        open()
    }

    background: Rectangle {
        radius: 9
        color: Qt.alpha(c.bgToolbar, 0.97)
        border.color: c.borderStrong
        Rectangle { z: -1; anchors.fill: parent; anchors.margins: -1; radius: 10; color: "transparent"; border.color: "#30000000" }
    }
    contentItem: Column {
        spacing: 0
        Repeater {
            model: pop.items
            delegate: Item {
                required property var modelData
                width: Math.max(190, lay.implicitWidth + 18)
                height: modelData.sep ? 9 : modelData.header ? 24 : 26
                Rectangle { visible: !!modelData.sep; anchors { left: parent.left; right: parent.right; margins: 2; verticalCenter: parent.verticalCenter } height: 1; color: c.border }
                Text {
                    visible: !!modelData.header
                    anchors { left: parent.left; leftMargin: 9; bottom: parent.bottom; bottomMargin: 2 }
                    text: (modelData.header || "").toUpperCase()
                    color: c.textFaint
                    font { pixelSize: 11; letterSpacing: 0.5 }
                }
                Rectangle {
                    visible: !modelData.sep && !modelData.header
                    anchors.fill: parent
                    radius: 5
                    color: ma.containsMouse && !modelData.disabled ? (modelData.danger ? c.danger : c.accent) : "transparent"
                }
                Row {
                    id: lay
                    visible: !modelData.sep && !modelData.header
                    anchors { left: parent.left; leftMargin: 9; verticalCenter: parent.verticalCenter }
                    spacing: 8
                    readonly property color fg: modelData.disabled ? c.textFaint : ma.containsMouse ? c.onAccent : modelData.danger ? c.danger : c.text
                    Item {
                        width: 14; height: 14; anchors.verticalCenter: parent.verticalCenter
                        Icon { anchors.centerIn: parent; visible: !!modelData.icon; name: modelData.icon || ""; size: 14; color: lay.fg }
                        Icon { anchors.centerIn: parent; visible: !modelData.icon && !!modelData.checked; name: "Check"; size: 14; color: lay.fg }
                    }
                    Text { text: modelData.label || ""; color: lay.fg; font.pixelSize: 13; anchors.verticalCenter: parent.verticalCenter }
                }
                Text {
                    visible: !!modelData.kbd
                    anchors { right: parent.right; rightMargin: 9; verticalCenter: parent.verticalCenter }
                    text: modelData.kbd || ""
                    color: ma.containsMouse ? "#ccffffff" : c.textFaint
                    font.pixelSize: 11
                }
                MouseArea {
                    id: ma
                    anchors.fill: parent
                    hoverEnabled: true
                    enabled: !modelData.sep && !modelData.header && !modelData.disabled
                    onClicked: { pop.close(); if (modelData.fn) modelData.fn() }
                }
            }
        }
    }
}

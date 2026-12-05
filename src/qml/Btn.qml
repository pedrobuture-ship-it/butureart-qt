import QtQuick
import QtQuick.Controls

// Botão do app: transparente, com fundo ao passar o mouse; `on` = realce azul; `primary` = preenchido.
Item {
    id: root
    property string icon
    property string text
    property real iconSize: 16
    property bool on: false
    property bool primary: false
    property bool danger: false
    property bool bordered: false
    property bool small: false
    property string tip
    property bool dim: false
    property alias hovered: mouse.containsMouse
    signal clicked(var mouse)
    signal pressed()
    property var c: ui.c

    implicitHeight: small ? 22 : 26
    implicitWidth: Math.max(implicitHeight, row.implicitWidth + (text ? 14 : 0))
    opacity: enabled ? 1 : 0.38

    readonly property color fg: primary ? c.onAccent : on ? c.accent : danger ? c.danger : dim ? c.textDim : c.text

    Rectangle {
        anchors.fill: parent
        radius: ui.radius
        color: root.primary ? (mouse.containsMouse ? Qt.darker(c.accent, 1.12) : c.accent)
             : root.on ? c.accentSoft
             : mouse.pressed ? c.bgActive
             : mouse.containsMouse ? c.bgHover
             : root.bordered ? c.bgInput : "transparent"
        border.width: root.bordered ? 1 : 0
        border.color: c.border
    }
    Row {
        id: row
        anchors.centerIn: parent
        spacing: 5
        Icon { visible: root.icon !== ""; name: root.icon; size: root.iconSize; color: root.fg; anchors.verticalCenter: parent.verticalCenter }
        Text {
            visible: root.text !== ""
            text: root.text
            color: root.fg
            font.pixelSize: root.small ? 11.5 : 12.5
            anchors.verticalCenter: parent.verticalCenter
        }
    }
    MouseArea {
        id: mouse
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onClicked: (m) => root.clicked(m)
        onPressed: root.pressed()
    }
    ToolTip.visible: tip !== "" && mouse.containsMouse
    ToolTip.text: tip
    ToolTip.delay: 600
}

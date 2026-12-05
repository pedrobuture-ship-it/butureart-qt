import QtQuick

// Campo de texto de uma linha no estilo do app.
Rectangle {
    id: root
    property alias text: input.text
    property alias placeholder: ph.text
    property alias readOnly: input.readOnly
    property alias validator: input.validator
    property alias inputMethodHints: input.inputMethodHints
    property bool round: false
    signal accepted()
    signal edited(string text)
    function focusAll() { input.forceActiveFocus(); input.selectAll() }
    implicitHeight: 24
    implicitWidth: 120
    radius: round ? height / 2 : 5
    color: ui.c.bgInput
    border.width: input.activeFocus ? 2 : 1
    border.color: input.activeFocus ? ui.c.accent : ui.c.border
    TextInput {
        id: input
        anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
        verticalAlignment: TextInput.AlignVCenter
        color: ui.c.text
        selectionColor: ui.c.accent
        font.pixelSize: 13
        clip: true
        selectByMouse: true
        onAccepted: root.accepted()
        onTextEdited: root.edited(text)
        Text { id: ph; visible: !input.text && !input.activeFocus; color: ui.c.textFaint; font: input.font; anchors.verticalCenter: parent.verticalCenter }
    }
}

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Abrir rápido (Ctrl+Shift+O): procura animações do projeto.
Popup {
    id: pop
    property var c: ui.c
    anchors.centerIn: undefined
    x: (Overlay.overlay.width - width) / 2
    y: Overlay.overlay.height * 0.12
    width: 560
    modal: true; focus: true; padding: 0
    closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
    Overlay.modal: Rectangle { color: "#47000000" }
    background: Rectangle { radius: 12; color: c.bgToolbar; border.color: c.borderStrong }
    property var all: []
    property var shown: []
    function refine(q) {
        const f = q.toLowerCase()
        shown = all.filter(r => !f || r.name.toLowerCase().indexOf(f) >= 0 || r.charName.toLowerCase().indexOf(f) >= 0)
        list.currentIndex = 0
    }
    onAboutToShow: {
        const out = []
        for (const ch of project.tree) for (const a of ch.animations) out.push({ charId: ch.id, charName: ch.name, id: a.id, name: a.name })
        all = out; field.text = ""; refine("")
        field.forceActiveFocus()
    }
    function accept() { if (shown.length) { const r = shown[list.currentIndex]; close(); editor.openAnim(r.charId, r.id) } }
    contentItem: ColumnLayout {
        spacing: 0
        TextInput {
            id: field
            Layout.fillWidth: true; Layout.margins: 16; Layout.preferredHeight: 28
            color: c.text; font.pixelSize: 16; selectionColor: c.accent
            onTextChanged: pop.refine(text)
            Keys.onDownPressed: list.currentIndex = Math.min(list.count - 1, list.currentIndex + 1)
            Keys.onUpPressed: list.currentIndex = Math.max(0, list.currentIndex - 1)
            Keys.onReturnPressed: pop.accept()
            Text { visible: !field.text; text: qsTr("Abrir animação…"); color: c.textFaint; font: field.font }
        }
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: c.border }
        ListView {
            id: list
            Layout.fillWidth: true; Layout.preferredHeight: Math.min(320, Math.max(40, count * 32 + 8)); Layout.margins: 4
            clip: true; model: pop.shown
            delegate: Rectangle {
                required property var modelData
                required property int index
                width: ListView.view.width; height: 32; radius: 6
                color: index === list.currentIndex ? c.accent : "transparent"
                Row {
                    anchors { fill: parent; leftMargin: 10 } spacing: 8
                    Icon { anchors.verticalCenter: parent.verticalCenter; name: "Film"; size: 15; color: index === list.currentIndex ? c.onAccent : c.textDim }
                    Text { anchors.verticalCenter: parent.verticalCenter; text: modelData.name; color: index === list.currentIndex ? c.onAccent : c.text; font.pixelSize: 13 }
                    Text { anchors.verticalCenter: parent.verticalCenter; text: modelData.charName; color: index === list.currentIndex ? "#ccffffff" : c.textFaint; font.pixelSize: 12 }
                }
                MouseArea { anchors.fill: parent; hoverEnabled: true; onEntered: list.currentIndex = index; onClicked: pop.accept() }
            }
            Text { visible: parent.count === 0; anchors.centerIn: parent; text: qsTr("Nada encontrado."); color: c.textDim }
        }
    }
}

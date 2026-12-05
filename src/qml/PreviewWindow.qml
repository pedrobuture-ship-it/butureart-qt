import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import ButureArt

// Janela de prévia: a animação em loop (com as camadas marcadas para "reprodução"), enquanto você desenha na outra.
Window {
    id: pw
    property var c: ui.c
    readonly property var ed: editor
    title: editor.hasDoc ? qsTr("Prévia · %1").arg(editor.animName) : qsTr("Prévia")
    width: 380; height: 460; minimumWidth: 240; minimumHeight: 260
    color: c.bgPanel

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        AnimPreview {
            id: pv
            Layout.fillWidth: true; Layout.fillHeight: true
            editor: pw.ed
            visible: editor.hasDoc
        }
        Text {
            visible: !editor.hasDoc
            Layout.fillWidth: true; Layout.fillHeight: true
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
            text: qsTr("Abra uma animação para ver a prévia."); color: c.textDim; font.pixelSize: 13
        }
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: c.border }
        RowLayout {
            Layout.fillWidth: true; Layout.margins: 8; spacing: 6
            Btn { icon: pv.playing && !pv.followEditor ? "Pause" : "Play"; iconSize: 15; enabled: !pv.followEditor
                  tip: qsTr("Tocar/pausar"); onClicked: pv.playing = !pv.playing }
            Seg {
                model: [ { id: "0.5", label: "½×" }, { id: "1", label: "1×" }, { id: "2", label: "2×" } ]
                current: String(pv.speed); onPicked: (id) => pv.speed = Number(id)
            }
            Seg {
                model: [ { id: "checker", label: qsTr("Xadrez") }, { id: "dark", label: qsTr("Escuro") }, { id: "light", label: qsTr("Claro") } ]
                current: pv.background; onPicked: (id) => pv.background = id
            }
            Item { Layout.fillWidth: true }
            Text { text: editor.hasDoc ? (pv.frame + 1) + " / " + editor.frameCount : ""; color: c.textDim; font.pixelSize: 12 }
        }
        RowLayout {
            Layout.fillWidth: true; Layout.leftMargin: 10; Layout.bottomMargin: 8
            Check { checked: pv.followEditor; text: qsTr("Mostrar o quadro que estou editando"); onToggled: (v) => pv.followEditor = v }
        }
    }
}

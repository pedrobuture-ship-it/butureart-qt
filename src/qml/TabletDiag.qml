import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Ajustes da mesa: quadro de teste ao vivo da caneta (pressão, taxa, níveis, botões) e o mapeamento dos botões laterais.
Sheet {
    id: sheet
    title: qsTr("Ajustes da mesa")
    okText: qsTr("Fechar"); showCancel: false
    width: 520
    readonly property var pen: editor.pen
    function btnNames(b) {
        const n = []
        if (b & 1) n.push(qsTr("ponta"))
        if (b & 4) n.push(qsTr("botão 1 (meio)"))
        if (b & 2) n.push(qsTr("botão 2 (direito)"))
        return n.length ? n.join(" + ") : "—"
    }
    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: c.textDim; font.pixelSize: 13
           text: qsTr("Passe a caneta sobre a janela e encoste a ponta. A pressão vem direto do protocolo da mesa do Wayland, sem passar pelo navegador.") }
    // gráfico de pressão
    Rectangle {
        Layout.fillWidth: true; Layout.preferredHeight: 90; radius: 8; color: c.bgInput; border.color: c.border; clip: true
        Canvas {
            id: graph
            anchors.fill: parent
            property var trail: sheet.pen.trail
            onTrailChanged: requestPaint()
            onPaint: {
                const g = getContext("2d"); g.reset()
                g.strokeStyle = c.accent; g.lineWidth = 1.6; g.beginPath()
                const t = trail, n = t.length
                for (let i = 0; i < n; ++i) { const x = i * width / 119, y = height - 4 - t[i] * (height - 8); i ? g.lineTo(x, y) : g.moveTo(x, y) }
                g.stroke()
            }
        }
    }
    GridLayout {
        Layout.fillWidth: true; columns: 2; columnSpacing: 16; rowSpacing: 4
        Text { text: qsTr("Dispositivo"); color: c.textDim; font.pixelSize: 12 }
        Text { text: sheet.pen.device || "—"; color: c.text; font.pixelSize: 13; elide: Text.ElideRight; Layout.fillWidth: true }
        Text { text: qsTr("Pressão"); color: c.textDim; font.pixelSize: 12 }
        RowLayout { Layout.fillWidth: true
            Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 8; radius: 4; color: c.bgActive
                        Rectangle { width: parent.width * sheet.pen.pressure; height: 8; radius: 4; color: c.accent } }
            Text { text: sheet.pen.pressure.toFixed(3); color: c.text; font.pixelSize: 12; Layout.preferredWidth: 40 } }
        Text { text: qsTr("Níveis neste traço"); color: c.textDim; font.pixelSize: 12 }
        Text { text: sheet.pen.levels + (sheet.pen.levels > 40 ? "  ✓ " + qsTr("pressão analógica") : sheet.pen.levels > 0 ? "  (" + qsTr("faça um traço lento") + ")" : ""); color: sheet.pen.levels > 40 ? c.ok : c.text; font.pixelSize: 13 }
        Text { text: qsTr("Amostras por segundo"); color: c.textDim; font.pixelSize: 12 }
        Text { text: Math.round(sheet.pen.rate); color: c.text; font.pixelSize: 13 }
        Text { text: qsTr("Botões apertados"); color: c.textDim; font.pixelSize: 12 }
        Text { text: sheet.btnNames(sheet.pen.buttons); color: c.text; font.pixelSize: 13 }
        Text { text: qsTr("Ponta de trás"); color: c.textDim; font.pixelSize: 12 }
        Text { text: sheet.pen.eraserEnd ? qsTr("borracha") : "—"; color: c.text; font.pixelSize: 13 }
    }
    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: c.border }
    Text { text: qsTr("Botões laterais"); color: c.textDim; font.pixelSize: 12 }
    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: c.text; font.pixelSize: 13
           text: qsTr("Botão 1: mover a tela (arraste com ele apertado).  Botão 2: borracha enquanto apertado.  Espaço + arrastar também move; roda do mouse dá zoom.") }
}

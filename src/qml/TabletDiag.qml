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
    GridLayout {
        Layout.fillWidth: true; columns: 2; columnSpacing: 16; rowSpacing: 6
        readonly property var acts: [ { id: "pan", label: qsTr("Mover a tela") }, { id: "erase", label: qsTr("Borracha") }, { id: "rotate", label: qsTr("Girar a tela") },
                                      { id: "picker", label: qsTr("Conta-gotas") }, { id: "undo", label: qsTr("Desfazer") }, { id: "none", label: qsTr("Nada") } ]
        Text { text: qsTr("Botão 1"); color: c.textDim; font.pixelSize: 12 }
        Seg { model: parent.acts; current: editor.penConfig.middle; onPicked: (id) => editor.penConfig.middle = id }
        Text { text: qsTr("Botão 2"); color: c.textDim; font.pixelSize: 12 }
        Seg { model: parent.acts; current: editor.penConfig.right; onPicked: (id) => editor.penConfig.right = id }
    }
    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: c.textDim; font.pixelSize: 12
           text: qsTr("Espaço + arrastar também move a tela, R + arrastar gira, e a roda do mouse dá zoom.") }
    Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: c.border }
    Text { text: qsTr("Curva de pressão"); color: c.textDim; font.pixelSize: 12 }
    RowLayout {
        Layout.fillWidth: true; spacing: 14
        // arraste os dois pontos; a bolinha mostra a pressão da caneta agora
        Rectangle {
            id: curveBox
            Layout.preferredWidth: 150; Layout.preferredHeight: 150; radius: 8; color: c.bgInput; border.color: c.border
            readonly property var cv: editor.penConfig.curve
            function px(v) { return 10 + v * (width - 20) }
            function py(v) { return height - 10 - v * (height - 20) }
            Canvas {
                id: curveCv
                anchors.fill: parent
                property var cv: curveBox.cv
                property real minP: editor.penConfig.minPressure
                onCvChanged: requestPaint()
                onMinPChanged: requestPaint()
                onPaint: {
                    const g = getContext("2d"); g.reset()
                    g.strokeStyle = c.border; g.lineWidth = 1
                    g.beginPath(); g.moveTo(curveBox.px(0), curveBox.py(0)); g.lineTo(curveBox.px(1), curveBox.py(1)); g.stroke()
                    g.strokeStyle = c.textFaint
                    g.beginPath(); g.moveTo(curveBox.px(0), curveBox.py(0)); g.lineTo(curveBox.px(cv[0]), curveBox.py(cv[1])); g.moveTo(curveBox.px(1), curveBox.py(1)); g.lineTo(curveBox.px(cv[2]), curveBox.py(cv[3])); g.stroke()
                    g.strokeStyle = c.accent; g.lineWidth = 2; g.beginPath()
                    for (let i = 0; i <= 64; ++i) { const p = i / 64; const x = curveBox.px(p), y = curveBox.py(editor.penConfig.preview(p)); i ? g.lineTo(x, y) : g.moveTo(x, y) }
                    g.stroke()
                }
            }
            Repeater {
                model: 2
                delegate: Rectangle {
                    required property int index
                    width: 14; height: 14; radius: 7; color: c.accent; border.color: "white"; border.width: 2
                    x: curveBox.px(curveBox.cv[index * 2]) - 7; y: curveBox.py(curveBox.cv[index * 2 + 1]) - 7
                    MouseArea {
                        anchors.fill: parent; anchors.margins: -6; preventStealing: true
                        onPositionChanged: (m) => {
                            if (!pressed) return
                            const p = mapToItem(curveBox, m.x, m.y)
                            const nx = Math.max(0, Math.min(1, (p.x - 10) / (curveBox.width - 20)))
                            const ny = Math.max(0, Math.min(1, 1 - (p.y - 10) / (curveBox.height - 20)))
                            const v = curveBox.cv.slice(); v[index * 2] = nx; v[index * 2 + 1] = ny
                            editor.penConfig.curve = v
                        }
                    }
                }
            }
            // a pressão atual passando pela curva
            Rectangle {
                visible: sheet.pen.tipDown
                width: 8; height: 8; radius: 4; color: c.warn
                x: curveBox.px(sheet.pen.pressure) - 4; y: curveBox.py(editor.penConfig.preview(sheet.pen.pressure)) - 4
            }
        }
        ColumnLayout {
            Layout.fillWidth: true; spacing: 6
            Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: c.textDim; font.pixelSize: 12
                   text: qsTr("Para cima: a linha engrossa com menos força. Para baixo: precisa apertar mais.") }
            RowLayout { Layout.fillWidth: true
                Text { text: qsTr("Toque leve ignorado"); color: c.textDim; font.pixelSize: 12 }
                Slide { Layout.fillWidth: true; from: 0; to: 0.4; value: editor.penConfig.minPressure; onMoved: (v) => editor.penConfig.minPressure = v } }
            Btn { text: qsTr("Restaurar"); bordered: true; onClicked: editor.penConfig.reset() }
        }
    }
}

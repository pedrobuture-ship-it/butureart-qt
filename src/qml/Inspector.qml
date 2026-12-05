import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Inspector (direita): ferramenta (pincel e cor), camadas e propriedades.
Rectangle {
    id: root
    objectName: "inspector"
    property var c: ui.c
    property var app: Window.window
    property string pane: "tool"
    color: c.bgPanel
    Rectangle { anchors { left: parent.left; top: parent.top; bottom: parent.bottom } width: 1; color: c.border }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        Rectangle {
            Layout.fillWidth: true; Layout.preferredHeight: 36; color: c.bgPanel
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: c.border }
            RowLayout {
                anchors { fill: parent; margins: 4 }
                spacing: 2
                Repeater {
                    model: [ { id: "tool", icon: "Pencil", tip: qsTr("Ferramenta") }, { id: "layers", icon: "Layers", tip: qsTr("Camadas") }, { id: "props", icon: "SlidersHorizontal", tip: qsTr("Propriedades") } ]
                    delegate: Btn { required property var modelData; Layout.fillWidth: true; icon: modelData.icon; tip: modelData.tip; dim: root.pane !== modelData.id; on: root.pane === modelData.id
                                    onClicked: root.pane = modelData.id }
                }
            }
        }
        Flickable {
            Layout.fillWidth: true; Layout.fillHeight: true
            contentWidth: width
            contentHeight: stack.implicitHeight + 16
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ScrollBar { }
            Item {
                id: stack
                width: parent.width
                implicitHeight: root.pane === "tool" ? toolPane.implicitHeight : root.pane === "layers" ? layersPane.implicitHeight : propsPane.implicitHeight

                // ───── ferramenta ─────
                ColumnLayout {
                    id: toolPane
                    visible: root.pane === "tool"
                    width: parent.width; spacing: 4
                    SectionHeader { text: qsTr("Pincel"); Layout.fillWidth: true }
                    GridLayout {
                        Layout.fillWidth: true; Layout.leftMargin: 12; Layout.rightMargin: 12
                        columns: 4; columnSpacing: 6; rowSpacing: 6
                        Repeater {
                            model: [ { id: "pencil", name: qsTr("Lápis"), icon: "PenLine" }, { id: "ink", name: qsTr("Nanquim"), icon: "Brush" },
                                     { id: "paint", name: qsTr("Pincel"), icon: "Brush" }, { id: "eraser", name: qsTr("Borracha"), icon: "Eraser" } ]
                            delegate: Rectangle {
                                id: tile
                                required property var modelData
                                readonly property bool on: modelData.id === "eraser" ? editor.tool === "eraser" : (editor.tool === "brush" && editor.brushId === modelData.id)
                                Layout.fillWidth: true; Layout.preferredHeight: 54; radius: 8
                                color: on ? c.accentSoft : c.bgInput; border.color: on ? c.accent : c.border
                                Column {
                                    anchors.centerIn: parent; spacing: 3
                                    Icon { anchors.horizontalCenter: parent.horizontalCenter; name: modelData.icon; size: 20; color: tile.on ? c.accent : c.textDim
                                           strokeWidth: modelData.id === "paint" ? 2.6 : 2 }
                                    Text { anchors.horizontalCenter: parent.horizontalCenter; text: modelData.name; font.pixelSize: 11; color: c.text }
                                }
                                MouseArea { anchors.fill: parent; onClicked: { if (modelData.id === "eraser") editor.tool = "eraser"; else { editor.brushId = modelData.id; editor.tool = "brush" } } }
                            }
                        }
                    }
                    FieldRow { label: qsTr("Tamanho")
                        Slide { Layout.fillWidth: true; from: 1; to: 200; value: editor.brushSize; onMoved: (v) => editor.brushSize = Math.round(v) }
                        Text { text: Math.round(editor.brushSize) + " px"; color: c.textDim; font.pixelSize: 12; Layout.preferredWidth: 42; horizontalAlignment: Text.AlignRight } }
                    FieldRow { label: qsTr("Pressão")
                        Slide { Layout.fillWidth: true; from: 0.4; to: 2.2; value: editor.gamma; onMoved: (v) => editor.gamma = v }
                        Text { text: editor.gamma < 0.95 ? qsTr("macia") : editor.gamma > 1.15 ? qsTr("dura") : qsTr("normal"); color: c.textDim; font.pixelSize: 12; Layout.preferredWidth: 42; horizontalAlignment: Text.AlignRight } }
                    FieldRow { visible: editor.tool === "brush" || editor.tool === "eraser"; label: qsTr("Suavizar")
                        Seg { model: [ { id: "none", label: qsTr("Não") }, { id: "basic", label: qsTr("Curva") }, { id: "weighted", label: qsTr("Peso") }, { id: "stabilizer", label: qsTr("Estab.") } ]
                              current: editor.smoothMode; onPicked: (id) => editor.smoothMode = id } }
                    FieldRow { visible: (editor.tool === "brush" || editor.tool === "eraser") && (editor.smoothMode === "weighted" || editor.smoothMode === "stabilizer"); label: qsTr("Alcance")
                        Slide { Layout.fillWidth: true; from: 3; to: 150; value: editor.smoothDistance; onMoved: (v) => editor.smoothDistance = Math.round(v) }
                        Text { text: Math.round(editor.smoothDistance); color: c.textDim; font.pixelSize: 12; Layout.preferredWidth: 42; horizontalAlignment: Text.AlignRight } }
                    SectionHeader { visible: editor.tool === "select"; text: qsTr("Seleção"); Layout.fillWidth: true }
                    Text { visible: editor.tool === "select" && !editor.selecting; Layout.fillWidth: true; Layout.leftMargin: 12; Layout.rightMargin: 12; wrapMode: Text.WordWrap
                           text: qsTr("Arraste um retângulo sobre o desenho (Ctrl+A seleciona tudo da camada). Ctrl+V cola uma foto ou print neste quadro. Depois mova, escale pelos cantos, gire ou espelhe."); color: c.textFaint; font.pixelSize: 12 }
                    FieldRow { visible: editor.tool === "select" && editor.selecting; stacked: true; label: qsTr("Transformar")
                        RowLayout { Layout.fillWidth: true; spacing: 4
                            Btn { icon: "RotateCcw"; bordered: true; tip: qsTr("Girar 15° para a esquerda"); onClicked: editor.rotateSelection(-15) }
                            Btn { icon: "RotateCw"; bordered: true; tip: qsTr("Girar 15° para a direita"); onClicked: editor.rotateSelection(15) }
                            Btn { icon: "FlipHorizontal2"; bordered: true; tip: qsTr("Espelhar na horizontal"); onClicked: editor.flipSelection(true) }
                            Btn { icon: "FlipVertical2"; bordered: true; tip: qsTr("Espelhar na vertical"); onClicked: editor.flipSelection(false) }
                            Btn { icon: "Minus"; bordered: true; tip: qsTr("Diminuir 10%"); onClicked: editor.scaleSelection(0.9) }
                            Btn { icon: "Plus"; bordered: true; tip: qsTr("Aumentar 10%"); onClicked: editor.scaleSelection(1.1) }
                        } }
                    FieldRow { visible: editor.tool === "select" && editor.selecting; label: qsTr("Proporção")
                        Check { checked: editor.selUniform; text: qsTr("manter ao escalar"); onToggled: (v) => editor.selUniform = v } }
                    FieldRow { visible: editor.tool === "select" && editor.selecting; stacked: true; label: ""
                        RowLayout { Layout.fillWidth: true; spacing: 6
                            Btn { text: qsTr("Aplicar"); primary: true; onClicked: editor.commitSelection() }
                            Btn { text: qsTr("Cancelar"); bordered: true; onClicked: editor.cancelSelection() }
                            Btn { text: qsTr("Apagar"); bordered: true; onClicked: editor.deleteSelection() } } }
                    FieldRow { visible: editor.tool === "fill"; label: qsTr("Quadros")
                        Check { checked: editor.fillAll; text: qsTr("pintar em todos os quadros"); onToggled: (v) => editor.fillAll = v } }
                    FieldRow { visible: editor.tool === "fill"; label: qsTr("Fechar falhas")
                        Slide { Layout.fillWidth: true; from: 0; to: 12; step: 1; value: editor.fillGap; onMoved: (v) => editor.fillGap = v }
                        Text { text: editor.fillGap + " px"; color: c.textDim; font.pixelSize: 12; Layout.preferredWidth: 42; horizontalAlignment: Text.AlignRight } }
                    Rectangle { Layout.fillWidth: true; Layout.topMargin: 6; Layout.bottomMargin: 2; Layout.preferredHeight: 1; color: c.border }
                    SectionHeader { text: qsTr("Cor"); Layout.fillWidth: true }
                    ColorPicker {
                        Layout.fillWidth: true; Layout.leftMargin: 12; Layout.rightMargin: 12
                        value: editor.color; swatches: editor.swatches
                        onPicked: (col) => editor.color = col
                        onSwatchAdded: (col) => editor.addSwatch(col)
                    }
                }

                // ───── camadas ─────
                LayersPane {
                    id: layersPane
                    visible: root.pane === "layers"
                    width: parent.width
                }

                // ───── propriedades ─────
                ColumnLayout {
                    id: propsPane
                    visible: root.pane === "props"
                    width: parent.width; spacing: 4
                    SectionHeader { text: qsTr("Animação"); Layout.fillWidth: true }
                    FieldRow { label: qsTr("Nome"); Pill { Layout.fillWidth: true; text: editor.animName; onAccepted: app.renameCurrentAnim(text) } }
                    FieldRow { label: qsTr("FPS"); Pill { Layout.preferredWidth: 60; text: String(editor.fps); onAccepted: editor.fps = parseInt(text) || editor.fps } }
                    FieldRow { stacked: true; label: qsTr("Repetição")
                        Seg { model: [ { id: "loop", label: qsTr("Repetir") }, { id: "pingpong", label: qsTr("Vai e volta") }, { id: "once", label: qsTr("Uma vez") } ]
                              current: editor.loopMode; onPicked: (id) => editor.loopMode = id } }
                    Rectangle { Layout.fillWidth: true; Layout.topMargin: 6; Layout.preferredHeight: 1; color: c.border }
                    SectionHeader { text: qsTr("Quadro %1").arg(editor.frame + 1); Layout.fillWidth: true }
                    FieldRow { label: qsTr("Duração")
                        Pill { Layout.preferredWidth: 50; text: String(editor.curHold); onAccepted: editor.setHold(editor.frame, parseInt(text) || 1) }
                        Text { text: qsTr("ticks de 1/fps"); color: c.textDim; font.pixelSize: 12 } }
                    FieldRow { label: qsTr("Pivô")
                        Text { text: editor.curHasPivot ? Math.round(editor.curPivot.x) + ", " + Math.round(editor.curPivot.y) : qsTr("do personagem")
                               color: c.textDim; font.pixelSize: 12; Layout.fillWidth: true }
                        Btn { text: qsTr("Limpar"); small: true; bordered: true; enabled: editor.curHasPivot; onClicked: editor.setFramePivot(editor.frame, 0, 0, false) } }
                    Rectangle { Layout.fillWidth: true; Layout.topMargin: 6; Layout.preferredHeight: 1; color: c.border }
                    SectionHeader { text: qsTr("Papel vegetal"); Layout.fillWidth: true }
                    FieldRow { label: qsTr("Anteriores"); Seg { model: [0,1,2,3,4].map(n => ({ id: String(n), label: String(n) })); current: String(editor.onionBefore); onPicked: (id) => editor.onionBefore = parseInt(id) } }
                    FieldRow { label: qsTr("Próximos"); Seg { model: [0,1,2,3,4].map(n => ({ id: String(n), label: String(n) })); current: String(editor.onionAfter); onPicked: (id) => editor.onionAfter = parseInt(id) } }
                    Rectangle { Layout.fillWidth: true; Layout.topMargin: 6; Layout.preferredHeight: 1; color: c.border }
                    SectionHeader {
                        text: qsTr("Caixas do quadro"); Layout.fillWidth: true
                        Btn { icon: "Copy"; small: true; dim: true; tip: qsTr("Copiar as caixas para todos os quadros"); enabled: editor.boxes.length > 0; onClicked: editor.copyBoxesToAllFrames() }
                    }
                    FieldRow { stacked: true; label: qsTr("Nova caixa (ferramenta X)")
                        Seg { model: [ { id: "hit", label: qsTr("Ataque") }, { id: "hurt", label: qsTr("Dano") }, { id: "attach", label: qsTr("Encaixe") }, { id: "event", label: qsTr("Evento") } ]
                              current: editor.boxKind; onPicked: (id) => { editor.boxKind = id; editor.tool = "box" } } }
                    Repeater {
                        model: editor.boxes
                        delegate: Rectangle {
                            id: bx
                            required property var modelData
                            Layout.fillWidth: true; Layout.leftMargin: 8; Layout.rightMargin: 8; Layout.preferredHeight: 28; radius: 6
                            color: editor.selectedBox === modelData.index ? c.accentSoft : "transparent"
                            MouseArea { anchors.fill: parent; onClicked: { editor.selectedBox = modelData.index; editor.tool = "box" } }
                            RowLayout {
                                anchors { fill: parent; leftMargin: 6; rightMargin: 4 }
                                spacing: 6
                                Rectangle { Layout.preferredWidth: 10; Layout.preferredHeight: 10; radius: modelData.point ? 5 : 2
                                            color: modelData.kind === "hit" ? "#ff453a" : modelData.kind === "hurt" ? "#30d158" : modelData.kind === "attach" ? "#0a84ff" : "#ffd60a" }
                                Pill { Layout.fillWidth: true; text: modelData.name; onAccepted: editor.renameBox(modelData.index, text) }
                                Text { text: modelData.point ? modelData.x + "," + modelData.y : modelData.w + "×" + modelData.h; color: c.textDim; font.pixelSize: 11 }
                                Btn { icon: "X"; small: true; dim: true; tip: qsTr("Apagar caixa"); onClicked: editor.removeBox(modelData.index) }
                            }
                        }
                    }
                    Text { visible: editor.boxes.length === 0; Layout.fillWidth: true; Layout.leftMargin: 12; Layout.rightMargin: 12; wrapMode: Text.WordWrap
                           text: qsTr("Sem caixas neste quadro. Escolha a ferramenta Caixas (X) e arraste no desenho."); color: c.textFaint; font.pixelSize: 12 }
                    Rectangle { Layout.fillWidth: true; Layout.topMargin: 6; Layout.preferredHeight: 1; color: c.border }
                    SectionHeader {
                        text: qsTr("Referências"); Layout.fillWidth: true
                        Btn { icon: "Image"; small: true; dim: true; tip: qsTr("Colar imagem da área de transferência (Ctrl+V)"); onClicked: if (project.pasteReference(editor.docWidth || 1024, editor.docHeight || 1024)) editor.tool = "ref" }
                        Btn { icon: "Plus"; small: true; dim: true; tip: qsTr("Importar imagem de referência"); onClicked: app.pickFiles(qsTr("Importar referência"), app.imageFilters, true, false, (p) => app.importReferences(p)) }
                    }
                    Text { visible: project.references.length === 0; Layout.fillWidth: true; Layout.leftMargin: 12; Layout.rightMargin: 12; wrapMode: Text.WordWrap
                           text: qsTr("Guias que ficam atrás do desenho em todos os quadros e não entram na exportação: importe pelo + (ou pelo botão de colar) e use a ferramenta Referências (F) para mover e puxar os cantos. Para colocar uma foto DENTRO do quadro, use Ctrl+V ou arraste o arquivo para a tela."); color: c.textFaint; font.pixelSize: 12 }
                    Repeater {
                        model: project.references
                        delegate: ColumnLayout {
                            id: rf
                            required property var modelData
                            Layout.fillWidth: true; spacing: 3
                            RowLayout {
                                Layout.fillWidth: true; Layout.leftMargin: 8; Layout.rightMargin: 8
                                Rectangle { Layout.preferredWidth: 3; Layout.preferredHeight: 18; radius: 1; color: project.selectedRef === modelData.id ? c.warn : "transparent" }
                                Btn { icon: modelData.visible ? "Eye" : "EyeOff"; small: true; dim: true; opacity: modelData.visible ? 1 : 0.4; onClicked: project.updateReference(modelData.id, "visible", !modelData.visible) }
                                Text { Layout.fillWidth: true; text: modelData.name; color: c.text; font.pixelSize: 13; elide: Text.ElideRight
                                       MouseArea { anchors.fill: parent; onClicked: { project.selectedRef = modelData.id; editor.tool = "ref" } } }
                                Btn { icon: "Trash2"; small: true; dim: true; tip: qsTr("Remover referência"); onClicked: project.deleteReference(modelData.id) }
                            }
                            FieldRow { label: qsTr("Opacidade")
                                Slide { Layout.fillWidth: true; from: 0.05; to: 1; value: modelData.opacity; onMoved: (v) => project.updateReference(modelData.id, "opacity", v) }
                                Text { text: Math.round(modelData.opacity * 100) + "%"; color: c.textDim; font.pixelSize: 12; Layout.preferredWidth: 42; horizontalAlignment: Text.AlignRight } }
                            FieldRow { label: qsTr("Tamanho")
                                Slide { Layout.fillWidth: true; from: 0.05; to: 3; value: modelData.scale; onMoved: (v) => project.updateReference(modelData.id, "scale", v) }
                                Text { text: Math.round(modelData.scale * 100) + "%"; color: c.textDim; font.pixelSize: 12; Layout.preferredWidth: 42; horizontalAlignment: Text.AlignRight } }
                            FieldRow { label: qsTr("Posição")
                                Pill { Layout.preferredWidth: 56; text: String(modelData.x); onAccepted: project.updateReference(modelData.id, "x", parseInt(text) || 0) }
                                Pill { Layout.preferredWidth: 56; text: String(modelData.y); onAccepted: project.updateReference(modelData.id, "y", parseInt(text) || 0) } }
                            FieldRow { label: qsTr("Por cima")
                                Check { checked: modelData.above; text: qsTr("desenhar sobre o desenho"); onToggled: (v) => project.updateReference(modelData.id, "above", v) } }
                        }
                    }
                }
            }
        }
    }
    readonly property var curLayer: { const ls = editor.layers; for (const l of ls) if (l.id === editor.layerId) return l; return null }
}

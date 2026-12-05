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
                ColumnLayout {
                    id: layersPane
                    visible: root.pane === "layers"
                    width: parent.width; spacing: 0
                    SectionHeader {
                        text: qsTr("Camadas"); Layout.fillWidth: true
                        Btn { icon: "Plus"; small: true; dim: true; tip: qsTr("Nova camada"); onClicked: editor.addLayer() }
                        Btn { icon: "ArrowUp"; small: true; dim: true; tip: qsTr("Subir"); onClicked: editor.moveLayer(editor.layerId, 1) }
                        Btn { icon: "ArrowDown"; small: true; dim: true; tip: qsTr("Descer"); onClicked: editor.moveLayer(editor.layerId, -1) }
                        Btn { icon: "Trash2"; small: true; dim: true; tip: qsTr("Apagar camada"); enabled: editor.layers.length > 1; onClicked: app.confirmDeleteLayer() }
                    }
                    Repeater {
                        // de cima para baixo, como numa pilha
                        model: { const l = editor.layers.slice(); l.reverse(); return l }
                        delegate: Rectangle {
                            id: lr
                            required property var modelData
                            readonly property bool sel: modelData.id === editor.layerId
                            Layout.fillWidth: true; Layout.preferredHeight: 32
                            color: sel ? c.accentSoft : lrMa.containsMouse ? c.bgHover : "transparent"
                            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: c.border }
                            MouseArea { id: lrMa; anchors.fill: parent; hoverEnabled: true; onClicked: editor.layerId = modelData.id
                                        onDoubleClicked: app.renameLayer(modelData.id, modelData.name) }
                            RowLayout {
                                anchors { fill: parent; leftMargin: 6; rightMargin: 8 }
                                spacing: 4
                                Btn { icon: modelData.visible ? "Eye" : "EyeOff"; small: true; dim: true; opacity: modelData.visible ? 1 : 0.35
                                      onClicked: editor.setLayerProp(modelData.id, "visible", !modelData.visible) }
                                Text { Layout.fillWidth: true; text: modelData.name; color: c.text; font.pixelSize: 13; elide: Text.ElideRight }
                                Rectangle { visible: modelData.clip; Layout.preferredWidth: ct.implicitWidth + 8; Layout.preferredHeight: 14; radius: 3; color: c.bgActive
                                            Text { id: ct; anchors.centerIn: parent; text: qsTr("recorte"); font.pixelSize: 10; color: c.textDim } }
                                Rectangle { visible: !modelData.inFinal; Layout.preferredWidth: ft.implicitWidth + 8; Layout.preferredHeight: 14; radius: 3; color: c.bgActive
                                            Text { id: ft; anchors.centerIn: parent; text: qsTr("guia"); font.pixelSize: 10; color: c.textDim } }
                                Btn { icon: modelData.locked ? "Lock" : "Unlock"; small: true; dim: true; opacity: modelData.locked ? 1 : 0.35
                                      onClicked: editor.setLayerProp(modelData.id, "locked", !modelData.locked) }
                            }
                        }
                    }
                    Rectangle { Layout.fillWidth: true; Layout.topMargin: 10; Layout.preferredHeight: 1; color: c.border }
                    Item { Layout.preferredHeight: 6 }
                    FieldRow { label: qsTr("Opacidade")
                        Slide { Layout.fillWidth: true; from: 0; to: 1; value: root.curLayer ? root.curLayer.opacity : 1; onMoved: (v) => editor.setLayerProp(editor.layerId, "opacity", v) }
                        Text { text: Math.round((root.curLayer ? root.curLayer.opacity : 1) * 100) + "%"; color: c.textDim; font.pixelSize: 12; Layout.preferredWidth: 42; horizontalAlignment: Text.AlignRight } }
                    FieldRow { label: qsTr("Mistura")
                        Seg { model: [ { id: "normal", label: qsTr("Normal") }, { id: "multiply", label: qsTr("Multip.") }, { id: "screen", label: qsTr("Tela") }, { id: "overlay", label: qsTr("Sobrep.") } ]
                              current: root.curLayer ? root.curLayer.blend : "normal"; onPicked: (id) => editor.setLayerProp(editor.layerId, "blend", id) } }
                    FieldRow { label: qsTr("Recortar")
                        Check { checked: root.curLayer ? root.curLayer.clip : false; text: qsTr("pela camada de baixo"); onToggled: (v) => editor.setLayerProp(editor.layerId, "clip", v) } }
                    FieldRow { label: qsTr("Exportar")
                        Check { checked: root.curLayer ? root.curLayer.inFinal : true; text: qsTr("entra no PNG final"); onToggled: (v) => editor.setLayerProp(editor.layerId, "inFinal", v) } }
                    FieldRow { label: qsTr("Balde")
                        Check { checked: root.curLayer ? root.curLayer.fillRef : false; text: qsTr("é parede do balde"); onToggled: (v) => editor.setLayerProp(editor.layerId, "fillRef", v) } }
                }

                // ───── propriedades ─────
                ColumnLayout {
                    id: propsPane
                    visible: root.pane === "props"
                    width: parent.width; spacing: 4
                    SectionHeader { text: qsTr("Animação"); Layout.fillWidth: true }
                    FieldRow { label: qsTr("Nome"); Pill { Layout.fillWidth: true; text: editor.animName; onAccepted: app.renameCurrentAnim(text) } }
                    FieldRow { label: qsTr("FPS"); Pill { Layout.preferredWidth: 60; text: String(editor.fps); onAccepted: editor.fps = parseInt(text) || editor.fps } }
                    FieldRow { label: qsTr("Repetição")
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
                }
            }
        }
    }
    readonly property var curLayer: { const ls = editor.layers; for (const l of ls) if (l.id === editor.layerId) return l; return null }
}

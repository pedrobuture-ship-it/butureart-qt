import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ButureArt

// Editor (centro): abas de documento, barra de caminho (jump bar), canvas com barra de ferramentas e HUD de zoom.
Rectangle {
    id: root
    property var c: ui.c
    property var app: Window.window
    property alias canvas: canvas
    // dentro do PaintCanvas, `editor` é a propriedade dele
    readonly property var ed: editor
    color: c.bgEditor

    readonly property var tools: [
        { id: "brush", label: qsTr("Pincel"), key: "B", icon: "Brush" },
        { id: "eraser", label: qsTr("Borracha"), key: "E", icon: "Eraser" },
        { id: "fill", label: qsTr("Balde de tinta"), key: "G", icon: "PaintBucket" },
        { id: "picker", label: qsTr("Conta-gotas"), key: "I", icon: "Pipette" },
        { id: "hand", label: qsTr("Mão (mover tela)"), key: "H", icon: "Hand", group: true },
        { id: "pivot", label: qsTr("Pivô do quadro"), key: "P", icon: "Crosshair" },
        { id: "ref", label: qsTr("Referências (mover e redimensionar imagens)"), key: "F", icon: "Image" },
        { id: "select", label: qsTr("Selecionar e transformar"), key: "S", icon: "BoxSelect" },
        { id: "box", label: qsTr("Caixas (ataque, dano, encaixe, evento)"), key: "X", icon: "Boxes" }
    ]

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        // abas
        Rectangle {
            Layout.fillWidth: true; Layout.preferredHeight: 30; color: c.bgToolbar
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: c.border }
            Row {
                anchors.fill: parent
                Repeater {
                    model: editor.tabs
                    delegate: Rectangle {
                        required property var modelData
                        required property int index
                        readonly property bool active: index === editor.tabIndex
                        height: 30; width: Math.min(230, tl.implicitWidth + 44)
                        color: active ? c.bgEditor : "transparent"
                        Rectangle { visible: parent.active; width: parent.width; height: 2; color: c.accent }
                        Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: c.border }
                        Text { id: tl; x: 10; anchors.verticalCenter: parent.verticalCenter; width: Math.min(implicitWidth, 170); text: modelData.title; elide: Text.ElideRight
                               color: parent.active ? c.text : c.textDim; font.pixelSize: 13 }
                        Btn { anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter } implicitHeight: 18; implicitWidth: 18
                              icon: "X"; iconSize: 12; dim: true; opacity: parent.active || hovered ? 0.9 : 0; onClicked: editor.closeTab(index) }
                        MouseArea { anchors.fill: parent; z: -1; onClicked: editor.activateTab(index); acceptedButtons: Qt.LeftButton | Qt.MiddleButton
                                    onPressed: (m) => { if (m.button === Qt.MiddleButton) editor.closeTab(index) } }
                    }
                }
            }
        }
        // jump bar
        Rectangle {
            Layout.fillWidth: true; Layout.preferredHeight: 26; color: c.bgEditor; clip: true
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: c.border }
            Row {
                visible: editor.tabIndex >= 0
                anchors { fill: parent; leftMargin: 8 }
                spacing: 2
                Repeater {
                    readonly property var tab: editor.tabIndex >= 0 ? editor.tabs[editor.tabIndex] : null
                    model: tab ? [project.name, qsTr("Personagens"), tab.charName, tab.title, qsTr("Quadro %1").arg(editor.frame + 1)] : []
                    delegate: Row {
                        required property string modelData
                        required property int index
                        spacing: 2
                        anchors.verticalCenter: parent.verticalCenter
                        Icon { visible: index > 0; name: "ChevronRight"; size: 11; color: c.textFaint; anchors.verticalCenter: parent.verticalCenter }
                        Rectangle {
                            width: seg.implicitWidth + 12; height: 20; radius: 4; color: segMa.containsMouse ? c.bgHover : "transparent"
                            Text { id: seg; anchors.centerIn: parent; text: modelData; font { pixelSize: 13; weight: index === 4 ? Font.Medium : Font.Normal }
                                   color: index === 4 ? c.text : c.textDim }
                            MouseArea { id: segMa; anchors.fill: parent; hoverEnabled: true
                                onClicked: { if (index === 3) app.openQuick(); else if (index === 4) app.showFrameMenu(parent) } }
                        }
                    }
                }
            }
        }
        // canvas
        Rectangle {
            id: wrap
            Layout.fillWidth: true; Layout.fillHeight: true; color: c.canvasBg; clip: true
            property int vt: 0
            Connections { target: canvas; function onViewChanged() { wrap.vt++ } }

            PaintCanvas {
                id: canvas
                objectName: "canvas"
                anchors.fill: parent
                editor: root.ed
                visible: root.ed.hasDoc
            }
            // contorno do pincel (só transform; o canvas não repinta ao pairar)
            Rectangle {
                objectName: "ring"
                visible: canvas.hovering && canvas.brushLike && editor.hasDoc
                width: canvas.ringRadius * 2; height: width; radius: width / 2
                x: canvas.hoverPos.x - width / 2; y: canvas.hoverPos.y - height / 2
                color: "transparent"; border.color: "#f2ffffff"; border.width: 1
                Rectangle { anchors.fill: parent; anchors.margins: -1; radius: width / 2; color: "transparent"; border.color: "#b3000000" }
            }
            // arrastar imagens do gerenciador de arquivos para cá importa como referência
            DropArea {
                anchors.fill: parent
                keys: ["text/uri-list"]
                onDropped: (drop) => {
                    const ok = drop.urls.map(String).filter(u => /\.(png|jpe?g|webp|bmp|gif)$/i.test(u))
                    if (ok.length && editor.pasteImageFile(ok[0])) { editor.tool = "select"; app.toast(qsTr("Imagem solta no quadro. Arraste para mover, puxe os cantos e Enter aplica.")) }
                    else if (!ok.length) app.toast(qsTr("Solte uma imagem (png, jpg, webp…)."))
                }
            }
            // referência selecionada: moldura e alças de redimensionar
            Item {
                id: refLayer
                readonly property var sel: { const l = project.references; for (const r of l) if (r.id === project.selectedRef) return r; return null }
                visible: editor.tool === "ref" && sel !== null
                width: editor.docWidth; height: editor.docHeight
                transform: Matrix4x4 { matrix: canvas.viewMatrix }
                readonly property real u: 1 / Math.max(0.05, canvas.zoom)
                Rectangle {
                    x: refLayer.sel ? refLayer.sel.x : 0; y: refLayer.sel ? refLayer.sel.y : 0
                    width: refLayer.sel ? refLayer.sel.w * refLayer.sel.scale : 0; height: refLayer.sel ? refLayer.sel.h * refLayer.sel.scale : 0
                    color: "transparent"; border.width: 2 * refLayer.u; border.color: c.warn
                    Repeater {
                        model: 4
                        delegate: Rectangle {
                            required property int index
                            x: (index === 1 || index === 2 ? parent.width : 0) - 6 * refLayer.u
                            y: (index >= 2 ? parent.height : 0) - 6 * refLayer.u
                            width: 12 * refLayer.u; height: width; color: "white"; border.color: c.warn; border.width: refLayer.u
                        }
                    }
                }
            }
            // seleção flutuante: moldura e alças seguem a transformação
            Item {
                id: selLayer
                visible: editor.selecting
                width: editor.docWidth; height: editor.docHeight
                transform: Matrix4x4 { matrix: canvas.viewMatrix }
                readonly property real u: 1 / Math.max(0.05, canvas.zoom)
                Item {
                    width: editor.selSize.width; height: editor.selSize.height
                    transform: Matrix4x4 { matrix: editor.selMatrix }
                    Rectangle { anchors.fill: parent; color: "transparent"; border.width: selLayer.u; border.color: c.accent }
                }
                Repeater {
                    model: [ Qt.point(0, 0), Qt.point(1, 0), Qt.point(1, 1), Qt.point(0, 1) ]
                    delegate: Rectangle {
                        required property var modelData
                        readonly property point at: editor.selMatrix.map(Qt.point(modelData.x * editor.selSize.width, modelData.y * editor.selSize.height))
                        x: at.x - 6 * selLayer.u; y: at.y - 6 * selLayer.u; width: 12 * selLayer.u; height: width
                        color: "white"; border.color: c.accent; border.width: selLayer.u
                    }
                }
            }
            // caixas do quadro (em coordenadas do desenho; a matriz da vista leva até a tela)
            Item {
                id: boxLayer
                visible: editor.hasDoc && (editor.boxes.length > 0 || editor.tool === "box" || canvas.boxPreview.width > 0)
                opacity: editor.tool === "box" ? 1 : 0.4
                width: editor.docWidth; height: editor.docHeight
                transform: Matrix4x4 { matrix: canvas.viewMatrix }
                readonly property real u: 1 / Math.max(0.05, canvas.zoom)
                function color(k) { return k === "hit" ? "#ff453a" : k === "hurt" ? "#30d158" : k === "attach" ? "#0a84ff" : "#ffd60a" }
                Repeater {
                    model: editor.boxes
                    delegate: Item {
                        required property var modelData
                        readonly property bool sel: editor.selectedBox === modelData.index && editor.tool === "box"
                        x: modelData.x; y: modelData.y
                        Rectangle {
                            visible: !modelData.point
                            width: modelData.w; height: modelData.h
                            color: Qt.alpha(boxLayer.color(modelData.kind), 0.16)
                            border.width: (sel ? 3 : 2) * boxLayer.u; border.color: boxLayer.color(modelData.kind)
                            Rectangle { visible: sel; x: parent.width - 6 * boxLayer.u; y: parent.height - 6 * boxLayer.u; width: 12 * boxLayer.u; height: width
                                        color: "white"; border.color: boxLayer.color(modelData.kind); border.width: boxLayer.u }
                        }
                        Item {
                            visible: modelData.point
                            Rectangle { x: -9 * boxLayer.u; y: -boxLayer.u; width: 18 * boxLayer.u; height: 2 * boxLayer.u; color: boxLayer.color(modelData.kind) }
                            Rectangle { x: -boxLayer.u; y: -9 * boxLayer.u; width: 2 * boxLayer.u; height: 18 * boxLayer.u; color: boxLayer.color(modelData.kind) }
                            Rectangle { x: -6 * boxLayer.u; y: -6 * boxLayer.u; width: 12 * boxLayer.u; height: width; radius: width / 2; color: "transparent"
                                        border.width: (sel ? 3 : 2) * boxLayer.u; border.color: boxLayer.color(modelData.kind) }
                        }
                        Text { x: 4 * boxLayer.u; y: -15 * boxLayer.u; text: modelData.name; color: boxLayer.color(modelData.kind); font.pixelSize: 11
                               scale: boxLayer.u; transformOrigin: Item.BottomLeft }
                    }
                }
                Rectangle {
                    visible: canvas.boxPreview.width > 0
                    x: canvas.boxPreview.x; y: canvas.boxPreview.y; width: canvas.boxPreview.width; height: canvas.boxPreview.height
                    color: Qt.alpha(editor.tool === "select" ? c.accent : boxLayer.color(editor.boxKind), 0.12); border.width: 2 * boxLayer.u
                    border.color: editor.tool === "select" ? c.accent : boxLayer.color(editor.boxKind)
                }
            }
            // cruz do pivô do quadro
            Item {
                visible: editor.hasDoc && editor.curHasPivot
                readonly property point p: { const dep = wrap.vt + canvas.zoom; return canvas.docToItem(editor.curPivot.x, editor.curPivot.y) }
                x: p.x; y: p.y
                Rectangle { x: -9; y: -0.5; width: 18; height: 1; color: c.warn }
                Rectangle { x: -0.5; y: -9; width: 1; height: 18; color: c.warn }
            }
            // barra de ferramentas flutuante
            Rectangle {
                visible: editor.hasDoc
                x: 10; y: 10; width: 38; height: toolCol.implicitHeight + 8; radius: 10
                color: Qt.alpha(c.bgToolbar, 0.92); border.color: c.border
                Column {
                    id: toolCol
                    anchors { top: parent.top; topMargin: 4; horizontalCenter: parent.horizontalCenter }
                    spacing: 2
                    Repeater {
                        model: root.tools
                        delegate: Column {
                            required property var modelData
                            spacing: 2
                            Rectangle { visible: !!modelData.group; width: 22; height: 1; color: c.border; anchors.horizontalCenter: parent.horizontalCenter }
                            Btn { icon: modelData.icon; iconSize: 17; implicitWidth: 30; implicitHeight: 30; on: editor.tool === modelData.id
                                  tip: modelData.label + "  (" + modelData.key + ")"; onClicked: editor.tool = modelData.id }
                        }
                    }
                }
            }
            // zoom
            Rectangle {
                visible: editor.hasDoc
                x: 10; anchors.bottom: parent.bottom; anchors.bottomMargin: 10
                width: hud.implicitWidth + 12; height: 30; radius: 8
                color: Qt.alpha(c.bgToolbar, 0.9); border.color: c.border
                Row {
                    id: hud
                    anchors.centerIn: parent
                    spacing: 4
                    Btn { icon: "ZoomOut"; small: true; tip: qsTr("Menos zoom"); onClicked: canvas.zoom = canvas.zoom / 1.25 }
                    Text { width: 46; height: 22; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter
                           text: Math.round(canvas.zoom * 100) + "%"; color: c.textDim; font.pixelSize: 12 }
                    Btn { icon: "ZoomIn"; small: true; tip: qsTr("Mais zoom"); onClicked: canvas.zoom = canvas.zoom * 1.25 }
                    Btn { icon: "Maximize2"; small: true; tip: qsTr("Ajustar à janela (Home)"); onClicked: canvas.fitView() }
                    Btn { icon: "RotateCcw"; small: true; tip: qsTr("Zerar a rotação (R + arrastar gira a tela)"); onClicked: canvas.viewRotation = 0 }
                    Btn { icon: "FlipHorizontal2"; small: true; on: canvas.mirrored; tip: qsTr("Espelhar a vista (M)"); onClicked: canvas.mirrored = !canvas.mirrored }
                }
            }
            // vazio
            Column {
                visible: !editor.hasDoc
                anchors.centerIn: parent
                spacing: 8
                Icon { anchors.horizontalCenter: parent.horizontalCenter; name: "Clapperboard"; size: 34; color: c.textFaint; strokeWidth: 1.5 }
                Text { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Nenhuma animação aberta"); color: c.text; font { pixelSize: 15; weight: Font.Medium } }
                Text { anchors.horizontalCenter: parent.horizontalCenter; text: qsTr("Escolha uma animação no navegador ou use Ctrl+Shift+O."); color: c.textDim; font.pixelSize: 13 }
            }
        }
    }
}

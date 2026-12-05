import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Linha do tempo (embaixo): controles de reprodução, fps, repetição, papel vegetal e a tira de quadros.
Rectangle {
    id: root
    property var c: ui.c
    property var app: Window.window
    color: c.bgPanel
    Rectangle { anchors.top: parent.top; width: parent.width; height: 1; color: c.border }
    readonly property int thumbH: 74
    readonly property real aspect: editor.hasDoc ? editor.docWidth / editor.docHeight : 1
    readonly property int thumbW: Math.max(56, Math.round(thumbH * aspect))

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        Rectangle {
            Layout.fillWidth: true; Layout.preferredHeight: 36; color: "transparent"; clip: true
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: c.border }
            RowLayout {
                anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                spacing: 6
                Btn { icon: "SkipBack"; tip: qsTr("Primeiro quadro"); onClicked: editor.frame = 0 }
                Btn { icon: "ChevronsLeft"; tip: qsTr("Quadro anterior ( , )"); onClicked: editor.step(-1) }
                Btn { icon: editor.playing ? "Pause" : "Play"; on: editor.playing; tip: qsTr("Reproduzir / pausar (Ctrl+R)"); onClicked: editor.togglePlay() }
                Btn { icon: "ChevronsRight"; tip: qsTr("Próximo quadro ( . )"); onClicked: editor.step(1) }
                Btn { icon: "SkipForward"; tip: qsTr("Último quadro"); onClicked: editor.frame = editor.frameCount - 1 }
                Sep {}
                Text { text: "FPS"; color: c.textDim; font.pixelSize: 12 }
                Pill { Layout.preferredWidth: 46; text: String(editor.fps); inputMethodHints: Qt.ImhDigitsOnly
                       onAccepted: editor.fps = parseInt(text) || editor.fps }
                Seg {
                    model: [ { id: "loop", label: "↻" }, { id: "pingpong", label: "⇄" }, { id: "once", label: "1×" } ]
                    current: editor.loopMode; onPicked: (id) => editor.loopMode = id
                }
                Sep {}
                Btn { text: qsTr("Papel vegetal"); on: editor.onion; tip: qsTr("Papel vegetal (Alt+O)"); onClicked: editor.onion = !editor.onion }
                Text { text: editor.onionBefore + "◂ ▸" + editor.onionAfter; color: c.textDim; font.pixelSize: 12 }
                Item { Layout.fillWidth: true }
                Btn { icon: "FilePlus2"; text: qsTr("Quadro"); bordered: true; tip: qsTr("Novo quadro em branco (Enter)"); onClicked: editor.addFrame() }
                Btn { icon: "Copy"; text: qsTr("Duplicar"); bordered: true; tip: qsTr("Duplicar quadro atual (Ctrl+D)"); onClicked: editor.addFrame(-1, editor.frame) }
                Btn { icon: "Trash2"; bordered: true; danger: true; tip: qsTr("Apagar quadro (Ctrl+Del)"); onClicked: editor.deleteFrame(editor.frame) }
                Text { Layout.minimumWidth: 58; horizontalAlignment: Text.AlignRight; text: (editor.frame + 1) + " / " + editor.frameCount; color: c.textDim; font.pixelSize: 12 }
            }
        }
        ListView {
            id: strip
            objectName: "frameStrip"
            Layout.fillWidth: true; Layout.fillHeight: true
            orientation: ListView.Horizontal
            spacing: 6; leftMargin: 8; rightMargin: 8; topMargin: 8
            clip: true
            model: editor.frames
            ScrollBar.horizontal: ScrollBar { }
            currentIndex: editor.frame
            highlightFollowsCurrentItem: false
            // arrastar quadros: de onde sai e onde cai (-1 = nada em andamento)
            property int dragFrom: -1
            property int dropIndex: -1
            onCurrentIndexChanged: positionViewAtIndex(currentIndex, ListView.Contain)
            delegate: Rectangle {
                id: fr
                required property var modelData
                required property int index
                readonly property bool cur: index === editor.frame
                width: root.thumbW + 2; height: root.thumbH + 22
                radius: 7; color: c.bgInput; border.color: c.border; clip: true
                Item {
                    x: 1; y: 1; width: root.thumbW; height: root.thumbH
                    Rectangle { anchors.fill: parent; color: "#f2f2f4"; radius: 5 }
                    Image {
                        anchors.fill: parent
                        source: editor.thumbUrl(index) // muda com a revisão do quadro
                        sourceSize: Qt.size(root.thumbW * 2, root.thumbH * 2)
                        fillMode: Image.PreserveAspectFit
                        cache: false
                        asynchronous: true
                    }
                }
                Row {
                    y: root.thumbH + 3; x: 6; width: parent.width - 12
                    Text { text: index + 1; color: fr.cur ? c.accent : c.textDim; font { pixelSize: 11; weight: fr.cur ? Font.DemiBold : Font.Normal } }
                    Item { width: parent.width - 48 - (modelData.hold > 1 ? 24 : 0); height: 1 }
                    Text { visible: modelData.hold > 1; text: "×" + modelData.hold; color: c.textDim; font.pixelSize: 11 }
                }
                // olho: este quadro aparece (ou não) como papel vegetal nos outros quadros
                Item {
                    id: eye
                    x: parent.width - 24; y: root.thumbH + 1; width: 20; height: 18; z: 6
                    Icon { anchors.centerIn: parent; name: modelData.onion ? "Eye" : "EyeOff"; size: 14; color: modelData.onion ? c.textDim : c.textFaint }
                    MouseArea {
                        anchors.fill: parent; anchors.margins: -2; hoverEnabled: true
                        onClicked: editor.setFrameOnion(index, !modelData.onion)
                        ToolTip.visible: containsMouse; ToolTip.delay: 500
                        ToolTip.text: modelData.onion ? qsTr("Ocultar este quadro do papel vegetal dos outros") : qsTr("Mostrar este quadro no papel vegetal dos outros")
                    }
                }
                Rectangle { visible: modelData.hold > 1; anchors.bottom: parent.bottom; width: parent.width; height: 4; color: c.accent; opacity: 0.8 }
                Rectangle { visible: modelData.hasPivot; x: parent.width - 9; y: 3; width: 6; height: 6; radius: 3; color: c.warn }
                Rectangle { visible: editor.lightbox === index; anchors.fill: parent; radius: 7; color: "transparent"; border.color: c.accent; border.width: 2 }
                Rectangle { visible: fr.cur; anchors.fill: parent; radius: 7; color: "transparent"; border.color: c.accent; border.width: 2 }
                // marca de onde o quadro arrastado vai cair
                Rectangle { visible: strip.dropIndex === index && strip.dragFrom !== index; x: strip.dropIndex > strip.dragFrom ? parent.width - 3 : 0; width: 3; height: parent.height; color: c.accent; z: 5 }
                Rectangle { visible: strip.dragFrom === index; anchors.fill: parent; radius: 7; color: c.bgPanel; opacity: 0.55; z: 4 }
                MouseArea {
                    id: frMa
                    preventStealing: true   // o arrasto move o quadro, não a faixa
                    anchors.fill: parent; acceptedButtons: Qt.LeftButton | Qt.RightButton
                    property real pressX: 0
                    property bool dragged: false
                    onPressed: (m) => { pressX = m.x; dragged = false }
                    onPositionChanged: (m) => {
                        if (!pressed || !(m.buttons & Qt.LeftButton)) return
                        if (!dragged && Math.abs(m.x - pressX) < 10) return
                        dragged = true
                        strip.dragFrom = index
                        const p = frMa.mapToItem(strip.contentItem, m.x, strip.topMargin + 10)
                        const t = strip.indexAt(p.x, p.y)
                        strip.dropIndex = t >= 0 ? t : (p.x < 0 ? 0 : strip.count - 1)
                    }
                    onReleased: (m) => {
                        // o estado volta ao normal antes de mover: mover refaz os delegates
                        const to = strip.dropIndex, was = dragged
                        strip.dragFrom = -1; strip.dropIndex = -1
                        if (was && to >= 0 && to !== index) editor.moveFrame(index, to)
                    }
                    onCanceled: { strip.dragFrom = -1; strip.dropIndex = -1; dragged = false }
                    onClicked: (m) => {
                        if (dragged) { dragged = false; return }
                        if (m.button === Qt.RightButton) app.frameMenu(index, fr, m.x, m.y); else editor.frame = index
                    }
                    onDoubleClicked: editor.togglePlay()
                }
            }
            footer: Item {
                width: 52; height: root.thumbH + 22
                Rectangle {
                    x: 6; width: 44; height: parent.height; radius: 7; color: "transparent"; border.color: c.border
                    Icon { anchors.centerIn: parent; name: "FilePlus2"; size: 18; color: c.textDim }
                    MouseArea { anchors.fill: parent; onClicked: editor.addFrame(editor.frameCount) }
                }
            }
        }
    }
}

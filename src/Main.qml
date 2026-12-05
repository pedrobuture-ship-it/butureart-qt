import QtQuick
import QtQuick.Controls
import QtQuick.Controls.Material
import QtQuick.Layouts
import QtCore
import ButureArt

ApplicationWindow {
    id: win
    width: 1440
    height: 900
    minimumWidth: 900
    minimumHeight: 560
    visible: true
    title: project.isOpen ? project.name + " — ButureArt" : "ButureArt"
    color: ui.c.bgWindow

    Material.theme: ui.dark ? Material.Dark : Material.Light
    Material.accent: ui.c.accent
    Material.background: ui.c.bgWindow
    Material.foreground: ui.c.text

    readonly property var c: ui.c
    readonly property bool rightToLeft: Qt.application.layoutDirection === Qt.RightToLeft
    // digitando num campo de texto: os atalhos de uma tecla só ficam desligados
    readonly property bool typing: activeFocusItem !== null && activeFocusItem.cursorPosition !== undefined
    readonly property alias canvas: workspaceLoader.canvasRef
    font.family: "Inter"
    font.pixelSize: 13

    Settings {
        id: layoutCfg
        category: "layout"
        property bool navVisible: true
        property bool inspectorVisible: true
        property bool bottomVisible: true
        property int navW: 250
        property int inspW: 280
        property int bottomH: 190
    }

    // ───────── ajudantes usados pelos componentes ─────────
    function showMenu(item, items) { menuPop.openFor(item, items) }
    function menuAt(item, x, y, items) { const p = item.mapToItem(Overlay.overlay, x, y); menuPop.openAt(p.x, p.y, items) }
    function toast(text) { toastText.text = text; toastBox.opacity = 1; toastTimer.restart() }
    function openQuick() { if (project.isOpen) quickOpen.open() }
    function openTablet() { tabletDiag.open() }
    // Windows e macOS: os diálogos nativos vêm do QML (no Linux o seletor é o portal, em C++)
    Loader { active: picker.useQmlDialogs; source: "NativeDialogs.qml" }
    // seletor de arquivos do desktop (portal); o resultado vai para o callback de quem pediu
    property var pickCb: null
    function pickFiles(title, filters, multiple, folder, cb) { pickCb = cb; picker.pick(title, filters, multiple, folder) }
    Connections {
        target: picker
        function onPicked(paths) { const cb = win.pickCb; win.pickCb = null; if (cb && paths.length) cb(paths) }
        function onFailed(reason) { win.pickCb = null; win.toast(reason) }
    }
    readonly property var imageFilters: ({ "Imagens": "*.png *.jpg *.jpeg *.webp *.bmp *.gif" })
    function importReferences(paths) {
        let n = 0
        for (const p of paths) if (project.importReference(p, editor.docWidth || 1024, editor.docHeight || 1024)) ++n
        if (n) { editor.tool = "ref"; toast(qsTr("%1 referência(s) importada(s). Arraste para mover e puxe os cantos para redimensionar.").arg(n)) }
    }
    function openExport() { if (editor.hasDoc) exportSheet.show() }
    function togglePreview() { previewWin.visible = !previewWin.visible; if (previewWin.visible) previewWin.raise() }
    function ask(title, label, initial, okText, cb) {
        promptSheet.title = title; promptLabel.text = label; promptField.text = initial; promptSheet.okText = okText; promptSheet.cb = cb
        promptSheet.open(); promptField.focusAll()
    }
    function confirm(title, text, okText, cb) {
        confirmSheet.title = title; confirmText.text = text; confirmSheet.okText = okText; confirmSheet.cb = cb; confirmSheet.open()
    }
    function newProject() { projName.text = qsTr("Meu jogo"); newProjectSheet.open(); projName.focusAll() }
    function openProjectPath(path) {
        if (project.openProject(path)) {
            const t = project.tree
            if (t.length && t[0].animations.length) editor.openAnim(t[0].id, t[0].animations[0].id)
        } else toast(qsTr("Não foi possível abrir o projeto."))
    }
    function openProjectMenu(item) {
        const list = project.listProjects(), items = []
        for (const p of list) items.push({ label: p.name, icon: "Folder", fn: () => openProjectPath(p.path) })
        if (!items.length) items.push({ label: qsTr("Nenhum projeto em %1").arg(project.projectsDir), disabled: true })
        showMenu(item, items)
    }
    function newCharacter() {
        ask(qsTr("Novo personagem"), qsTr("Nome"), "", qsTr("Criar"), (n) => {
            if (!n.trim()) return
            const id = project.addCharacter(n.trim())
            const ch = project.tree.find(x => x.id === id)
            if (ch && ch.animations.length) editor.openAnim(id, ch.animations[0].id)
        })
    }
    function newAnimation(charId) {
        ask(qsTr("Nova animação"), qsTr("Nome"), "", qsTr("Criar"), (n) => {
            if (!n.trim()) return
            const id = project.addAnimation(charId, n.trim())
            if (id) editor.openAnim(charId, id)
        })
    }
    function showNewMenu(item) {
        const cur = editor.tabIndex >= 0 ? editor.tabs[editor.tabIndex] : null
        showMenu(item, [
            { label: qsTr("Novo personagem…"), icon: "User", fn: () => newCharacter() },
            { label: qsTr("Nova animação…"), icon: "Film", disabled: !cur && project.tree.length === 0,
              fn: () => newAnimation(cur ? cur.charId : project.tree[0].id) },
            { sep: true },
            { label: qsTr("Nova camada"), icon: "Layers2", disabled: !editor.hasDoc, fn: () => editor.addLayer() },
            { label: qsTr("Novo quadro"), icon: "FilePlus2", disabled: !editor.hasDoc, kbd: "Enter", fn: () => editor.addFrame() } ])
    }
    function rowMenu(row, x, y, item) {
        if (row.kind === "char")
            menuAt(item, x, y, [
                { label: qsTr("Nova animação…"), icon: "Film", fn: () => newAnimation(row.id) },
                { label: qsTr("Renomear…"), fn: () => ask(qsTr("Renomear personagem"), qsTr("Nome"), row.name, qsTr("Renomear"), (n) => { if (n.trim()) project.renameCharacter(row.id, n.trim()) }) } ])
        else
            menuAt(item, x, y, [
                { label: qsTr("Abrir"), icon: "Film", fn: () => editor.openAnim(row.charId, row.id) },
                { label: qsTr("Renomear…"), fn: () => ask(qsTr("Renomear animação"), qsTr("Nome"), row.name, qsTr("Renomear"), (n) => { if (n.trim()) project.renameAnimation(row.charId, row.id, n.trim()) }) },
                { sep: true },
                { label: qsTr("Apagar animação"), icon: "Trash2", danger: true, fn: () => confirm(qsTr("Apagar animação"), qsTr("“%1” e todos os seus quadros serão apagados do disco.").arg(row.name), qsTr("Apagar"), () => {
                    for (let i = editor.tabs.length - 1; i >= 0; --i) if (editor.tabs[i].charId === row.charId && editor.tabs[i].animId === row.id) editor.closeTab(i)
                    project.deleteAnimation(row.charId, row.id) }) } ])
    }
    function frameMenu(i, item, x, y) {
        const hold = editor.frames[i].hold
        menuAt(item, x, y, [
            { label: qsTr("Novo quadro à direita"), icon: "FilePlus2", fn: () => editor.addFrame(i + 1) },
            { label: qsTr("Duplicar quadro"), icon: "Copy", kbd: "Ctrl+D", fn: () => editor.addFrame(i + 1, i) },
            { label: qsTr("Duplicar espelhado"), fn: () => editor.addFrame(i + 1, i, true) },
            { sep: true },
            { label: qsTr("Duração: %1 (+1)").arg(hold), fn: () => editor.setHold(i, hold + 1) },
            { label: qsTr("Duração −1"), disabled: hold <= 1, fn: () => editor.setHold(i, hold - 1) },
            { sep: true },
            { label: editor.lightbox === i ? qsTr("Tirar da mesa de luz") : qsTr("Usar na mesa de luz"), icon: "Layers2", fn: () => editor.toggleLightbox(i) },
            { label: qsTr("Mover para a esquerda"), icon: "ArrowUp", disabled: i === 0, fn: () => editor.moveFrame(i, i - 1) },
            { label: qsTr("Mover para a direita"), icon: "ArrowDown", disabled: i >= editor.frameCount - 1, fn: () => editor.moveFrame(i, i + 1) },
            { sep: true },
            { label: qsTr("Limpar desenho"), fn: () => editor.clearFrame(i) },
            { label: qsTr("Apagar quadro"), icon: "Trash2", danger: true, kbd: "Ctrl+Del", fn: () => editor.deleteFrame(i) } ])
    }
    function showFrameMenu(item) {
        const items = []
        for (let i = 0; i < editor.frameCount; ++i) { const k = i; items.push({ label: qsTr("Quadro %1").arg(k + 1), checked: k === editor.frame, fn: () => editor.frame = k }) }
        showMenu(item, items)
    }
    function confirmDeleteLayer() {
        const l = editor.layers.find(x => x.id === editor.layerId)
        if (l) confirm(qsTr("Apagar camada"), qsTr("A camada “%1” e o desenho dela em todos os quadros serão apagados.").arg(l.name), qsTr("Apagar"), () => editor.deleteLayer(l.id))
    }
    function renameLayer(id, name) { ask(qsTr("Renomear camada"), qsTr("Nome"), name, qsTr("Renomear"), (n) => { if (n.trim()) editor.setLayerProp(id, "name", n.trim()) }) }
    function renameCurrentAnim(name) {
        if (editor.tabIndex < 0 || !name.trim()) return
        const t = editor.tabs[editor.tabIndex]
        project.renameAnimation(t.charId, t.animId, name.trim())
    }

    // ───────── atalhos ─────────
    Shortcut { sequence: "Ctrl+Q"; onActivated: Qt.quit() }
    Shortcut { sequence: "Ctrl+Shift+V"; onActivated: win.togglePreview() }
    Shortcut { sequence: "Ctrl+E"; enabled: editor.hasDoc; onActivated: win.openExport() }
    Shortcut { sequence: "Ctrl+Alt+1"; onActivated: editor.toggleLayerAt(1) }
    Shortcut { sequence: "Ctrl+Alt+2"; onActivated: editor.toggleLayerAt(2) }
    Shortcut { sequence: "Ctrl+Alt+3"; onActivated: editor.toggleLayerAt(3) }
    Shortcut { sequence: "Ctrl+Alt+4"; onActivated: editor.toggleLayerAt(4) }
    Shortcut { sequence: "Ctrl+Alt+5"; onActivated: editor.toggleLayerAt(5) }
    Shortcut { sequence: "Ctrl+Alt+6"; onActivated: editor.toggleLayerAt(6) }
    Shortcut { sequence: "Ctrl+Alt+7"; onActivated: editor.toggleLayerAt(7) }
    Shortcut { sequence: "Ctrl+Alt+8"; onActivated: editor.toggleLayerAt(8) }
    Shortcut { sequence: "Ctrl+Alt+9"; onActivated: editor.toggleLayerAt(9) }
    Shortcut { sequence: "F1"; onActivated: editor.applyView(0) }
    Shortcut { sequence: "F2"; onActivated: editor.applyView(1) }
    Shortcut { sequence: "F3"; onActivated: editor.applyView(2) }
    Shortcut { sequence: "F4"; onActivated: editor.applyView(3) }
    Shortcut { sequence: "Ctrl+Shift+H"; onActivated: editor.focusMode = !editor.focusMode }

    Shortcut { sequence: "Ctrl+S"; onActivated: project.saveNow() }
    Shortcut { sequences: [StandardKey.Undo]; onActivated: editor.undo() }
    Shortcut { sequences: [StandardKey.Redo, "Ctrl+Y"]; onActivated: editor.redo() }
    Shortcut { sequence: "Ctrl+0"; onActivated: layoutCfg.navVisible = !layoutCfg.navVisible }
    Shortcut { sequence: "Ctrl+Alt+0"; onActivated: layoutCfg.inspectorVisible = !layoutCfg.inspectorVisible }
    Shortcut { sequence: "Ctrl+Shift+Y"; onActivated: layoutCfg.bottomVisible = !layoutCfg.bottomVisible }
    Shortcut { sequence: "Ctrl+Shift+O"; onActivated: win.openQuick() }
    Shortcut { sequence: "Ctrl+R"; enabled: editor.hasDoc; onActivated: editor.togglePlay() }
    Shortcut { sequence: "Ctrl+."; onActivated: editor.stop() }
    Shortcut { sequence: "Ctrl+D"; enabled: editor.hasDoc; onActivated: editor.addFrame(-1, editor.frame) }
    Shortcut { sequence: "Ctrl+Del"; enabled: editor.hasDoc; onActivated: editor.deleteFrame(editor.frame) }
    Shortcut { sequences: ["Return", "Enter"]; enabled: editor.hasDoc && !win.typing; onActivated: editor.addFrame() }
    Shortcut { sequence: ","; enabled: editor.hasDoc && !win.typing; onActivated: editor.step(-1) }
    Shortcut { sequence: "."; enabled: editor.hasDoc && !win.typing; onActivated: editor.step(1) }
    Shortcut { sequence: "Alt+O"; onActivated: editor.onion = !editor.onion }
    Shortcut { sequence: "M"; enabled: !win.typing; onActivated: if (canvas) canvas.mirrored = !canvas.mirrored }
    Shortcut { sequence: "Home"; enabled: !win.typing; onActivated: if (canvas) canvas.fitView() }
    Shortcut { sequence: "Delete"; enabled: editor.tool === "box" && editor.selectedBox >= 0 && !win.typing; onActivated: editor.removeBox(editor.selectedBox) }
    Shortcut { sequence: "S"; enabled: editor.hasDoc && !win.typing; onActivated: editor.tool = "select" }
    Shortcut { sequences: ["Return", "Enter"]; enabled: editor.selecting && !win.typing; onActivated: editor.commitSelection() }
    Shortcut { sequence: "Escape"; enabled: editor.selecting && !win.typing; onActivated: editor.cancelSelection() }
    Shortcut { sequence: "Delete"; enabled: editor.selecting && !win.typing; onActivated: editor.deleteSelection() }
    Shortcut { sequence: "Ctrl+A"; enabled: editor.hasDoc && editor.tool === "select" && !win.typing; onActivated: editor.selectAll() }
    Shortcut { sequence: "F"; enabled: editor.hasDoc && !win.typing; onActivated: editor.tool = "ref" }
    Shortcut { sequence: "Delete"; enabled: editor.tool === "ref" && project.selectedRef !== "" && !win.typing; onActivated: project.deleteReference(project.selectedRef) }
    // Ctrl+V: cola um print ou foto copiada dentro do quadro atual, como seleção que dá para mover e redimensionar
    Shortcut { sequence: "Ctrl+V"; enabled: editor.hasDoc && !win.typing
               onActivated: { if (editor.pasteFromClipboard()) { editor.tool = "select"; toast(qsTr("Imagem colada no quadro. Arraste para mover, puxe os cantos e Enter aplica.")) } } }
    Shortcut { sequence: "X"; enabled: !win.typing; onActivated: editor.tool = "box" }
    Shortcut { sequence: "B"; enabled: !win.typing; onActivated: editor.tool = "brush" }
    Shortcut { sequence: "E"; enabled: !win.typing; onActivated: editor.tool = "eraser" }
    Shortcut { sequence: "G"; enabled: !win.typing; onActivated: editor.tool = "fill" }
    Shortcut { sequence: "I"; enabled: !win.typing; onActivated: editor.tool = "picker" }
    Shortcut { sequence: "H"; enabled: !win.typing; onActivated: editor.tool = "hand" }
    Shortcut { sequence: "P"; enabled: !win.typing; onActivated: editor.tool = "pivot" }
    Shortcut { sequence: "1"; enabled: !win.typing; onActivated: { editor.brushId = "pencil"; editor.tool = "brush" } }
    Shortcut { sequence: "2"; enabled: !win.typing; onActivated: { editor.brushId = "ink"; editor.tool = "brush" } }
    Shortcut { sequence: "3"; enabled: !win.typing; onActivated: { editor.brushId = "paint"; editor.tool = "brush" } }
    Shortcut { sequence: "4"; enabled: !win.typing; onActivated: editor.tool = "eraser" }
    Shortcut { sequence: "["; enabled: !win.typing; onActivated: editor.stepBrushSize(1 / 1.15) }
    Shortcut { sequence: "]"; enabled: !win.typing; onActivated: editor.stepBrushSize(1.15) }

    Connections { target: editor; function onMessage(t) { win.toast(t) } }

    // ───────── conteúdo ─────────
    Item {
        anchors.fill: parent
        LayoutMirroring.enabled: win.rightToLeft
        LayoutMirroring.childrenInherit: true

        Loader {
            id: workspaceLoader
            anchors.fill: parent
            property var canvasRef: item && item.editorArea ? item.editorArea.canvas : null
            sourceComponent: project.isOpen ? workspaceC : welcomeC
        }
        Component { id: workspaceC; Workspace { layout: layoutCfg } }
        Component { id: welcomeC; Welcome { } }
    }

    MenuPop { id: menuPop }
    QuickOpen { id: quickOpen }
    TabletDiag { id: tabletDiag }
    PreviewWindow { id: previewWin }
    ExportSheet { id: exportSheet }

    Sheet {
        id: promptSheet
        property var cb
        onAccepted: if (cb) cb(promptField.text)
        Text { id: promptLabel; color: win.c.textDim; font.pixelSize: 13 }
        Pill { id: promptField; Layout.fillWidth: true; onAccepted: { promptSheet.accepted(); promptSheet.close() } }
    }
    Sheet {
        id: confirmSheet
        property var cb
        onAccepted: if (cb) cb()
        Text { id: confirmText; Layout.fillWidth: true; wrapMode: Text.WordWrap; color: win.c.text; font.pixelSize: 13 }
    }
    Sheet {
        id: newProjectSheet
        title: qsTr("Novo projeto")
        okText: qsTr("Criar")
        property int cw: 1024
        property int ch: 1024
        okEnabled: projName.text.trim().length > 0 && cw >= 16 && cw <= 8192 && ch >= 16 && ch <= 8192
        onAccepted: {
            if (!project.createProject(projName.text.trim(), cw, ch)) return
            const id = project.addCharacter(qsTr("Personagem"))
            const chr = project.tree.find(x => x.id === id)
            if (chr && chr.animations.length) editor.openAnim(id, chr.animations[0].id)
        }
        Text { text: qsTr("Nome do projeto"); color: win.c.textDim; font.pixelSize: 13 }
        Pill { id: projName; Layout.fillWidth: true; onAccepted: { newProjectSheet.accepted(); newProjectSheet.close() } }
        Text { text: qsTr("Tamanho do quadro (px)"); color: win.c.textDim; font.pixelSize: 13 }
        Seg {
            Layout.fillWidth: true
            model: [ { id: "512x512", label: "512" }, { id: "1024x1024", label: "1024" }, { id: "2048x2048", label: "2048" },
                     { id: "1920x1080", label: "1920×1080" }, { id: "1080x1920", label: "1080×1920" } ]
            current: newProjectSheet.cw + "x" + newProjectSheet.ch
            onPicked: (id) => { const p = id.split("x"); newProjectSheet.cw = parseInt(p[0]); newProjectSheet.ch = parseInt(p[1]) }
        }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Text { text: qsTr("Largura"); color: win.c.textDim; font.pixelSize: 12 }
            Pill { Layout.preferredWidth: 72; text: String(newProjectSheet.cw); inputMethodHints: Qt.ImhDigitsOnly; onAccepted: newProjectSheet.cw = parseInt(text) || newProjectSheet.cw }
            Text { text: qsTr("Altura"); color: win.c.textDim; font.pixelSize: 12 }
            Pill { Layout.preferredWidth: 72; text: String(newProjectSheet.ch); inputMethodHints: Qt.ImhDigitsOnly; onAccepted: newProjectSheet.ch = parseInt(text) || newProjectSheet.ch }
            Text { Layout.fillWidth: true; text: qsTr("16 a 8192"); color: win.c.textFaint; font.pixelSize: 12; horizontalAlignment: Text.AlignRight }
        }
    }

    // Tamanho da tela do personagem aberto (todas as animações dele)
    function openCanvasSize() {
        if (!editor.hasDoc) return
        const t = editor.tabs[editor.tabIndex]
        canvasSheet.charId = t.charId
        canvasSheet.charName = t.charName
        canvasSheet.cw = editor.docWidth
        canvasSheet.ch = editor.docHeight
        canvasSheet.oldW = editor.docWidth
        canvasSheet.oldH = editor.docHeight
        canvasSheet.open()
    }
    Sheet {
        id: canvasSheet
        title: qsTr("Tamanho da tela")
        okText: qsTr("Aplicar")
        property string charId; property string charName
        property int oldW: 1024; property int oldH: 1024
        property int cw: 1024; property int ch: 1024
        property string mode: "canvas"
        property real ax: 0.5; property real ay: 0.5
        okEnabled: cw >= 16 && cw <= 8192 && ch >= 16 && ch <= 8192 && (cw !== oldW || ch !== oldH)
        onAccepted: {
            if (project.resizeCanvas(charId, cw, ch, mode, ax, ay)) toast(qsTr("Tela de %1 agora é %2×%3.").arg(charName).arg(cw).arg(ch))
        }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: win.c.textDim; font.pixelSize: 13
               text: qsTr("Vale para todas as animações de %1 (hoje %2×%3). Uma cópia de segurança é feita antes e não dá para desfazer depois.").arg(canvasSheet.charName).arg(canvasSheet.oldW).arg(canvasSheet.oldH) }
        RowLayout {
            Layout.fillWidth: true; spacing: 8
            Text { text: qsTr("Largura"); color: win.c.textDim; font.pixelSize: 12 }
            Pill { Layout.preferredWidth: 72; text: String(canvasSheet.cw); inputMethodHints: Qt.ImhDigitsOnly; onAccepted: canvasSheet.cw = parseInt(text) || canvasSheet.cw }
            Text { text: qsTr("Altura"); color: win.c.textDim; font.pixelSize: 12 }
            Pill { Layout.preferredWidth: 72; text: String(canvasSheet.ch); inputMethodHints: Qt.ImhDigitsOnly; onAccepted: canvasSheet.ch = parseInt(text) || canvasSheet.ch }
            Text { Layout.fillWidth: true; text: qsTr("16 a 8192"); color: win.c.textFaint; font.pixelSize: 12; horizontalAlignment: Text.AlignRight }
        }
        Text { text: qsTr("O que fazer com o desenho"); color: win.c.textDim; font.pixelSize: 13 }
        Seg {
            Layout.fillWidth: true
            model: [ { id: "canvas", label: qsTr("Manter o tamanho dele") }, { id: "scale", label: qsTr("Escalar para caber") } ]
            current: canvasSheet.mode; onPicked: (id) => canvasSheet.mode = id
        }
        Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: win.c.textFaint; font.pixelSize: 12
               text: canvasSheet.mode === "canvas" ? qsTr("A tela ganha ou perde espaço em volta; o que sair da borda é cortado. Escolha de que lado.")
                                                   : qsTr("O desenho todo é redimensionado, mantendo a proporção, e fica centralizado.") }
        // âncora 3x3: de que lado a tela cresce ou encolhe
        Item {
            visible: canvasSheet.mode === "canvas"
            Layout.alignment: Qt.AlignHCenter; Layout.preferredWidth: 96; Layout.preferredHeight: 96
            Repeater {
                model: 9
                delegate: Rectangle {
                    required property int index
                    readonly property real gx: (index % 3) / 2
                    readonly property real gy: Math.floor(index / 3) / 2
                    x: (index % 3) * 34; y: Math.floor(index / 3) * 34; width: 28; height: 28; radius: 6
                    readonly property bool on: Math.abs(gx - canvasSheet.ax) < 0.01 && Math.abs(gy - canvasSheet.ay) < 0.01
                    color: on ? win.c.accent : win.c.bgInput; border.color: on ? win.c.accent : win.c.border
                    MouseArea { anchors.fill: parent; onClicked: { canvasSheet.ax = parent.gx; canvasSheet.ay = parent.gy } }
                }
            }
        }
    }

    Rectangle {
        id: toastBox
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 40 }
        width: toastText.implicitWidth + 28; height: 34; radius: 10
        color: "#f01e1e20"; opacity: 0; visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 180 } }
        Text { id: toastText; anchors.centerIn: parent; color: "white"; font.pixelSize: 13 }
        Timer { id: toastTimer; interval: 2600; onTriggered: toastBox.opacity = 0 }
    }
}

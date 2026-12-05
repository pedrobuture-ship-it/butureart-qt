import QtQuick
import QtQuick.Layouts

// Camadas: lista com pastas, olho (arrastar liga/desliga várias; Alt+clique = solo; botão direito = menu),
// vistas salvas e as chaves de onde cada camada aparece (tela, papel vegetal, reprodução, exportação).
ColumnLayout {
    id: pane
    property var c: ui.c
    property var app: Window.window
    spacing: 0

    readonly property var curLayer: editor.layers.find(l => l.id === editor.layerId) || null
    property string selGroup: ""
    readonly property var curGroup: selGroup ? (editor.layerRows.find(r => r.kind === "group" && r.id === selGroup) || null) : null
    readonly property bool hiddenHere: editor.hiddenHere.indexOf(editor.layerId) >= 0
    // arrastar sobre os olhos: o valor aplicado às linhas que o ponteiro atravessa
    property var eyeDrag: null

    function setEye(row, v) {
        if (row.kind === "group") { if (row.visible !== v) editor.setGroupProp(row.id, "visible", v) }
        else if (row.visible !== v) editor.setLayerProp(row.id, "visible", v)
    }
    function layerName(id) { const l = editor.layers.find(x => x.id === id); return l ? l.name : id }

    function eyeMenu(row, item) {
        app.showMenu(item, [
            { label: qsTr("Solo (Alt+clique)"), icon: "Eye", checked: row.kind === "layer" && editor.solo === row.id, disabled: row.kind !== "layer", fn: () => editor.soloLayer(row.id) },
            { label: qsTr("Esconder as outras"), fn: () => editor.showOnlyLayer(row.id), disabled: row.kind !== "layer" },
            { label: qsTr("Mostrar todas"), fn: () => editor.setAllVisible(true) },
            { label: qsTr("Inverter"), fn: () => editor.invertVisibility() } ])
    }

    function rowMenu(row, item, x, y) {
        if (row.kind === "group") {
            app.menuAt(item, x, y, [
                { label: qsTr("Renomear pasta…"), fn: () => app.ask(qsTr("Renomear pasta"), qsTr("Nome"), row.name, qsTr("Renomear"), (n) => { if (n.trim()) editor.setGroupProp(row.id, "name", n.trim()) }) },
                { label: row.collapsed ? qsTr("Expandir") : qsTr("Recolher"), fn: () => editor.setGroupProp(row.id, "collapsed", !row.collapsed) },
                { label: qsTr("Subir pasta"), icon: "ArrowUp", fn: () => editor.moveGroup(row.id, 1) },
                { label: qsTr("Descer pasta"), icon: "ArrowDown", fn: () => editor.moveGroup(row.id, -1) },
                { sep: true },
                { label: qsTr("Desagrupar"), danger: true, fn: () => editor.ungroup(row.id) } ])
            return
        }
        const hidden = editor.hiddenHere.indexOf(row.id) >= 0
        const items = [
            { label: qsTr("Renomear…"), fn: () => app.renameLayer(row.id, row.name) },
            { label: qsTr("Solo"), icon: "Eye", checked: editor.solo === row.id, fn: () => editor.soloLayer(row.id) },
            { label: qsTr("Mostrar só esta"), fn: () => editor.showOnlyLayer(row.id) },
            { sep: true },
            { label: hidden ? qsTr("Mostrar neste quadro") : qsTr("Esconder neste quadro"), fn: () => { editor.layerId = row.id; editor.setCelHidden(row.id, !hidden) } },
            { label: qsTr("Mostrar só neste quadro"), fn: () => editor.showOnlyHere(row.id) },
            { label: qsTr("Mostrar em todos os quadros"), fn: () => editor.showInAllFrames(row.id) },
            { sep: true },
            { label: qsTr("Agrupar em nova pasta"), icon: "Folder", fn: () => editor.createGroup("", row.id) } ]
        for (const g of editor.groups)
            if (g.id !== row.group) items.push({ label: qsTr("Mover para a pasta “%1”").arg(g.name), fn: () => editor.setLayerGroup(row.id, g.id) })
        if (row.group) items.push({ label: qsTr("Tirar da pasta"), fn: () => editor.setLayerGroup(row.id, "") })
        items.push({ sep: true }, { label: qsTr("Apagar camada"), icon: "Trash2", danger: true, disabled: editor.layers.length < 2,
                                     fn: () => { editor.layerId = row.id; app.confirmDeleteLayer() } })
        app.menuAt(item, x, y, items)
    }

    function viewsMenu(item) {
        const items = []
        const names = editor.views
        for (let i = 0; i < names.length; ++i) {
            const k = i
            items.push({ label: names[i], kbd: i < 4 ? "F" + (i + 1) : "", fn: () => editor.applyView(k) })
        }
        if (names.length) items.push({ sep: true })
        items.push({ label: qsTr("Salvar a vista atual…"), icon: "Plus", fn: () => app.ask(qsTr("Salvar vista"), qsTr("Nome"), qsTr("Vista %1").arg(names.length + 1), qsTr("Salvar"), (n) => editor.saveView(n)) })
        for (let i = 0; i < names.length; ++i) {
            const k = i
            items.push({ label: qsTr("Apagar “%1”").arg(names[i]), danger: true, fn: () => editor.deleteView(k) })
        }
        app.showMenu(item, items)
    }

    SectionHeader {
        text: qsTr("Camadas"); Layout.fillWidth: true
        Btn { icon: "Plus"; small: true; dim: true; tip: qsTr("Nova camada"); onClicked: editor.addLayer() }
        Btn { icon: "Folder"; small: true; dim: true; tip: qsTr("Nova pasta com a camada atual"); onClicked: editor.createGroup() }
        Btn { icon: "ArrowUp"; small: true; dim: true; tip: qsTr("Subir"); onClicked: editor.moveLayer(editor.layerId, 1) }
        Btn { icon: "ArrowDown"; small: true; dim: true; tip: qsTr("Descer"); onClicked: editor.moveLayer(editor.layerId, -1) }
        Btn { icon: "Trash2"; small: true; dim: true; tip: qsTr("Apagar camada"); enabled: editor.layers.length > 1; onClicked: app.confirmDeleteLayer() }
    }

    // vistas, destaque, mostrar todas
    RowLayout {
        Layout.fillWidth: true; Layout.leftMargin: 8; Layout.rightMargin: 8; Layout.bottomMargin: 6
        spacing: 4
        Btn { id: viewsBtn; text: qsTr("Vistas"); icon: "SlidersHorizontal"; iconSize: 13; small: true; bordered: true; tip: qsTr("Vistas salvas (F1–F4)"); onClicked: pane.viewsMenu(viewsBtn) }
        Btn { icon: "SquareDashed"; small: true; bordered: true; on: editor.focusMode; tip: qsTr("Destacar a camada atual (Ctrl+Shift+H)"); onClicked: editor.focusMode = !editor.focusMode }
        Btn { icon: "Eye"; small: true; bordered: true; tip: qsTr("Mostrar todas"); onClicked: editor.setAllVisible(true) }
        Item { Layout.fillWidth: true }
        Rectangle {
            visible: editor.solo !== ""
            Layout.preferredWidth: soloText.implicitWidth + 24; Layout.preferredHeight: 20; radius: 10; color: c.accentSoft
            Row {
                anchors.centerIn: parent; spacing: 4
                Text { id: soloText; text: qsTr("Solo: %1").arg(pane.layerName(editor.solo)); color: c.accent; font.pixelSize: 11; anchors.verticalCenter: parent.verticalCenter }
                Icon { name: "X"; size: 10; color: c.accent; anchors.verticalCenter: parent.verticalCenter }
            }
            MouseArea { anchors.fill: parent; onClicked: editor.soloLayer(editor.solo) }
        }
    }

    ColumnLayout {
        id: rowsCol
        Layout.fillWidth: true
        spacing: 0
        Repeater {
            // o modelo é só a contagem: os delegates (e o arrasto do olho em andamento) sobrevivem às mudanças de dados
            model: editor.layerRows.length
            delegate: Rectangle {
                id: lr
                required property int index
                readonly property var rd: editor.layerRows[index] || ({ kind: "layer", id: "", name: "", visible: true })
                readonly property var rowData: rd
                readonly property bool isGroup: rd.kind === "group"
                readonly property bool sel: isGroup ? (pane.selGroup === rd.id) : (pane.selGroup === "" && rd.id === editor.layerId)
                readonly property bool shown: isGroup ? rd.visible : rd.visible
                readonly property bool soloOff: !isGroup && editor.solo !== "" && editor.solo !== rd.id
                Layout.fillWidth: true; Layout.preferredHeight: 30
                color: sel ? c.accentSoft : lrMa.containsMouse ? c.bgHover : "transparent"
                Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: c.border }
                MouseArea {
                    id: lrMa; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onClicked: (m) => {
                        if (m.button === Qt.RightButton) { pane.rowMenu(lr.rd, lr, m.x, m.y); return }
                        if (lr.isGroup) { pane.selGroup = lr.rd.id; return }
                        pane.selGroup = ""; editor.layerId = lr.rd.id
                    }
                    onDoubleClicked: { if (lr.isGroup) app.ask(qsTr("Renomear pasta"), qsTr("Nome"), lr.rd.name, qsTr("Renomear"), (n) => { if (n.trim()) editor.setGroupProp(lr.rd.id, "name", n.trim()) })
                                       else app.renameLayer(lr.rd.id, lr.rd.name) }
                }
                RowLayout {
                    anchors { fill: parent; leftMargin: 4 + (lr.rd.indent ? 16 : 0); rightMargin: 8 }
                    spacing: 3
                    Item {
                        visible: lr.isGroup
                        Layout.preferredWidth: 16; Layout.preferredHeight: 22
                        Icon { anchors.centerIn: parent; name: lr.rd.collapsed ? "ChevronRight" : "ChevronDown"; size: 12; color: c.textFaint }
                        MouseArea { anchors.fill: parent; onClicked: editor.setGroupProp(lr.rd.id, "collapsed", !lr.rd.collapsed) }
                    }
                    // olho: clique alterna, arrastar aplica o mesmo valor às linhas por onde passa, Alt+clique = solo
                    Item {
                        objectName: "eye-" + lr.rd.id
                        Layout.preferredWidth: 24; Layout.preferredHeight: 24
                        Rectangle { anchors.fill: parent; radius: ui.radius; color: eyeMa.containsMouse ? c.bgHover : "transparent" }
                        Icon {
                            anchors.centerIn: parent; size: 15; color: editor.solo === lr.rd.id ? c.accent : c.textDim
                            name: lr.shown ? "Eye" : "EyeOff"
                            opacity: lr.soloOff ? 0.25 : lr.shown ? 1 : 0.35
                        }
                        MouseArea {
                            id: eyeMa; anchors.fill: parent; hoverEnabled: true; preventStealing: true
                            acceptedButtons: Qt.LeftButton | Qt.RightButton
                            onPressed: (m) => {
                                if (m.button === Qt.RightButton) { pane.eyeMenu(lr.rd, eyeMa); return }
                                if ((m.modifiers & Qt.AltModifier) && !lr.isGroup) { editor.soloLayer(lr.rd.id); return }
                                pane.eyeDrag = { value: !lr.rd.visible }
                                pane.setEye(lr.rd, pane.eyeDrag.value)
                            }
                            onPositionChanged: (m) => {
                                                if (!pressed || !pane.eyeDrag) return
                                const p = eyeMa.mapToItem(rowsCol, m.x, m.y)
                                const it = rowsCol.childAt(10, p.y)
                                if (it && it.rowData) pane.setEye(it.rowData, pane.eyeDrag.value)
                            }
                            onReleased: pane.eyeDrag = null
                            onCanceled: pane.eyeDrag = null
                        }
                    }
                    Icon { visible: lr.isGroup; name: "Folder"; size: 14; color: c.textDim }
                    Text {
                        Layout.fillWidth: true; text: lr.rd.name; elide: Text.ElideRight
                        color: c.text; font { pixelSize: 13; weight: lr.isGroup ? Font.DemiBold : Font.Normal }
                        opacity: lr.soloOff ? 0.4 : 1
                    }
                    Text { visible: lr.isGroup && lr.rd.collapsed; text: String(lr.rd.count !== undefined ? lr.rd.count : ""); color: c.textFaint; font.pixelSize: 11 }
                    Rectangle { visible: !lr.isGroup && lr.rd.clip; Layout.preferredWidth: ct.implicitWidth + 8; Layout.preferredHeight: 14; radius: 3; color: c.bgActive
                                Text { id: ct; anchors.centerIn: parent; text: qsTr("recorte"); font.pixelSize: 10; color: c.textDim } }
                    Rectangle { visible: !lr.isGroup && !lr.rd.inFinal; Layout.preferredWidth: ft.implicitWidth + 8; Layout.preferredHeight: 14; radius: 3; color: c.bgActive
                                Text { id: ft; anchors.centerIn: parent; text: qsTr("guia"); font.pixelSize: 10; color: c.textDim } }
                    Icon { visible: !lr.isGroup && editor.hiddenHere.indexOf(lr.rd.id) >= 0; name: "EyeOff"; size: 12; color: c.warn }
                    Btn { icon: lr.rd.locked ? "Lock" : "Unlock"; small: true; dim: true; opacity: lr.rd.locked ? 1 : 0.35
                          onClicked: lr.isGroup ? editor.setGroupProp(lr.rd.id, "locked", !lr.rd.locked) : editor.setLayerProp(lr.rd.id, "locked", !lr.rd.locked) }
                }
            }
        }
    }
    Rectangle { Layout.fillWidth: true; Layout.topMargin: 10; Layout.preferredHeight: 1; color: c.border }
    Item { Layout.preferredHeight: 6 }

    // ───── pasta selecionada ─────
    ColumnLayout {
        visible: pane.curGroup !== null
        Layout.fillWidth: true; spacing: 4
        FieldRow { label: qsTr("Pasta")
            Text { Layout.fillWidth: true; text: pane.curGroup ? pane.curGroup.name : ""; color: c.text; font.pixelSize: 13; elide: Text.ElideRight } }
        FieldRow { label: qsTr("Opacidade")
            Slide { Layout.fillWidth: true; from: 0; to: 1; value: pane.curGroup ? pane.curGroup.opacity : 1; onMoved: (v) => editor.setGroupProp(pane.selGroup, "opacity", v) }
            Text { text: Math.round((pane.curGroup ? pane.curGroup.opacity : 1) * 100) + "%"; color: c.textDim; font.pixelSize: 12; Layout.preferredWidth: 42; horizontalAlignment: Text.AlignRight } }
    }

    // ───── camada selecionada ─────
    ColumnLayout {
        visible: pane.curGroup === null
        Layout.fillWidth: true; spacing: 4
        FieldRow { label: qsTr("Opacidade")
            Slide { Layout.fillWidth: true; from: 0; to: 1; value: pane.curLayer ? pane.curLayer.opacity : 1; onMoved: (v) => editor.setLayerProp(editor.layerId, "opacity", v) }
            Text { text: Math.round((pane.curLayer ? pane.curLayer.opacity : 1) * 100) + "%"; color: c.textDim; font.pixelSize: 12; Layout.preferredWidth: 42; horizontalAlignment: Text.AlignRight } }
        FieldRow { label: qsTr("Na tela")
            Slide { Layout.fillWidth: true; from: 0; to: 1; value: pane.curLayer ? pane.curLayer.viewOpacity : 1; onMoved: (v) => editor.setLayerProp(editor.layerId, "viewOpacity", v) }
            Text { text: Math.round((pane.curLayer ? pane.curLayer.viewOpacity : 1) * 100) + "%"; color: c.textDim; font.pixelSize: 12; Layout.preferredWidth: 42; horizontalAlignment: Text.AlignRight } }
        FieldRow { stacked: true; label: qsTr("Mistura")
            Seg { model: [ { id: "normal", label: qsTr("Normal") }, { id: "multiply", label: qsTr("Multip.") }, { id: "screen", label: qsTr("Tela") }, { id: "overlay", label: qsTr("Sobrep.") } ]
                  current: pane.curLayer ? pane.curLayer.blend : "normal"; onPicked: (id) => editor.setLayerProp(editor.layerId, "blend", id) } }
        FieldRow { label: qsTr("Recortar")
            Check { checked: pane.curLayer ? pane.curLayer.clip : false; text: qsTr("pela camada de baixo"); onToggled: (v) => editor.setLayerProp(editor.layerId, "clip", v) } }
        FieldRow { stacked: true; label: qsTr("Aparece em")
            Btn { text: qsTr("Tela"); small: true; bordered: true; on: pane.curLayer ? pane.curLayer.visible : false; tip: qsTr("Tela de edição (o olho)")
                  onClicked: editor.setLayerProp(editor.layerId, "visible", !(pane.curLayer && pane.curLayer.visible)) }
            Btn { text: qsTr("Papel"); small: true; bordered: true; on: pane.curLayer ? pane.curLayer.showOnion : false; tip: qsTr("Papel vegetal (quadros vizinhos)")
                  onClicked: editor.setLayerProp(editor.layerId, "showOnion", !(pane.curLayer && pane.curLayer.showOnion)) }
            Btn { text: qsTr("Play"); small: true; bordered: true; on: pane.curLayer ? pane.curLayer.showPlayback : false; tip: qsTr("Reprodução")
                  onClicked: editor.setLayerProp(editor.layerId, "showPlayback", !(pane.curLayer && pane.curLayer.showPlayback)) }
            Btn { text: qsTr("PNG"); small: true; bordered: true; on: pane.curLayer ? pane.curLayer.inFinal : false; tip: qsTr("Exportação e miniaturas")
                  onClicked: editor.setLayerProp(editor.layerId, "inFinal", !(pane.curLayer && pane.curLayer.inFinal)) }
        }
        FieldRow { stacked: true; label: qsTr("Neste quadro")
            Btn { text: pane.hiddenHere ? qsTr("Mostrar") : qsTr("Esconder"); small: true; bordered: true; on: pane.hiddenHere; tip: qsTr("Esconder esta camada só no quadro atual")
                  onClicked: editor.setCelHidden(editor.layerId, !pane.hiddenHere) }
            Btn { text: qsTr("Só aqui"); small: true; bordered: true; tip: qsTr("Mostrar esta camada só no quadro atual"); onClicked: editor.showOnlyHere(editor.layerId) }
            Btn { text: qsTr("Todos"); small: true; bordered: true; tip: qsTr("Mostrar em todos os quadros"); onClicked: editor.showInAllFrames(editor.layerId) }
        }
        FieldRow { label: qsTr("Balde")
            Check { checked: pane.curLayer ? pane.curLayer.fillRef : false; text: qsTr("é parede do balde"); onToggled: (v) => editor.setLayerProp(editor.layerId, "fillRef", v) } }
    }
}

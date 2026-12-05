import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Navegador (esquerda): abas de ícones, árvore do projeto e filtro.
Rectangle {
    id: root
    objectName: "navigator"
    property var c: ui.c
    property var app: Window.window
    property string pane: "project"
    property string filter: ""
    color: c.bgNav
    Rectangle { anchors { right: parent.right; top: parent.top; bottom: parent.bottom } width: 1; color: c.border }

    // linhas visíveis (personagem, animação) conforme o filtro
    function rows() {
        const f = filter.toLowerCase(), out = []
        for (const ch of project.tree) {
            const anims = ch.animations.filter(a => !f || a.name.toLowerCase().indexOf(f) >= 0 || ch.name.toLowerCase().indexOf(f) >= 0)
            if (f && !anims.length && ch.name.toLowerCase().indexOf(f) < 0) continue
            out.push({ kind: "char", id: ch.id, name: ch.name, count: ch.animations.length })
            if (!collapsed[ch.id]) for (const a of anims) out.push({ kind: "anim", id: a.id, charId: ch.id, name: a.name })
        }
        return out
    }
    property var collapsed: ({})
    property var model: rows()
    Connections { target: project; function onChanged() { root.model = root.rows() } }
    onFilterChanged: model = rows()
    onCollapsedChanged: model = rows()

    ColumnLayout {
        anchors.fill: parent
        spacing: 0
        // abas de ícones
        Rectangle {
            Layout.fillWidth: true; Layout.preferredHeight: 36; color: c.bgNav
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: c.border }
            RowLayout {
                anchors { fill: parent; margins: 4 }
                spacing: 2
                Repeater {
                    model: [ { id: "project", icon: "FolderTree", tip: qsTr("Projeto") }, { id: "anims", icon: "Clapperboard", tip: qsTr("Animações") },
                             { id: "maps", icon: "Map", tip: qsTr("Mapas") }, { id: "tiles", icon: "Grid3x3", tip: qsTr("Tilesets") }, { id: "search", icon: "Search", tip: qsTr("Busca") } ]
                    delegate: Btn {
                        required property var modelData
                        Layout.fillWidth: true
                        icon: modelData.icon; tip: modelData.tip; dim: root.pane !== modelData.id; on: root.pane === modelData.id
                        onClicked: root.pane = modelData.id
                    }
                }
            }
        }
        SectionHeader {
            Layout.fillWidth: true
            text: root.pane === "project" ? qsTr("Personagens") : root.pane === "anims" ? qsTr("Animações") : root.pane === "maps" ? qsTr("Mapas") : root.pane === "tiles" ? qsTr("Tilesets") : qsTr("Busca")
            Btn { visible: root.pane === "project"; icon: "Plus"; small: true; dim: true; tip: qsTr("Novo personagem"); onClicked: app.newCharacter() }
        }
        ListView {
            id: list
            visible: root.pane === "project" || root.pane === "anims" || root.pane === "search"
            Layout.fillWidth: true; Layout.fillHeight: true
            clip: true
            model: root.pane === "anims" || root.pane === "search" ? root.model.filter(r => r.kind === "anim") : root.model
            ScrollBar.vertical: ScrollBar { }
            delegate: Item {
                id: row
                required property var modelData
                readonly property bool isChar: modelData.kind === "char"
                readonly property bool current: !isChar && editor.tabIndex >= 0 && editor.tabs[editor.tabIndex].charId === modelData.charId && editor.tabs[editor.tabIndex].animId === modelData.id
                width: list.width; height: 24
                Rectangle {
                    x: 4; width: parent.width - 8; height: parent.height; radius: 5
                    color: row.current ? c.accent : rowMa.containsMouse ? c.bgHover : "transparent"
                }
                RowLayout {
                    anchors { fill: parent; leftMargin: 10 + (row.isChar || root.pane !== "project" ? 0 : 16); rightMargin: 10 }
                    spacing: 5
                    Icon { visible: row.isChar && root.pane === "project"; name: root.collapsed[modelData.id] ? "ChevronRight" : "ChevronDown"; size: 12; color: c.textFaint }
                    Icon { name: row.isChar ? "FolderOpen" : "Film"; size: 14; color: row.current ? c.onAccent : c.textDim }
                    Text { Layout.fillWidth: true; text: modelData.name; color: row.current ? c.onAccent : c.text; font.pixelSize: 13; elide: Text.ElideRight }
                    Text { visible: row.isChar; text: String(modelData.count !== undefined ? modelData.count : ""); color: c.textFaint; font.pixelSize: 11 }
                }
                MouseArea {
                    id: rowMa; anchors.fill: parent; hoverEnabled: true; acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onClicked: (m) => {
                        if (m.button === Qt.RightButton) { app.rowMenu(row.modelData, m.x, m.y, row); return }
                        if (row.isChar) { const cc = Object.assign({}, root.collapsed); cc[modelData.id] = !cc[modelData.id]; root.collapsed = cc }
                        else editor.openAnim(modelData.charId, modelData.id)
                    }
                }
            }
            Text {
                visible: list.count === 0
                anchors.centerIn: parent; width: parent.width - 30; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap
                text: root.filter ? qsTr("Nada encontrado.") : qsTr("Sem personagens ainda. Use + para criar o primeiro.")
                color: c.textDim; font.pixelSize: 12
            }
        }
        Text {
            visible: root.pane === "maps" || root.pane === "tiles"
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 20
            horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; wrapMode: Text.WordWrap
            text: qsTr("Mapas e tilesets ainda não foram portados para a versão nativa. Os arquivos do projeto continuam intactos.")
            color: c.textDim; font.pixelSize: 12
        }
        Rectangle {
            Layout.fillWidth: true; Layout.preferredHeight: 34; color: "transparent"
            Rectangle { anchors.top: parent.top; width: parent.width; height: 1; color: c.border }
            Pill { anchors { fill: parent; margins: 6 } round: true; placeholder: qsTr("Filtrar"); onEdited: (t) => root.filter = t }
        }
    }
}

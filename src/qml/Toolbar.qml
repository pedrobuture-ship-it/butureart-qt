import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore

// Barra do topo (44 px): painéis, tocar/parar, "scheme", atividade, biblioteca, desfazer, mesa, tema, projeto.
Rectangle {
    id: root
    property var c: ui.c
    property var app: Window.window
    property Settings layout
    implicitHeight: 44
    color: c.bgToolbar
    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: c.border }

    readonly property string saveText: project.saveStatus === "saving" ? qsTr("Salvando…")
        : project.saveStatus === "error" ? qsTr("Erro ao salvar: %1").arg(project.saveError)
        : project.saveStatus === "saved" ? qsTr("Salvo") : qsTr("Pronto")

    RowLayout {
        anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
        spacing: 6
        // mascote: o tatu-bola no canto superior esquerdo
        Image {
            Layout.preferredWidth: 30; Layout.preferredHeight: 30
            source: "qrc:/butureart.svg"
            sourceSize: Qt.size(90, 90)
            smooth: true; mipmap: true
            fillMode: Image.PreserveAspectFit
            Accessible.name: "ButureArt"
        }
        Btn { icon: "PanelLeft"; tip: qsTr("Mostrar/esconder navegador (Ctrl+0)"); onClicked: layout.navVisible = !layout.navVisible }
        Row {
            spacing: 2
            Btn { icon: "Play"; iconSize: 15; on: editor.playing; enabled: editor.hasDoc; tip: qsTr("Reproduzir (Ctrl+R)"); onClicked: editor.play() }
            Btn { icon: "Square"; iconSize: 13; enabled: editor.playing; tip: qsTr("Parar (Ctrl+.)"); onClicked: editor.stop() }
        }
        // "scheme": personagem › animação ativos
        Rectangle {
            id: scheme
            Layout.preferredWidth: 200; Layout.preferredHeight: 26
            radius: ui.radius; color: c.bgInput; border.color: schemeMa.containsMouse ? c.borderStrong : c.border
            RowLayout {
                anchors { fill: parent; leftMargin: 9; rightMargin: 9 }
                spacing: 6
                Text {
                    Layout.fillWidth: true
                    text: editor.tabIndex >= 0 ? editor.tabs[editor.tabIndex].charName + "  ›  " + editor.tabs[editor.tabIndex].title : qsTr("Nenhum documento")
                    color: c.text; font.pixelSize: 13; elide: Text.ElideRight
                }
                Icon { name: "ChevronsUpDown"; size: 13; color: c.textDim }
            }
            MouseArea {
                id: schemeMa; anchors.fill: parent; hoverEnabled: true
                onClicked: {
                    const items = []
                    for (const ch of project.tree) {
                        items.push({ header: ch.name })
                        for (const a of ch.animations)
                            items.push({ label: a.name, checked: editor.tabIndex >= 0 && editor.tabs[editor.tabIndex].charId === ch.id && editor.tabs[editor.tabIndex].animId === a.id,
                                         fn: () => editor.openAnim(ch.id, a.id) })
                    }
                    if (!items.length) items.push({ label: qsTr("Sem personagens"), disabled: true })
                    app.showMenu(scheme, items)
                }
            }
        }
        Item { Layout.fillWidth: true }
        // atividade
        Rectangle {
            Layout.preferredWidth: Math.min(380, activity.implicitWidth + 28); Layout.preferredHeight: 28
            radius: 7; color: Qt.alpha(c.bgInput, 0.7); border.color: c.border; clip: true
            Row {
                id: activity
                anchors.centerIn: parent
                spacing: 8
                Rectangle {
                    width: 7; height: 7; radius: 4; anchors.verticalCenter: parent.verticalCenter
                    color: project.saveStatus === "saving" ? c.warn : project.saveStatus === "error" ? c.danger : c.ok
                    SequentialAnimation on opacity { running: project.saveStatus === "saving"; loops: Animation.Infinite
                        NumberAnimation { to: 0.35; duration: 450 } NumberAnimation { to: 1; duration: 450 } }
                }
                Text { text: project.name; color: c.text; font { pixelSize: 12; weight: Font.DemiBold } anchors.verticalCenter: parent.verticalCenter }
                Text { text: "·"; color: c.textDim; font.pixelSize: 12; anchors.verticalCenter: parent.verticalCenter }
                Text { text: root.saveText; color: c.textDim; font.pixelSize: 12; anchors.verticalCenter: parent.verticalCenter }
                Text { visible: editor.hasDoc; text: "· " + editor.animName + " · " + qsTr("%1 quadros").arg(editor.frameCount)
                       color: c.textDim; font.pixelSize: 12; anchors.verticalCenter: parent.verticalCenter }
            }
        }
        Item { Layout.fillWidth: true }
        Btn { icon: "Plus"; iconSize: 16; tip: qsTr("Novo… (personagem, animação)"); onClicked: app.showNewMenu(this) }
        Sep {}
        Btn { icon: "Undo2"; iconSize: 15; enabled: editor.canUndo; tip: editor.undoLabel ? qsTr("Desfazer: %1 (Ctrl+Z)").arg(editor.undoLabel) : qsTr("Desfazer (Ctrl+Z)"); onClicked: editor.undo() }
        Btn { icon: "Redo2"; iconSize: 15; enabled: editor.canRedo; tip: editor.redoLabel ? qsTr("Refazer: %1 (Ctrl+Shift+Z)").arg(editor.redoLabel) : qsTr("Refazer (Ctrl+Shift+Z)"); onClicked: editor.redo() }
        Sep {}
        Btn { icon: "Clapperboard"; iconSize: 15; tip: qsTr("Prévia flutuante (Ctrl+Shift+V)"); onClicked: app.togglePreview() }
        Btn { icon: "PenTool"; iconSize: 15; tip: qsTr("Ajustes da mesa (caneta)"); onClicked: app.openTablet() }
        Btn {
            icon: ui.mode === "dark" ? "Moon" : ui.mode === "light" ? "Sun" : "Monitor"; iconSize: 15; tip: qsTr("Tema")
            onClicked: app.showMenu(this, [
                { label: qsTr("Seguir o sistema"), icon: "Monitor", checked: ui.mode === "system", fn: () => ui.mode = "system" },
                { label: qsTr("Claro"), icon: "Sun", checked: ui.mode === "light", fn: () => ui.mode = "light" },
                { label: qsTr("Escuro"), icon: "Moon", checked: ui.mode === "dark", fn: () => ui.mode = "dark" } ])
        }
        Btn {
            icon: "FolderOpen"; iconSize: 15; tip: qsTr("Projeto")
            onClicked: app.showMenu(this, [
                { label: qsTr("Salvar agora"), kbd: "Ctrl+S", fn: () => project.saveNow() },
                { label: qsTr("Exportar…"), icon: "Upload", kbd: "Ctrl+E", fn: () => app.openExport(), disabled: !editor.hasDoc },
                { label: qsTr("Tamanho da tela…"), icon: "Maximize2", fn: () => app.openCanvasSize(), disabled: !editor.hasDoc },
                { label: qsTr("Abrir rápido…"), kbd: "Ctrl+Shift+O", fn: () => app.openQuick() },
                { sep: true },
                { label: qsTr("Fechar projeto"), icon: "House", fn: () => project.closeProject() } ])
        }
        Sep {}
        Btn { icon: "PanelBottom"; on: layout.bottomVisible; tip: qsTr("Linha do tempo (Ctrl+Shift+Y)"); onClicked: layout.bottomVisible = !layout.bottomVisible }
        Btn { icon: "PanelRight"; on: layout.inspectorVisible; tip: qsTr("Inspector (Ctrl+Alt+0)"); onClicked: layout.inspectorVisible = !layout.inspectorVisible }
    }
}

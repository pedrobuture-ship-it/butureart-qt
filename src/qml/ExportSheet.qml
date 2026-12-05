import QtQuick
import QtQuick.Layouts
import QtQuick.Window

// Exportar para jogos: spritesheet + JSON, Godot (SpriteFrames), sequência de PNG, GIF, APNG, WebP, MP4, WebM.
Sheet {
    id: sheet
    title: qsTr("Exportar")
    okText: exporter.busy ? qsTr("Exportando…") : qsTr("Exportar")
    okEnabled: !exporter.busy && editor.tabIndex >= 0
    width: 460
    property string format: "sheet"
    property string scope: "anim"
    property real exportScale: 1
    property string result: ""
    property bool failed: false
    property var lastFiles: []
    readonly property var cur: editor.tabIndex >= 0 ? editor.tabs[editor.tabIndex] : null
    readonly property bool video: format === "mp4" || format === "webm" || format === "gif" || format === "apng" || format === "webp"
    readonly property bool sheetLike: format === "sheet" || format === "godot"

    function show() { result = ""; failed = false; outField.text = exporter.defaultOutDir(); nameField.text = ""; open() }
    // o botão principal exporta e mantém a janela aberta para mostrar o resultado
    onAccepted: sheet.doExport()
    onClosed: result = ""
    function doExport() {
        if (!cur) return
        result = ""
        exporter.run(cur.charId, scope === "anim" ? cur.animId : "", {
            format: format, scale: exportScale, trim: trimCheck.checked, padding: parseInt(padField.text || "2"),
            columns: parseInt(colsField.text || "0"), expandHolds: expandCheck.checked, outDir: outField.text, name: nameField.text,
            background: bgField.text })
    }
    Connections {
        target: exporter
        function onFinished(ok, message, files) { sheet.failed = !ok; sheet.result = message; sheet.lastFiles = files; sheet.open() }
    }

    Text { text: qsTr("Formato"); color: c.textDim; font.pixelSize: 12 }
    Seg {
        model: [ { id: "sheet", label: qsTr("Spritesheet") }, { id: "godot", label: "Godot" }, { id: "sequence", label: qsTr("PNGs") },
                 { id: "gif", label: "GIF" }, { id: "apng", label: "APNG" }, { id: "webp", label: "WebP" }, { id: "mp4", label: "MP4" }, { id: "webm", label: "WebM" } ]
        current: sheet.format; onPicked: (id) => sheet.format = id
    }
    Text { Layout.fillWidth: true; wrapMode: Text.WordWrap; color: c.textFaint; font.pixelSize: 12
           text: sheet.format === "sheet" ? qsTr("Um PNG com todos os quadros e um JSON no estilo do Aseprite, com o pivô de cada quadro e as animações como faixas.")
               : sheet.format === "godot" ? qsTr("O mesmo PNG e um SpriteFrames (.tres) pronto para o Godot 4 — jogue na pasta do projeto do jogo.")
               : sheet.format === "sequence" ? qsTr("Um PNG por quadro.")
               : qsTr("Uma animação por arquivo, na velocidade e com a repetição dela. Usa o ffmpeg.") }
    RowLayout {
        Layout.fillWidth: true; spacing: 14
        ColumnLayout {
            spacing: 4
            Text { text: qsTr("O que exportar"); color: c.textDim; font.pixelSize: 12 }
            Seg { model: [ { id: "anim", label: qsTr("Esta animação") }, { id: "all", label: qsTr("Todas do personagem") } ]
                  current: sheet.scope; onPicked: (id) => sheet.scope = id }
        }
        ColumnLayout {
            spacing: 4
            Text { text: qsTr("Escala"); color: c.textDim; font.pixelSize: 12 }
            Seg { model: [ { id: "0.25", label: "¼×" }, { id: "0.5", label: "½×" }, { id: "1", label: "1×" }, { id: "2", label: "2×" } ]
                  current: String(sheet.exportScale); onPicked: (id) => sheet.exportScale = Number(id) }
        }
    }
    RowLayout {
        Layout.fillWidth: true; spacing: 16
        Check { id: trimCheck; checked: true; text: qsTr("Cortar o espaço vazio") }
        Check { id: expandCheck; checked: false; text: qsTr("Repetir quadros longos") }
    }
    RowLayout {
        Layout.fillWidth: true; spacing: 8; visible: sheet.sheetLike
        Text { text: qsTr("Folga"); color: c.textDim; font.pixelSize: 12 }
        Pill { id: padField; Layout.preferredWidth: 46; text: "2" }
        Text { text: qsTr("Colunas (0 = uma linha por animação)"); color: c.textDim; font.pixelSize: 12 }
        Pill { id: colsField; Layout.preferredWidth: 46; text: "0" }
    }
    RowLayout {
        Layout.fillWidth: true; spacing: 8; visible: sheet.video
        Text { text: qsTr("Fundo"); color: c.textDim; font.pixelSize: 12 }
        Pill { id: bgField; Layout.preferredWidth: 100; placeholder: sheet.format === "mp4" || sheet.format === "webm" ? "#000000" : qsTr("transparente") }
    }
    Text { text: qsTr("Pasta de saída"); color: c.textDim; font.pixelSize: 12 }
    RowLayout {
        Layout.fillWidth: true; spacing: 6
        Pill { id: outField; Layout.fillWidth: true }
        Btn { icon: "FolderOpen"; text: qsTr("Escolher…"); bordered: true; tip: qsTr("Escolher a pasta"); onClicked: Window.window.pickFiles(qsTr("Pasta de saída"), {}, false, true, (p) => { outField.text = p[0]; sheet.open() }) }
    }
    Text { text: qsTr("Nome dos arquivos (vazio = nome do personagem)"); color: c.textDim; font.pixelSize: 12 }
    Pill { id: nameField; Layout.fillWidth: true }
    Rectangle {
        visible: sheet.result !== ""
        Layout.fillWidth: true; Layout.preferredHeight: msg.implicitHeight + 16; radius: 8
        color: sheet.failed ? Qt.alpha(c.danger, 0.15) : Qt.alpha(c.ok, 0.15)
        Text { id: msg; anchors { fill: parent; margins: 8 } wrapMode: Text.WordWrap; color: sheet.failed ? c.danger : c.ok; font.pixelSize: 12; text: sheet.result }
    }
    Btn { visible: !sheet.failed && sheet.result !== ""; text: qsTr("Abrir a pasta"); icon: "FolderOpen"; bordered: true; onClicked: exporter.openFolder(outField.text) }
}

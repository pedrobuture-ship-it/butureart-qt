import QtQuick
import QtQuick.Layouts

// Linha do inspector: rótulo à esquerda (78 px), controle à direita. `stacked` põe o rótulo em cima,
// para controles largos (conjuntos de botões) caberem no painel de 280 px.
GridLayout {
    id: root
    property string label
    property bool stacked: false
    default property alias content: holder.data
    Layout.fillWidth: true
    Layout.leftMargin: 12
    Layout.rightMargin: 12
    Layout.minimumHeight: 28
    columns: stacked ? 1 : 2
    columnSpacing: 8
    rowSpacing: 2
    Text { text: root.label; color: ui.c.textDim; font.pixelSize: 12; Layout.preferredWidth: root.stacked ? -1 : 78; Layout.fillWidth: root.stacked; elide: Text.ElideRight }
    RowLayout { id: holder; Layout.fillWidth: true; Layout.minimumWidth: 0; spacing: 6 }
}

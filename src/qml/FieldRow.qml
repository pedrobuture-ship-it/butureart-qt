import QtQuick
import QtQuick.Layouts

// Linha do inspector: rótulo à esquerda (84 px), controle à direita.
RowLayout {
    id: root
    property string label
    default property alias content: holder.data
    Layout.fillWidth: true
    Layout.leftMargin: 12
    Layout.rightMargin: 12
    Layout.minimumHeight: 28
    spacing: 8
    Text { text: root.label; color: ui.c.textDim; font.pixelSize: 12; Layout.preferredWidth: 78; elide: Text.ElideRight }
    RowLayout { id: holder; Layout.fillWidth: true; spacing: 6 }
}

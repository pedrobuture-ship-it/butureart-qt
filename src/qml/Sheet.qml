import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Janela modal simples (folha): título, corpo e rodapé com botões.
Popup {
    id: sheet
    property string title
    property string okText: "OK"
    property bool danger: false
    property bool showCancel: true
    property bool okEnabled: true
    default property alias body: bodyCol.data
    signal accepted()
    property var c: ui.c
    anchors.centerIn: Overlay.overlay
    modal: true
    focus: true
    padding: 0
    width: 420
    closePolicy: Popup.CloseOnEscape
    Overlay.modal: Rectangle { color: "#47000000" }
    background: Rectangle { radius: 12; color: c.bgToolbar; border.color: c.borderStrong }
    contentItem: ColumnLayout {
        spacing: 0
        Text { text: sheet.title; color: c.text; font { pixelSize: 15; weight: Font.DemiBold } Layout.margins: 18; Layout.bottomMargin: 4 }
        ColumnLayout { id: bodyCol; Layout.fillWidth: true; Layout.leftMargin: 18; Layout.rightMargin: 18; Layout.bottomMargin: 14; Layout.topMargin: 6; spacing: 10 }
        Rectangle { Layout.fillWidth: true; Layout.preferredHeight: 1; color: c.border }
        RowLayout {
            Layout.fillWidth: true; Layout.margins: 10
            Item { Layout.fillWidth: true }
            Btn { visible: sheet.showCancel; text: qsTr("Cancelar"); bordered: true; implicitHeight: 28; onClicked: sheet.close() }
            Btn { text: sheet.okText; primary: !sheet.danger; danger: false; implicitHeight: 28; enabled: sheet.okEnabled
                  onClicked: { sheet.accepted(); sheet.close() }
                  Rectangle { z: -1; anchors.fill: parent; radius: ui.radius; color: c.danger; visible: sheet.danger } }
        }
    }
}

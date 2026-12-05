import QtQuick
import QtQuick.Layouts

// Cabeçalho de seção pequeno, em caixa alta.
Item {
    id: root
    property string text
    default property alias actions: actionRow.data
    implicitHeight: 28
    implicitWidth: 100
    Text {
        anchors { left: parent.left; leftMargin: 10; verticalCenter: parent.verticalCenter; bottomMargin: -2 }
        text: root.text.toUpperCase()
        color: ui.c.textFaint
        font { pixelSize: 11; weight: Font.DemiBold; letterSpacing: 0.6 }
    }
    Row { id: actionRow; anchors { right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter } spacing: 2 }
}

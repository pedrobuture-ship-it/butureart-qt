import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

// Tela de boas-vindas: novo projeto, abrir um existente e projetos recentes.
Rectangle {
    id: root
    property var c: ui.c
    property var app: Window.window
    color: c.bgWindow
    readonly property var recent: project.recent

    Rectangle {
        anchors.centerIn: parent
        width: Math.min(760, parent.width * 0.94); height: Math.min(470, parent.height * 0.92)
        radius: 14; color: c.bgToolbar; border.color: c.border; clip: true
        RowLayout {
            anchors.fill: parent
            spacing: 0
            Rectangle {
                Layout.preferredWidth: 280; Layout.fillHeight: true; color: c.bgNav
                Rectangle { anchors.right: parent.right; width: 1; height: parent.height; color: c.border }
                ColumnLayout {
                    anchors { fill: parent; margins: 26; topMargin: 36 }
                    spacing: 10
                    Rectangle {
                        Layout.alignment: Qt.AlignHCenter; Layout.preferredWidth: 92; Layout.preferredHeight: 92; radius: 22
                        gradient: Gradient { orientation: Gradient.Horizontal
                            GradientStop { position: 0; color: "#ff9f0a" } GradientStop { position: 0.55; color: "#ff375f" } GradientStop { position: 1; color: "#5e5ce6" } }
                        Icon { anchors.centerIn: parent; name: "Brush"; size: 46; color: "white"; strokeWidth: 1.8 }
                    }
                    Text { Layout.alignment: Qt.AlignHCenter; Layout.topMargin: 6; text: "ButureArt"; color: c.text; font { pixelSize: 24; weight: Font.DemiBold } }
                    Text { Layout.alignment: Qt.AlignHCenter; Layout.bottomMargin: 14; horizontalAlignment: Text.AlignHCenter; Layout.fillWidth: true; wrapMode: Text.WordWrap
                           text: qsTr("Personagens, animações e mapas 2D\npara a sua mesa Wacom"); color: c.textDim; font.pixelSize: 13 }
                    Btn { Layout.fillWidth: true; implicitHeight: 34; icon: "FilePlus2"; text: qsTr("Novo projeto…"); onClicked: app.newProject() }
                    Btn { Layout.fillWidth: true; implicitHeight: 34; icon: "FolderOpen"; text: qsTr("Abrir em %1").arg(project.projectsDir.replace(/^.*\//, "~/") ); onClicked: app.openProjectMenu(this) }
                    Item { Layout.fillHeight: true }
                    Btn { Layout.fillWidth: true; icon: "PenTool"; text: qsTr("Ajustes da mesa"); dim: true; onClicked: app.openTablet() }
                }
            }
            ColumnLayout {
                Layout.fillWidth: true; Layout.fillHeight: true; Layout.margins: 14; spacing: 0
                SectionHeader { Layout.fillWidth: true; text: qsTr("Recentes") }
                ListView {
                    Layout.fillWidth: true; Layout.fillHeight: true; clip: true
                    model: root.recent
                    delegate: Rectangle {
                        required property var modelData
                        width: ListView.view.width; height: 52; radius: 8
                        color: ma.containsMouse ? c.bgHover : "transparent"
                        Row {
                            anchors { fill: parent; leftMargin: 12 }
                            spacing: 10
                            Icon { anchors.verticalCenter: parent.verticalCenter; name: "Folder"; size: 22; color: c.accent; strokeWidth: 1.6 }
                            Column {
                                anchors.verticalCenter: parent.verticalCenter; width: parent.width - 50
                                Text { text: modelData.name; color: c.text; font { pixelSize: 14; weight: Font.Medium } width: parent.width; elide: Text.ElideRight }
                                Text { text: modelData.path.replace("/home/" + modelData.path.split("/")[2], "~"); color: c.textFaint; font.pixelSize: 11; width: parent.width; elide: Text.ElideMiddle }
                            }
                        }
                        MouseArea { id: ma; anchors.fill: parent; hoverEnabled: true; onClicked: app.openProjectPath(modelData.path) }
                    }
                    Text { visible: parent.count === 0; anchors.centerIn: parent; text: qsTr("Nenhum projeto recente."); color: c.textDim; font.pixelSize: 13 }
                }
            }
        }
    }
}

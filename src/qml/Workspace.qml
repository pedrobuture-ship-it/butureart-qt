import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtCore

// O espaço de trabalho: toolbar, navegador | editor + linha do tempo | inspector, e a barra de estado.
ColumnLayout {
    id: root
    property var c: ui.c
    property Settings layout
    property alias editorArea: editorArea
    spacing: 0

    Toolbar { Layout.fillWidth: true; layout: root.layout }

    RowLayout {
        Layout.fillWidth: true; Layout.fillHeight: true
        spacing: 0

        Navigator {
            id: nav
            visible: root.layout.navVisible
            Layout.preferredWidth: root.layout.navW; Layout.fillHeight: true
        }
        Splitter {
            visible: nav.visible; Layout.fillHeight: true
            property real w0: 0
            onDragStarted: w0 = root.layout.navW
            onDragged: (d) => root.layout.navW = Math.max(170, Math.min(460, w0 + d))
        }
        ColumnLayout {
            Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumWidth: 320
            spacing: 0
            EditorArea { id: editorArea; Layout.fillWidth: true; Layout.fillHeight: true; Layout.minimumHeight: 160 }
            Splitter {
                vertical: false; visible: tl.visible; Layout.fillWidth: true
                property real h0: 0
                onDragStarted: h0 = root.layout.bottomH
                onDragged: (d) => root.layout.bottomH = Math.max(110, Math.min(420, h0 - d))
            }
            Timeline { id: tl; visible: root.layout.bottomVisible; Layout.fillWidth: true; Layout.preferredHeight: root.layout.bottomH }
        }
        Splitter {
            visible: insp.visible; Layout.fillHeight: true
            property real w0: 0
            onDragStarted: w0 = root.layout.inspW
            onDragged: (d) => root.layout.inspW = Math.max(220, Math.min(460, w0 - d))
        }
        Inspector {
            id: insp
            visible: root.layout.inspectorVisible
            Layout.preferredWidth: root.layout.inspW; Layout.fillHeight: true
        }
    }

    // barra de estado
    Rectangle {
        Layout.fillWidth: true; Layout.preferredHeight: 22; color: c.bgToolbar
        Rectangle { anchors.top: parent.top; width: parent.width; height: 1; color: c.border }
        RowLayout {
            anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
            spacing: 14
            Text { text: editor.hasDoc ? editor.docWidth + " × " + editor.docHeight + " px" : ""; color: c.textDim; font.pixelSize: 11 }
            Text { text: editor.hasDoc ? qsTr("Quadro %1 de %2").arg(editor.frame + 1).arg(editor.frameCount) : ""; color: c.textDim; font.pixelSize: 11 }
            Text { text: editor.hasDoc ? qsTr("Zoom %1%").arg(Math.round(editorArea.canvas.zoom * 100)) : ""; color: c.textDim; font.pixelSize: 11 }
            Item { Layout.fillWidth: true }
            Text {
                text: editor.pen.inRange ? qsTr("Caneta: pressão %1  ·  %2 amostras/s").arg(editor.pen.pressure.toFixed(2)).arg(Math.round(editor.pen.rate)) : qsTr("Caneta fora de alcance")
                color: editor.pen.inRange ? c.ok : c.textFaint; font.pixelSize: 11
            }
        }
    }
}

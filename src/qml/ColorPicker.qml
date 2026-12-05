import QtQuick
import QtQuick.Layouts

// Seletor de cor: quadrado de saturação/valor, barra de matiz, hex e amostras.
ColumnLayout {
    id: root
    property color value: "#000000"
    property var swatches: []
    signal picked(color value)
    signal swatchAdded(color value)
    property var c: ui.c
    spacing: 8

    // h/s/v locais (a cor pura perde o matiz quando s=0 ou v=0)
    property real h: 0.58
    property real s: 0
    property real v: 0
    property bool internal: false
    onValueChanged: {
        if (internal) return
        const col = Qt.color(value)
        if (col.hsvSaturation > 0.001 && col.hsvValue > 0.001) h = col.hsvHue < 0 ? h : col.hsvHue
        s = col.hsvSaturation
        v = col.hsvValue
    }
    function emitColor() { internal = true; root.picked(Qt.hsva(h, s, v, 1)); internal = false }

    Item {
        Layout.fillWidth: true; Layout.preferredHeight: 130
        Rectangle {
            anchors.fill: parent; radius: 7; border.color: c.border
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: "#ffffff" }
                GradientStop { position: 1; color: Qt.hsva(root.h, 1, 1, 1) }
            }
        }
        Rectangle {
            anchors.fill: parent; radius: 7
            gradient: Gradient { GradientStop { position: 0; color: "#00000000" } GradientStop { position: 1; color: "#000000" } }
        }
        Rectangle {
            x: root.s * parent.width - 6.5; y: (1 - root.v) * parent.height - 6.5; width: 13; height: 13; radius: 7
            color: "transparent"; border.color: "white"; border.width: 2
            Rectangle { anchors.fill: parent; anchors.margins: -1; radius: 8; color: "transparent"; border.color: "#80000000" }
        }
        MouseArea {
            anchors.fill: parent; preventStealing: true
            function pick(m) { root.s = Math.max(0, Math.min(1, m.x / width)); root.v = 1 - Math.max(0, Math.min(1, m.y / height)); root.emitColor() }
            onPressed: (m) => pick(m)
            onPositionChanged: (m) => { if (pressed) pick(m) }
        }
    }
    Item {
        Layout.fillWidth: true; Layout.preferredHeight: 12
        Rectangle {
            anchors.fill: parent; radius: 6; border.color: c.border
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: "#ff0000" } GradientStop { position: 0.17; color: "#ffff00" }
                GradientStop { position: 0.33; color: "#00ff00" } GradientStop { position: 0.5; color: "#00ffff" }
                GradientStop { position: 0.67; color: "#0000ff" } GradientStop { position: 0.83; color: "#ff00ff" }
                GradientStop { position: 1.0; color: "#ff0000" }
            }
        }
        Rectangle { x: root.h * (parent.width - 13); y: -0.5; width: 13; height: 13; radius: 7; color: Qt.hsva(root.h, 1, 1, 1); border.color: "white"; border.width: 2 }
        MouseArea {
            anchors.fill: parent; preventStealing: true
            function pick(m) { root.h = Math.max(0, Math.min(0.9999, m.x / width)); if (root.s === 0) root.s = 1; if (root.v === 0) root.v = 1; root.emitColor() }
            onPressed: (m) => pick(m)
            onPositionChanged: (m) => { if (pressed) pick(m) }
        }
    }
    RowLayout {
        spacing: 8
        Rectangle { Layout.preferredWidth: 30; Layout.preferredHeight: 24; radius: 5; color: root.value; border.color: c.borderStrong }
        Pill {
            id: hex
            Layout.fillWidth: true
            text: Qt.color(root.value).toString().toUpperCase()
            onAccepted: { const t = text.startsWith("#") ? text : "#" + text; if (/^#[0-9a-fA-F]{6}$/.test(t)) root.picked(t) }
            Connections { target: root; function onValueChanged() { if (!hex.activeFocus) hex.text = Qt.color(root.value).toString().toUpperCase() } }
        }
        Btn { icon: "Plus"; small: true; tip: qsTr("Guardar nas amostras"); bordered: true; onClicked: root.swatchAdded(root.value) }
    }
    Flow {
        Layout.fillWidth: true; spacing: 5
        Repeater {
            model: root.swatches
            Rectangle {
                required property string modelData
                width: 20; height: 20; radius: 5; color: modelData; border.color: c.borderStrong
                property bool outline: Qt.color(root.value).toString() === Qt.color(modelData).toString()
                Rectangle { visible: parent.outline; anchors.fill: parent; anchors.margins: -3; radius: 7; color: "transparent"; border.color: c.accent; border.width: 2 }
                MouseArea { anchors.fill: parent; onClicked: root.picked(modelData) }
            }
        }
    }
}

import QtQuick
import QtQuick.Shapes
import "Icons.js" as Icons

// Ícone Lucide (24x24, traço 2) desenhado como forma vetorial, na cor pedida.
Item {
    id: root
    property string name
    property real size: 16
    property color color: "white"
    property real strokeWidth: 2
    property bool filled: false
    implicitWidth: size
    implicitHeight: size

    Shape {
        width: 24; height: 24
        scale: root.size / 24
        transformOrigin: Item.TopLeft
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            strokeColor: root.color
            strokeWidth: root.strokeWidth
            fillColor: root.filled ? root.color : "transparent"
            capStyle: ShapePath.RoundCap
            joinStyle: ShapePath.RoundJoin
            PathSvg { path: (Icons.paths[root.name] || []).join(" ") }
        }
    }
}

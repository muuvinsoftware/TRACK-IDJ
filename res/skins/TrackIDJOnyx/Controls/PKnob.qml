import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Shapes
import "../Theme"

// Rotary knob bound to the normalized parameter (0..1) of a Mixxx control.
// Drag vertically to change, double click to reset to the center/default.
Item {
    id: root

    required property string group
    required property string key
    property real resetParameter: 0.5
    property bool bipolar: false
    property color arcColor: Theme.accent
    property string label: ""
    readonly property real parameter: proxy.parameter

    implicitWidth: 30
    implicitHeight: 30

    Mixxx.ControlProxy {
        id: proxy

        group: root.group
        key: root.key
    }

    Rectangle {
        id: body

        anchors.centerIn: parent
        width: Math.min(root.width, root.height) - 6
        height: width
        radius: width / 2
        color: Theme.knobBody
        border.color: Theme.border
        // Acabamento profissional: corpo com leve volume (luz de cima)
        gradient: Gradient {
            GradientStop {
                position: 0.0
                color: Qt.lighter(Theme.knobBody, 1.35)
            }
            GradientStop {
                position: 1.0
                color: Qt.darker(Theme.knobBody, 1.15)
            }
        }

        // Relevo 3D do knob: sombra embaixo, luz no topo e aresta clara
        Rectangle {
            z: -1
            y: 2
            width: parent.width
            height: parent.height
            radius: width / 2
            color: "#000000"
            opacity: 0.6
        }
        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: "transparent"
            border.width: 1
            border.color: Qt.rgba(0, 0, 0, 0.6)
        }
        Rectangle {
            anchors.fill: parent
            anchors.margins: 1
            radius: width / 2
            gradient: Gradient {
                GradientStop {
                    position: 0.0
                    color: Qt.rgba(1, 1, 1, 0.14)
                }
                GradientStop {
                    position: 0.5
                    color: Qt.rgba(1, 1, 1, 0.0)
                }
                GradientStop {
                    position: 1.0
                    color: Qt.rgba(0, 0, 0, 0.22)
                }
            }
            border.width: 1
            border.color: Qt.rgba(1, 1, 1, 0.08)
        }

        Rectangle {
            // Pointer
            width: 2
            height: body.height / 2 - 3
            radius: 1
            color: Theme.text
            // Smooth edges at every angle
            antialiasing: true
            x: body.width / 2 - width / 2
            y: 3
            transform: Rotation {
                origin.x: 1
                origin.y: body.height / 2 - 3
                angle: -135 + root.parameter * 270
            }
        }
    }

    Shape {
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer

        // Trilho do arco (o curso todo, discreto), como nos programas
        // profissionais
        ShapePath {
            fillColor: "transparent"
            strokeColor: Theme.border
            strokeWidth: 2
            capStyle: ShapePath.RoundCap

            PathAngleArc {
                centerX: root.width / 2
                centerY: root.height / 2
                radiusX: Math.min(root.width, root.height) / 2 - 1
                radiusY: radiusX
                startAngle: 135
                sweepAngle: 270
            }
        }
        ShapePath {
            fillColor: "transparent"
            strokeColor: root.arcColor
            strokeWidth: 2
            capStyle: ShapePath.RoundCap

            PathAngleArc {
                centerX: root.width / 2
                centerY: root.height / 2
                radiusX: Math.min(root.width, root.height) / 2 - 1
                radiusY: radiusX
                // Angles in degrees, 0 = 3 o'clock
                startAngle: root.bipolar ? -90 : 135
                sweepAngle: root.bipolar ? (root.parameter - 0.5) * 270 : root.parameter * 270
            }
        }
    }

    Text {
        renderType: Text.NativeRendering
        anchors.top: parent.bottom
        anchors.horizontalCenter: parent.horizontalCenter
        visible: root.label !== ""
        text: root.label
        color: Theme.textDim
        font.pixelSize: Theme.fontSmall - 1
    }

    MouseArea {
        property real lastY: 0

        anchors.fill: parent
        cursorShape: Qt.SizeVerCursor

        onPressed: function(mouse) {
            lastY = mouse.y;
        }
        onPositionChanged: function(mouse) {
            // Each move adds its own distance: SHIFT (fine) can be pressed
            // or released while turning without a jump
            const sensitivity = (mouse.modifiers & Qt.ShiftModifier) ? 600 : 150;
            proxy.parameter = Math.max(0, Math.min(1, proxy.parameter + (lastY - mouse.y) / sensitivity));
            lastY = mouse.y;
        }
        onDoubleClicked: proxy.parameter = root.resetParameter
        onWheel: function(wheel) {
            // SHIFT: fine steps, like the drag
            const step = (wheel.modifiers & Qt.ShiftModifier) ? 0.005 : 0.02;
            proxy.parameter = Math.max(0, Math.min(1, proxy.parameter + wheel.angleDelta.y / 120 * step));
        }
    }
}

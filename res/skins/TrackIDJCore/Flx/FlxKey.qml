import QtQuick
import "../Controls"
import "../Theme"

// A key of the DDJ-FLX4 body, with its label below and the function it has
// with SHIFT in small gray type under it, like the print on the hardware.
//  - "round": orange round key (IN, OUT, ON/OFF)
//  - "small": small dark round key that lights orange (4 BEAT/EXIT)
//  - "outline": key with an orange outline that fills when lit (pad modes,
//    channel CUE, BEAT SYNC, master CUE)
//  - "dark": dark key (◀ ▶, SHIFT, LOAD, FX SELECT)
//  - "big": big round key with a colored outline (CUE, PLAY/PAUSE)
Item {
    id: root

    property string style: "dark"
    property string text: ""
    property string caption: ""
    property string shiftCaption: ""
    property bool lit: false
    property color tint: Theme.flxOrange
    property real s: 1
    readonly property int labelSize: Math.max(8, Math.round((root.style === "big" ? 12 : 10) * root.s))
    property real keyWidth: 40 * s
    property real keyHeight: 22 * s
    // The key takes the whole width given by the layout (pad mode keys)
    property bool fillWidth: false
    readonly property bool down: mouseArea.pressed

    signal pressed
    signal released
    signal clicked
    signal rightClicked

    readonly property bool roundKey: style === "round" || style === "small" || style === "big"

    implicitWidth: Math.max(root.fillWidth ? root.keyWidth : key.width,
            captionText.visible ? captionText.implicitWidth : 0,
            shiftText.visible ? shiftText.implicitWidth : 0)
    implicitHeight: key.height + (captionText.visible ? captionText.height + 2 * s : 0) +
            (shiftText.visible ? shiftText.height : 0)

    Rectangle {
        id: key

        anchors.horizontalCenter: parent.horizontalCenter
        width: root.roundKey ? Math.min(root.keyWidth, root.keyHeight)
                : (root.fillWidth ? root.width : root.keyWidth)
        height: root.keyHeight
        radius: root.roundKey ? height / 2 : 5 * root.s
        // Tecla branca: face branca pura, sem sombreado
        readonly property bool whiteFace: key.color.hslLightness > 0.8
        // Acabamento profissional: leve degrade (luz de cima)
        gradient: Gradient {
            GradientStop {
                position: 0.0
                color: key.whiteFace ? key.color : Qt.lighter(key.color, 1.14)
            }
            GradientStop {
                position: 1.0
                color: key.whiteFace ? key.color : Qt.darker(key.color, 1.10)
            }
        }
        color: {
            switch (root.style) {
            case "round":
                return root.down ? Qt.darker(root.tint, 1.25) : root.tint;
            case "small":
                return root.lit ? root.tint : (root.down ? "#282a2e" : "#2c2f33");
            case "outline":
                return root.lit ? root.tint : (root.down ? Theme.flxOrangeDark : Theme.flxKey);
            case "big":
                return root.lit ? Qt.darker(root.tint, 2.2) : (root.down ? "#282a2e" : Theme.flxKey);
            default:
                return root.lit ? "#e4e6e9" : (root.down ? "#282a2e" : Theme.flxKey);
            }
        }
        border.width: Math.round(root.style === "big" ? 2 * root.s : Math.max(1, 1.2 * root.s))
        border.color: {
            switch (root.style) {
            case "round":
                return root.lit ? "#ffffff" : Qt.lighter(root.tint, 1.15);
            case "small":
                return "#484c53";
            case "outline":
            case "big":
                return root.tint;
            default:
                return mouseArea.containsMouse ? "#7d8188" : Theme.flxKeyBorder;
            }
        }

        // Relevo 3D: sombra projetada, luz de cima e arestas
        KeyShadow {
            radius: key.radius
            pressed: root.down
            lit: root.lit
            glowColor: root.tint
        }
        Bevel3D {
            radius: key.radius
            pressed: root.down
            lit: root.lit
            lightFace: key.whiteFace
        }

        TextMetrics {
            id: labelMetrics

            text: root.text
            font.family: Theme.fontFamily
            font.pixelSize: root.labelSize
            font.bold: true
        }

        Text {
            renderType: Text.NativeRendering
            anchors.centerIn: parent
            width: parent.width - 4
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            visible: root.text !== ""
            text: root.text
            color: {
                if (root.style === "outline") {
                    return root.lit ? "#1b1b1b" : root.tint;
                }
                if (root.style === "big") {
                    return root.tint;
                }
                if (root.style === "round") {
                    return "#1b1b1b";
                }
                return root.lit ? "#1a1c1f" : Theme.flxLabel;
            }
            font.family: Theme.fontFamily
            // Longer texts (translations) get a smaller font instead of "..."
            font.pixelSize: Math.max(6, Math.min(root.labelSize,
                    Math.floor(root.labelSize * width / Math.max(1, labelMetrics.advanceWidth))))
            font.bold: true
        }

        MouseArea {
            id: mouseArea

            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            onPressed: function(mouse) {
                if (mouse.button === Qt.RightButton) {
                    root.rightClicked();
                    return;
                }
                root.pressed();
            }
            onReleased: function(mouse) {
                if (mouse.button === Qt.RightButton) {
                    return;
                }
                root.released();
                if (containsMouse) {
                    root.clicked();
                }
            }
            // A press taken away (window loses focus, a system dialog) still
            // releases the key: a momentary key never stays held
            onCanceled: root.released()
        }
    }

    Text {
        renderType: Text.NativeRendering
        id: captionText

        anchors.top: key.bottom
        anchors.topMargin: 2 * root.s
        anchors.horizontalCenter: parent.horizontalCenter
        visible: root.caption !== ""
        text: root.caption
        color: Theme.flxLabel
        font.family: Theme.fontFamily
        font.pixelSize: Math.max(8, Math.round(10 * root.s))
        font.bold: true
    }
    Text {
        renderType: Text.NativeRendering
        id: shiftText

        anchors.top: captionText.visible ? captionText.bottom : key.bottom
        anchors.topMargin: captionText.visible ? 0 : 2 * root.s
        anchors.horizontalCenter: parent.horizontalCenter
        visible: root.shiftCaption !== ""
        text: root.shiftCaption
        color: Theme.flxShiftLabel
        font.family: Theme.fontFamily
        font.pixelSize: Math.max(8, Math.round(9 * root.s))
    }
}

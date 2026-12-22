import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Flat button bound to a Mixxx control.
//  - momentary (default): sets the control to 1 while pressed
//  - toggle: flips the control on each click
// The lit state follows displayKey (or key when empty).
Rectangle {
    id: root

    property string group: ""
    property string key: ""
    property string displayKey: ""
    property string rightClickKey: ""
    property bool toggle: false
    property string text: ""
    property color activeColor: Theme.accent
    property color inactiveColor: Theme.button
    property color textColor: Theme.buttonText
    property color activeTextColor: "white"
    property int fontSize: Theme.fontSmall
    property bool bold: true
    // Allows using the button without a control (e.g. for skin state)
    property bool checked: false
    readonly property bool hasControl: group !== "" && key !== ""
    readonly property bool active: hasControl ? displayProxy.value > 0 : checked
    readonly property bool pressed: mouseArea.pressed

    signal clicked
    signal rightClicked

    radius: Theme.radius + 1
    color: active ? activeColor : (pressed ? Qt.lighter(inactiveColor, 1.4) : (mouseArea.containsMouse ? Qt.lighter(inactiveColor, 1.15) : inactiveColor))
    border.color: active ? Qt.lighter(activeColor, 1.2)
            : (Theme.buttonBorder.hslLightness > 0.5 ? Qt.darker(Theme.buttonBorder, 1.12) : Qt.lighter(Theme.buttonBorder, 1.45))
    border.width: 1
    // Acabamento profissional: leve degrade de cima para baixo, brilho fino
    // no topo e transicao suave de cor (o tamanho e a posicao nao mudam)
    Behavior on color {
        ColorAnimation {
            duration: 90
        }
    }
    implicitWidth: Math.max(36, Math.ceil(labelMetrics.advanceWidth) + 12)
    implicitHeight: 24

    Mixxx.ControlProxy {
        id: controlProxy

        group: root.hasControl ? root.group : "[App]"
        key: root.hasControl ? root.key : "num_decks"
    }
    Mixxx.ControlProxy {
        id: displayProxy

        group: root.hasControl ? root.group : "[App]"
        key: root.hasControl ? (root.displayKey !== "" ? root.displayKey : root.key) : "num_decks"
    }
    Mixxx.ControlProxy {
        id: rightClickProxy

        group: root.hasControl && root.rightClickKey !== "" ? root.group : "[App]"
        key: root.hasControl && root.rightClickKey !== "" ? root.rightClickKey : "num_decks"
    }

    // Soft light from above and a darker bottom edge, so the keys look
    // pressable without heavy borders

    TextMetrics {
        id: labelMetrics

        // The widest line counts for two line labels
        text: root.text.split("\n").reduce((a, b) => b.length > a.length ? b : a, "")
        font.pixelSize: root.fontSize
        font.family: Theme.fontFamily
        font.weight: root.bold ? Font.DemiBold : Font.Normal
    }

    // Brilho fino no topo
    Rectangle {
        x: root.radius
        y: 1
        width: Math.max(0, root.width - 2 * root.radius)
        height: 1
        color: "#ffffff"
        opacity: root.pressed ? 0.0 : 0.07
    }

    Text {
        renderType: Text.NativeRendering
        id: label

        anchors.centerIn: parent
        width: parent.width - 4
        elide: Text.ElideRight
        horizontalAlignment: Text.AlignHCenter
        lineHeight: 0.9
        text: root.text
        color: root.active ? root.activeTextColor : root.textColor
        // Longer texts (translations) get a smaller font instead of "..."
        font.pixelSize: Math.max(6, Math.min(root.fontSize,
                Math.floor(root.fontSize * width / Math.max(1, labelMetrics.advanceWidth))))
        font.family: Theme.fontFamily
        font.weight: root.bold ? Font.DemiBold : Font.Normal
    }

    MouseArea {
        id: mouseArea

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        acceptedButtons: Qt.LeftButton | Qt.RightButton

        // Releases a momentary control. Also when the press is taken away
        // (window loses focus, a system dialog, a touch that leaves the
        // window): a momentary key never stays held
        function releaseControls(button) {
            if (button === Qt.RightButton) {
                if (root.hasControl && root.rightClickKey !== "") {
                    rightClickProxy.value = 0;
                }
                return;
            }
            if (root.hasControl && !root.toggle) {
                controlProxy.value = 0;
            }
        }

        onPressed: function(mouse) {
            if (mouse.button === Qt.RightButton) {
                if (root.hasControl && root.rightClickKey !== "") {
                    rightClickProxy.value = 1;
                }
                root.rightClicked();
                return;
            }
            if (!root.hasControl) {
                return;
            }
            if (root.toggle) {
                controlProxy.value = controlProxy.value > 0 ? 0 : 1;
            } else {
                controlProxy.value = 1;
            }
        }
        onReleased: function(mouse) {
            releaseControls(mouse.button);
            // A click counts only when released over the button (dragging
            // off it cancels, as on the desktop)
            if (mouse.button !== Qt.RightButton && containsMouse) {
                root.clicked();
            }
        }
        onCanceled: {
            releaseControls(Qt.LeftButton);
            releaseControls(Qt.RightButton);
        }
    }
}

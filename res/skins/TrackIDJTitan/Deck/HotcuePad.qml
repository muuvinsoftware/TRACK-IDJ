import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Hot cue pad: filled with the hot cue color, the number in the middle and
// the cue time in the bottom right corner. Empty pads show a "+". Click to
// set/jump (like a controller pad), right click to clear.
Rectangle {
    id: root

    required property string group
    required property int number

    readonly property bool isSet: statusProxy.value > 0
    readonly property color cueColor: colorProxy.value >= 0
            ? "#" + Math.round(colorProxy.value).toString(16).padStart(6, "0")
            : Theme.deck1Accent
    readonly property real cueSeconds: sampleRateProxy.value > 0 && positionProxy.value >= 0
            ? positionProxy.value / (2 * sampleRateProxy.value)
            : -1
    // Dark text on light hot cue colors (yellow, light green, ...)
    readonly property bool lightColor: (0.299 * cueColor.r + 0.587 * cueColor.g + 0.114 * cueColor.b) > 0.6

    function formatTime(seconds) {
        const minutes = Math.floor(seconds / 60);
        const rest = Math.floor(seconds - minutes * 60);
        return minutes + ":" + rest.toString().padStart(2, "0");
    }

    radius: 2
    // Acabamento profissional: leve degrade (luz de cima), sem mudar tamanho
    gradient: Gradient {
        GradientStop {
            position: 0.0
            color: Qt.lighter(root.color, 1.14)
        }
        GradientStop {
            position: 1.0
            color: Qt.darker(root.color, 1.1)
        }
    }
    color: isSet ? (mouseArea.pressed ? Qt.darker(cueColor, 1.3) : cueColor)
                 : (mouseArea.pressed ? Theme.buttonHover : Theme.padEmpty)
    border.color: isSet ? Qt.lighter(cueColor, 1.15) : Theme.padBorder
    border.width: 1

    Mixxx.ControlProxy {
        id: activateProxy

        group: root.group
        key: "hotcue_" + root.number + "_activate"
    }
    Mixxx.ControlProxy {
        id: clearProxy

        group: root.group
        key: "hotcue_" + root.number + "_clear"
    }
    Mixxx.ControlProxy {
        id: statusProxy

        group: root.group
        key: "hotcue_" + root.number + "_status"
    }
    Mixxx.ControlProxy {
        id: colorProxy

        group: root.group
        key: "hotcue_" + root.number + "_color"
    }
    Mixxx.ControlProxy {
        id: positionProxy

        group: root.group
        key: "hotcue_" + root.number + "_position"
    }
    Mixxx.ControlProxy {
        id: sampleRateProxy

        group: root.group
        key: "track_samplerate"
    }

    Text {
        renderType: Text.NativeRendering
        anchors.centerIn: parent
        text: root.isSet ? root.number : "+"
        color: root.isSet ? (root.lightColor ? "#111111" : "#ffffff") : Theme.textDim
        font.family: Theme.fontFamily
        font.pixelSize: Math.max(12, Math.round(root.height * (root.isSet ? 0.38 : 0.5)))
        font.weight: root.isSet ? Font.DemiBold : Font.Light
    }
    Text {
        renderType: Text.NativeRendering
        visible: root.isSet && root.cueSeconds >= 0 && root.height >= 24
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 4
        anchors.bottomMargin: 2
        text: root.formatTime(root.cueSeconds)
        color: root.lightColor ? "#222222" : "#f0f0f0"
        font.family: Theme.fontFamily
        font.pixelSize: Math.max(8, Math.round(root.height * 0.22))
    }

    MouseArea {
        id: mouseArea

        anchors.fill: parent
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: function(mouse) {
            if (mouse.button === Qt.RightButton) {
                clearProxy.value = 1;
                clearProxy.value = 0;
            } else {
                activateProxy.value = 1;
            }
        }
        onReleased: function(mouse) {
            if (mouse.button === Qt.LeftButton) {
                activateProxy.value = 0;
            }
        }
    }
}

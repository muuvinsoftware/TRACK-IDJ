import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Botao da Aura: preto, borda grafite de 1 px e, quando ligado, borda e texto
// na cor do deck sobre um fundo levemente tingido. Liga a um controle do Mixxx
// (o mesmo que a FLX4 aciona), entao acende junto com a controladora.
Rectangle {
    id: root

    property string group: ""
    property string key: ""
    // Controle que diz se o botao esta aceso (ex.: play_indicator)
    property string displayKey: ""
    // Controle do clique direito (ex.: ajuste fino da grid); vazio: so esquerdo
    property string rightClickKey: ""
    property bool toggle: false
    property string text: ""
    property color accent: Theme.accent
    property real fontSize: 11
    // Botao sem controle: aceso por esta propriedade
    property bool checked: false
    readonly property bool hasControl: group !== "" && key !== ""
    readonly property bool active: hasControl ? displayProxy.value > 0 : checked

    signal clicked

    radius: 4
    color: root.active ? Qt.tint("#000000", Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.16))
            : (mouse.pressed ? "#141414" : (mouse.containsMouse ? "#0b0b0b" : "#050505"))
    border.width: 1
    border.color: root.active ? Qt.rgba(root.accent.r, root.accent.g, root.accent.b, 0.75) : "#242424"

    Behavior on color {
        ColorAnimation {
            duration: 90
        }
    }

    Mixxx.ControlProxy {
        id: controlProxy

        group: root.group
        key: root.key
    }
    Mixxx.ControlProxy {
        id: rightClickProxy

        group: root.group
        key: root.rightClickKey !== "" ? root.rightClickKey : root.key
    }
    Mixxx.ControlProxy {
        id: displayProxy

        group: root.group
        key: root.displayKey !== "" ? root.displayKey : root.key
    }

    Text {
        renderType: Text.NativeRendering
        anchors.fill: parent
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        text: root.text
        color: root.active ? root.accent : "#a8a8a8"
        font.family: Theme.fontFamily
        font.pixelSize: Math.max(8, Math.round(root.fontSize))
        font.weight: Font.DemiBold
        font.letterSpacing: 0.4
        elide: Text.ElideRight
    }

    MouseArea {
        id: mouse

        anchors.fill: parent
        hoverEnabled: true
        cursorShape: Qt.PointingHandCursor
        acceptedButtons: root.rightClickKey !== "" ? (Qt.LeftButton | Qt.RightButton) : Qt.LeftButton
        onPressed: mouse => {
            if (mouse.button === Qt.RightButton) {
                rightClickProxy.value = 1;
            } else if (root.hasControl && !root.toggle) {
                controlProxy.value = 1;
            }
        }
        onReleased: mouse => {
            if (mouse.button === Qt.RightButton) {
                rightClickProxy.value = 0;
            } else if (root.hasControl && !root.toggle) {
                controlProxy.value = 0;
            }
        }
        onCanceled: {
            if (root.rightClickKey !== "") {
                rightClickProxy.value = 0;
            }
            if (root.hasControl && !root.toggle) {
                controlProxy.value = 0;
            }
        }
        onClicked: mouse => {
            if (mouse.button === Qt.RightButton) {
                return;
            }
            if (root.hasControl && root.toggle) {
                controlProxy.value = controlProxy.value > 0 ? 0 : 1;
            }
            root.clicked();
        }
    }
}

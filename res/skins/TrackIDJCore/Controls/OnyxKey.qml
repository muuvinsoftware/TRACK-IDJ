import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Tecla plana da TRACK IDJ ONYX: caixa preta com texto ou icone, acesa em azul.
// Ligada a um controle do TRACK IDJ (o mesmo que a DDJ-FLX4 usa), ou livre
// (sinal clicked) quando group/key ficam vazios.
//  - momentanea (padrao): 1 enquanto pressionada
//  - toggle: inverte a cada clique
//  - trigger: manda 1 e 0 num clique (botoes de acao)
Rectangle {
    id: root

    property string group: ""
    property string key: ""
    property string displayKey: ""
    property bool toggle: false
    property bool trigger: false
    property string text: ""
    property string icon: ""
    property real iconScale: 0.7
    property int fontSize: 12
    property bool bold: false
    property bool checked: false
    property color baseColor: Theme.button
    property color litColor: Theme.accent
    property color textColor: Theme.buttonText
    property color litTextColor: "#ffffff"
    property color outline: Theme.buttonBorder
    readonly property bool hasControl: group !== "" && key !== ""
    readonly property bool lit: (hasControl ? displayProxy.value > 0 : false) || checked
    readonly property bool pressed: mouse.pressed

    signal clicked
    signal rightClicked

    radius: 3
    antialiasing: true
    color: lit ? litColor : (pressed ? Qt.lighter(baseColor, 1.5) : (mouse.containsMouse ? Qt.lighter(baseColor, 1.22) : baseColor))
    border.width: outline.a > 0 ? 1 : 0
    border.color: lit ? Qt.lighter(litColor, 1.15) : outline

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

    OnyxIcon {
        visible: root.icon !== ""
        anchors.centerIn: parent
        width: Math.min(parent.width, parent.height) * root.iconScale
        height: width
        name: root.icon
        color: root.lit ? root.litTextColor : root.textColor
    }
    Text {
        renderType: Text.NativeRendering
        visible: root.text !== ""
        anchors.centerIn: parent
        width: parent.width - 4
        horizontalAlignment: Text.AlignHCenter
        elide: Text.ElideRight
        text: root.text
        color: root.lit ? root.litTextColor : root.textColor
        font.family: Theme.fontFamily
        font.pixelSize: root.fontSize
        font.weight: root.bold ? Font.Bold : Font.DemiBold
        font.letterSpacing: 0.4
    }
    MouseArea {
        id: mouse

        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        cursorShape: Qt.PointingHandCursor
        onPressed: function(event) {
            if (event.button === Qt.LeftButton && root.hasControl && !root.toggle && !root.trigger) {
                controlProxy.value = 1;
            }
        }
        onReleased: function(event) {
            if (event.button === Qt.LeftButton && root.hasControl && !root.toggle && !root.trigger) {
                controlProxy.value = 0;
            }
        }
        onCanceled: {
            if (root.hasControl && !root.toggle && !root.trigger) {
                controlProxy.value = 0;
            }
        }
        onClicked: function(event) {
            if (event.button === Qt.RightButton) {
                root.rightClicked();
                return;
            }
            if (root.hasControl && root.toggle) {
                controlProxy.value = controlProxy.value > 0 ? 0 : 1;
            } else if (root.hasControl && root.trigger) {
                controlProxy.value = 1;
                controlProxy.value = 0;
            }
            root.clicked();
        }
    }
}

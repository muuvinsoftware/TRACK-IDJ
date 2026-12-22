import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import "../Controls"
import "../Theme"
import "../../../qml/Effects" as SharedEffects

// Faixa entre as waveforms e os decks: FX 1 a esquerda, o medidor de fase no
// meio e FX 2 a direita. Cada unidade: os decks em que ela atua (1, 2), o
// efeito, ON, a intensidade do efeito e o MIX.
Item {
    id: root

    property real s: 1

    function fs(size) {
        return Math.max(8, Math.round(size * root.s));
    }

    Component {
        id: unitComponent

        Rectangle {
            id: unit

            property int unitNumber: 1
            readonly property string unitGroup: "[EffectRack1_EffectUnit" + unit.unitNumber + "]"
            readonly property string slotGroup: "[EffectRack1_EffectUnit" + unit.unitNumber + "_Effect1]"
            readonly property int h: Math.round(height - 8 * root.s)

            color: "#000000"
            radius: 6
            border.width: 1
            border.color: "#181818"

            Row {
                anchors.verticalCenter: parent.verticalCenter
                x: Math.round(10 * root.s)
                spacing: Math.round(8 * root.s)

                Text {
                    renderType: Text.NativeRendering
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("FX %1").arg(unit.unitNumber)
                    color: "#eaeaea"
                    font.family: Theme.fontFamily
                    font.pixelSize: root.fs(11)
                    font.weight: Font.DemiBold
                    font.letterSpacing: 0.8
                }
                Repeater {
                    model: 2

                    AuraButton {
                        required property int index

                        anchors.verticalCenter: parent.verticalCenter
                        width: Math.round(24 * root.s)
                        height: unit.h
                        group: unit.unitGroup
                        key: "group_[Channel" + (index + 1) + "]_enable"
                        toggle: true
                        text: index + 1
                        accent: Theme.deckAccent(index + 1)
                        fontSize: 10.5 * root.s
                    }
                }
                SharedEffects.EffectSelector {
                    id: selector

                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.round(150 * root.s)
                    height: unit.h
                    slot: Mixxx.EffectsManager.getEffectSlot(unit.unitNumber, 1)
                    font.pixelSize: root.fs(11)

                    background: Rectangle {
                        color: "#050505"
                        border.color: "#242424"
                        radius: 4
                    }
                    indicator: Text {
                        x: selector.width - width - 8
                        anchors.verticalCenter: parent.verticalCenter
                        text: "▾"
                        color: "#6e6e6e"
                        font.pixelSize: root.fs(10)
                    }
                    contentItem: Text {
                        leftPadding: 8
                        rightPadding: 18
                        text: selector.displayText
                        color: "#a8a8a8"
                        font.family: Theme.fontFamily
                        font.pixelSize: root.fs(11)
                        verticalAlignment: Text.AlignVCenter
                        elide: Text.ElideRight
                    }
                }
                AuraButton {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.round(34 * root.s)
                    height: unit.h
                    group: unit.slotGroup
                    key: "enabled"
                    toggle: true
                    text: qsTr("ON")
                    accent: Theme.loopOn
                    fontSize: 10.5 * root.s
                }
                PKnob {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.round(24 * root.s)
                    height: width
                    group: unit.slotGroup
                    key: "meta"
                    resetParameter: 0
                    arcColor: Theme.loopOn
                }
                Text {
                    renderType: Text.NativeRendering
                    anchors.verticalCenter: parent.verticalCenter
                    text: qsTr("MIX")
                    color: "#5e5e5e"
                    font.family: Theme.fontFamily
                    font.pixelSize: root.fs(10)
                    font.letterSpacing: 0.6
                }
                PKnob {
                    anchors.verticalCenter: parent.verticalCenter
                    width: Math.round(24 * root.s)
                    height: width
                    group: unit.unitGroup
                    key: "mix"
                    resetParameter: 0
                    arcColor: "#dcdcdc"
                }
            }
        }
    }

    Loader {
        id: fx1

        width: Math.round(root.width * 0.36)
        height: root.height
        sourceComponent: unitComponent
        onLoaded: item.unitNumber = 1
    }
    Loader {
        x: root.width - width
        width: fx1.width
        height: root.height
        sourceComponent: unitComponent
        onLoaded: item.unitNumber = 2
    }

    // Medidor de fase: a distancia entre as batidas dos dois decks. No meio
    // (verde) as batidas caem juntas; para um lado, o deck 2 esta atrasado,
    // para o outro, adiantado.
    Rectangle {
        id: phase

        readonly property bool active: play1.value > 0 && play2.value > 0
        readonly property real offset: {
            let d = beat1.value - beat2.value;
            while (d > 0.5) {
                d -= 1;
            }
            while (d < -0.5) {
                d += 1;
            }
            return d;
        }
        readonly property bool inPhase: active && Math.abs(offset) < 0.04

        x: fx1.width + Math.round(12 * root.s)
        width: root.width - 2 * x
        height: root.height
        color: "#000000"
        radius: 6
        border.width: 1
        border.color: "#181818"

        Mixxx.ControlProxy {
            id: beat1

            group: "[Channel1]"
            key: "beat_distance"
        }
        Mixxx.ControlProxy {
            id: beat2

            group: "[Channel2]"
            key: "beat_distance"
        }
        Mixxx.ControlProxy {
            id: play1

            group: "[Channel1]"
            key: "play"
        }
        Mixxx.ControlProxy {
            id: play2

            group: "[Channel2]"
            key: "play"
        }

        Text {
            renderType: Text.NativeRendering
            id: phaseLabel

            x: Math.round(10 * root.s)
            anchors.verticalCenter: parent.verticalCenter
            text: qsTr("FASE")
            color: "#5e5e5e"
            font.family: Theme.fontFamily
            font.pixelSize: root.fs(10)
            font.letterSpacing: 0.8
        }
        Text {
            renderType: Text.NativeRendering
            id: phaseState

            anchors.right: parent.right
            anchors.rightMargin: Math.round(10 * root.s)
            anchors.verticalCenter: parent.verticalCenter
            text: !phase.active ? "--" : (phase.inPhase ? qsTr("em fase") : (phase.offset > 0 ? qsTr("2 atrás") : qsTr("2 à frente")))
            color: phase.inPhase ? "#3ddc84" : "#8a8a8a"
            font.family: Theme.fontFamily
            font.pixelSize: root.fs(11)
        }
        Rectangle {
            id: track

            anchors.left: phaseLabel.right
            anchors.leftMargin: Math.round(10 * root.s)
            anchors.right: phaseState.left
            anchors.rightMargin: Math.round(10 * root.s)
            anchors.verticalCenter: parent.verticalCenter
            height: Math.max(3, Math.round(4 * root.s))
            radius: height / 2
            color: "#0c0c0c"

            Rectangle {
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.verticalCenter: parent.verticalCenter
                width: 1
                height: parent.height + 6
                color: "#3a3a3a"
            }
            Rectangle {
                visible: phase.active
                readonly property real half: track.width / 2
                x: phase.offset >= 0 ? half : half + phase.offset * 2 * half
                width: Math.max(2, Math.abs(phase.offset) * 2 * half)
                height: parent.height
                radius: height / 2
                color: phase.inPhase ? "#3ddc84" : "#ffcc00"
            }
        }
    }
}

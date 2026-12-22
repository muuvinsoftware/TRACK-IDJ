import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../Theme"

// TRACK IDJ LIMITER na barra superior, ao lado do REC:
//   [ LIMITER ON ]  [▾]  ▬▬▬▬▬▬▬ L
//                        ▬▬▬▬▬▬▬ R
// O botão liga e desliga o limitador do master (vale para o som da festa e
// para a gravação); o número é quanto ele está segurando (dB). A seta abre
// os ajustes: GANHO (quanto o set sobe), TETO (pico máximo, true peak) e
// CARÁTER (transparente .. agressivo), com o volume (LUFS) do set. O VU
// deitado em RGB mostra o master já limitado, esquerdo em cima e direito
// embaixo.
RowLayout {
    id: root

    property real s: 1
    property int buttonHeight: 22

    spacing: Math.round(4 * root.s)

    Mixxx.ControlProxy {
        id: enabledProxy

        group: "[Master]"
        key: "pulse_limiter"

        // Desligado: os ajustes fecham
        onValueChanged: {
            if (value <= 0) {
                limiterPopup.close();
            }
        }
    }
    Mixxx.ControlProxy {
        id: reductionProxy

        group: "[Master]"
        key: "pulse_limiter_reduction"
    }
    Mixxx.ControlProxy {
        id: loudnessProxy

        group: "[Master]"
        key: "pulse_limiter_lufs"
    }
    Mixxx.ControlProxy {
        id: gainProxy

        group: "[Master]"
        key: "pulse_limiter_gain"
    }
    Mixxx.ControlProxy {
        id: ceilingProxy

        group: "[Master]"
        key: "pulse_limiter_ceiling"
    }
    Mixxx.ControlProxy {
        id: characterProxy

        group: "[Master]"
        key: "pulse_limiter_character"
    }

    // Redução mostrada com retenção: sobe na hora, desce devagar (legível)
    property real heldReduction: 0
    Timer {
        interval: 50
        repeat: true
        running: true
        onTriggered: {
            const now = enabledProxy.value > 0 ? reductionProxy.value : 0;
            root.heldReduction = now >= root.heldReduction
                    ? now
                    : Math.max(now, root.heldReduction - 0.25);
        }
    }

    PButton {
        id: limitButton

        Layout.preferredHeight: root.buttonHeight
        Layout.preferredWidth: Math.round(84 * root.s)
        group: "[Master]"
        key: "pulse_limiter"
        toggle: true
        // A redução (dB) aparece nos ajustes (▾)
        text: enabledProxy.value > 0 ? qsTr("LIMITER ON") : qsTr("LIMITER OFF")
        fontSize: Math.round(10 * root.s)
    }
    PButton {
        id: limitMenuButton

        Layout.preferredHeight: root.buttonHeight
        Layout.preferredWidth: Math.round(18 * root.s)
        text: "▾"
        checked: limiterPopup.visible
        // Os ajustes só abrem com o LIMITER ON
        textColor: enabledProxy.value > 0 ? Theme.buttonText : Theme.textDim
        fontSize: Math.round(10 * root.s)
        onClicked: {
            if (enabledProxy.value <= 0) {
                return;
            }
            limiterPopup.x = limitButton.x;
            limiterPopup.y = root.height + Math.round(6 * root.s);
            limiterPopup.open();
        }
    }
    // VU deitado em RGB: esquerdo em cima, direito embaixo
    ColumnLayout {
        Layout.alignment: Qt.AlignVCenter
        spacing: Math.max(1, Math.round(2 * root.s))

        PVuMeter {
            Layout.preferredWidth: Math.round(64 * root.s)
            Layout.preferredHeight: Math.max(3, Math.round(4 * root.s))
            group: "[Main]"
            key: "vu_meter_left"
            peakKey: "peak_indicator_left"
            horizontal: true
            rgb: true
            segments: 18
        }
        PVuMeter {
            Layout.preferredWidth: Math.round(64 * root.s)
            Layout.preferredHeight: Math.max(3, Math.round(4 * root.s))
            group: "[Main]"
            key: "vu_meter_right"
            peakKey: "peak_indicator_right"
            horizontal: true
            rgb: true
            segments: 18
        }
    }

    Popup {
        id: limiterPopup

        padding: Math.round(12 * root.s)
        background: Rectangle {
            color: Theme.menuBackground
            border.color: Theme.border
            radius: 4
        }

        ColumnLayout {
            spacing: Math.round(10 * root.s)

            RowLayout {
                Layout.fillWidth: true
                spacing: Math.round(10 * root.s)

                Text {
                    renderType: Text.NativeRendering
                    text: qsTr("TRACK IDJ LIMITER")
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(11 * root.s)
                    font.bold: true
                }
                Item {
                    Layout.fillWidth: true
                }
                Text {
                    renderType: Text.NativeRendering
                    text: enabledProxy.value > 0 ? qsTr("LIGADO") : qsTr("DESLIGADO")
                    color: enabledProxy.value > 0 ? Theme.text : Theme.textDim
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(10 * root.s)
                }
            }
            RowLayout {
                spacing: Math.round(18 * root.s)

                ColumnLayout {
                    spacing: Math.round(3 * root.s)

                    LabeledKnob {
                        Layout.alignment: Qt.AlignHCenter
                        group: "[Master]"
                        key: "pulse_limiter_gain"
                        label: qsTr("GANHO")
                        bipolar: false
                        resetParameter: 0
                        knobSize: Math.round(32 * root.s)
                    }
                    Text {
                        renderType: Text.NativeRendering
                        Layout.alignment: Qt.AlignHCenter
                        text: "+" + gainProxy.value.toFixed(1) + " dB"
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.round(10 * root.s)
                    }
                }
                ColumnLayout {
                    spacing: Math.round(3 * root.s)

                    LabeledKnob {
                        Layout.alignment: Qt.AlignHCenter
                        group: "[Master]"
                        key: "pulse_limiter_ceiling"
                        label: qsTr("TETO")
                        bipolar: false
                        // -1.0 dBTP
                        resetParameter: 2.0 / 2.9
                        knobSize: Math.round(32 * root.s)
                    }
                    Text {
                        renderType: Text.NativeRendering
                        Layout.alignment: Qt.AlignHCenter
                        text: ceilingProxy.value.toFixed(1) + " dBTP"
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.round(10 * root.s)
                    }
                }
                ColumnLayout {
                    spacing: Math.round(3 * root.s)

                    LabeledKnob {
                        Layout.alignment: Qt.AlignHCenter
                        group: "[Master]"
                        key: "pulse_limiter_character"
                        label: qsTr("CARÁTER")
                        bipolar: false
                        resetParameter: 0.5
                        knobSize: Math.round(32 * root.s)
                    }
                    Text {
                        renderType: Text.NativeRendering
                        Layout.alignment: Qt.AlignHCenter
                        text: characterProxy.value < 0.34
                                ? qsTr("Transparente")
                                : characterProxy.value < 0.67 ? qsTr("Equilibrado") : qsTr("Agressivo")
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.round(10 * root.s)
                    }
                }
            }
            RowLayout {
                Layout.fillWidth: true
                spacing: Math.round(14 * root.s)

                Text {
                    renderType: Text.NativeRendering
                    text: qsTr("Redução %1 dB").arg(root.heldReduction.toFixed(1))
                    color: Theme.textDim
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(10 * root.s)
                }
                Item {
                    Layout.fillWidth: true
                }
                Text {
                    renderType: Text.NativeRendering
                    text: qsTr("Volume %1 LUFS").arg(loudnessProxy.value > -69 ? loudnessProxy.value.toFixed(1) : "—")
                    color: Theme.textDim
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(10 * root.s)
                }
            }
        }
    }
}

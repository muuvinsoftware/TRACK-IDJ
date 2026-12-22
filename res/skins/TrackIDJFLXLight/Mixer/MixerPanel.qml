import QtQuick
import QtQuick.Layouts
import "../Controls"
import "../Theme"

// Center mixer laid out on a clean grid:
//   VU | CH 1 knobs | HP MIX  BAL | CH 2 knobs | VU
//   VU | CUE  CH 1  | crossfader  |  CH 2  CUE | VU
// The two channel columns have the same width, the center column a fixed
// width, so nothing overlaps at any window size.
Rectangle {
    id: root

    property real s: 1

    readonly property int centerWidth: Math.round(170 * root.s)
    readonly property int meterWidth: Math.round(10 * root.s)
    readonly property int bottomRowHeight: Math.round(22 * root.s)

    color: Theme.chrome
    // Acabamento profissional: painel com leve volume (luz de cima)
    gradient: Gradient {
        GradientStop {
            position: 0.0
            color: Qt.lighter(root.color, 1.07)
        }
        GradientStop {
            position: 1.0
            color: root.color
        }
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Math.round(10 * root.s)
        anchors.rightMargin: Math.round(10 * root.s)
        anchors.topMargin: Math.round(8 * root.s)
        anchors.bottomMargin: Math.round(8 * root.s)
        spacing: Math.round(12 * root.s)

        PVuMeter {
            Layout.preferredWidth: root.meterWidth
            Layout.fillHeight: true
            group: "[Channel1]"
            segments: 18
        }

        // Channel 1
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Math.round(6 * root.s)

            ChannelStrip {
                Layout.fillWidth: true
                group: "[Channel1]"
                s: root.s
            }
            Item {
                Layout.fillHeight: true
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: root.bottomRowHeight
                Layout.maximumHeight: root.bottomRowHeight
                spacing: Math.round(8 * root.s)

                CueButton {
                    group: "[Channel1]"
                    deckNumber: 1
                    s: root.s
                }
                Text {
                    renderType: Text.NativeRendering
                    text: qsTr("CH 1")
                    color: Theme.textDim
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(10 * root.s)
                }
                Item {
                    Layout.fillWidth: true
                }
            }
        }

        // Headphone mix, balance and the crossfader
        ColumnLayout {
            Layout.preferredWidth: root.centerWidth
            Layout.maximumWidth: root.centerWidth
            Layout.fillHeight: true
            spacing: Math.round(6 * root.s)

            RowLayout {
                Layout.alignment: Qt.AlignHCenter
                spacing: Math.round(24 * root.s)

                LabeledKnob {
                    group: "[Master]"
                    key: "headMix"
                    label: qsTr("HP MIX")
                    knobSize: Math.round(26 * root.s)
                }
                LabeledKnob {
                    group: "[Master]"
                    key: "balance"
                    label: qsTr("BAL")
                    knobSize: Math.round(26 * root.s)
                }
            }
            Item {
                Layout.fillHeight: true
            }
            ColumnLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: root.bottomRowHeight
                Layout.maximumHeight: root.bottomRowHeight
                spacing: 0

                Crossfader {
                    Layout.fillWidth: true
                    Layout.preferredHeight: Math.round(14 * root.s)
                }
                Text {
                    renderType: Text.NativeRendering
                    Layout.alignment: Qt.AlignHCenter
                    text: qsTr("CROSSFADER")
                    color: Theme.textDim
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(9 * root.s)
                }
            }
        }

        // Channel 2
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Math.round(6 * root.s)

            ChannelStrip {
                Layout.fillWidth: true
                group: "[Channel2]"
                s: root.s
            }
            Item {
                Layout.fillHeight: true
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: root.bottomRowHeight
                Layout.maximumHeight: root.bottomRowHeight
                spacing: Math.round(8 * root.s)

                Item {
                    Layout.fillWidth: true
                }
                Text {
                    renderType: Text.NativeRendering
                    text: qsTr("CH 2")
                    color: Theme.textDim
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(10 * root.s)
                }
                CueButton {
                    group: "[Channel2]"
                    deckNumber: 2
                    s: root.s
                }
            }
        }

        PVuMeter {
            Layout.preferredWidth: root.meterWidth
            Layout.fillHeight: true
            group: "[Channel2]"
            segments: 18
        }
    }

    // Headphone pre-listen button of a channel
    // (group comes from PButton and is set by each use)
    component CueButton: PButton {
        required property int deckNumber
        property real s: 1

        Layout.preferredWidth: Math.round(58 * s)
        Layout.fillHeight: true
        key: "pfl"
        toggle: true
        text: "🎧 " + qsTr("CUE")
        textColor: Theme.buttonText
        activeColor: Theme.tint(Theme.deckAccent(deckNumber))
        activeTextColor: Theme.deckAccent(deckNumber)
        fontSize: Math.round(10 * s)
    }
}

import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "../Controls"
import "../Theme"
import "../../../qml/Effects" as SharedEffects

// DJ-FX unit in the style of Serato's Multi FX bank, on a two row grid:
//   FX 1          | effect 1      | effect 2      | effect 3      | MIX
//   1  2  M  HP   | ON  depth     | ON  depth     | ON  depth     | SUPER
// The three effect columns have the same width, so everything lines up.
Rectangle {
    id: root

    required property int unitNumber
    property real s: 1

    readonly property string unitGroup: "[EffectRack1_EffectUnit" + root.unitNumber + "]"
    readonly property int rowHeight: Math.round(24 * root.s)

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

    GridLayout {
        anchors.fill: parent
        anchors.leftMargin: Math.round(14 * root.s)
        anchors.rightMargin: Math.round(14 * root.s)
        anchors.topMargin: Math.round(10 * root.s)
        anchors.bottomMargin: Math.round(10 * root.s)
        columns: 5
        rowSpacing: Math.round(8 * root.s)
        columnSpacing: Math.round(16 * root.s)

        // Row 1
        Text {
            renderType: Text.NativeRendering
            Layout.preferredHeight: root.rowHeight
            verticalAlignment: Text.AlignVCenter
            text: qsTr("FX %1").arg(root.unitNumber)
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(13 * root.s)
            font.bold: true
        }
        Repeater {
            model: 3

            SharedEffects.EffectSelector {
                id: selector

                required property int index

                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: root.rowHeight
                slot: Mixxx.EffectsManager.getEffectSlot(root.unitNumber, index + 1)
                font.pixelSize: Math.round(12 * root.s)

                background: Rectangle {
                    color: Theme.chromeDark
                    border.color: Theme.border
                    radius: Theme.radius
                }
                indicator: Text {
                    x: selector.width - width - 8
                    anchors.verticalCenter: parent.verticalCenter
                    text: "▾"
                    color: Theme.textDim
                    font.pixelSize: Math.round(11 * root.s)
                }
                contentItem: Text {
                    leftPadding: 8
                    rightPadding: 18
                    text: selector.displayText
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(12 * root.s)
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                }
            }
        }
        // MIX / SUPER across both rows
        RowLayout {
            Layout.rowSpan: 2
            Layout.alignment: Qt.AlignVCenter
            spacing: Math.round(14 * root.s)

            LabeledKnob {
                group: root.unitGroup
                key: "mix"
                label: qsTr("MIX")
                bipolar: false
                resetParameter: 1
                knobSize: Math.round(28 * root.s)
            }
            LabeledKnob {
                group: root.unitGroup
                key: "super1"
                label: qsTr("SUPER")
                bipolar: false
                resetParameter: 0.5
                knobSize: Math.round(28 * root.s)
            }
        }

        // Row 2
        RowLayout {
            Layout.preferredHeight: root.rowHeight
            spacing: Math.round(4 * root.s)

            Repeater {
                model: [
                    {"key": "group_[Channel1]_enable", "text": "1"},
                    {"key": "group_[Channel2]_enable", "text": "2"},
                    {"key": "group_[Master]_enable", "text": "M"},
                    {"key": "group_[Headphone]_enable", "text": "HP"}
                ]

                PButton {
                    required property var modelData

                    Layout.preferredWidth: Math.round((modelData.text.length > 1 ? 28 : 22) * root.s)
                    Layout.fillHeight: true
                    group: root.unitGroup
                    key: modelData.key
                    toggle: true
                    text: modelData.text
                    inactiveColor: Theme.chromeDark
                    activeColor: Theme.tint(Theme.deck1Accent)
                    activeTextColor: Theme.deck1Accent
                    fontSize: Math.round(10 * root.s)
                }
            }
        }
        Repeater {
            model: 3

            RowLayout {
                id: slotRow

                required property int index
                readonly property string slotGroup: "[EffectRack1_EffectUnit" + root.unitNumber + "_Effect" + (index + 1) + "]"

                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: root.rowHeight
                spacing: Math.round(10 * root.s)

                PButton {
                    Layout.preferredWidth: Math.round(40 * root.s)
                    Layout.fillHeight: true
                    group: slotRow.slotGroup
                    key: "enabled"
                    toggle: true
                    text: qsTr("ON")
                    textColor: Theme.textDim
                    activeColor: Theme.blueActiveBg
                    activeTextColor: Theme.deck2Accent
                    fontSize: Math.round(10 * root.s)
                }
                // Beat FX name and beat value; the space stays when the
                // slot holds another effect
                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true

                    BeatFxDisplay {
                        anchors.fill: parent
                        slotGroup: slotRow.slotGroup
                        s: root.s
                    }
                }
                PKnob {
                    Layout.preferredWidth: Math.round(28 * root.s)
                    Layout.preferredHeight: Math.round(28 * root.s)
                    group: slotRow.slotGroup
                    key: "meta"
                    resetParameter: 0
                }
            }
        }
    }
}

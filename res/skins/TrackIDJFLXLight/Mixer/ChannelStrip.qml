import QtQuick
import QtQuick.Layouts
import "../Controls"
import "../Theme"

// The knobs of one mixer channel: GAIN, HI, MID, LOW and FILTER, evenly
// spaced. The level meter and the headphone CUE are placed by MixerPanel.
RowLayout {
    id: root

    required property string group
    property real s: 1

    readonly property int knobSize: Math.round(28 * root.s)

    spacing: Math.round(10 * root.s)

    Repeater {
        model: [
            {"group": root.group, "key": "pregain", "label": qsTr("GAIN")},
            {"group": "[EqualizerRack1_" + root.group + "_Effect1]", "key": "parameter3", "label": qsTr("HI")},
            {"group": "[EqualizerRack1_" + root.group + "_Effect1]", "key": "parameter2", "label": qsTr("MID")},
            {"group": "[EqualizerRack1_" + root.group + "_Effect1]", "key": "parameter1", "label": qsTr("LOW")},
            {"group": "[QuickEffectRack1_" + root.group + "]", "key": "super1", "label": qsTr("FILTER")}
        ]

        LabeledKnob {
            required property var modelData

            Layout.fillWidth: true
            Layout.preferredWidth: root.knobSize
            group: modelData.group
            key: modelData.key
            label: modelData.label
            knobSize: root.knobSize
        }
    }
}

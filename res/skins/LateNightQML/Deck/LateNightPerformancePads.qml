pragma ComponentBehavior: Bound

import QtQuick
import QtQuick.Layouts
import "../LateNightTheme"

// 8 performance pads whose function follows [ChannelN],pad_mode
// (Roll, Slicer, Sampler, Pitch Play). Hot Cue mode uses the regular
// hotcue buttons instead.
GridLayout {
    id: root

    required property string group
    required property int padMode
    property real padSize: 26

    columnSpacing: 0
    columns: 4
    rowSpacing: 0
    rows: 2

    Repeater {
        model: 8

        LateNightControlButton {
            id: pad

            required property int index
            readonly property int padNumber: index + 1

            Layout.preferredWidth: root.padSize
            Layout.preferredHeight: root.padSize
            activeBackgroundSuffix: "set"
            activeColor: root.padMode === 2 ? LateNightTheme.keyControlsPressedColor
                    : (root.padMode === 4 ? LateNightTheme.accentColor : LateNightTheme.activePlayCueColor)
            activeIconSuffix: LateNightTheme.isPaleMoon ? "active" : ""
            backgroundSource: LateNightTheme.lateNightSubRegionButton("square")
            // Slicer and Pitch Play light the pad of the active slice/pitch
            displayKey: root.padMode === 2 ? "slicer_" + pad.padNumber + "_enabled"
                    : (root.padMode === 4 ? "pitchplay_" + pad.padNumber + "_enabled" : "")
            group: root.group
            iconSource: LateNightTheme.lateNightButton("btn__" + pad.padNumber + ".svg")
            inactiveColor: LateNightTheme.deckEmbeddedButtonInactiveColor
            key: "pad_" + pad.padNumber + "_activate"
            pressedActivatesFill: true
            pressedBackgroundSuffix: "active"
            pressedIconSuffix: LateNightTheme.isPaleMoon ? "active" : ""
        }
    }
}

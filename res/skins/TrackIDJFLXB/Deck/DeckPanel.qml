import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Layouts
import "../Controls"
import "../Theme"

// Deck body, deck A from left to right: hot cue pads with the loop controls
// below, the platter, the command column (deck letter, SYNC, square
// KEY / Q, SLIP / REV and TAP / eject buttons, and the big CUE / PLAY
// buttons filling the rest like on a controller) and the tempo fader. Deck B is the mirror image
// (mirrored = true), except for the pads and the loop controls, which keep
// their reading order.
Rectangle {
    id: root

    required property string group
    required property int deckNumber
    property bool mirrored: false

    readonly property color accent: Theme.deckAccent(root.deckNumber)
    // Decks are labeled A and B
    readonly property string deckLetter: root.deckNumber % 2 === 1 ? "1" : "2"
    // Everything scales with the deck height (reference: 248 px)
    // The command column needs about 272 * s of height: keep it inside the deck
    readonly property real s: Math.max(0.6, Math.min(1.35, height / 290))
    readonly property int toolSize: Math.round(22 * s)
    readonly property int rowHeight: Math.round(22 * s)
    // Command column width and its square buttons
    readonly property int commandWidth: Math.round(72 * s)
    readonly property int squareButton: Math.round((commandWidth - 6 * s) / 2)

    LayoutMirroring.enabled: root.mirrored
    LayoutMirroring.childrenInherit: true

    color: Theme.deckBody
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

    Mixxx.ControlProxy {
        id: rateRangeProxy

        group: root.group
        key: "rateRange"
    }
    Mixxx.ControlProxy {
        id: beatloopSizeProxy

        group: root.group
        key: "beatloop_size"
    }
    Mixxx.ControlProxy {
        id: beatjumpSizeProxy

        group: root.group
        key: "beatjump_size"
    }
    Mixxx.ControlProxy {
        id: loopEnabledProxy

        group: root.group
        key: "loop_enabled"
    }

    function formatBeats(beats) {
        if (beats >= 1) {
            return Math.round(beats).toString();
        }
        return "1/" + Math.round(1 / beats);
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Math.round(10 * root.s)
        anchors.rightMargin: Math.round(10 * root.s)
        anchors.topMargin: Math.round(8 * root.s)
        anchors.bottomMargin: Math.round(8 * root.s)
        spacing: Math.round(14 * root.s)

        // Hot cue pads and loop controls
        ColumnLayout {
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true
            Layout.preferredWidth: Math.round(156 * root.s)
            Layout.fillHeight: true
            spacing: Math.round(8 * root.s)

            GridLayout {
                Layout.fillWidth: true
                Layout.fillHeight: true
                columns: 2
                rowSpacing: Math.round(9 * root.s)
                columnSpacing: Math.round(8 * root.s)

                Repeater {
                    model: 8

                    HotcuePad {
                        required property int index

                        Layout.fillWidth: true
                        Layout.fillHeight: true
                        group: root.group
                        number: index + 1
                    }
                }
            }

            // < loop size | beat jump size >
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: root.rowHeight
                Layout.maximumHeight: root.rowHeight
                Layout.fillHeight: false
                spacing: Math.round(6 * root.s)

                PButton {
                    Layout.preferredWidth: Math.round(20 * root.s)
                    Layout.fillHeight: true
                    group: root.group
                    key: "loop_halve"
                    text: "‹"
                    fontSize: Math.round(13 * root.s)
                }
                PButton {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    group: root.group
                    key: "beatloop_activate"
                    text: root.formatBeats(beatloopSizeProxy.value)
                    textColor: loopEnabledProxy.value > 0 ? Theme.buttonActiveText : Theme.text
                    inactiveColor: loopEnabledProxy.value > 0 ? Theme.loopOn : Theme.button
                    fontSize: Math.round(13 * root.s)
                }
                PButton {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    text: root.formatBeats(beatjumpSizeProxy.value)
                    fontSize: Math.round(13 * root.s)
                    onClicked: beatjumpSizeProxy.value = beatjumpSizeProxy.value >= 64 ? 0.125 : beatjumpSizeProxy.value * 2
                    onRightClicked: beatjumpSizeProxy.value = beatjumpSizeProxy.value <= 0.125 ? 64 : beatjumpSizeProxy.value / 2
                }
                PButton {
                    Layout.preferredWidth: Math.round(20 * root.s)
                    Layout.fillHeight: true
                    group: root.group
                    key: "loop_double"
                    text: "›"
                    fontSize: Math.round(13 * root.s)
                }
            }

            // IN OUT LOOP
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: root.rowHeight
                Layout.maximumHeight: root.rowHeight
                Layout.fillHeight: false
                spacing: Math.round(6 * root.s)

                PButton {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    group: root.group
                    key: "loop_in"
                    text: qsTr("IN")
                    fontSize: Math.round(11 * root.s)
                }
                PButton {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    group: root.group
                    key: "loop_out"
                    text: qsTr("OUT")
                    fontSize: Math.round(11 * root.s)
                }
                PButton {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    group: root.group
                    key: "reloop_toggle"
                    displayKey: "loop_enabled"
                    text: qsTr("LOOP")
                    activeColor: Theme.greenActiveBg
                    activeTextColor: Theme.loopOn
                    fontSize: Math.round(11 * root.s)
                }
            }
        }

        Platter {
            // The platter text (BPM, tempo, times) keeps its reading order
            LayoutMirroring.enabled: false
            LayoutMirroring.childrenInherit: true
            Layout.fillWidth: true
            Layout.fillHeight: true
            // Uses almost the whole deck height (about 245 px on a Full HD screen)
            Layout.maximumWidth: Math.round(268 * root.s)
            Layout.maximumHeight: Math.round(268 * root.s)
            Layout.alignment: Qt.AlignCenter
            Layout.minimumWidth: Math.round(120 * root.s)
            group: root.group
        }

        // Command column
        ColumnLayout {
            Layout.preferredWidth: root.commandWidth
            Layout.maximumWidth: root.commandWidth
            Layout.fillHeight: true
            spacing: Math.round(6 * root.s)

            // Deck letter
            Rectangle {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.round(28 * root.s)
                radius: 3
                color: root.accent

                Text {
                    renderType: Text.NativeRendering
                    anchors.centerIn: parent
                    text: root.deckLetter
                    color: Theme.deckLetterText
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(18 * root.s)
                    font.bold: true
                }
            }
            // SYNC and the vinyl brake share a row, aligned with the square
            // buttons below
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: Math.round(28 * root.s)
                Layout.maximumHeight: Math.round(28 * root.s)
                Layout.fillHeight: false
                spacing: Math.round(6 * root.s)

                PButton {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    group: root.group
                    key: "sync_enabled"
                    toggle: true
                    text: qsTr("SYNC")
                    inactiveColor: Theme.button
                    textColor: root.accent
                    activeColor: Theme.tint(root.accent)
                    activeTextColor: root.accent
                    fontSize: Math.round(10 * root.s)
                }
                // Vinyl brake (CDJ style): slows the track down to a stop like
                // a turntable switched off; press again to cancel
                PButton {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    group: root.group
                    key: "vinyl_brake"
                    toggle: true
                    text: qsTr("BRAKE")
                    activeColor: Theme.tint(root.accent)
                    activeTextColor: root.accent
                    fontSize: Math.round(9 * root.s)
                }
            }
            RowLayout {
                Layout.fillWidth: true
                // KEY and Q are square: as tall as each one is wide
                Layout.preferredHeight: root.squareButton
                Layout.maximumHeight: root.squareButton
                Layout.fillHeight: false
                spacing: Math.round(6 * root.s)

                PButton {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    group: root.group
                    key: "keylock"
                    toggle: true
                    text: qsTr("KEY")
                    activeColor: Theme.blueActiveBg
                    activeTextColor: Theme.deck2Accent
                    fontSize: Math.round(10 * root.s)
                }
                PButton {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    group: root.group
                    key: "quantize"
                    toggle: true
                    text: "Q"
                    activeColor: Theme.tint(root.accent)
                    activeTextColor: root.accent
                    fontSize: Math.round(10 * root.s)
                }
            }

            // More square deck tools (also in the DECKS menu)
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: root.squareButton
                Layout.maximumHeight: root.squareButton
                Layout.fillHeight: false
                spacing: Math.round(6 * root.s)

                PButton {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    group: root.group
                    key: "slip_enabled"
                    toggle: true
                    text: qsTr("SLIP")
                    activeColor: Theme.tint(root.accent)
                    activeTextColor: root.accent
                    fontSize: Math.round(10 * root.s)
                }
                PButton {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    group: root.group
                    key: "reverseroll"
                    toggle: true
                    text: qsTr("REV")
                    activeColor: Theme.tint(root.accent)
                    activeTextColor: root.accent
                    fontSize: Math.round(10 * root.s)
                }
            }
            RowLayout {
                Layout.fillWidth: true
                Layout.preferredHeight: root.squareButton
                Layout.maximumHeight: root.squareButton
                Layout.fillHeight: false
                spacing: Math.round(6 * root.s)

                PButton {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    group: root.group
                    key: "bpm_tap"
                    toggle: false
                    text: qsTr("TAP")
                    activeColor: Theme.tint(root.accent)
                    activeTextColor: root.accent
                    fontSize: Math.round(10 * root.s)
                }
                PButton {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    group: root.group
                    key: "eject"
                    toggle: false
                    text: "▲"
                    activeColor: Theme.tint(root.accent)
                    activeTextColor: root.accent
                    fontSize: Math.round(10 * root.s)
                }
            }

            // Transport, like on a controller
            PButton {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: Math.round(30 * root.s)
                group: root.group
                key: "cue_default"
                displayKey: "cue_indicator"
                rightClickKey: "cue_gotoandstop"
                text: qsTr("CUE")
                textColor: Theme.cueOn
                activeColor: Theme.tint(Theme.cueOn)
                activeTextColor: Theme.cueOn
                fontSize: Math.round(12 * root.s)
            }
            PButton {
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumHeight: Math.round(30 * root.s)
                group: root.group
                key: "play"
                displayKey: "play_indicator"
                toggle: true
                text: "▶ ❚❚"
                textColor: Theme.playOn
                activeColor: Theme.greenActiveBg
                activeTextColor: Theme.playOn
                fontSize: Math.round(12 * root.s)
            }
        }

        // Tempo range and tempo fader
        ColumnLayout {
            Layout.preferredWidth: Math.round(24 * root.s)
            Layout.fillHeight: true
            spacing: Math.round(4 * root.s)

            Text {
                renderType: Text.NativeRendering
                Layout.alignment: Qt.AlignHCenter
                text: "±" + Math.round(rateRangeProxy.value * 100)
                color: Theme.textDim
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(10 * root.s)

                MouseArea {
                    anchors.fill: parent
                    anchors.margins: -4
                    cursorShape: Qt.PointingHandCursor
                    // 8% -> 16% -> 50% -> 100% -> 8%
                    onClicked: {
                        const ranges = [0.08, 0.16, 0.5, 1.0];
                        let next = ranges[0];
                        for (let i = 0; i < ranges.length; i++) {
                            if (ranges[i] > rateRangeProxy.value + 0.001) {
                                next = ranges[i];
                                break;
                            }
                        }
                        rateRangeProxy.value = next;
                    }
                }
            }
            PPitchSlider {
                Layout.alignment: Qt.AlignHCenter
                Layout.preferredWidth: Math.round(18 * root.s)
                Layout.fillHeight: true
                group: root.group
            }
        }
    }

    // A track dragged from the library loads when dropped anywhere on the
    // deck, not only on its waveform (clicks still reach the controls)
    Mixxx.PlayerDropArea {
        anchors.fill: parent
        group: root.group
    }
}

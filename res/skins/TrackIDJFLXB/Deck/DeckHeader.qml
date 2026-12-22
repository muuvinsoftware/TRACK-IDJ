import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Layouts
import "../Theme"

// Track info of a deck: title and artist in the deck color, remaining
// minutes, BPM, the Repeat toggle, the key badge and the remaining
// time, in the same order on both decks like the reference layout.
Rectangle {
    id: root

    required property string group
    required property int deckNumber

    readonly property Mixxx.Player player: Mixxx.PlayerManager.getPlayer(root.group)
    readonly property Mixxx.Track track: root.player ? root.player.currentTrack : null
    readonly property color accent: Theme.deckAccent(root.deckNumber)
    readonly property real remaining: Math.max(0, durationProxy.value * (1 - playPositionProxy.value))
    readonly property real scale: Math.max(0.75, Math.min(1.2, height / 72))

    function formatRemaining(seconds) {
        if (!Number.isFinite(seconds) || seconds < 0) {
            seconds = 0;
        }
        const minutes = Math.floor(seconds / 60);
        const rest = seconds - minutes * 60;
        return "-" + minutes.toString().padStart(2, "0") + ":" + rest.toFixed(1).padStart(4, "0");
    }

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

    // Deck color line on top, so the two decks are told apart at a glance
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 3
        color: root.accent
    }

    Mixxx.ControlProxy {
        id: durationProxy

        group: root.group
        key: "duration"
    }
    Mixxx.ControlProxy {
        id: playPositionProxy

        group: root.group
        key: "playposition"
    }
    Mixxx.ControlProxy {
        id: bpmProxy

        group: root.group
        key: "bpm"
    }
    Mixxx.ControlProxy {
        id: repeatProxy

        group: root.group
        key: "repeat"
    }
    Mixxx.ControlProxy {
        id: trackLoadedProxy

        group: root.group
        key: "track_loaded"
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        anchors.topMargin: 6
        anchors.bottomMargin: 8
        spacing: 10
        layoutDirection: Qt.LeftToRight

        // Deck letter (A / B)
        Rectangle {
            Layout.alignment: Qt.AlignVCenter
            Layout.preferredWidth: Math.round(34 * root.scale)
            Layout.preferredHeight: Math.round(34 * root.scale)
            radius: 4
            color: root.accent

            Text {
                renderType: Text.NativeRendering
                anchors.centerIn: parent
                text: root.deckNumber % 2 === 1 ? "1" : "2"
                color: Theme.deckLetterText
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(20 * root.scale)
                font.bold: true
            }
        }

        // Title and artist
        ColumnLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 0

            Text {
                renderType: Text.NativeRendering
                Layout.fillWidth: true
                text: root.track && root.track.title !== "" ? root.track.title : (trackLoadedProxy.value > 0 ? qsTr("Sem título") : "")
                color: root.accent
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(24 * root.scale)
                font.weight: Font.DemiBold
            }
            Text {
                renderType: Text.NativeRendering
                Layout.fillWidth: true
                text: root.track ? root.track.artist : ""
                color: root.accent
                elide: Text.ElideRight
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(16 * root.scale)
            }
        }

        // Remaining minutes and Repeat
        ColumnLayout {
            Layout.fillHeight: true
            spacing: 2

            Text {
                renderType: Text.NativeRendering
                Layout.alignment: Qt.AlignRight
                text: trackLoadedProxy.value > 0 ? Math.ceil(root.remaining / 60) + "m" : ""
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(22 * root.scale)
            }
            Row {
                Layout.alignment: Qt.AlignRight
                spacing: 12

                Text {
                    renderType: Text.NativeRendering
                    text: qsTr("Repeat")
                    color: repeatProxy.value > 0 ? root.accent : Theme.textDim
                    font.family: Theme.fontFamily
                    font.pixelSize: Math.round(12 * root.scale)

                    MouseArea {
                        anchors.fill: parent
                        anchors.margins: -4
                        cursorShape: Qt.PointingHandCursor
                        onClicked: repeatProxy.value = repeatProxy.value > 0 ? 0 : 1
                    }
                }
            }
        }

        // Key badge
        Rectangle {
            Layout.alignment: Qt.AlignBottom
            Layout.bottomMargin: 2
            Layout.preferredWidth: Math.max(28, keyLabel.implicitWidth + 10)
            Layout.preferredHeight: Math.round(18 * root.scale)
            radius: 2
            color: Theme.keyBadge
            visible: keyLabel.text !== ""

            Text {
                renderType: Text.NativeRendering
                id: keyLabel

                anchors.centerIn: parent
                text: root.track ? root.track.keyText : ""
                color: Theme.keyBadgeText
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(12 * root.scale)
                font.bold: true
            }
        }

        // BPM and remaining time
        ColumnLayout {
            Layout.fillHeight: true
            spacing: 2

            Text {
                renderType: Text.NativeRendering
                Layout.alignment: Qt.AlignRight
                text: bpmProxy.value > 0 ? bpmProxy.value.toFixed(2) : "--.--"
                color: root.accent
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(24 * root.scale)
            }
            Text {
                renderType: Text.NativeRendering
                Layout.alignment: Qt.AlignRight
                text: trackLoadedProxy.value > 0 ? root.formatRemaining(root.remaining) : ""
                color: root.accent
                font.family: "Consolas"
                font.pixelSize: Math.round(16 * root.scale)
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

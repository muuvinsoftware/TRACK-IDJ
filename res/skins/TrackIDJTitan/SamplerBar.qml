import Mixxx 1.0 as Mixxx
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import "Controls"
import "Theme"

// SAMPLER: bank selector and eight slots (play/number, name, length and a
// progress line while playing). Click plays from the start (or loads the
// selected library track into an empty slot), right click stops, tracks
// can be dropped on a slot.
Rectangle {
    id: root

    property real s: 1
    // Remembered across restarts in [Skin],djpros_sampler_bank
    readonly property int bank: Math.max(0, Math.min(root.bankCount - 1, Math.round(bankProxy.value)))
    readonly property int bankCount: Math.max(1, Math.floor(samplerCountProxy.value / 8))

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

    Mixxx.ControlProxy {
        id: bankProxy

        group: "[Skin]"
        key: "djpros_sampler_bank"
    }
    Mixxx.ControlProxy {
        id: samplerCountProxy

        group: "[App]"
        key: "num_samplers"
    }

    function formatLength(seconds) {
        if (!Number.isFinite(seconds) || seconds <= 0) {
            return "";
        }
        const minutes = Math.floor(seconds / 60);
        return minutes + ":" + Math.round(seconds - minutes * 60).toString().padStart(2, "0");
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: Math.round(14 * root.s)
        anchors.rightMargin: Math.round(14 * root.s)
        anchors.topMargin: Math.round(3 * root.s)
        anchors.bottomMargin: Math.round(3 * root.s)
        spacing: Math.round(8 * root.s)

        Text {
            renderType: Text.NativeRendering
            text: qsTr("SAMPLER")
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Math.round(12 * root.s)
            font.bold: true
        }

        ComboBox {
            id: bankBox

            Layout.preferredWidth: Math.round(64 * root.s)
            Layout.fillHeight: true
            model: {
                const banks = [];
                for (let i = 0; i < root.bankCount; i++) {
                    banks.push(qsTr("Bank %1").arg(i + 1));
                }
                return banks;
            }
            currentIndex: root.bank
            onActivated: index => bankProxy.value = index
            font.pixelSize: Math.round(11 * root.s)

            background: Rectangle {
                color: Theme.chromeLight
                border.color: Theme.border
                radius: Theme.radius
            }
            contentItem: Text {
                leftPadding: 6
                text: bankBox.displayText
                color: Theme.text
                font.family: Theme.fontFamily
                font.pixelSize: Math.round(11 * root.s)
                verticalAlignment: Text.AlignVCenter
            }
            indicator: Text {
                x: bankBox.width - width - 5
                anchors.verticalCenter: parent.verticalCenter
                text: "▾"
                color: Theme.textDim
                font.pixelSize: Math.round(10 * root.s)
            }
        }

        Repeater {
            model: 8

            Rectangle {
                id: slot

                required property int index
                readonly property int samplerNumber: root.bank * 8 + index + 1
                readonly property string group: "[Sampler" + slot.samplerNumber + "]"
                readonly property Mixxx.Player player: Mixxx.PlayerManager.getPlayer(slot.group)
                readonly property Mixxx.Track track: slot.player ? slot.player.currentTrack : null
                readonly property bool loaded: loadedProxy.value > 0
                readonly property bool playing: playProxy.value > 0

                Layout.fillWidth: true
                Layout.fillHeight: true
                radius: Theme.radius
                color: Theme.chromeDark
                border.color: slot.playing ? Theme.playOn : Theme.border

                Mixxx.ControlProxy {
                    id: playProxy

                    group: slot.group
                    key: "play"
                }
                Mixxx.ControlProxy {
                    id: loadedProxy

                    group: slot.group
                    key: "track_loaded"
                }
                Mixxx.ControlProxy {
                    id: durationProxy

                    group: slot.group
                    key: "duration"
                }
                Mixxx.ControlProxy {
                    id: positionProxy

                    group: slot.group
                    key: "playposition"
                }
                Mixxx.ControlProxy {
                    id: startProxy

                    group: slot.group
                    key: "cue_gotoandplay"
                }
                Mixxx.ControlProxy {
                    id: stopProxy

                    group: slot.group
                    key: "cue_gotoandstop"
                }
                Mixxx.ControlProxy {
                    id: loadSelectedProxy

                    group: slot.group
                    key: "LoadSelectedTrack"
                }

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 3
                    anchors.rightMargin: Math.round(8 * root.s)
                    spacing: Math.round(8 * root.s)

                    // Play button when loaded, the slot number otherwise
                    Rectangle {
                        Layout.preferredWidth: parent.height - 6
                        Layout.preferredHeight: parent.height - 6
                        radius: 2
                        color: slot.loaded ? (slot.playing ? Theme.samplerPlaying : Theme.playOn) : Theme.chromeLight

                        Text {
                            renderType: Text.NativeRendering
                            anchors.centerIn: parent
                            text: slot.loaded ? "▶" : slot.samplerNumber
                            color: slot.loaded ? Theme.keyBadgeText : Theme.textDim
                            font.family: Theme.fontFamily
                            font.pixelSize: Math.round(10 * root.s)
                        }
                    }
                    Text {
                        renderType: Text.NativeRendering
                        Layout.fillWidth: true
                        text: slot.loaded && slot.track ? slot.track.title : qsTr("Empty")
                        color: slot.loaded ? Theme.text : Theme.textFaint
                        elide: Text.ElideRight
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.round(12 * root.s)
                    }
                    Text {
                        renderType: Text.NativeRendering
                        text: slot.loaded ? root.formatLength(durationProxy.value) : ""
                        color: Theme.textDim
                        font.family: Theme.fontFamily
                        font.pixelSize: Math.round(11 * root.s)
                    }
                }

                // Progress while playing
                Rectangle {
                    visible: slot.playing
                    anchors.left: parent.left
                    anchors.bottom: parent.bottom
                    height: 2
                    width: parent.width * Math.max(0, Math.min(1, positionProxy.value))
                    color: Theme.playOn
                }

                MouseArea {
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onPressed: function(mouse) {
                        let proxy = startProxy;
                        if (mouse.button === Qt.RightButton) {
                            proxy = stopProxy;
                        } else if (!slot.loaded) {
                            proxy = loadSelectedProxy;
                        }
                        proxy.value = 1;
                        proxy.value = 0;
                    }
                }
                Mixxx.PlayerDropArea {
                    anchors.fill: parent
                    group: slot.group
                }
            }
        }
    }
}

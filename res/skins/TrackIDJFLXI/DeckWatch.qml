import Mixxx 1.0 as Mixxx
import QtQuick

// What the mix assistant reads of one deck: whether it is heard, its lows,
// its tempo and where it is in its bars
Item {
    id: root

    required property string group
    property real crossfader: 0

    visible: false

    readonly property bool playing: playProxy.value > 0
    readonly property real bpm: bpmProxy.value
    readonly property int bar: Math.round(barProxy.value)
    readonly property int beat: Math.round(beatProxy.value)
    readonly property real beatDistance: distanceProxy.value
    readonly property int orientation: Math.round(orientationProxy.value)
    // Gain of the deck at the crossfader position (smooth curve of the
    // engine: constant power along an S curve); a center deck is not faded
    readonly property real sideGain: {
        if (orientation === 1) {
            return 1.0;
        }
        const p = Math.max(0, Math.min(1, (crossfader + 1) / 2));
        const eased = p * p * p * (p * (p * 6 - 15) + 10);
        const angle = eased * Math.PI / 2;
        return orientation === 0 ? Math.cos(angle) : Math.sin(angle);
    }
    readonly property real level: volumeProxy.value * sideGain
    // Heard in the mix: playing, fader up, on the crossfader and with sound
    readonly property bool audible: playing && volumeProxy.value > 0.05 && sideGain > 0.1 &&
            vuProxy.value > 0.08
    // The low knob turned up (not near its minimum)
    readonly property bool lowKnobUp: lowProxy.value > 0.5
    readonly property bool lowKilled: killProxy.value > 0
    // How much bass the music has right now (from the analyzed waveform,
    // before the EQ): 1 like its loud parts, near 0 in intros of hi-hats
    // and breaks. -1 while unknown (then only the knob counts)
    property real bassPresence: -1
    readonly property bool hasBass: bassPresence < 0 || bassPresence > 0.45

    function updateBass() {
        if (!playing) {
            bassPresence = -1;
            return;
        }
        const player = Mixxx.PlayerManager.getPlayer(root.group);
        const track = player ? player.currentTrack : null;
        bassPresence = track ? track.bassPresence(positionProxy.value) : -1;
    }

    // Beats left until the next phrase (8 bars from bar 1 of the grid)
    function beatsToPhrase() {
        if (bar <= 0 || beat <= 0) {
            return 0;
        }
        return (8 - ((bar - 1) % 8)) * 4 - (beat - 1) - Math.max(0, Math.min(1, beatDistance));
    }

    Mixxx.ControlProxy {
        id: playProxy

        group: root.group
        key: "play"
    }
    Mixxx.ControlProxy {
        id: volumeProxy

        group: root.group
        key: "volume"
    }
    Mixxx.ControlProxy {
        id: orientationProxy

        group: root.group
        key: "orientation"
    }
    Mixxx.ControlProxy {
        id: vuProxy

        group: root.group
        key: "vu_meter"
    }
    Mixxx.ControlProxy {
        id: bpmProxy

        group: root.group
        key: "bpm"
    }
    Mixxx.ControlProxy {
        id: barProxy

        group: root.group
        key: "bar_current"
    }
    Mixxx.ControlProxy {
        id: beatProxy

        group: root.group
        key: "bar_beat"
    }
    Mixxx.ControlProxy {
        id: distanceProxy

        group: root.group
        key: "beat_distance"
    }
    Mixxx.ControlProxy {
        id: positionProxy

        group: root.group
        key: "playposition"
    }
    Mixxx.ControlProxy {
        id: lowProxy

        group: "[EqualizerRack1_" + root.group + "_Effect1]"
        key: "parameter1"
    }
    Mixxx.ControlProxy {
        id: killProxy

        group: "[EqualizerRack1_" + root.group + "_Effect1]"
        key: "button_parameter1"
    }
}

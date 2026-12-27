import Mixxx 1.0 as Mixxx
import QtQml
import QtQuick

// The pad tabs of the deck follow any controller, not only the DDJ-FLX4
// (whose script sets controller_pad_mode itself): a hot cue, beat jump or
// beat loop played on the controller shows that mode on the screen. It only
// moves between these three modes; pad FX, keyboard, key shift and stems are
// chosen on purpose and use the same controls, so they are left alone.
Item {
    id: follower

    required property string group
    required property var padModeProxy

    readonly property int hotcueMode: 0
    readonly property int beatjumpMode: 2
    readonly property int beatloopMode: 6
    readonly property var watched: {
        const list = [];
        for (let i = 1; i <= 8; i++) {
            list.push(["hotcue_" + i + "_activate", follower.hotcueMode]);
            list.push(["hotcue_" + i + "_gotoandplay", follower.hotcueMode]);
        }
        for (const size of ["1", "2", "4", "8", "16", "32"]) {
            list.push(["beatjump_" + size + "_forward", follower.beatjumpMode]);
            list.push(["beatjump_" + size + "_backward", follower.beatjumpMode]);
        }
        // beatloop_4_activate is left out: it is the dedicated 4 BEAT loop
        // key of many controllers (and LOOP IN right click), not a pad
        for (const size of ["0.25", "0.5", "1", "2", "4", "8", "16", "32"]) {
            if (size !== "4") {
                list.push(["beatloop_" + size + "_activate", follower.beatloopMode]);
            }
            list.push(["beatlooproll_" + size + "_activate", follower.beatloopMode]);
        }
        return list;
    }

    function follow(mode) {
        const current = Math.round(follower.padModeProxy.value);
        if (current !== follower.hotcueMode && current !== follower.beatjumpMode &&
                current !== follower.beatloopMode) {
            return;
        }
        if (current !== mode) {
            follower.padModeProxy.value = mode;
        }
    }

    visible: false
    width: 0
    height: 0

    Instantiator {
        model: follower.watched

        delegate: Mixxx.ControlProxy {
            required property var modelData

            group: follower.group
            key: modelData[0]
            onValueChanged: {
                if (value > 0) {
                    follower.follow(modelData[1]);
                }
            }
        }
    }
}

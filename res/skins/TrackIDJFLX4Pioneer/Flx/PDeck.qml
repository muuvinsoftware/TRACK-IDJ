import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// Um deck da DDJ-FLX4 em formato largo: as pecas sao as do desenho aprovado,
// na medida do deck 1 (1280 x 709) e nas mesmas posicoes; como a tela e mais
// larga que a controladora, cada grupo (Parte) so se afasta um pouco dos
// outros. Cada tecla faz o mesmo que a
// tecla da controladora e acende junto com ela. As caixinhas escritas sob
// as teclas (SHIFT na controladora) tambem sao teclas:
//   IN / OUT         loop in (segurar: 4 batidas para tras) / loop out
//   IN ADJ / OUT ADJ ajusta o ponto do loop com o jog
//   4 BEAT/EXIT      loop de 4 batidas ou sai do loop; ACTIVE: volta ao loop
//   CUE/LOOP CALL    metade / dobro do loop; DEL. / MEMORY: parte anterior /
//                    seguinte da musica
//   BEAT SYNC        sync (segurar: MASTER); TEMPO RANGE: faixa do tempo
//   SEARCH           32 batidas para tras / para a frente
Item {
    id: root

    required property int deckNumber
    property real k: 1
    // O que fica embaixo do jog (SHIFT, CUE, PLAY, modos, pads e TEMPO)
    readonly property real kb: k * 1.25
    // A linha de cima (IN, OUT, EXIT, CUE/LOOP CALL e BEAT SYNC)
    readonly property real kt: k * 1.14
    // O tamanho do deck nas medidas do desenho e a largura que sobra
    readonly property real w: width / k
    readonly property real h: height / k
    readonly property real spare: w - 424
    readonly property real leftX: -15
    readonly property real centerX: -15 + spare * 0.5
    readonly property real rightX: -15 + spare
    readonly property real topY: (h - 693) / 2 - 15
    readonly property string group: "[Channel" + deckNumber + "]"
    // SHIFT da tela ou da controladora
    property bool screenShift: false
    readonly property bool shift: screenShift || controllerShift.value > 0
    readonly property var padModes: ["hotcue", "padfx1", "beatjump", "sampler",
        "keyboard", "padfx2", "beatloop", "keyshift"]
    readonly property int padMode: Math.max(0, Math.min(7, Math.round(padModeProxy.value)))
    readonly property var tempoRanges: [0.06, 0.10, 0.16, 0.25]
    readonly property bool looping: loopEnabled.value > 0
    // 0 nada, 1 IN ADJ, 2 OUT ADJ
    property int loopAdjust: 0
    // O ponto que pisca: da tela ou da controladora
    readonly property int adjusting: loopAdjust > 0 ? loopAdjust : Math.round(controllerAdjust.value)
    property bool blink: true

    function trigger(proxy) {
        proxy.value = 1;
        proxy.value = 0;
    }
    function cycleTempoRange() {
        let next = 0;
        for (let i = 0; i < tempoRanges.length; i++) {
            if (Math.abs(rateRange.value - tempoRanges[i]) < 0.001)
                next = (i + 1) % tempoRanges.length;
        }
        rateRange.value = tempoRanges[next];
    }
    function toggleAdjust(which) {
        loopAdjust = looping && loopAdjust !== which ? which : 0;
    }
    // Cerca de 1 ms por grau do jog
    function moveLoopPoint(degrees) {
        const proxy = loopAdjust === 1 ? loopStart : (loopAdjust === 2 ? loopEnd : null);
        if (!proxy || !looping || proxy.value < 0)
            return;
        const value = proxy.value + Math.round(degrees * sampleRate.value * 0.001) * 2;
        proxy.value = loopAdjust === 1 ? Math.max(0, Math.min(value, loopEnd.value - 2)) : Math.max(loopStart.value + 2, value);
    }
    function pressMode(base, shifted) {
        padModeProxy.value = base + (shifted ? 4 : 0);
    }

    onLoopingChanged: {
        if (!looping)
            loopAdjust = 0;
    }

    Timer {
        interval: 500
        repeat: true
        running: root.looping
        onRunningChanged: root.blink = true
        onTriggered: root.blink = !root.blink
    }

    Mixxx.ControlProxy { id: controllerShift; group: "[Flx4]"; key: "shift_" + root.deckNumber }
    Mixxx.ControlProxy { id: controllerAdjust; group: "[Flx4]"; key: "loop_adjust_" + root.deckNumber }
    Mixxx.ControlProxy { id: padModeProxy; group: root.group; key: "controller_pad_mode" }
    Mixxx.ControlProxy { id: rateRange; group: root.group; key: "rateRange" }
    Mixxx.ControlProxy { id: rate; group: root.group; key: "rate" }
    Mixxx.ControlProxy { id: rateDir; group: root.group; key: "rate_dir" }
    Mixxx.ControlProxy { id: loopEnabled; group: root.group; key: "loop_enabled" }
    Mixxx.ControlProxy { id: loopStart; group: root.group; key: "loop_start_position" }
    Mixxx.ControlProxy { id: loopEnd; group: root.group; key: "loop_end_position" }
    Mixxx.ControlProxy { id: loop4; group: root.group; key: "beatloop_4_activate" }
    Mixxx.ControlProxy { id: loopAnchor; group: root.group; key: "loop_anchor" }
    Mixxx.ControlProxy { id: loopSize; group: root.group; key: "beatloop_size" }
    Mixxx.ControlProxy { id: loopActivate; group: root.group; key: "beatloop_activate" }
    Mixxx.ControlProxy { id: loopIn; group: root.group; key: "loop_in" }
    Mixxx.ControlProxy { id: reloop; group: root.group; key: "reloop_toggle" }
    Mixxx.ControlProxy { id: reloopStop; group: root.group; key: "reloop_andstop" }
    Mixxx.ControlProxy { id: halve; group: root.group; key: "loop_halve" }
    Mixxx.ControlProxy { id: twice; group: root.group; key: "loop_double" }
    Mixxx.ControlProxy { id: partBefore; group: root.group; key: "pulse_section_prev" }
    Mixxx.ControlProxy { id: partAfter; group: root.group; key: "pulse_section_next" }
    Mixxx.ControlProxy { id: beatjump; group: root.group; key: "beatjump" }
    Mixxx.ControlProxy { id: sync; group: root.group; key: "sync_enabled" }
    Mixxx.ControlProxy { id: leader; group: root.group; key: "sync_leader" }
    Mixxx.ControlProxy { id: cueLight; group: root.group; key: "cue_indicator" }
    Mixxx.ControlProxy { id: playLight; group: root.group; key: "play_indicator" }
    Mixxx.ControlProxy { id: sampleRate; group: root.group; key: "track_samplerate" }

    PadModeFollower {
        group: root.group
        padModeProxy: padModeProxy
    }

    component Parte: Item {
        property real dx: 0
        property real dy: root.topY
        // Um grupo maior: cresce a partir do ponto (px, py) do desenho, que
        // anda (mx, my). Dentro dele as pecas usam k: kg
        property bool big: false
        property real kg: root.kb
        property real px: 0
        property real py: 0
        property real mx: 0
        property real my: 0

        x: Math.round(big ? (dx + px + mx) * root.k - px * kg : dx * root.k)
        y: Math.round(big ? (dy + py + my) * root.k - py * kg : dy * root.k)
    }

    // ---------------- linha do loop ----------------
    Parte {
        big: true; kg: root.kt; px: 52; py: 116
        dx: root.leftX

        Peca { k: root.kt; peca: "loopa"; rx: 40; ry: 38; rw: 198; rh: 84 }
        // IN e OUT ficam acesas e piscam com o loop ligado
        Peca { k: root.kt; peca: "in"; rx: 51; ry: 56; rw: 45; rh: 45; visible: root.looping && (root.adjusting === 2 || !root.blink) }
        Peca { k: root.kt; peca: "out"; rx: 117; ry: 56; rw: 45; rh: 45; visible: root.looping && (root.adjusting === 1 || !root.blink) }
        Peca { k: root.kt; peca: "exit"; rx: 188; ry: 62; rw: 34; rh: 33; visible: root.looping }

        Tecla {
            k: root.kt; rx: 52.3; ry: 57.3; rw: 42.4; rh: 42.4; press: "press_in_" + root.deckNumber; round: true
            holdMs: 500
            onClicked: root.shift ? root.toggleAdjust(1) : root.trigger(loopIn)
            // Segurar: loop das ultimas 4 batidas, como na controladora
            onHeld: {
                const anchor = loopAnchor.value;
                loopAnchor.value = 1;
                loopSize.value = 4;
                root.trigger(loopActivate);
                loopAnchor.value = anchor;
            }
        }
        Tecla {
            k: root.kt; rx: 118.2; ry: 57.3; rw: 42.4; rh: 42.4; press: "press_out_" + root.deckNumber; round: true
            group: root.shift ? "" : root.group
            key: "loop_out"
            onClicked: {
                if (root.shift)
                    root.toggleAdjust(2);
            }
        }
        Tecla { k: root.kt; rx: 61.6; ry: 108; rw: 24.4; rh: 8; onClicked: root.toggleAdjust(1) }
        Tecla { k: root.kt; rx: 122.4; ry: 108; rw: 34.1; rh: 8; onClicked: root.toggleAdjust(2) }
        Tecla {
            k: root.kt; rx: 189.8; ry: 63.3; rw: 30; rh: 30; press: "press_exit_" + root.deckNumber; round: true
            onClicked: root.trigger(root.shift ? reloopStop : (root.looping ? reloop : loop4))
        }
        Tecla { k: root.kt; rx: 190.5; ry: 101.2; rw: 29.1; rh: 8.6; onClicked: root.trigger(reloop) }
    }
    Parte {
        big: true; kg: root.kt; px: 298; py: 112
        dx: root.centerX

        Peca { k: root.kt; peca: "loopb"; rx: 246; ry: 38; rw: 106; rh: 84 }
        Tecla { k: root.kt; rx: 259; ry: 66.5; rw: 24; rh: 24; press: "press_call_left_" + root.deckNumber; round: true; onClicked: root.trigger(root.shift ? partBefore : halve) }
        Tecla { k: root.kt; rx: 313; ry: 66.5; rw: 24; rh: 24; press: "press_call_right_" + root.deckNumber; round: true; onClicked: root.trigger(root.shift ? partAfter : twice) }
        Tecla { k: root.kt; rx: 259.2; ry: 101.2; rw: 23.4; rh: 8.6; onClicked: root.trigger(partBefore) }
        Tecla { k: root.kt; rx: 310.4; ry: 101.2; rw: 29.2; rh: 8.6; onClicked: root.trigger(partAfter) }
    }
    Parte {
        big: true; kg: root.kt; px: 409; py: 112
        dx: root.rightX

        Peca { k: root.kt; peca: "loopc"; rx: 356; ry: 38; rw: 62; rh: 84 }
        Peca { k: root.kt; peca: "sync"; rx: 370; ry: 61; rw: 35; rh: 35; visible: sync.value > 0 }
        Tecla {
            k: root.kt; rx: 369.6; ry: 60.7; rw: 36; rh: 36; press: "press_sync_" + root.deckNumber; round: true
            holdMs: 700
            onClicked: {
                if (root.shift)
                    root.cycleTempoRange();
                else
                    sync.value = sync.value > 0 ? 0 : 1;
            }
            onHeld: leader.value = 1
        }
        Tecla { k: root.kt; rx: 365; ry: 101.2; rw: 44.2; rh: 8.6; onClicked: root.cycleTempoRange() }
    }

    // ---------------- jog ----------------
    Parte {
        dx: root.centerX

        Peca { k: root.k; peca: "jog" + (root.deckNumber - 1); rx: 40; ry: 106; rw: 384; rh: 386 }
        // SEARCH
        Item {
            x: 94.9 * root.k
            y: 162.6 * root.k
            rotation: -44.5
            width: 0
            height: 0

            Tecla { k: root.k; rx: -24; ry: -6; rw: 24; rh: 12; radius: 5; onClicked: beatjump.value = -32 }
            Tecla { k: root.k; rx: 0; ry: -6; rw: 24; rh: 12; radius: 5; onClicked: beatjump.value = 32 }
        }

        Jog {
            x: (230.8 - 170.6) * root.k
            y: (297.8 - 170.6) * root.k
            width: 341.2 * root.k
            height: width
            k: root.k
            group: root.group
            deckNumber: root.deckNumber
            loopAdjusting: root.loopAdjust > 0
            adjusting: root.adjusting > 0
            onLoopAdjustTurned: degrees => root.moveLoopPoint(degrees)
        }
    }

    // ---------------- SHIFT ----------------
    Parte {
        big: true; px: 73.5; py: 490.4; mx: 8.7; my: -14
        dx: root.leftX

        Peca { k: root.kb; peca: "teclashift"; rx: 50; ry: 444; rw: 47; rh: 54 }
        Peca { k: root.kb; peca: "shift"; rx: 56; ry: 449; rw: 35; rh: 43; visible: root.shift }
        Tecla { k: root.kb; rx: 58; ry: 451; rw: 31; rh: 39.4; onClicked: root.screenShift = !root.screenShift }
    }

    // ---------------- CUE, PLAY, modos e pads ----------------
    Parte {
        big: true; px: 40; py: 669; my: 12.5
        dx: root.leftX

        Peca { k: root.kb; peca: "cueplay"; rx: 32; ry: 506; rw: 81; rh: 168 }
        Peca { k: root.kb; peca: "cue"; rx: 38; ry: 513; rw: 72; rh: 72; visible: cueLight.value > 0 }
        Peca { k: root.kb; peca: "play"; rx: 38; ry: 586; rw: 72; rh: 72; visible: playLight.value > 0 }

        Tecla {
            k: root.kb; rx: 40.2; ry: 515; rw: 67.2; rh: 67.2; press: "press_cue_" + root.deckNumber; round: true
            group: root.group
            key: root.shift ? "start_stop" : "cue_default"
        }
        Tecla {
            k: root.kb; rx: 40.2; ry: 587.8; rw: 67.2; rh: 67.2; press: "press_play_" + root.deckNumber; round: true
            group: root.group
            key: root.shift ? "reverseroll" : "play"
            toggle: !root.shift
        }
    }
    Parte {
        big: true; px: 230.6; py: 661; my: 20
        dx: root.centerX

        Peca { k: root.kb; peca: "pads"; rx: 114; ry: 500; rw: 236; rh: 174 }
        Repeater {
            model: 4

            Item {
                id: mode

                required property int index
                readonly property real cx: 144.6 + 57.35 * index
                readonly property bool on: root.padMode === index || (index === 3 && root.padMode > 7)

                Peca { k: root.kb; peca: "modo" + mode.index; rx: Math.round(mode.cx - 27); ry: 505; rw: Math.round(mode.cx + 27) - rx; rh: 24; visible: mode.on }
                Peca { k: root.kb; peca: "modo" + mode.index + "s"; rx: Math.round(mode.cx - 25); ry: 529; rw: Math.round(mode.cx + 25) - rx; rh: 14; visible: root.padMode === mode.index + 4 }
                Tecla { k: root.kb; rx: mode.cx - 22.4; ry: 509.7; rw: 44.8; rh: 16.4; press: "press_mode" + (mode.index + 1) + "_" + root.deckNumber; onClicked: root.pressMode(mode.index, root.shift); onRightClicked: root.pressMode(mode.index, true) }
                Tecla { k: root.kb; rx: mode.cx - 20.8; ry: 530.8; rw: 41.6; rh: 8.9; onClicked: root.pressMode(mode.index, true) }
            }
        }
        PPads {
            x: 124.4 * root.kb
            y: 556.6 * root.kb
            width: 213 * root.kb
            height: 99 * root.kb
            k: root.kb
            s: root.k
            group: root.group
            deckNumber: root.deckNumber
            mode: root.padModes[root.padMode]
            shift: root.shift
        }
    }

    // ---------------- TEMPO ----------------
    Parte {
        big: true; px: 414; py: 669; my: 12.5
        dx: root.rightX

        Peca { k: root.kb; peca: "trilho"; rx: 346; ry: 462; rw: 74; rh: 212 }
        Fader {
            k: root.kb
            rx: 362; ry: 466; rw: 52; rh: 182
            peca: "tempo"
            pecaX: 356; pecaY: 530.2; pecaW: 72; pecaH: 68
            pecaCenter: 556.44
            from: 489; to: 624
            // Para baixo (+) acelera, seja qual for a opcao de sentido do programa
            readonly property int direction: rateDir.value < 0 ? -1 : 1
            mirrorKey: "pos_tempo_" + root.deckNumber
            fraction: (rate.value * direction + 1) / 2
            onMoved: value => rate.value = (value * 2 - 1) * direction
            onReset: rate.value = 0
            onWheeled: (steps, fine) => rate.value = Math.max(-1, Math.min(1, rate.value - steps * direction * (fine ? 0.0004 : 0.002)))
        }
    }
}

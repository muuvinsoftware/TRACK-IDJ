import Mixxx 1.0 as Mixxx
import QtQuick
import "../Theme"

// O meio da DDJ-FLX4: LOAD e BROWSE, os canais, o fone, o microfone, o
// BEAT FX e o crossfader, nas medidas do desenho (1280 x 709).
Item {
    id: root

    property real k: 1
    readonly property string unit: "[EffectRack1_EffectUnit1]"
    readonly property string slot: "[EffectRack1_EffectUnit1_Effect1]"
    // SHIFT de um dos decks
    property bool shift: false
    readonly property bool beatFxMode: beatFx.value > 0
    readonly property bool fxOn: enabled1.value > 0 || enabled2.value > 0 || enabled3.value > 0
    property bool blink: true

    signal loadPressed(int deck)
    signal browsePressed
    signal browseTurned(int steps)
    signal backPressed
    signal expandPressed
    signal viewPressed
    signal smartFaderPressed

    property bool smartFaderOn: false

    function trigger(proxy) {
        proxy.value = 1;
        proxy.value = 0;
    }
    // Os mesmos passos do script da controladora
    function selectBeatFx(proxy) {
        const wasOn = enabled1.value > 0;
        focused.value = 1;
        enabled2.value = 0;
        enabled3.value = 0;
        proxy.value = 1;
        enabled1.value = wasOn ? 1 : 0;
    }
    function step(direction) {
        if (beatFxMode)
            (direction > 0 ? stepUp : stepDown).value = 1;
        else
            focused.value = ((Math.round(focused.value) - 1 + direction) % 3 + 3) % 3 + 1;
    }
    function toggleFx() {
        if (beatFxMode) {
            enabled1.value = enabled1.value > 0 ? 0 : 1;
            return;
        }
        const on = !fxOn;
        [[enabled1, loaded1], [enabled2, loaded2], [enabled3, loaded3]].forEach(pair => pair[0].value = on && pair[1].value > 0 ? 1 : 0);
    }
    function releaseFx() {
        mix.parameter = 0;
        [enabled1, enabled2, enabled3].forEach(proxy => proxy.value = 0);
    }
    function assign(one, two) {
        assign1.value = one ? 1 : 0;
        assign2.value = two ? 1 : 0;
        assignMaster.value = !one && !two ? 1 : 0;
    }
    // SMART CFX: os knobs CFX tocam um efeito combinado em vez do filtro
    function setCfx(preset) {
        cfx1.value = preset;
        cfx2.value = preset;
    }
    function toggleSmartCfx() {
        setCfx(cfx1.value > 0 ? 0 : Math.max(1, cfxPreset.value));
    }
    function nextCfx() {
        if (cfxCount.value < 1)
            return;
        cfxPreset.value = cfxPreset.value % cfxCount.value + 1;
        setCfx(cfxPreset.value);
    }
    // AUTO: 1 batida. TAP: o valor mais perto do intervalo batido
    function beatNumber(text) {
        const parts = text.split("/");
        return parts.length === 2 ? parts[0] / parts[1] : Number(text);
    }
    function setFxBeats(beats) {
        const list = fxName.steps[fxName.fx];
        if (!list || list.some(text => /[%+-]/.test(text)))
            return;
        let best = 0;
        list.forEach((text, i) => {
            if (Math.abs(Math.log(beatNumber(text) / beats)) < Math.abs(Math.log(beatNumber(list[best]) / beats)))
                best = i;
        });
        beatFxStep.value = best + 1;
    }
    property var taps: []
    function tapFx() {
        const now = Date.now();
        if (taps.length > 0 && now - taps[taps.length - 1] > 3000)
            taps = [];
        taps = taps.concat([now]).slice(-5);
        const bpm = assign2.value > 0 && assign1.value <= 0 ? bpm2.value : (bpm1.value > 0 ? bpm1.value : bpm2.value);
        if (taps.length < 2 || bpm <= 0)
            return;
        setFxBeats((taps[taps.length - 1] - taps[0]) / (taps.length - 1) * bpm / 60000);
    }

    // Sem a controladora ligada, os knobs CFX tambem comecam com o filtro
    Mixxx.ControlProxy { id: cfxLoaded1; group: "[QuickEffectRack1_[Channel1]_Effect1]"; key: "loaded" }
    Mixxx.ControlProxy { id: cfxLoaded2; group: "[QuickEffectRack1_[Channel2]_Effect1]"; key: "loaded" }
    Timer {
        interval: 1500
        running: true
        onTriggered: [[cfx1, cfxLoaded1], [cfx2, cfxLoaded2]].forEach(pair => {
            if (pair[1].value <= 0) {
                pair[0].value = -1;
                pair[0].value = 0;
            }
        })
    }
    Timer {
        interval: 400
        repeat: true
        running: root.fxOn
        onRunningChanged: root.blink = true
        onTriggered: root.blink = !root.blink
    }

    Mixxx.ControlProxy { id: focused; group: root.unit; key: "focused_effect" }
    Mixxx.ControlProxy { id: mix; group: root.unit; key: "mix" }
    Mixxx.ControlProxy { id: beatFx; group: root.slot; key: "beat_fx" }
    Mixxx.ControlProxy { id: beatFxStep; group: root.slot; key: "beat_fx_step" }
    Mixxx.ControlProxy { id: fxNext; group: root.slot; key: "beat_fx_next" }
    Mixxx.ControlProxy { id: fxPrev; group: root.slot; key: "beat_fx_prev" }
    Mixxx.ControlProxy { id: stepUp; group: root.slot; key: "beat_fx_step_up" }
    Mixxx.ControlProxy { id: stepDown; group: root.slot; key: "beat_fx_step_down" }
    Mixxx.ControlProxy { id: enabled1; group: root.slot; key: "enabled" }
    Mixxx.ControlProxy { id: enabled2; group: "[EffectRack1_EffectUnit1_Effect2]"; key: "enabled" }
    Mixxx.ControlProxy { id: enabled3; group: "[EffectRack1_EffectUnit1_Effect3]"; key: "enabled" }
    Mixxx.ControlProxy { id: loaded1; group: root.slot; key: "loaded" }
    Mixxx.ControlProxy { id: loaded2; group: "[EffectRack1_EffectUnit1_Effect2]"; key: "loaded" }
    Mixxx.ControlProxy { id: loaded3; group: "[EffectRack1_EffectUnit1_Effect3]"; key: "loaded" }
    Mixxx.ControlProxy { id: assign1; group: root.unit; key: "group_[Channel1]_enable" }
    Mixxx.ControlProxy { id: assign2; group: root.unit; key: "group_[Channel2]_enable" }
    Mixxx.ControlProxy { id: assignMaster; group: root.unit; key: "group_[Master]_enable" }
    Mixxx.ControlProxy { id: cfx1; group: "[QuickEffectRack1_[Channel1]]"; key: "smart_cfx" }
    Mixxx.ControlProxy { id: cfx2; group: "[QuickEffectRack1_[Channel2]]"; key: "smart_cfx" }
    Mixxx.ControlProxy { id: cfxCount; group: "[QuickEffectRack1_[Channel1]]"; key: "smart_cfx_count" }
    Mixxx.ControlProxy { id: cfxPreset; group: "[Flx4]"; key: "smart_cfx_preset" }
    Mixxx.ControlProxy { id: wavesKey; group: "[Flx4]"; key: "waves" }
    Mixxx.ControlProxy { id: masterCue; group: "[Flx4]"; key: "master_cue" }
    Mixxx.ControlProxy { id: autoButton; group: "[Flx4]"; key: "fx_auto"; onValueChanged: if (value > 0) root.setFxBeats(1) }
    Mixxx.ControlProxy { id: tapButton; group: "[Flx4]"; key: "fx_tap"; onValueChanged: if (value > 0) root.tapFx() }
    Mixxx.ControlProxy { id: bpm1; group: "[Channel1]"; key: "bpm" }
    Mixxx.ControlProxy { id: bpm2; group: "[Channel2]"; key: "bpm" }
    Mixxx.ControlProxy { id: headMix; group: "[Master]"; key: "headMix" }
    Mixxx.ControlProxy { id: crossfader; group: "[Master]"; key: "crossfader" }

    // A tela e mais larga que a controladora: as tres partes do mixer, nas
    // posicoes do desenho, so se afastam um pouco
    readonly property real spare: width / k - 397
    readonly property real topY: (height / k - 693) / 2 - 15

    // A linha que liga o SMART CFX aos dois CFX, por baixo de tudo
    component Ligacao: Rectangle {
        property real de: 0
        property real ate: 0

        x: Math.round(de * root.k)
        y: Math.round((360.6 + root.topY) * root.k)
        width: Math.round((ate - de) * root.k)
        height: Math.max(1, Math.round(root.k))
        color: "#181818"
    }
    Ligacao { de: 66.5 + root.spare * 0.13; ate: 122 + root.spare * 0.5 }
    Ligacao { de: 172 + root.spare * 0.5; ate: 225.5 + root.spare * 0.5 }

    Grupo {
        id: canais

        k: root.k; art: "mixerc"; ax: 532; ay: 18; aw: 212; ah: 674
        cx: 198.8 + root.spare * 0.5
        topo: ay + root.topY

        // ---------------- LOAD e BROWSE ----------------
        Repeater {
            model: 2

            Tecla {
                required property int index

                k: root.k; rx: index === 0 ? 533.2 : 701; ry: 42.6; rw: 40.4; rh: 19.6; press: "press_load_" + (index + 1)
                // SHIFT, como na controladora: tela cheia e VIEW
                onClicked: !root.shift ? root.loadPressed(index + 1) : (index === 0 ? root.expandPressed() : root.viewPressed())
            }
        }
        Tecla { k: root.k; rx: 540.2; ry: 65.2; rw: 27.6; rh: 11; onClicked: root.expandPressed() }
        Tecla { k: root.k; rx: 708.2; ry: 67; rw: 26.8; rh: 8; onClicked: root.viewPressed() }
        Tecla {
            k: root.k; rx: 615.7; ry: 13.5; rw: 43.6; rh: 43.6; press: "press_browse"; round: true
            onClicked: root.shift ? root.backPressed() : root.browsePressed()
            onWheeled: steps => root.browseTurned(steps)
        }
        Tecla { k: root.k; rx: 622.8; ry: 71.2; rw: 29; rh: 8.2; onClicked: root.backPressed() }

        // ---------------- canais ----------------
        Repeater {
            model: 2

            Item {
                id: strip

                required property int index
                readonly property string group: "[Channel" + (index + 1) + "]"
                readonly property string eq: "[EqualizerRack1_" + group + "_Effect1]"
                readonly property real dx: 103.4 * index
                // Luzes do nivel: 5, como na controladora
                readonly property int leds: vu.value < 0.02 ? 0 : Math.max(1, Math.min(5, Math.ceil(vu.value * 5 - 0.15)))

                Mixxx.ControlProxy { id: volume; group: strip.group; key: "volume" }
                Mixxx.ControlProxy { id: pfl; group: strip.group; key: "pfl" }
                Mixxx.ControlProxy { id: quantize; group: strip.group; key: "quantize" }
                Mixxx.ControlProxy { id: vu; group: strip.group; key: "vu_meter" }

                Knob { k: root.k; cx: 585.9 + strip.dx; cy: 106.4; r: 16.4; group: strip.group; key: "pregain"; mirrorKey: "pos_trim_" + (strip.index + 1) }
                Knob { k: root.k; cx: 585.9 + strip.dx; cy: 169.7; group: strip.eq; key: "parameter3"; mirrorKey: "pos_high_" + (strip.index + 1) }
                Knob { k: root.k; cx: 585.9 + strip.dx; cy: 232.6; group: strip.eq; key: "parameter2"; mirrorKey: "pos_mid_" + (strip.index + 1) }
                Knob { k: root.k; cx: 585.9 + strip.dx; cy: 295.6; group: strip.eq; key: "parameter1"; mirrorKey: "pos_low_" + (strip.index + 1) }
                Knob { k: root.k; cx: 585.9 + strip.dx; cy: 360.8; group: "[QuickEffectRack1_" + strip.group + "]"; key: "super1"; mirrorKey: "pos_cfx_" + (strip.index + 1) }

                // As 5 luzes nunca saem do lugar: cada uma e um recorte fixo do
                // desenho, presa ao fundo do mixer (em cima da luz apagada),
                // que so acende e apaga
                Repeater {
                    model: 5

                    Item {
                        id: led

                        required property int index
                        readonly property real kx: canais.fundo.width / (canais.aw + 2 * canais.fundo.m)
                        readonly property real ky: canais.fundo.height / (canais.ah + 2 * canais.fundo.m)

                        // 0 em cima; os cortes ficam no meio do vao entre as luzes
                        x: canais.fundo.x + (620 - 8 + 22.7 * strip.index - canais.ax + canais.fundo.m) * kx
                        y: canais.fundo.y + (177 + 1.25 + 22 * index - canais.ay + canais.fundo.m) * ky
                        width: 29 * kx
                        height: 22 * ky
                        // Apagada, a luz continua no lugar, so sem brilho
                        opacity: strip.leds >= 5 - index ? 1 : 0.26
                        clip: true

                        Image {
                            y: -(8 + 1.25 + 22 * led.index) * led.ky
                            width: 29 * led.kx
                            height: 128 * led.ky
                            sourceSize.width: Math.max(1, Math.round(29 * Theme.artScale))
                            sourceSize.height: Math.max(1, Math.round(128 * Theme.artScale))
                            source: Theme.artScale > 0 ? Qt.resolvedUrl("../images/vu.png") : ""
                            smooth: true
                        }
                    }
                }

                Peca { k: root.k; peca: "fone"; rx: 562 + strip.dx; ry: 411; rw: 48; rh: 27; visible: pfl.value > 0 }
                Tecla {
                    k: root.k; rx: 567 + strip.dx; ry: 415.6; rw: 38; rh: 17.8; press: "press_headphone_" + (strip.index + 1)
                    onClicked: {
                        const proxy = root.shift ? quantize : pfl;
                        proxy.value = proxy.value > 0 ? 0 : 1;
                    }
                }
                Fader {
                    k: root.k
                    rx: 554 + strip.dx; ry: 466; rw: 64; rh: 124
                    peca: "canal"
                    pecaX: 546 + strip.dx; pecaY: 507; pecaW: 86; pecaH: 49
                    pecaCenter: 529
                    from: 579.4; to: 478.6
                    fraction: volume.parameter
                    mirrorKey: "pos_volume_" + (strip.index + 1)
                    onMoved: value => volume.parameter = value
                    onReset: volume.parameter = 1
                    onWheeled: (steps, fine) => volume.parameter = Math.max(0, Math.min(1, volume.parameter + steps * (fine ? 0.01 : 0.05)))
                }
            }
        }

        // ---------------- crossfader ----------------
        Fader {
            k: root.k
            horizontal: true
            rx: 576; ry: 620; rw: 124; rh: 64
            peca: "crossfader"
            pecaX: 616; pecaY: 612; pecaW: 52; pecaH: 86
            pecaCenter: 637.5
            from: 587; to: 688
            fraction: (crossfader.value + 1) / 2
            mirrorKey: "pos_crossfader"
            onMoved: value => crossfader.value = value * 2 - 1
            onReset: crossfader.value = 0
            onWheeled: (steps, fine) => crossfader.value = Math.max(-1, Math.min(1, crossfader.value + steps * (fine ? 0.02 : 0.1)))
        }
    }

    Grupo {
        k: root.k; art: "mixere"; ax: 446; ay: 84; aw: 85; ah: 518
        cx: 49.3 + root.spare * 0.13
        topo: ay + root.topY

        // ---------------- esquerda: microfone, CFX e fone ----------------
        Knob { k: root.k; cx: 490.3; cy: 233; r: 17.2; group: "[Microphone]"; key: "pregain" }
        Knob { k: root.k; cx: 490.3; cy: 437.4; r: 17.6; group: "[Master]"; key: "headMix"; mirrorKey: "pos_headmix" }
        Knob { k: root.k; cx: 490.3; cy: 505; r: 17.6; group: "[Master]"; key: "headGain"; mirrorKey: "head_level" }
        Peca { k: root.k; peca: "cfx"; rx: 473; ry: 343; rw: 35; rh: 35; visible: cfx1.value > 0 }
        Tecla { k: root.k; rx: 475.3; ry: 345; rw: 30; rh: 30; press: "press_smart_cfx"; round: true; onClicked: root.shift ? root.nextCfx() : root.toggleSmartCfx() }
        Tecla { k: root.k; rx: 472.2; ry: 382.6; rw: 36.8; rh: 9; onClicked: root.nextCfx() }
        Peca { k: root.k; peca: "smart"; rx: 473; ry: 562; rw: 35; rh: 35; visible: root.smartFaderOn }
        Tecla { k: root.k; rx: 475.3; ry: 563.9; rw: 30; rh: 30; press: "press_smart_fader"; round: true; onClicked: root.smartFaderPressed() }
    }

    Grupo {
        k: root.k; art: "mixerd"; ax: 744; ay: 66; aw: 85; ah: 554
        cx: 347.3 + root.spare * 0.87
        topo: ay + root.topY

        // ---------------- direita: master e BEAT FX ----------------
        Knob { k: root.k; cx: 784.7; cy: 106.4; r: 19; group: "[Master]"; key: "gain"; resetParameter: 1; mirrorKey: "pos_master" }
        // CUE do master: na controladora o proprio hardware manda o master para o
        // fone e a tela acompanha; pela tela, vai pelo HEADPHONES MIX
        Peca { k: root.k; peca: "master"; rx: 761; ry: 157; rw: 47; rh: 25; visible: masterCue.value > 0 }
        Tecla {
            k: root.k; rx: 766.2; ry: 161.2; rw: 37.1; rh: 16.8; press: "press_master_cue"
            onClicked: {
                // SHIFT: liga e desliga as waveforms
                if (root.shift) {
                    wavesKey.value = wavesKey.value + 1;
                    return;
                }
                masterCue.value = masterCue.value > 0 ? 0 : 1;
                headMix.value = masterCue.value > 0 ? 0 : -1;
            }
        }

        // Nome e batida do efeito, por alguns segundos depois de mudar
        Text {
            id: fxName

            readonly property var names: ["DELAY", "ECHO", "PING PONG", "SPIRAL", "HELIX", "REVERB", "SHIMMER", "FLANGER", "PHASER", "FILTER", "TRANS", "ROLL", "PITCH", "VINYL BRAKE"]
            readonly property var echo: ["1/8", "1/4", "1/2", "3/4", "1", "2", "4"]
            readonly property var lfo: ["1/4", "1/2", "1", "3/2", "2", "3", "4", "8", "16", "32", "64"]
            readonly property var percent: ["20%", "40%", "60%", "80%", "100%"]
            readonly property var steps: [echo, echo, echo, echo, echo, percent, percent, lfo, lfo, lfo, ["1/8", "1/4", "1/2", "1"], ["1/32", "1/16", "1/8", "1/4", "1/2", "1", "2", "4"], ["-12", "-7", "-5", "-3", "-2", "-1", "+1", "+2", "+3", "+5", "+7", "+12"], ["1/4", "1/2", "1", "2", "4", "8", "16"]]
            readonly property int fx: Math.round(beatFx.value) - 1
            readonly property string beat: fx >= 0 && fx < names.length ? (steps[fx][Math.round(beatFxStep.value) - 1] || "") : ""
            readonly property string full: fx >= 0 && fx < names.length ? names[fx] + "  " + beat : ""

            x: 744 * root.k
            y: 246 * root.k
            width: 82 * root.k
            horizontalAlignment: Text.AlignHCenter
            renderType: Text.NativeRendering
            text: full
            color: "#f0922e"
            opacity: showFx.running || root.fxOn ? 1 : 0
            font.family: "Arial"
            font.pixelSize: Math.max(8, Math.round(8 * root.k))
            onFullChanged: showFx.restart()

            Timer {
                id: showFx

                interval: 3000
            }
            Behavior on opacity {
                NumberAnimation { duration: 200 }
            }
        }
        // CH SELECT: 1, 2 ou 1&2 (nenhum dos dois: o efeito vai no master)
        Rectangle {
            readonly property bool one: assign1.value > 0
            readonly property bool two: assign2.value > 0
            readonly property real pos: one && !two ? 772.4 : (two && !one ? 784.4 : 796.4)

            x: 762 * root.k
            y: 286.8 * root.k
            width: 44.6 * root.k
            height: 18.8 * root.k
            radius: root.k
            color: "#090909"

            Rectangle {
                x: (parent.pos - 762 - 9) * root.k
                y: 1.6 * root.k
                width: 18 * root.k
                height: 15.6 * root.k
                radius: root.k
                color: "#2a2a2a"

                Rectangle {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.max(1, 1.4 * root.k)
                    height: parent.height
                    color: "#cfcfcf"
                }
                Relevo { nome: "tecla"; canto: 44; f: root.k / 2.1447 * 0.8 }
            }
        }
        Repeater {
            model: 3

            Tecla {
                required property int index

                k: root.k; rx: 762 + 14.9 * index; ry: 270; rw: 14.8; rh: 36
                onClicked: root.assign(index !== 1, index !== 0)
            }
        }
        Tecla { k: root.k; rx: 765.2; ry: 350.2; rw: 39; rh: 19; press: "press_fx_select"; onClicked: root.selectBeatFx(root.shift ? fxPrev : fxNext) }
        Tecla { k: root.k; rx: 772.5; ry: 374.4; rw: 24.2; rh: 8.1; onClicked: root.selectBeatFx(fxPrev) }
        Tecla { k: root.k; rx: 752.2; ry: 415.6; rw: 26.8; rh: 18.6; press: "press_fx_left"; onClicked: root.step(-1) }
        Tecla { k: root.k; rx: 790; ry: 415.6; rw: 26.8; rh: 18.6; press: "press_fx_right"; onClicked: root.step(1) }
        Tecla { k: root.k; rx: 752.8; ry: 437.8; rw: 25.6; rh: 8; onClicked: root.setFxBeats(1) }
        Tecla { k: root.k; rx: 790.6; ry: 437.8; rw: 25.6; rh: 8; onClicked: root.tapFx() }
        Knob { k: root.k; cx: 784.7; cy: 504.4; r: 19; group: root.unit; key: "mix"; resetParameter: 0; mirrorKey: "pos_depth" }
        Peca { k: root.k; peca: "fx"; rx: 767; ry: 561; rw: 36; rh: 36; visible: root.fxOn && !root.blink }
        Tecla { k: root.k; rx: 768; ry: 562.2; rw: 33.4; rh: 33.4; press: "press_fx_on"; round: true; onClicked: root.shift ? root.releaseFx() : root.toggleFx() }
        Tecla { k: root.k; rx: 759.8; ry: 606.2; rw: 49.6; rh: 8.2; onClicked: root.releaseFx() }
    }
}

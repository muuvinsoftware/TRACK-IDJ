// Pioneer-DDJ-FLX4-script.js
// ****************************************************************************
// * Mixxx mapping script file for the Pioneer DDJ-FLX4.
// * Mostly adapted from the DDJ-400 mapping script
// * Authors: Warker, nschloe, dj3730, jusko, Robert904
// ****************************************************************************
//
//  Implemented (as per manufacturer's manual):
//      * Mixer Section (Faders, EQ, Filter, Gain, Cue)
//      * Browsing and loading + Waveform zoom (shift)
//        BROWSE press opens folders, SHIFT + BROWSE press goes back
//      * Jogwheels, Scratching, Bending, Loop adjust
//      * Cycle Temporange
//      * Beat Sync
//      * Hot Cue Mode
//      * Beat Loop Mode
//      * Beat Jump Mode
//      * Sampler Mode
//      * Keyshift mode
//      * Keyboard mode: plays the last used hot cue in 8 different keys
//                       (SHIFT + pad selects the hot cue to play)
//      * Pad FX1 mode: eight effects, one per pad, on while a pad is held;
//        LEVEL/DEPTH sets how strong it is. The effects are chosen in the
//        skin (right click on a pad in PAD FX1 mode).
//                      (SHIFT + pad: slicer, 8 slices of the next 8 beats)
//      * -4BEAT: holding LOOP IN sets a 4 beat loop that ends at the current
//                position
//      * CUE/LOOP CALL: 1/2X and 2X of the loop size, of the active loop or
//                       of the next one (the size on screen follows)
//
//  Custom (Mixxx specific mappings):
//      * BeatFX: Assigned Effect Unit 1
//                v FX_SELECT Load next effect.
//                SHIFT + v FX_SELECT Load previous effect.
//                < LEFT Cycle effect focus leftward
//                > RIGHT Cycle effect focus rightward
//                ON/OFF toggles focused effect slot
//                SHIFT + ON/OFF disables all three effect slots.
//
//      * Phrase map: next / previous part (Intro, Verse, Build, Drop, Break,
//        Outro) with Shift + </> CUE/LOOP CALL arrows, in sync; BEAT JUMP
//        mode Shift + PAD 1 / 2 / 3: previous part, next part, next DROP
//      * Toggle quantize (Shift + channel cue)
//      * Toggle BPM/beatgrid lock (Shift + LOAD)
//      * PAD FX2 mode: the same effects and slicer as PAD FX1
//
//  Not implemented (after discussion and trial attempts):
//      * CUE/LOOP CALL - memory & delete (complex and not useful. Hot cues are sufficient)
//
//  CFX: plain filter (Filter quick effect)
//  BEAT FX SELECT (SHIFT: back): Delay, Echo, Ping Pong, Spiral, Helix,
//      Reverb, Shimmer, Flanger, Phaser, Filter, Trans, Roll, Pitch, Vinyl Brake
//  BEAT ◀ ▶: beat value of the Beat FX; LEVEL/DEPTH: its level
//  BEAT FX ON/OFF: echoes and reverbs fade out when switched off (echo out)
//  SHIFT + LEVEL/DEPTH: browse all the Beat FX effect chains
//
//  SMART CFX: the CFX knobs play a combined effect instead of the filter;
//      SHIFT: next combined effect
//  SMART FADER: opens SMART MIX
//  SHIFT + LOAD 1: full screen; SHIFT + LOAD 2 (VIEW): library on and off;
//  SHIFT + MASTER CUE: waveforms on and off (skin FLEX 4 - PIONEER DJ)
//  SHIFT + BEAT <: 1 beat (AUTO); SHIFT + BEAT >: beat value by tapping (TAP)
//  SHIFT + channel fader: fader start (up: play, down: back to the cue)

var PioneerDDJFLX4 = {};

PioneerDDJFLX4.lights = {
    beatFx: {
        status: 0x94,
        data1: 0x47,
    },
    shiftBeatFx: {
        status: 0x94,
        data1: 0x43,
    },
    deck1: {
        vuMeter: {
            status: 0xB0,
            data1: 0x02,
        },
        playPause: {
            status: 0x90,
            data1: 0x0B,
        },
        shiftPlayPause: {
            status: 0x90,
            data1: 0x47,
        },
        cue: {
            status: 0x90,
            data1: 0x0C,
        },
        shiftCue: {
            status: 0x90,
            data1: 0x48,
        },
        hotcueMode: {
            status: 0x90,
            data1: 0x1B,
        },
        keyboardMode: {
            status: 0x90,
            data1: 0x69,
        },
        padFX1Mode: {
            status: 0x90,
            data1: 0x1E,
        },
        padFX2Mode: {
            status: 0x90,
            data1: 0x6B,
        },
        beatJumpMode: {
            status: 0x90,
            data1: 0x20,
        },
        beatLoopMode: {
            status: 0x90,
            data1: 0x6D,
        },
        samplerMode: {
            status: 0x90,
            data1: 0x22,
        },
        keyShiftMode: {
            status: 0x90,
            data1: 0x6F,
        },
    },
    deck2: {
        vuMeter: {
            status: 0xB0,
            data1: 0x02,
        },
        playPause: {
            status: 0x91,
            data1: 0x0B,
        },
        shiftPlayPause: {
            status: 0x91,
            data1: 0x47,
        },
        cue: {
            status: 0x91,
            data1: 0x0C,
        },
        shiftCue: {
            status: 0x91,
            data1: 0x48,
        },
        hotcueMode: {
            status: 0x91,
            data1: 0x1B,
        },
        keyboardMode: {
            status: 0x91,
            data1: 0x69,
        },
        padFX1Mode: {
            status: 0x91,
            data1: 0x1E,
        },
        padFX2Mode: {
            status: 0x91,
            data1: 0x6B,
        },
        beatJumpMode: {
            status: 0x91,
            data1: 0x20,
        },
        beatLoopMode: {
            status: 0x91,
            data1: 0x6D,
        },
        samplerMode: {
            status: 0x91,
            data1: 0x22,
        },
        keyShiftMode: {
            status: 0x91,
            data1: 0x6F,
        },
    },
};

// Store timer IDs
PioneerDDJFLX4.timers = {};

// Keep alive timer
PioneerDDJFLX4.sendKeepAlive = function() {
    midi.sendSysexMsg([0xF0, 0x00, 0x40, 0x05, 0x00, 0x00, 0x04, 0x05, 0x00, 0x50, 0x02, 0xf7], 12); // This was reverse engineered with Wireshark
};

// Jog wheel constants
PioneerDDJFLX4.vinylMode = true;
PioneerDDJFLX4.alpha = 1.0/8;
PioneerDDJFLX4.beta = PioneerDDJFLX4.alpha/32;

// Multiplier for fast seek through track using SHIFT+JOGWHEEL
PioneerDDJFLX4.fastSeekScale = 150;
PioneerDDJFLX4.bendScale = 0.8;

PioneerDDJFLX4.tempoRanges = [0.06, 0.10, 0.16, 0.25];

PioneerDDJFLX4.shiftButtonDown = [false, false];

// Jog wheel loop adjust
PioneerDDJFLX4.loopAdjustIn = [false, false];
PioneerDDJFLX4.loopAdjustOut = [false, false];
PioneerDDJFLX4.loopAdjustMultiply = 50;

// Beatjump pad (beatjump_size values)
PioneerDDJFLX4.beatjumpSizeForPad = {
    0x20: -1, // PAD 1
    0x21: 1,  // PAD 2
    0x22: -2, // PAD 3
    0x23: 2,  // PAD 4
    0x24: -4, // PAD 5
    0x25: 4,  // PAD 6
    0x26: -8, // PAD 7
    0x27: 8   // PAD 8
};

// Pads mode status for deck 1 and 2, without or with SHIFT pressed
PioneerDDJFLX4.padsStatus = {
    "[Channel1]": [0x97, 0x98],
    "[Channel2]": [0x99, 0x9a],
};

// Keyboard pad 1 control (pad control = [this value] + [pad  number] - 1)
PioneerDDJFLX4.keyboardPadsFirstControl = 0x40;

// Pad FX1 pad 1 control (pad control = [this value] + [pad  number] - 1)
PioneerDDJFLX4.padFx1PadsFirstControl = 0x10;

// Loop roll sizes (SHIFT + BEAT LOOP pads)
PioneerDDJFLX4.rollSizes = [0.0625, 0.125, 0.25, 0.5, 1, 2, 4, 8];

// Pad FX: each deck has its own effect unit, which plays the effect of the
// held pad (loaded by the load_pad_effect control of its first slot)
PioneerDDJFLX4.padFxUnit = {
    "[Channel1]": "[EffectRack1_EffectUnit3]",
    "[Channel2]": "[EffectRack1_EffectUnit4]",
};
// Pad held per deck (0: none)
PioneerDDJFLX4.padFxHeld = {
    "[Channel1]": 0,
    "[Channel2]": 0,
};
// Strength of the Pad FX, set with LEVEL/DEPTH while a pad is held: the meta
// knob of the effect (echo amount, flanger depth, filter sweep, ...). Its
// unit plays it fully wet.
PioneerDDJFLX4.padFxLevel = 0.8;

// Hot cue played by the Keyboard mode, per deck
PioneerDDJFLX4.keyboardHotcue = {
    "[Channel1]": 1,
    "[Channel2]": 1,
};

// Holding LOOP IN longer than this sets a 4 beat loop ending at the current
// position (-4BEAT)
PioneerDDJFLX4.minus4BeatHoldMs = 500;
PioneerDDJFLX4.loopInTimers = {};
PioneerDDJFLX4.loopInHeld = {};

// Pitch shift (KEY SHIFT) pads mode status for deck 1 and 2, without or with SHIFT pressed
PioneerDDJFLX4.pitchPadsModesStatus = {
    "[Channel1]": [0x97, 0x98],
    "[Channel2]": [0x99, 0x9a],
};

// Pitch shift (KEY SHIFT) pad 1 control (pad control = [this value] + [pad  number] - 1)
PioneerDDJFLX4.pitchPadsFirstControl = 0x70;

PioneerDDJFLX4.quickJumpSize = 32;

// Used for tempo slider
PioneerDDJFLX4.highResMSB = {
    "[Channel1]": {},
    "[Channel2]": {}
};

PioneerDDJFLX4.trackLoadedLED = function(value, group, _control) {
    midi.sendShortMsg(
        0x9F,
        group.match(script.channelRegEx)[1] - 1,
        value > 0 ? 0x7F : 0x00
    );
};

PioneerDDJFLX4.toggleLight = function(midiIn, active) {
    midi.sendShortMsg(midiIn.status, midiIn.data1, active ? 0x7F : 0);
};

//
// Init
//

// PLAY/PAUSE and CUE of both decks (and their SHIFT layer) are always lit
PioneerDDJFLX4.playCueLights = function(value) {
    for (const status of [0x90, 0x91]) {
        for (const note of [0x0B, 0x0C, 0x47, 0x48]) {
            midi.sendShortMsg(status, note, value);
        }
    }
};

PioneerDDJFLX4.init = function() {
    PioneerDDJFLX4.skinReady = false;
    PioneerDDJFLX4.playCueLights(0x7F);
    // Again after the light show of the start and whatever the hardware does
    engine.beginTimer(2000, function() {
        PioneerDDJFLX4.playCueLights(0x7F);
    });
    engine.beginTimer(4000, function() {
        PioneerDDJFLX4.skinReady = true;
    }, true);
    // Pad FX units: routed to their deck, with only the first slot used
    for (const group of Object.keys(PioneerDDJFLX4.padFxUnit)) {
        const unit = PioneerDDJFLX4.padFxUnit[group];
        const effectGroup = unit.slice(0, -1) + "_Effect1]";
        engine.setValue(effectGroup, "enabled", 0);
        for (const slot of [2, 3]) {
            engine.setValue(unit.slice(0, -1) + "_Effect" + slot + "]", "enabled", 0);
        }
        engine.setValue(unit, "group_" + group + "_enable", 1);
        engine.setValue(unit, "enabled", 1);
    }
    engine.setValue("[EffectRack1_EffectUnit1]", "show_focus", 1);

    engine.makeConnection("[Channel1]", "vu_meter", PioneerDDJFLX4.vuMeterUpdate);
    engine.makeConnection("[Channel2]", "vu_meter", PioneerDDJFLX4.vuMeterUpdate);

    PioneerDDJFLX4.toggleLight(PioneerDDJFLX4.lights.deck1.vuMeter, false);
    PioneerDDJFLX4.toggleLight(PioneerDDJFLX4.lights.deck2.vuMeter, false);

    engine.softTakeover("[Channel1]", "rate", true);
    engine.softTakeover("[Channel2]", "rate", true);
    engine.softTakeover("[EffectRack1_EffectUnit1_Effect1]", "meta", true);
    engine.softTakeover("[EffectRack1_EffectUnit1_Effect2]", "meta", true);
    engine.softTakeover("[EffectRack1_EffectUnit1_Effect3]", "meta", true);
    engine.softTakeover("[EffectRack1_EffectUnit1]", "mix", true);
    engine.makeConnection("[Master]", "crossfader", PioneerDDJFLX4.crossfaderChanged);

    // Until the BEAT FX CH SELECT switch reports a deck, the Beat FX is on
    // the main mix (switch on MASTER)
    PioneerDDJFLX4.applyBeatFxAssignment();

    // CFX knobs are plain filters: load the Filter quick effect so turning CFX
    // never switches on another effect. (Number 0 of loaded_chain_preset is "no
    // effect": the knobs did nothing.) -1 first, so that 0 always loads.
    for (let deck = 1; deck <= 2; deck++) {
        engine.setValue(`[QuickEffectRack1_[Channel${deck}]]`, "smart_cfx", -1);
        engine.setValue(`[QuickEffectRack1_[Channel${deck}]]`, "smart_cfx", 0);
        // Middle: the filter is open until the FLX4 reports its knobs
        engine.setValue(`[QuickEffectRack1_[Channel${deck}]]`, "super1", 0.5);
    }

    const samplerCount = 16;
    if (engine.getValue("[App]", "num_samplers") < samplerCount) {
        engine.setValue("[App]", "num_samplers", samplerCount);
    }
    for (let i = 1; i <= samplerCount; ++i) {
        engine.makeConnection("[Sampler" + i + "]", "play", PioneerDDJFLX4.samplerPlayOutputCallbackFunction);
    }

    engine.makeConnection("[Channel1]", "track_loaded", PioneerDDJFLX4.trackLoadedLED);
    engine.makeConnection("[Channel2]", "track_loaded", PioneerDDJFLX4.trackLoadedLED);

    // play the "track loaded" animation on both decks at startup
    midi.sendShortMsg(0x9F, 0x00, 0x7F);
    midi.sendShortMsg(0x9F, 0x01, 0x7F);

    PioneerDDJFLX4.setLoopButtonLights(0x90, 0x7F);
    PioneerDDJFLX4.setLoopButtonLights(0x91, 0x7F);

    engine.makeConnection("[Channel1]", "loop_enabled", PioneerDDJFLX4.loopToggle);
    engine.makeConnection("[Channel2]", "loop_enabled", PioneerDDJFLX4.loopToggle);

    for (i = 1; i <= 3; i++) {
        engine.makeConnection("[EffectRack1_EffectUnit1_Effect" + i +"]", "enabled", PioneerDDJFLX4.toggleFxLight);
    }
    engine.makeConnection("[EffectRack1_EffectUnit1]", "focused_effect", PioneerDDJFLX4.toggleFxLight);

    // Register callbacks for each deck, when a file is loaded to reset pitch shift
    engine.makeConnection("[Channel1]", "track_loaded", PioneerDDJFLX4.pitchAdjusted);
    engine.makeConnection("[Channel2]", "track_loaded", PioneerDDJFLX4.pitchAdjusted);

    // Register callbacks for each deck, when the pitch shift is modified
    engine.makeConnection("[Channel1]", "pitch_adjust", PioneerDDJFLX4.pitchAdjusted);
    engine.makeConnection("[Channel2]", "pitch_adjust", PioneerDDJFLX4.pitchAdjusted);

    for (let deck = 1; deck <= 2; deck++) {
        const group = `[Channel${deck}]`;
        for (let pad = 1; pad <= 8; pad++) {
            // Remember the last used hot cue for the Keyboard mode
            engine.makeConnection(group, `hotcue_${pad}_activate`, PioneerDDJFLX4.hotcueActivated);
            // Keyboard (pitch play), loop roll and slicer LEDs
            engine.makeConnection(group, `pitchplay_${pad}_enabled`, PioneerDDJFLX4.keyboardLed);
            engine.makeConnection(group, `beatlooproll_${PioneerDDJFLX4.rollSizes[pad - 1]}_activate`,
                PioneerDDJFLX4.rollLed);
            engine.makeConnection(group, `slicer_${pad}_enabled`, PioneerDDJFLX4.slicerLed);
        }
        engine.makeConnection(group, "track_loaded", PioneerDDJFLX4.resetKeyboardHotcue);
        // STEMS mode: pad LEDs follow the stems of the deck
        engine.makeConnection(group, "stem_count", PioneerDDJFLX4.stemsLedsOfGroup);
        engine.makeConnection(group, "controller_pad_mode", PioneerDDJFLX4.stemsPadModeChanged);
        engine.makeConnection(group, "stem_fx_select", PioneerDDJFLX4.stemsLedsOfGroup);
        for (let stem = 1; stem <= 4; stem++) {
            engine.makeConnection(`[Channel${deck}_Stem${stem}]`, "mute", PioneerDDJFLX4.stemsLedsOfGroup);
            engine.makeConnection(`[Channel${deck}_Stem${stem}]`, "fx", PioneerDDJFLX4.stemsLedsOfGroup);
            engine.makeConnection(`[Channel${deck}_Stem${stem}]`, "solo", PioneerDDJFLX4.stemsLedsOfGroup);
        }
    }

    // SMART CFX and SMART FADER lights
    engine.makeConnection("[QuickEffectRack1_[Channel1]]", "smart_cfx", PioneerDDJFLX4.smartCfxLight);
    engine.makeConnection("[MixAssistant]", "open", PioneerDDJFLX4.smartFaderLight);
    midi.sendShortMsg(0x96, 0x00, 0x00);
    midi.sendShortMsg(0x96, 0x01, engine.getValue("[MixAssistant]", "open") ? 0x7F : 0x00);

    PioneerDDJFLX4.keepAliveTimer = engine.beginTimer(200, PioneerDDJFLX4.sendKeepAlive);

    // query the controller for current control positions on startup
    PioneerDDJFLX4.sendKeepAlive(); // the query seems to double as a keep alive message
};

//
// Browser
//

// Values of [Library],focused_widget
PioneerDDJFLX4.focusSidebar = 2;
PioneerDDJFLX4.focusTracks = 3;

// BROWSE press: open the selected folder (or go to its tracks); in the track
// list go back to the folders.
// Crossfader with pick up: when the crossfader is moved on the screen or by
// the ⇄ MIX of the TRACK IDJ skin, the crossfader of the FLX4 stays where it was.
// It takes over again only when it reaches the crossfader of the screen (no
// jump in the mix). While the ⇄ MIX runs, touching it stops the MIX.
PioneerDDJFLX4.crossfader = {
    msb: 0,
    lsb: 0,
    // Where the FLX4 crossfader is (-1 .. 1), before the current move
    physical: null,
    // The FLX4 crossfader leads the crossfader of the mix
    pickedUp: true,
    // The value this script set last (to tell its own changes apart)
    lastSent: null,
};

PioneerDDJFLX4.crossfaderMsb = function(_channel, _control, value) {
    PioneerDDJFLX4.crossfader.msb = value;
    PioneerDDJFLX4.crossfaderMoved();
};

PioneerDDJFLX4.crossfaderLsb = function(_channel, _control, value) {
    PioneerDDJFLX4.crossfader.lsb = value;
    PioneerDDJFLX4.crossfaderMoved();
};

PioneerDDJFLX4.crossfaderMoved = function() {
    const state = PioneerDDJFLX4.crossfader;
    const position = ((state.msb << 7) | state.lsb) / 16383 * 2 - 1;
    const previous = state.physical;
    state.physical = position;
    // Only once the skin is up (it creates [Skin],pulse_xf_touch): before that
    // every move would look up a missing control
    if (PioneerDDJFLX4.skinReady && previous !== null && Math.abs(position - previous) > 0.004) {
        // Touched: the ⇄ MIX of the skin stops and the DJ leads
        engine.setValue("[Skin]", "pulse_xf_touch", 1 - engine.getValue("[Skin]", "pulse_xf_touch"));
    }
    if (!state.pickedUp) {
        const current = engine.getValue("[Master]", "crossfader");
        const near = Math.abs(position - current) < 0.04;
        const crossed = previous !== null &&
                (previous - current) * (position - current) <= 0;
        if (!near && !crossed) {
            return;
        }
        state.pickedUp = true;
    }
    state.lastSent = position;
    engine.setValue("[Master]", "crossfader", position);
};

PioneerDDJFLX4.crossfaderChanged = function(value) {
    const state = PioneerDDJFLX4.crossfader;
    // Moved by something else (screen, ⇄ MIX): the FLX4 picks up again
    if (state.lastSent === null || Math.abs(value - state.lastSent) > 0.001) {
        state.pickedUp = false;
    }
};

PioneerDDJFLX4.browsePress = function(_channel, _control, value, _status, _group) {
    if (!value) {
        return;
    }
    PioneerDDJFLX4.skinButton("browse");
    const focus = engine.getValue("[Library]", "focused_widget");
    if (focus === PioneerDDJFLX4.focusTracks) {
        engine.setValue("[Library]", "focused_widget", PioneerDDJFLX4.focusSidebar);
    } else if (focus === PioneerDDJFLX4.focusSidebar) {
        script.triggerControl("[Library]", "GoToItem");
    } else {
        // Nothing of the library focused yet: start in the folders
        engine.setValue("[Library]", "focused_widget", PioneerDDJFLX4.focusSidebar);
    }
};

// SHIFT + BROWSE press (BACK): close the selected folder, or go back from the
// track list to the folders.
PioneerDDJFLX4.browseShiftPress = function(_channel, _control, value, _status, _group) {
    if (!value) {
        return;
    }
    if (engine.getValue("[Library]", "focused_widget") === PioneerDDJFLX4.focusSidebar) {
        script.triggerControl("[Library]", "MoveLeft");
    } else {
        engine.setValue("[Library]", "focused_widget", PioneerDDJFLX4.focusSidebar);
    }
};

//
// Waveform zoom
//

PioneerDDJFLX4.waveformZoom = function(midichan, control, value, status, group) {
    if (value === 0x7f) {
        script.triggerControl(group, "waveform_zoom_up", 100);
    } else {
        script.triggerControl(group, "waveform_zoom_down", 100);
    }
};

//
// Channel level lights
//

PioneerDDJFLX4.vuMeterUpdate = function(value, group) {
    const newVal = value * 127;

    switch (group) {
    case "[Channel1]":
        midi.sendShortMsg(0xB0, 0x02, newVal);
        break;

    case "[Channel2]":
        midi.sendShortMsg(0xB1, 0x02, newVal);
        break;
    }
};

//
// Effects
//

PioneerDDJFLX4.toggleFxLight = function(_value, _group, _control) {
    const enabled = engine.getValue(PioneerDDJFLX4.focusedFxGroup(), "enabled");

    PioneerDDJFLX4.toggleLight(PioneerDDJFLX4.lights.beatFx, enabled);
    PioneerDDJFLX4.toggleLight(PioneerDDJFLX4.lights.shiftBeatFx, enabled);
};

PioneerDDJFLX4.focusedFxGroup = function() {
    // focused_effect is 0 when no effect is focused; use the first one then
    const focusedFx = Math.max(1, engine.getValue("[EffectRack1_EffectUnit1]", "focused_effect"));
    return "[EffectRack1_EffectUnit1_Effect" + focusedFx + "]";
};

// LEVEL/DEPTH: level (dry/wet) of the Beat FX.
// SHIFT + LEVEL/DEPTH: browse all the effect chains (the chain presets: Echo,
// Reverb, Gater, Filter Echo, ...) of the Beat FX unit; turning right loads
// the next chain, turning left the previous one.
PioneerDDJFLX4.fxBrowseStep = 6; // knob units per effect
PioneerDDJFLX4.fxBrowseLastValue = -1;
PioneerDDJFLX4.fxBrowseAccumulated = 0;

PioneerDDJFLX4.beatFxLevelDepthRotate = function(_channel, _control, value) {
    if (PioneerDDJFLX4.shiftButtonDown[0] || PioneerDDJFLX4.shiftButtonDown[1]) {
        // Keep the level where it is while browsing
        engine.softTakeoverIgnoreNextValue("[EffectRack1_EffectUnit1]", "mix");
        if (PioneerDDJFLX4.fxBrowseLastValue < 0) {
            PioneerDDJFLX4.fxBrowseLastValue = value;
            return;
        }
        PioneerDDJFLX4.fxBrowseAccumulated += value - PioneerDDJFLX4.fxBrowseLastValue;
        PioneerDDJFLX4.fxBrowseLastValue = value;
        while (PioneerDDJFLX4.fxBrowseAccumulated >= PioneerDDJFLX4.fxBrowseStep) {
            PioneerDDJFLX4.fxBrowseAccumulated -= PioneerDDJFLX4.fxBrowseStep;
            PioneerDDJFLX4.chainMode = true;
            engine.setValue("[EffectRack1_EffectUnit1]", "next_chain_preset", 1);
        }
        while (PioneerDDJFLX4.fxBrowseAccumulated <= -PioneerDDJFLX4.fxBrowseStep) {
            PioneerDDJFLX4.fxBrowseAccumulated += PioneerDDJFLX4.fxBrowseStep;
            PioneerDDJFLX4.chainMode = true;
            engine.setValue("[EffectRack1_EffectUnit1]", "prev_chain_preset", 1);
        }
    } else {
        PioneerDDJFLX4.fxBrowseLastValue = -1;
        PioneerDDJFLX4.fxBrowseAccumulated = 0;
        // While a Pad FX pad is held the knob sets how strong it is
        let padFxActive = false;
        for (const group of Object.keys(PioneerDDJFLX4.padFxHeld)) {
            if (PioneerDDJFLX4.padFxHeld[group] > 0) {
                padFxActive = true;
                PioneerDDJFLX4.padFxLevel = value / 0x7F;
                const unit = PioneerDDJFLX4.padFxUnit[group];
                engine.setParameter(unit.slice(0, -1) + "_Effect1]", "meta",
                    PioneerDDJFLX4.padFxLevel);
            }
        }
        if (!padFxActive) {
            engine.setParameter("[EffectRack1_EffectUnit1]", "mix", value / 0x7F);
        }
    }
};

PioneerDDJFLX4.changeFocusedEffectBy = function(numberOfSteps) {
    let focusedEffect = engine.getValue("[EffectRack1_EffectUnit1]", "focused_effect");

    // Convert to zero-based index
    focusedEffect -= 1;

    // Standard Euclidean modulo by use of two plain modulos
    const numberOfEffectsPerEffectUnit = 3;
    focusedEffect = (((focusedEffect + numberOfSteps) % numberOfEffectsPerEffectUnit) + numberOfEffectsPerEffectUnit) % numberOfEffectsPerEffectUnit;

    // Convert back to one-based index
    focusedEffect += 1;

    engine.setValue("[EffectRack1_EffectUnit1]", "focused_effect", focusedEffect);
};

// Beat FX like a Pioneer mixer: one effect at a time in the first slot of
// the Beat FX unit.
// BEAT FX SELECT: next effect of the list (Delay, Echo, Ping Pong, Spiral,
// Helix, Reverb, Shimmer, Flanger, Phaser, Filter, Trans, Roll, Pitch,
// Vinyl Brake); SHIFT + BEAT FX SELECT: the previous one.
// BEAT ◀ ▶: the beat value of the effect (1/8 .. 4 beats, 20 .. 100 % ...).
// LEVEL/DEPTH: how much of the effect is heard.
// BEAT FX ON/OFF: on and off; echoes and reverbs fade out (echo out).
PioneerDDJFLX4.beatFxGroup = "[EffectRack1_EffectUnit1_Effect1]";

// Whether the unit plays a single Beat FX (FX SELECT) or a whole effect chain
// chosen with SHIFT + LEVEL/DEPTH
PioneerDDJFLX4.chainMode = false;

PioneerDDJFLX4.isBeatFxMode = function() {
    return !PioneerDDJFLX4.chainMode &&
        engine.getValue(PioneerDDJFLX4.beatFxGroup, "beat_fx") > 0;
};

PioneerDDJFLX4.selectBeatFx = function(control) {
    PioneerDDJFLX4.chainMode = false;
    const wasOn = engine.getValue(PioneerDDJFLX4.beatFxGroup, "enabled") > 0;
    engine.setValue("[EffectRack1_EffectUnit1]", "focused_effect", 1);
    // The other slots of the unit stay silent: one Beat FX at a time
    for (let i = 2; i <= 3; i++) {
        engine.setValue("[EffectRack1_EffectUnit1_Effect" + i + "]", "enabled", 0);
    }
    engine.setValue(PioneerDDJFLX4.beatFxGroup, control, 1);
    // Switching effects while one plays keeps the new one playing
    engine.setValue(PioneerDDJFLX4.beatFxGroup, "enabled", wasOn ? 1 : 0);
    PioneerDDJFLX4.toggleLight(PioneerDDJFLX4.lights.beatFx, wasOn);
    PioneerDDJFLX4.toggleLight(PioneerDDJFLX4.lights.shiftBeatFx, wasOn);
};

// The BEAT FX buttons come as 0x94 (channel 1) or 0x95 (channel 2), following
// the CH SELECT switch. A press sent as both counts only once.
PioneerDDJFLX4.fxPresses = {};
PioneerDDJFLX4.sameFxPress = function(status, control) {
    const last = PioneerDDJFLX4.fxPresses[control];
    const now = Date.now();
    if (last && last.status !== status && now - last.time < 40) {
        return true;
    }
    PioneerDDJFLX4.fxPresses[control] = {status: status, time: now};
    return false;
};

PioneerDDJFLX4.beatFxSelectPressed = function(_channel, control, value, status) {
    if (value === 0 || PioneerDDJFLX4.sameFxPress(status, control)) { return; }

    PioneerDDJFLX4.selectBeatFx("beat_fx_next");
};

PioneerDDJFLX4.beatFxSelectShiftPressed = function(_channel, control, value, status) {
    if (value === 0 || PioneerDDJFLX4.sameFxPress(status, control)) { return; }

    PioneerDDJFLX4.selectBeatFx("beat_fx_prev");
};

PioneerDDJFLX4.beatFxLeftPressed = function(_channel, control, value, status) {
    if (value === 0 || PioneerDDJFLX4.sameFxPress(status, control)) { return; }

    if (PioneerDDJFLX4.isBeatFxMode()) {
        engine.setValue(PioneerDDJFLX4.beatFxGroup, "beat_fx_step_down", 1);
    } else {
        PioneerDDJFLX4.changeFocusedEffectBy(-1);
    }
};

PioneerDDJFLX4.beatFxRightPressed = function(_channel, control, value, status) {
    if (value === 0 || PioneerDDJFLX4.sameFxPress(status, control)) { return; }

    if (PioneerDDJFLX4.isBeatFxMode()) {
        engine.setValue(PioneerDDJFLX4.beatFxGroup, "beat_fx_step_up", 1);
    } else {
        PioneerDDJFLX4.changeFocusedEffectBy(1);
    }
};

// BEAT FX ON: the Beat FX on or off; with an effect chain chosen with SHIFT +
// LEVEL/DEPTH, the whole chain (all its loaded effects)
PioneerDDJFLX4.beatFxOnOffPressed = function(_channel, control, value, status) {
    if (value === 0 || PioneerDDJFLX4.sameFxPress(status, control)) { return; }

    if (PioneerDDJFLX4.isBeatFxMode()) {
        const on = engine.getValue(PioneerDDJFLX4.beatFxGroup, "enabled") === 0;
        engine.setValue(PioneerDDJFLX4.beatFxGroup, "enabled", on ? 1 : 0);
        PioneerDDJFLX4.toggleLight(PioneerDDJFLX4.lights.beatFx, on);
        PioneerDDJFLX4.toggleLight(PioneerDDJFLX4.lights.shiftBeatFx, on);
        return;
    }
    let anyEnabled = false;
    for (let i = 1; i <= 3; i++) {
        const effectGroup = "[EffectRack1_EffectUnit1_Effect" + i + "]";
        if (engine.getValue(effectGroup, "loaded") && engine.getValue(effectGroup, "enabled")) {
            anyEnabled = true;
        }
    }
    for (let i = 1; i <= 3; i++) {
        const effectGroup = "[EffectRack1_EffectUnit1_Effect" + i + "]";
        const enable = !anyEnabled && engine.getValue(effectGroup, "loaded") > 0;
        engine.setValue(effectGroup, "enabled", enable ? 1 : 0);
    }
    PioneerDDJFLX4.toggleLight(PioneerDDJFLX4.lights.beatFx, !anyEnabled);
    PioneerDDJFLX4.toggleLight(PioneerDDJFLX4.lights.shiftBeatFx, !anyEnabled);
};

PioneerDDJFLX4.beatFxOnOffShiftPressed = function(_channel, control, value, status) {
    if (value === 0 || PioneerDDJFLX4.sameFxPress(status, control)) { return; }

    engine.setParameter("[EffectRack1_EffectUnit1]", "mix", 0);
    engine.softTakeoverIgnoreNextValue("[EffectRack1_EffectUnit1]", "mix");

    for (let i = 1; i <= 3; i++) {
        engine.setValue("[EffectRack1_EffectUnit1_Effect" + i + "]", "enabled", 0);
    }
    PioneerDDJFLX4.toggleLight(PioneerDDJFLX4.lights.beatFx, false);
    PioneerDDJFLX4.toggleLight(PioneerDDJFLX4.lights.shiftBeatFx, false);
};

// BEAT FX CH SELECT switch: 1, 2 or MASTER. The controller only reports the
// 1 and 2 positions; when neither is selected the switch is on MASTER and the
// Beat FX goes on the main mix, so the effects are always heard somewhere.
PioneerDDJFLX4.beatFxChannelSelected = [false, false];

PioneerDDJFLX4.applyBeatFxAssignment = function() {
    const group = "[EffectRack1_EffectUnit1]";
    const deck1 = PioneerDDJFLX4.beatFxChannelSelected[0];
    const deck2 = PioneerDDJFLX4.beatFxChannelSelected[1];
    engine.setValue(group, "group_[Channel1]_enable", deck1 ? 1 : 0);
    engine.setValue(group, "group_[Channel2]_enable", deck2 ? 1 : 0);
    engine.setValue(group, "group_[Master]_enable", !deck1 && !deck2 ? 1 : 0);
};

PioneerDDJFLX4.beatFxChannel1 = function(_channel, _control, value, _status, _group) {
    PioneerDDJFLX4.beatFxChannelSelected[0] = value === 0x7f;
    PioneerDDJFLX4.applyBeatFxAssignment();
};

PioneerDDJFLX4.beatFxChannel2 = function(_channel, _control, value, _status, _group) {
    PioneerDDJFLX4.beatFxChannelSelected[1] = value === 0x7f;
    PioneerDDJFLX4.applyBeatFxAssignment();
};

//
// Loop IN/OUT ADJUST
//

PioneerDDJFLX4.toggleLoopAdjustIn = function(channel, _control, value, _status, group) {
    if (value === 0 || engine.getValue(group, "loop_enabled") === 0) {
        return;
    }
    PioneerDDJFLX4.loopAdjustIn[channel] = !PioneerDDJFLX4.loopAdjustIn[channel];
    PioneerDDJFLX4.loopAdjustOut[channel] = false;
    PioneerDDJFLX4.showLoopAdjust(channel);
};

PioneerDDJFLX4.toggleLoopAdjustOut = function(channel, _control, value, _status, group) {
    if (value === 0 || engine.getValue(group, "loop_enabled") === 0) {
        return;
    }
    PioneerDDJFLX4.loopAdjustOut[channel] = !PioneerDDJFLX4.loopAdjustOut[channel];
    PioneerDDJFLX4.loopAdjustIn[channel] = false;
    PioneerDDJFLX4.showLoopAdjust(channel);
};

// Two signals are sent here so that the light stays lit/unlit in its shift state too
PioneerDDJFLX4.setReloopLight = function(status, value) {
    midi.sendShortMsg(status, 0x4D, value);
    midi.sendShortMsg(status, 0x50, value);
};


PioneerDDJFLX4.setLoopButtonLights = function(status, value) {
    [0x10, 0x11, 0x4E, 0x4C].forEach(function(control) {
        midi.sendShortMsg(status, control, value);
    });
};

PioneerDDJFLX4.startLoopLightsBlink = function(channel, control, status, group) {
    let blink = 0x7F;

    PioneerDDJFLX4.stopLoopLightsBlink(group, control, status);

    PioneerDDJFLX4.timers[group][control] = engine.beginTimer(500, () => {
        blink = 0x7F - blink;

        // When adjusting the loop out position, turn the loop in light off
        if (PioneerDDJFLX4.loopAdjustOut[channel]) {
            midi.sendShortMsg(status, 0x10, 0x00);
            midi.sendShortMsg(status, 0x4C, 0x00);
        } else {
            midi.sendShortMsg(status, 0x10, blink);
            midi.sendShortMsg(status, 0x4C, blink);
        }

        // When adjusting the loop in position, turn the loop out light off
        if (PioneerDDJFLX4.loopAdjustIn[channel]) {
            midi.sendShortMsg(status, 0x11, 0x00);
            midi.sendShortMsg(status, 0x4E, 0x00);
        } else {
            midi.sendShortMsg(status, 0x11, blink);
            midi.sendShortMsg(status, 0x4E, blink);
        }
    });

};

PioneerDDJFLX4.stopLoopLightsBlink = function(group, control, status) {
    PioneerDDJFLX4.timers[group] = PioneerDDJFLX4.timers[group] || {};

    if (PioneerDDJFLX4.timers[group][control] !== undefined) {
        engine.stopTimer(PioneerDDJFLX4.timers[group][control]);
    }
    PioneerDDJFLX4.timers[group][control] = undefined;
    PioneerDDJFLX4.setLoopButtonLights(status, 0x7F);
};

PioneerDDJFLX4.loopToggle = function(value, group, control) {
    const status = group === "[Channel1]" ? 0x90 : 0x91,
        channel = group === "[Channel1]" ? 0 : 1;

    PioneerDDJFLX4.setReloopLight(status, value ? 0x7F : 0x00);

    if (value) {
        PioneerDDJFLX4.startLoopLightsBlink(channel, control, status, group);
    } else {
        PioneerDDJFLX4.stopLoopLightsBlink(group, control, status);
        PioneerDDJFLX4.loopAdjustIn[channel] = false;
        PioneerDDJFLX4.loopAdjustOut[channel] = false;
        PioneerDDJFLX4.showLoopAdjust(channel);
    }
};

//
// CUE/LOOP CALL
//

PioneerDDJFLX4.cueLoopCallLeft = function(_channel, _control, value, _status, group) {
    if (!value) {
        return;
    }
    // Halves the active loop, or the size of the next loop: beatloop_size
    // follows, so the size shown by the skins changes too
    script.triggerControl(group, "loop_halve");
};

PioneerDDJFLX4.cueLoopCallRight = function(_channel, _control, value, _status, group) {
    if (!value) {
        return;
    }
    // Doubles the active loop, or the size of the next loop
    script.triggerControl(group, "loop_double");
};

// Jumps to the closest hot cue before (direction -1) or after (direction 1)
// the play position, like calling stored cue points on the hardware.
PioneerDDJFLX4.callHotcue = function(group, direction) {
    const trackSamples = engine.getValue(group, "track_samples");
    if (trackSamples <= 0) {
        return;
    }
    // Hot cue positions are in samples, playposition is 0..1
    const position = engine.getValue(group, "playposition") * trackSamples;
    // Ignore the cue we are standing on (about 50 ms at 44.1 kHz stereo)
    const tolerance = 4410;
    let bestHotcue = 0;
    let bestDistance = Infinity;
    for (let hotcue = 1; hotcue <= 8; hotcue++) {
        if (engine.getValue(group, `hotcue_${hotcue}_status`) <= 0) {
            continue;
        }
        const distance = (engine.getValue(group, `hotcue_${hotcue}_position`) - position) * direction;
        if (distance > tolerance && distance < bestDistance) {
            bestDistance = distance;
            bestHotcue = hotcue;
        }
    }
    if (bestHotcue > 0) {
        script.triggerControl(group, `hotcue_${bestHotcue}_goto`);
    }
};

//
// LOOP IN / -4BEAT
//

PioneerDDJFLX4.loopInPressed = function(_channel, _control, value, _status, group) {
    if (value) {
        PioneerDDJFLX4.loopInHeld[group] = false;
        PioneerDDJFLX4.loopInTimers[group] = engine.beginTimer(
            PioneerDDJFLX4.minus4BeatHoldMs, () => {
                PioneerDDJFLX4.loopInTimers[group] = undefined;
                PioneerDDJFLX4.loopInHeld[group] = true;
                // Anchor the loop at its end so it covers the last 4 beats
                const anchor = engine.getValue(group, "loop_anchor");
                engine.setValue(group, "loop_anchor", 1);
                engine.setValue(group, "beatloop_size", 4);
                engine.setValue(group, "beatloop_activate", 1);
                engine.setValue(group, "beatloop_activate", 0);
                engine.setValue(group, "loop_anchor", anchor);
            }, true);
        return;
    }
    if (PioneerDDJFLX4.loopInTimers[group] !== undefined) {
        engine.stopTimer(PioneerDDJFLX4.loopInTimers[group]);
        PioneerDDJFLX4.loopInTimers[group] = undefined;
    }
    if (!PioneerDDJFLX4.loopInHeld[group]) {
        // Short press: regular loop in
        engine.setValue(group, "loop_in", 1);
        engine.setValue(group, "loop_in", 0);
    }
};

//
// Keyboard mode: plays the selected hot cue transposed by the pad
//

PioneerDDJFLX4.hotcueActivated = function(value, group, control) {
    if (value > 0) {
        PioneerDDJFLX4.keyboardHotcue[group] = Number(control.match(/hotcue_(\d+)_/)[1]);
    }
};

PioneerDDJFLX4.resetKeyboardHotcue = function(_value, group, _control) {
    PioneerDDJFLX4.keyboardHotcue[group] = 1;
};

PioneerDDJFLX4.keyboardPadPressed = function(_channel, control, value, _status, group) {
    const pad = control - PioneerDDJFLX4.keyboardPadsFirstControl + 1;
    if (value) {
        engine.setValue(group, "pitchplay_cue", PioneerDDJFLX4.keyboardHotcue[group]);
    }
    engine.setValue(group, `pitchplay_${pad}_activate`, value ? 1 : 0);
};

// SHIFT + pad selects the hot cue played by the keyboard
PioneerDDJFLX4.keyboardPadShiftPressed = function(_channel, control, value, _status, group) {
    if (value) {
        PioneerDDJFLX4.keyboardHotcue[group] = control - PioneerDDJFLX4.keyboardPadsFirstControl + 1;
    }
};

PioneerDDJFLX4.keyboardLed = function(value, group, control) {
    const pad = Number(control.match(/pitchplay_(\d+)_/)[1]);
    midi.sendShortMsg(PioneerDDJFLX4.padsStatus[group][0],
        PioneerDDJFLX4.keyboardPadsFirstControl + pad - 1,
        value > 0 ? 0x7f : 0x00);
};

//
// Pad FX1 mode: an effect per pad while it is held, SHIFT: slicer
//

PioneerDDJFLX4.padFx1PadPressed = function(_channel, control, value, _status, group) {
    PioneerDDJFLX4.padFxPadPressedAt(PioneerDDJFLX4.padFx1PadsFirstControl, control, value, group);
};

// One pad of a pad FX page (firstControl: its pad 1)
PioneerDDJFLX4.padFxPadPressedAt = function(firstControl, control, value, group) {
    const pad = control - firstControl + 1;
    const unit = PioneerDDJFLX4.padFxUnit[group];
    if (unit === undefined || pad < 1 || pad > 8) {
        return;
    }
    const effectGroup = unit.slice(0, -1) + "_Effect1]";
    const ledStatus = PioneerDDJFLX4.padsStatus[group][0];
    if (value) {
        // The last pressed pad plays; the previous one goes dark
        const previous = PioneerDDJFLX4.padFxHeld[group];
        if (previous > 0 && previous !== pad) {
            midi.sendShortMsg(ledStatus, firstControl + previous - 1, 0x00);
        }
        PioneerDDJFLX4.padFxHeld[group] = pad;
        engine.setValue(effectGroup, "load_pad_effect", pad);
        engine.setParameter(unit, "mix", 1);
        engine.setParameter(effectGroup, "meta", PioneerDDJFLX4.padFxLevel);
        engine.setValue(unit, "enabled", 1);
        engine.setValue(effectGroup, "enabled", 1);
        midi.sendShortMsg(ledStatus, control, 0x7F);
    } else if (PioneerDDJFLX4.padFxHeld[group] === pad) {
        PioneerDDJFLX4.padFxHeld[group] = 0;
        engine.setValue(effectGroup, "enabled", 0);
        midi.sendShortMsg(ledStatus, control, 0x00);
    }
};

// The slicer cuts a phrase (8 bars, 32 beats) into 8 slices of a bar
PioneerDDJFLX4.slicerBeats = 32;

PioneerDDJFLX4.padFx1PadShiftPressed = function(_channel, control, value, _status, group) {
    const pad = control - PioneerDDJFLX4.padFx1PadsFirstControl + 1;
    if (value && !engine.getValue(group, "slicer_enabled")) {
        // The domain moves along with the track, so no loop stays behind
        engine.setValue(group, "slicer_loop", 0);
        engine.setValue(group, "slicer_size", PioneerDDJFLX4.slicerBeats);
        engine.setValue(group, "slicer_enabled", 1);
    }
    engine.setValue(group, `slicer_${pad}_activate`, value ? 1 : 0);
};

// SHIFT + BEAT LOOP pads: loop roll while the pad is held (1/16 to 8
// beats); the track goes on underneath and plays on from there on release
PioneerDDJFLX4.beatLoopPadsFirstControl = 0x60;

PioneerDDJFLX4.rollPadPressed = function(_channel, control, value, _status, group) {
    const size = PioneerDDJFLX4.rollSizes[control - PioneerDDJFLX4.beatLoopPadsFirstControl];
    if (size !== undefined) {
        engine.setValue(group, `beatlooproll_${size}_activate`, value ? 1 : 0);
    }
};

PioneerDDJFLX4.rollLed = function(value, group, control) {
    const size = Number(control.match(/beatlooproll_([\d.]+)_/)[1]);
    const pad = PioneerDDJFLX4.rollSizes.indexOf(size) + 1;
    if (pad > 0) {
        midi.sendShortMsg(PioneerDDJFLX4.padsStatus[group][1],
            PioneerDDJFLX4.beatLoopPadsFirstControl + pad - 1,
            value > 0 ? 0x7f : 0x00);
    }
};

PioneerDDJFLX4.slicerLed = function(value, group, control) {
    const pad = Number(control.match(/slicer_(\d+)_/)[1]);
    midi.sendShortMsg(PioneerDDJFLX4.padsStatus[group][1],
        PioneerDDJFLX4.padFx1PadsFirstControl + pad - 1,
        value > 0 ? 0x7f : 0x00);
    midi.sendShortMsg(PioneerDDJFLX4.padsStatus[group][1],
        PioneerDDJFLX4.padFx2PadsFirstControl + pad - 1,
        value > 0 ? 0x7f : 0x00);
};

//
// BEAT SYNC
//
// Note that the controller sends different signals for a short press and a long
// press of the same button.
//

// A tap latches sync on (and a second tap turns it off) like rekordbox and
// Serato do; a one-shot beatsync that switched itself off again looked like
// SYNC turning itself off.
PioneerDDJFLX4.syncPressed = function(channel, control, value, status, group) {
    if (!value) {
        return;
    }
    engine.setValue(group, "sync_enabled", engine.getValue(group, "sync_enabled") ? 0 : 1);
};

PioneerDDJFLX4.syncLongPressed = function(channel, control, value, status, group) {
    if (value) {
        engine.setValue(group, "sync_enabled", 1);
    }
};

PioneerDDJFLX4.cycleTempoRange = function(_channel, _control, value, _status, group) {
    if (value === 0) { return; } // ignore release

    const currRange = engine.getValue(group, "rateRange");
    let idx = 0;

    for (let i = 0; i < this.tempoRanges.length; i++) {
        if (currRange === this.tempoRanges[i]) {
            // idx get the index of the value in tempoRanges following the currently configured one
            // or cycle back to 0 if the current is the last value of the list.
            idx = (i + 1) % this.tempoRanges.length;
            break;
        }
    }
    engine.setValue(group, "rateRange", this.tempoRanges[idx]);
};

//
// Jog wheels
//

PioneerDDJFLX4.jogTurn = function(channel, _control, value, _status, group) {
    const deckNum = channel + 1;
    // wheel center at 64; <64 rew >64 fwd
    let newVal = value - 64;

    // loop_in / out adjust
    const loopEnabled = engine.getValue(group, "loop_enabled");
    if (loopEnabled > 0) {
        if (PioneerDDJFLX4.loopAdjustIn[channel]) {
            newVal = newVal * PioneerDDJFLX4.loopAdjustMultiply + engine.getValue(group, "loop_start_position");
            engine.setValue(group, "loop_start_position", newVal);
            return;
        }
        if (PioneerDDJFLX4.loopAdjustOut[channel]) {
            newVal = newVal * PioneerDDJFLX4.loopAdjustMultiply + engine.getValue(group, "loop_end_position");
            engine.setValue(group, "loop_end_position", newVal);
            return;
        }
    }

    if (engine.isScratching(deckNum)) {
        PioneerDDJFLX4.trackJogMotion(channel, newVal);
        engine.scratchTick(deckNum, newVal);
    } else { // fallback
        engine.setValue(group, "jog", newVal * this.bendScale);
    }
};


PioneerDDJFLX4.jogSearch = function(_channel, _control, value, _status, group) {
    const newVal = (value - 64) * PioneerDDJFLX4.fastSeekScale;
    engine.setValue(group, "jog", newVal);
};

PioneerDDJFLX4.jogTouch = function(channel, _control, value) {
    const deckNum = channel + 1;

    // skip while adjusting the loop points
    if (PioneerDDJFLX4.loopAdjustIn[channel] || PioneerDDJFLX4.loopAdjustOut[channel]) {
        return;
    }

    // Vinyl mode: the VINYL key of the FLX4 - DJ skin can turn it off for
    // each deck (controller_vinyl_mode, on in the other skins)
    const vinylMode = this.vinylMode &&
        engine.getValue(`[Channel${deckNum}]`, "controller_vinyl_mode") > 0;
    if (value !== 0 && vinylMode) {
        // Touching the jog again ends a running backspin
        PioneerDDJFLX4.stopBackspin(channel, false);
        PioneerDDJFLX4.jogMotion[channel] = 0;
        PioneerDDJFLX4.jogMotionTime[channel] = Date.now();
        engine.scratchEnable(deckNum, 720, 33+1/3, this.alpha, this.beta);
    } else if (PioneerDDJFLX4.logJogRelease(channel) < PioneerDDJFLX4.backspinThreshold) {
        // Released right after a fast counterclockwise spin: backspin
        const rate = Math.max(PioneerDDJFLX4.backspinMaxRate,
            Math.min(PioneerDDJFLX4.backspinMinRate,
                PioneerDDJFLX4.currentJogMotion(channel) * PioneerDDJFLX4.backspinRateScale));
        PioneerDDJFLX4.startBackspin(channel, rate);
    } else {
        engine.scratchDisable(deckNum);
    }
};

//
// Backspin (like modern CDJs): a fast counterclockwise spin on the top of
// the jog wheel, released, keeps the record spinning backwards and slowing
// down for a few seconds before it stops
//

PioneerDDJFLX4.jogMotion = [0, 0];
PioneerDDJFLX4.jogMotionTime = [0, 0];
// Recent jog motion in ticks, decaying with this time constant (ms)
PioneerDDJFLX4.jogMotionDecayMs = 80;
// A bit faster than the normal playback speed backwards (720 ticks per turn)
PioneerDDJFLX4.backspinThreshold = -38;
// Motion over the decay window to a playback rate (about 24 ticks = 1x)
PioneerDDJFLX4.backspinRateScale = 0.06;
PioneerDDJFLX4.backspinMinRate = -6;
PioneerDDJFLX4.backspinMaxRate = -25;
// The backspin slows down evenly and stops after this time
PioneerDDJFLX4.backspinDurationMs = 15000;

PioneerDDJFLX4.startBackspin = function(channel, rate) {
    // The engine runs the backspin (it takes over from the jog scratching,
    // slows down evenly and stops the deck at the end)
    engine.spinbackTimed(channel + 1, rate, PioneerDDJFLX4.backspinDurationMs);
};

// Touching the jog wheel ends a running backspin (done by the engine)
PioneerDDJFLX4.stopBackspin = function(_channel, _stopDeck) {
};

// Logs backwards spins at release (pt-BR), to tune the backspin
PioneerDDJFLX4.logJogRelease = function(channel) {
    const motion = PioneerDDJFLX4.currentJogMotion(channel);
    if (motion < PioneerDDJFLX4.backspinThreshold) {
        console.log("Backspin no deck " + (channel + 1) + ": giro " + motion.toFixed(0) +
            " (limite " + PioneerDDJFLX4.backspinThreshold + "), 15 s");
    } else if (motion < -10) {
        console.log("Giro para trás no deck " + (channel + 1) + " sem backspin: " +
            motion.toFixed(0) + " (precisa passar de " + PioneerDDJFLX4.backspinThreshold + ")");
    }
    return motion;
};

PioneerDDJFLX4.currentJogMotion = function(channel) {
    const elapsed = Date.now() - PioneerDDJFLX4.jogMotionTime[channel];
    return PioneerDDJFLX4.jogMotion[channel] *
        Math.exp(-elapsed / PioneerDDJFLX4.jogMotionDecayMs);
};

PioneerDDJFLX4.trackJogMotion = function(channel, ticks) {
    PioneerDDJFLX4.jogMotion[channel] = PioneerDDJFLX4.currentJogMotion(channel) + ticks;
    PioneerDDJFLX4.jogMotionTime[channel] = Date.now();
};

//
// Shift button
//

PioneerDDJFLX4.shiftPressTime = [0, 0];

PioneerDDJFLX4.shiftPressed = function(channel, _control, value, _status, _group) {
    PioneerDDJFLX4.shiftButtonDown[channel] = value === 0x7F;
    engine.setValue("[Flx4]", "shift_" + (channel + 1), value === 0x7F ? 1 : 0);
    // A quick tap on SHIFT toggles the vinyl brake (BRAKE) of the deck;
    // holding SHIFT for the other SHIFT functions does not
    if (value === 0x7F) {
        PioneerDDJFLX4.shiftPressTime[channel] = Date.now();
    } else if (Date.now() - PioneerDDJFLX4.shiftPressTime[channel] < 350) {
        const group = "[Channel" + (channel + 1) + "]";
        engine.setValue(group, "vinyl_brake", engine.getValue(group, "vinyl_brake") ? 0 : 1);
    }
    // Each SHIFT press starts a new effect browse from the knob's position
    PioneerDDJFLX4.fxBrowseLastValue = -1;
    PioneerDDJFLX4.fxBrowseAccumulated = 0;
};


//
// Tempo sliders
//
// The tempo option in Mixxx's deck preferences determine whether down/up
// increases/decreases the rate. Therefore it must be inverted here so that the
// UI and the control sliders always move in the same direction.
//

// MASTER LEVEL knob (14 bit). The knob also sets the hardware output level;
// the software master gain ends at 0 dB (never a boost), so the whole turn of
// the knob is the whole turn of the knob on screen.
PioneerDDJFLX4.masterLevelMSB = 0;

PioneerDDJFLX4.masterLevelHigh = function(channel, control, value) {
    PioneerDDJFLX4.masterLevelMSB = value;
};

PioneerDDJFLX4.masterLevelLow = function(channel, control, value) {
    const fullValue = (PioneerDDJFLX4.masterLevelMSB << 7) + value;
    engine.setParameter("[Master]", "gain", fullValue / 0x3FFF);
};

PioneerDDJFLX4.tempoSliderMSB = function(channel, control, value, status, group) {
    PioneerDDJFLX4.highResMSB[group].tempoSlider = value;
};

PioneerDDJFLX4.tempoSliderLSB = function(channel, control, value, status, group) {
    const fullValue = (PioneerDDJFLX4.highResMSB[group].tempoSlider << 7) + value;

    engine.setValue(
        group,
        "rate",
        1 - (fullValue / 0x2000)
    );
};

//
// Beat Jump mode
//
// Note that when we increase/decrease the sizes on the pad buttons, we use the
// value of the first pad (0x21) as an upper/lower limit beyond which we don't
// allow further increasing/decreasing of all the values.
//

PioneerDDJFLX4.beatjumpPadPressed = function(_channel, control, value, _status, group) {
    if (value === 0) {
        return;
    }
    engine.setValue(group, "beatjump_size", Math.abs(PioneerDDJFLX4.beatjumpSizeForPad[control]));
    engine.setValue(group, "beatjump", PioneerDDJFLX4.beatjumpSizeForPad[control]);
};

PioneerDDJFLX4.increaseBeatjumpSizes = function(_channel, control, value, _status, group) {
    if (value === 0 || PioneerDDJFLX4.beatjumpSizeForPad[0x21] * 16 > 16) {
        return;
    }
    Object.keys(PioneerDDJFLX4.beatjumpSizeForPad).forEach(function(pad) {
        PioneerDDJFLX4.beatjumpSizeForPad[pad] = PioneerDDJFLX4.beatjumpSizeForPad[pad] * 16;
    });
    engine.setValue(group, "beatjump_size", PioneerDDJFLX4.beatjumpSizeForPad[0x21]);
};

PioneerDDJFLX4.decreaseBeatjumpSizes = function(_channel, control, value, _status, group) {
    if (value === 0 || PioneerDDJFLX4.beatjumpSizeForPad[0x21] / 16 < 1/16) {
        return;
    }
    Object.keys(PioneerDDJFLX4.beatjumpSizeForPad).forEach(function(pad) {
        PioneerDDJFLX4.beatjumpSizeForPad[pad] = PioneerDDJFLX4.beatjumpSizeForPad[pad] / 16;
    });
    engine.setValue(group, "beatjump_size", PioneerDDJFLX4.beatjumpSizeForPad[0x21]);
};

//
// Sampler mode
//

PioneerDDJFLX4.samplerPlayOutputCallbackFunction = function(value, group, _control) {
    if (value === 1) {
        const curPad = group.match(script.samplerRegEx)[1];
        let deckIndex = 0;
        let padIndex = 0;

        if (curPad >=1 && curPad <= 4) {
            deckIndex = 0;
            padIndex = curPad - 1;
        } else if (curPad >=5 && curPad <= 8) {
            deckIndex = 2;
            padIndex = curPad - 5;
        } else if (curPad >=9 && curPad <= 12) {
            deckIndex = 0;
            padIndex = curPad - 5;
        } else if (curPad >=13 && curPad <= 16) {
            deckIndex = 2;
            padIndex = curPad - 9;
        }

        if (PioneerDDJFLX4.inStemsMode(deckIndex === 0 ? "[Channel1]" : "[Channel2]")) {
            return;
        }
        PioneerDDJFLX4.startSamplerBlink(
            0x97 + deckIndex,
            0x30 + padIndex,
            group);
    }
};

// Pad mode keys and the mode the skins show (controller_pad_mode)
PioneerDDJFLX4.padModeOfKey = {
    0x1B: 0, // HOT CUE
    0x1E: 1, // PAD FX1
    0x20: 2, // BEAT JUMP
    0x22: 3, // SAMPLER
    0x69: 4, // SHIFT + HOT CUE: KEYBOARD
    0x6B: 5, // SHIFT + PAD FX1: PAD FX2
    0x6D: 6, // SHIFT + BEAT JUMP: BEAT LOOP
    0x6F: 7, // SHIFT + SAMPLER: KEY SHIFT
};

PioneerDDJFLX4.padModeKeyPressed = function(_channel, _control, value, _status, _group) {
    const deck = (_status === 0x90 ? PioneerDDJFLX4.lights.deck1 : PioneerDDJFLX4.lights.deck2);

    // The pads on screen follow the mode of the controller
    let mode = PioneerDDJFLX4.padModeOfKey[_control];
    if (value && mode !== undefined) {
        const group = _status === 0x90 ? "[Channel1]" : "[Channel2]";
        // SAMPLER pressed again: STEMS, again: STEM FX, again: SAMPLER (the
        // FLX4 stays in its SAMPLER mode, the script gives its pads to the stems)
        if (mode === 3) {
            const current = Math.round(engine.getValue(group, "controller_pad_mode"));
            if (current === 3) {
                mode = PioneerDDJFLX4.stemsPadMode;
            } else if (current === PioneerDDJFLX4.stemsPadMode) {
                mode = PioneerDDJFLX4.stemFxPadMode;
            }
        }
        engine.setValue(group, "controller_pad_mode", mode);
        // Leaving PAD FX1 ends the slicer
        if (mode !== 1 && engine.getValue(group, "slicer_enabled")) {
            engine.setValue(group, "slicer_enabled", 0);
        }
    }

    if (_control === 0x1B) {
        PioneerDDJFLX4.toggleLight(deck.hotcueMode, true);
    } else if (_control === 0x69) {
        PioneerDDJFLX4.toggleLight(deck.keyboardMode, true);
    } else if (_control === 0x1E) {
        PioneerDDJFLX4.toggleLight(deck.padFX1Mode, true);
    } else if (_control === 0x6B) {
        PioneerDDJFLX4.toggleLight(deck.padFX2Mode, true);
    } else if (_control === 0x20) {
        PioneerDDJFLX4.toggleLight(deck.beatJumpMode, true);
    } else if (_control === 0x6D) {
        PioneerDDJFLX4.toggleLight(deck.beatLoopMode, true);
    } else if (_control === 0x22) {
        PioneerDDJFLX4.toggleLight(deck.samplerMode, true);
    } else if (_control === 0x6F) {
        PioneerDDJFLX4.toggleLight(deck.keyShiftMode, true);
    }
};

// STEMS mode (controller_pad_mode 8, the same as the skins): SAMPLER pressed
// again gives the pads to the stems separated by TRACK IDJ
//   pads 1-4   VOCAL, DRUMS, BASS, MELODY on / off (lit: plays)
//   pads 5-8   SOLO of that stem, one or more at once (lit: in solo)
// Only for a track with stems (stem_count > 0), otherwise the pads stay dark.
PioneerDDJFLX4.stemsPadMode = 8;
// STEM FX mode (controller_pad_mode 9), SAMPLER pressed once more:
//   pads 1-4   chosen effect on VOCAL, DRUMS, BASS, MELODY (lit: effect on)
//   pads 5-8   choose ECHO, ROLL, FILTER, REVERB (lit: chosen); the stems
//              with an effect change to the new one
PioneerDDJFLX4.stemFxPadMode = 9;
// Pad order on screen and on the FLX4: stems 4 (vocals), 1 (drums),
// 2 (bass), 3 (other = melody)
PioneerDDJFLX4.stemsOrder = [4, 1, 2, 3];

PioneerDDJFLX4.inStemsMode = function(group) {
    const mode = Math.round(engine.getValue(group, "controller_pad_mode"));
    return mode === PioneerDDJFLX4.stemsPadMode || mode === PioneerDDJFLX4.stemFxPadMode;
};

PioneerDDJFLX4.inStemFxMode = function(group) {
    return Math.round(engine.getValue(group, "controller_pad_mode")) === PioneerDDJFLX4.stemFxPadMode;
};

PioneerDDJFLX4.stemGroup = function(group, i) {
    return group.slice(0, -1) + "_Stem" + PioneerDDJFLX4.stemsOrder[i] + "]";
};

PioneerDDJFLX4.stemFxSelected = function(group) {
    return Math.max(1, Math.min(4, Math.round(engine.getValue(group, "stem_fx_select"))));
};

PioneerDDJFLX4.stemMuted = function(group, i) {
    const stemGroup = group.slice(0, -1) + "_Stem" + PioneerDDJFLX4.stemsOrder[i] + "]";
    return engine.getValue(stemGroup, "mute") > 0;
};

PioneerDDJFLX4.setStemMuted = function(group, i, muted) {
    const stemGroup = group.slice(0, -1) + "_Stem" + PioneerDDJFLX4.stemsOrder[i] + "]";
    engine.setValue(stemGroup, "mute", muted ? 1 : 0);
};

// SOLO like a mixer: one or more stems at once; while any stem is in solo
// only the stems in solo play
PioneerDDJFLX4.stemSolo = function(group, i) {
    return engine.getValue(PioneerDDJFLX4.stemGroup(group, i), "solo") > 0;
};

PioneerDDJFLX4.stemPlays = function(group, i) {
    let anySolo = false;
    for (let k = 0; k < 4; k++) {
        anySolo = anySolo || PioneerDDJFLX4.stemSolo(group, k);
    }
    return !PioneerDDJFLX4.stemMuted(group, i) && (!anySolo || PioneerDDJFLX4.stemSolo(group, i));
};

// Returns true when the pad was used by the STEMS mode
PioneerDDJFLX4.stemsPadPressed = function(control, value, status) {
    const group = status === 0x97 ? "[Channel1]" : "[Channel2]";
    if (!PioneerDDJFLX4.inStemsMode(group)) {
        return false;
    }
    if (!value || engine.getValue(group, "stem_count") <= 0) {
        return true;
    }
    const pad = control - 0x30;
    const i = pad % 4;
    if (PioneerDDJFLX4.inStemFxMode(group)) {
        const selected = PioneerDDJFLX4.stemFxSelected(group);
        if (pad < 4) {
            const stemGroup = PioneerDDJFLX4.stemGroup(group, i);
            const fx = Math.round(engine.getValue(stemGroup, "fx"));
            engine.setValue(stemGroup, "fx", fx === selected ? 0 : selected);
        } else {
            engine.setValue(group, "stem_fx_select", i + 1);
            for (let k = 0; k < 4; k++) {
                const stemGroup = PioneerDDJFLX4.stemGroup(group, k);
                if (engine.getValue(stemGroup, "fx") > 0) {
                    engine.setValue(stemGroup, "fx", i + 1);
                }
            }
        }
        PioneerDDJFLX4.stemsLeds(group);
        return true;
    }
    if (pad < 4) {
        PioneerDDJFLX4.setStemMuted(group, i, !PioneerDDJFLX4.stemMuted(group, i));
    } else {
        engine.setValue(PioneerDDJFLX4.stemGroup(group, i), "solo",
            PioneerDDJFLX4.stemSolo(group, i) ? 0 : 1);
    }
    PioneerDDJFLX4.stemsLeds(group);
    return true;
};

PioneerDDJFLX4.stemsLeds = function(group) {
    if (!PioneerDDJFLX4.inStemsMode(group)) {
        return;
    }
    const status = PioneerDDJFLX4.padsStatus[group][0];
    const hasStems = engine.getValue(group, "stem_count") > 0;
    const fxMode = PioneerDDJFLX4.inStemFxMode(group);
    const selected = PioneerDDJFLX4.stemFxSelected(group);
    for (let pad = 0; pad < 8; pad++) {
        const i = pad % 4;
        const lit = hasStems && (fxMode
            ? (pad < 4 ? engine.getValue(PioneerDDJFLX4.stemGroup(group, i), "fx") > 0 : selected === i + 1)
            : (pad < 4
                ? PioneerDDJFLX4.stemPlays(group, i)
                : PioneerDDJFLX4.stemSolo(group, i)));
        midi.sendShortMsg(status, 0x30 + pad, lit ? 0x7F : 0x00);
        midi.sendShortMsg(status + 1, 0x30 + pad, lit ? 0x7F : 0x00);
    }
};

// Connection callback of stem_count and [ChannelN_StemM] mute
PioneerDDJFLX4.stemsLedsOfGroup = function(_value, group, _control) {
    PioneerDDJFLX4.stemsLeds(group.replace(/_Stem\d\]$/, "]"));
};

// Entering STEMS: the stem LEDs; leaving it: the sampler LEDs again
PioneerDDJFLX4.stemsPadModeChanged = function(value, group, _control) {
    if (Math.round(value) === PioneerDDJFLX4.stemsPadMode ||
            Math.round(value) === PioneerDDJFLX4.stemFxPadMode) {
        PioneerDDJFLX4.stemsLeds(group);
        return;
    }
    const status = PioneerDDJFLX4.padsStatus[group][0];
    const first = group === "[Channel1]" ? [1, 9] : [5, 13];
    for (let pad = 0; pad < 8; pad++) {
        const sampler = pad < 4 ? first[0] + pad : first[1] + pad - 4;
        const loaded = engine.getValue("[Sampler" + sampler + "]", "track_loaded") > 0;
        midi.sendShortMsg(status, 0x30 + pad, loaded ? 0x7F : 0x00);
    }
};

PioneerDDJFLX4.samplerPadPressed = function(_channel, _control, value, _status, group) {
    if (PioneerDDJFLX4.stemsPadPressed(_control, value, _status)) {
        return;
    }
    if (engine.getValue(group, "track_loaded")) {
        engine.setValue(group, "cue_gotoandplay", value);
    } else {
        engine.setValue(group, "LoadSelectedTrack", value);
    }
};

PioneerDDJFLX4.samplerPadShiftPressed = function(_channel, _control, value, _status, group) {
    if (PioneerDDJFLX4.stemsPadPressed(_control, value, _status - 1)) {
        return;
    }
    if (engine.getValue(group, "play")) {
        engine.setValue(group, "cue_gotoandstop", value);
    } else if (engine.getValue(group, "track_loaded")) {
        engine.setValue(group, "eject", value);
    }
};

PioneerDDJFLX4.startSamplerBlink = function(channel, control, group) {
    let val = 0x7f;

    PioneerDDJFLX4.stopSamplerBlink(channel, control);
    PioneerDDJFLX4.timers[channel][control] = engine.beginTimer(250, () => {
        val = 0x7f - val;

        // blink the appropriate pad
        midi.sendShortMsg(channel, control, val);
        // also blink the pad while SHIFT is pressed
        midi.sendShortMsg((channel+1), control, val);

        const isPlaying = engine.getValue(group, "play") === 1;

        if (!isPlaying) {
            // kill timer
            PioneerDDJFLX4.stopSamplerBlink(channel, control);
            // set the pad LED to ON
            midi.sendShortMsg(channel, control, 0x7f);
            // set the pad LED to ON while SHIFT is pressed
            midi.sendShortMsg((channel+1), control, 0x7f);
        }
    });
};

PioneerDDJFLX4.stopSamplerBlink = function(channel, control) {
    PioneerDDJFLX4.timers[channel] = PioneerDDJFLX4.timers[channel] || {};

    if (PioneerDDJFLX4.timers[channel][control] !== undefined) {
        engine.stopTimer(PioneerDDJFLX4.timers[channel][control]);
        PioneerDDJFLX4.timers[channel][control] = undefined;
    }
};


PioneerDDJFLX4.toggleQuantize = function(_channel, _control, value, _status, group) {
    if (value) {
        script.toggleControl(group, "quantize");
    }
};

PioneerDDJFLX4.toggleBpmLock = function(_channel, _control, value, _status, group) {
    // SHIFT + LOAD: lock of the BPM and beatgrid of the track (the L key of
    // the DJS skin)
    if (value) {
        script.toggleControl(group, "bpmlock");
    }
};

// SHIFT + CUE/LOOP CALL ▶ / ◀: next / previous part of the phrase map
// (Intro, Verse, Build, Drop, Break, Outro), on the same beat of the bar so
// the deck stays in sync; 32 beats while the track has no phrase map yet
PioneerDDJFLX4.quickJumpForward = function(_channel, _control, value, _status, group) {
    if (value) {
        engine.setValue(group, "pulse_section_next", 1);
    }
};

PioneerDDJFLX4.quickJumpBack = function(_channel, _control, value, _status, group) {
    if (value) {
        engine.setValue(group, "pulse_section_prev", 1);
    }
};

// BEAT JUMP mode, SHIFT + PAD 1 / 2 / 3: previous part, next part, next drop
PioneerDDJFLX4.phraseJumpPadPressed = function(_channel, control, value, _status, group) {
    if (value === 0) {
        return;
    }
    const keys = {0x20: "pulse_section_prev", 0x21: "pulse_section_next", 0x22: "pulse_drop_next"};
    if (keys[control]) {
        engine.setValue(group, keys[control], 1);
    }
};

//
// Pad FX2 mode: the same as Pad FX1 (effect per pad while held, SHIFT:
// slicer), on the pads of the PAD FX2 page
//

PioneerDDJFLX4.padFx2PadsFirstControl = 0x50;

PioneerDDJFLX4.padFx2PadPressed = function(channel, control, value, status, group) {
    PioneerDDJFLX4.padFxPadPressedAt(PioneerDDJFLX4.padFx2PadsFirstControl, control, value, group);
};

PioneerDDJFLX4.padFx2PadShiftPressed = function(channel, control, value, status, group) {
    PioneerDDJFLX4.padFx1PadShiftPressed(channel,
        control - PioneerDDJFLX4.padFx2PadsFirstControl + PioneerDDJFLX4.padFx1PadsFirstControl,
        value, status, group);
};

//
// Pitch Shift mode
//

PioneerDDJFLX4.pitchAdjusted = function(_value, group, _control) {
    const pitchAdjust = Math.round(engine.getValue(group, "pitch_adjust"));
    let lights = 0b00000000;

    if (pitchAdjust === 0) {
        lights = 0b10000001;
    } else if (pitchAdjust === 1) {
        lights = 0b01000000;
    } else if (pitchAdjust === 2) {
        lights = 0b00100000;
    } else if (pitchAdjust === 3) {
        lights = 0b00010000;
    } else if (pitchAdjust === 4) {
        lights = 0b10010000;
    } else if (pitchAdjust === 5) {
        lights = 0b01010000;
    } else if (pitchAdjust === 6) {
        lights = 0b00110000;
    } else if (pitchAdjust === 7) {
        lights = 0b10110000;
    } else if (pitchAdjust === 8) {
        lights = 0b01110000;
    } else if (pitchAdjust > 8) {
        lights = 0b11110000;
    } else if (pitchAdjust === -1) {
        lights = 0b00000010;
    } else if (pitchAdjust === -2) {
        lights = 0b00000100;
    } else if (pitchAdjust === -3) {
        lights = 0b00001000;
    } else if (pitchAdjust === -4) {
        lights = 0b00001001;
    } else if (pitchAdjust === -5) {
        lights = 0b00001010;
    } else if (pitchAdjust === -6) {
        lights = 0b00001100;
    } else if (pitchAdjust === -7) {
        lights = 0b00001101;
    } else if (pitchAdjust === -8) {
        lights = 0b00001110;
    } else if (pitchAdjust < -8) {
        lights = 0b00001111;
    } else {
        lights = 0b11111111;
    }

    for (let i=0; i<8; i++) {
        let code = 0x00;
        const pad = 0b10000000 >>> i;

        if (lights & pad) {
            code = 0x7f;
        } else {
            code = 0x00;
        }

        PioneerDDJFLX4.pitchPadsModesStatus[group].forEach(
            (padMode) => midi.sendShortMsg(
                padMode,
                PioneerDDJFLX4.pitchPadsFirstControl + i,
                code,
            )
        );
    }
};

PioneerDDJFLX4.pitchPadPressed = function(_channel, control, value, _status, group) {
    if (value !== 0x7f) {
        return;
    }

    const pad = control - this.pitchPadsFirstControl;
    let pitch = 0;

    if (pad === 0) {
        pitch = 0;
    } else if (pad === 1) {
        pitch = 1;
    } else if (pad === 2) {
        pitch = 2;
    } else if (pad === 3) {
        pitch = 3;
    } else if (pad === 4) {
        pitch = -3;
    } else if (pad === 5) {
        pitch = -2;
    } else if (pad === 6) {
        pitch = -1;
    } else if (pad === 7) {
        pitch = 0;
    }

    engine.setValue(group, "pitch_adjust", pitch);
};

PioneerDDJFLX4.pitchPadShiftPressed = function(_channel, control, value, _status, group) {
    if (value !== 0x7f) {
        return;
    }

    const pad = control - this.pitchPadsFirstControl;

    let currentPitch = engine.getValue(group, "pitch_adjust");

    if (pad === 0) {
        currentPitch += 1;
    } else if (pad === 1) {
        currentPitch += 2;
    } else if (pad === 2) {
        currentPitch += 3;
    } else if (pad === 3) {
        currentPitch += 4;
    } else if (pad === 4) {
        currentPitch += -4;
    } else if (pad === 5) {
        currentPitch += -3;
    } else if (pad === 6) {
        currentPitch += -2;
    } else if (pad === 7) {
        currentPitch += -1;
    }

    engine.setValue(group, "pitch_adjust", currentPitch);
};


//
// Shutdown
//

// Loop point being adjusted, shown in the skin
PioneerDDJFLX4.showLoopAdjust = function(channel) {
    engine.setValue("[Flx4]", "loop_adjust_" + (channel + 1),
        PioneerDDJFLX4.loopAdjustIn[channel] ? 1 : (PioneerDDJFLX4.loopAdjustOut[channel] ? 2 : 0));
};

// SMART CFX: the CFX knobs of both channels play a combined effect; off, they
// are plain filters again. The knobs always work, on or off.
PioneerDDJFLX4.setCfxPreset = function(preset) {
    for (let deck = 1; deck <= 2; deck++) {
        engine.setValue(`[QuickEffectRack1_[Channel${deck}]]`, "smart_cfx", preset);
    }
};

PioneerDDJFLX4.smartCfxPressed = function(_channel, _control, value) {
    if (value === 0) { return; }
    const on = engine.getValue("[QuickEffectRack1_[Channel1]]", "smart_cfx") > 0;
    PioneerDDJFLX4.setCfxPreset(on ? 0 : Math.max(1, engine.getValue("[Flx4]", "smart_cfx_preset")));
};

// SHIFT + SMART CFX: the next combined effect (it also switches SMART CFX on)
PioneerDDJFLX4.smartCfxSelectPressed = function(_channel, _control, value) {
    if (value === 0) { return; }
    const count = engine.getValue("[QuickEffectRack1_[Channel1]]", "smart_cfx_count");
    if (count < 1) { return; }
    const next = engine.getValue("[Flx4]", "smart_cfx_preset") % count + 1;
    engine.setValue("[Flx4]", "smart_cfx_preset", next);
    PioneerDDJFLX4.setCfxPreset(next);
};

PioneerDDJFLX4.smartCfxLight = function(value) {
    midi.sendShortMsg(0x96, 0x00, value > 0 ? 0x7F : 0x00);
};

// SMART FADER: opens and closes SMART MIX
PioneerDDJFLX4.smartFaderPressed = function(_channel, _control, value) {
    if (value === 0) { return; }
    script.toggleControl("[MixAssistant]", "open");
};

PioneerDDJFLX4.smartFaderLight = function(value) {
    midi.sendShortMsg(0x96, 0x01, value > 0 ? 0x7F : 0x00);
};

// MASTER CUE: the FLX4 itself sends the master to the headphones; the skin
// only shows it
PioneerDDJFLX4.masterCuePressed = function(_channel, _control, value) {
    if (value === 0) { return; }
    script.toggleControl("[Flx4]", "master_cue");
};

// Buttons that act on the window of the skin: each press changes the value
PioneerDDJFLX4.skinButton = function(key) {
    engine.setValue("[Flx4]", key, engine.getValue("[Flx4]", key) + 1);
};
PioneerDDJFLX4.expandPressed = function(_channel, _control, value) {
    if (value) { PioneerDDJFLX4.skinButton("expand"); }
};
PioneerDDJFLX4.viewPressed = function(_channel, _control, value) {
    if (value) { PioneerDDJFLX4.skinButton("view"); }
};
PioneerDDJFLX4.wavesPressed = function(_channel, _control, value) {
    if (value) { PioneerDDJFLX4.skinButton("waves"); }
};
PioneerDDJFLX4.beatFxAutoPressed = function(_channel, control, value, status) {
    if (value && !PioneerDDJFLX4.sameFxPress(status, control)) { PioneerDDJFLX4.skinButton("fx_auto"); }
};
PioneerDDJFLX4.beatFxTapPressed = function(_channel, control, value, status) {
    if (value && !PioneerDDJFLX4.sameFxPress(status, control)) { PioneerDDJFLX4.skinButton("fx_tap"); }
};

// HEADPHONES LEVEL: the FLX4 itself sets the level; the skin only shows it
PioneerDDJFLX4.headLevel = function(_channel, _control, value) {
    engine.setValue("[Flx4]", "head_level", value / 0x7F);
};

// Fader start: only with SHIFT held, so closing a channel in the mix never
// stops its track
PioneerDDJFLX4.faderStartPlay = function(channel, _control, value, _status, group) {
    if (value && PioneerDDJFLX4.shiftButtonDown[channel]) {
        engine.setValue(group, "play", 1);
    }
};
PioneerDDJFLX4.faderStartCue = function(channel, _control, value, _status, group) {
    if (value && PioneerDDJFLX4.shiftButtonDown[channel]) {
        script.triggerControl(group, "cue_gotoandstop");
    }
};

PioneerDDJFLX4.shutdown = function() {
    PioneerDDJFLX4.playCueLights(0x00);
    PioneerDDJFLX4.smartCfxLight(0);
    PioneerDDJFLX4.smartFaderLight(0);
    // reset vumeter
    PioneerDDJFLX4.toggleLight(PioneerDDJFLX4.lights.deck1.vuMeter, false);
    PioneerDDJFLX4.toggleLight(PioneerDDJFLX4.lights.deck2.vuMeter, false);

    // housekeeping
    // turn off all Sampler LEDs
    for (var i = 0; i <= 7; ++i) {
        midi.sendShortMsg(0x97, 0x30 + i, 0x00);    // Deck 1 pads
        midi.sendShortMsg(0x98, 0x30 + i, 0x00);    // Deck 1 pads with SHIFT
        midi.sendShortMsg(0x99, 0x30 + i, 0x00);    // Deck 2 pads
        midi.sendShortMsg(0x9A, 0x30 + i, 0x00);    // Deck 2 pads with SHIFT
    }
    // turn off all Hotcue LEDs
    for (i = 0; i <= 7; ++i) {
        midi.sendShortMsg(0x97, 0x00 + i, 0x00);    // Deck 1 pads
        midi.sendShortMsg(0x98, 0x00 + i, 0x00);    // Deck 1 pads with SHIFT
        midi.sendShortMsg(0x99, 0x00 + i, 0x00);    // Deck 2 pads
        midi.sendShortMsg(0x9A, 0x00 + i, 0x00);    // Deck 2 pads with SHIFT
    }

    // turn off loop in and out lights
    PioneerDDJFLX4.setLoopButtonLights(0x90, 0x00);
    PioneerDDJFLX4.setLoopButtonLights(0x91, 0x00);

    // turn off reloop lights
    PioneerDDJFLX4.setReloopLight(0x90, 0x00);
    PioneerDDJFLX4.setReloopLight(0x91, 0x00);

    // stop any flashing lights
    PioneerDDJFLX4.toggleLight(PioneerDDJFLX4.lights.beatFx, false);
    PioneerDDJFLX4.toggleLight(PioneerDDJFLX4.lights.shiftBeatFx, false);

    // stop the keepalive timer
    engine.stopTimer(PioneerDDJFLX4.keepAliveTimer);
};

#include "effects/backends/builtin/djpro/djprobuffer.h"

namespace djpro {

namespace {

constexpr double kBufferSeconds = 9.0;
// Fade at the edges of the slices (frames)
constexpr double kSliceFade = 64.0;

// Beatmasher 2 loop lengths in beats, LEN from left to right
constexpr double kBeatmasherLengths[] = {4.0, 2.0, 1.0, 0.5, 0.25, 0.125, 0.0625, 0.03125};
// Bouncer slice lengths in beats, SPEED from left to right
constexpr double kBouncerLengths[] = {1.0, 0.5, 0.25, 0.125, 0.0625};
// Reverse Grain grain sizes in beats, GRAIN from left to right
constexpr double kGrainLengths[] = {1.0, 0.5, 0.25, 0.125, 0.0625};
// Auto Bouncer retriggers per beat over a bar, PATTERN 0 .. 4
constexpr int kBouncerPatterns[5][4] = {
        {1, 1, 1, 1},
        {2, 2, 2, 2},
        {1, 2, 4, 8},
        {4, 4, 8, 8},
        {2, 4, 8, 16},
};

// BeatSlicer: 5 styles of 4 patterns of 16 steps (1/16 notes). A step
// plays a slice of the bar (0 .. 15), the slice reversed (16 .. 31) or
// nothing (-1). The first pattern of each style is straight.
constexpr int kSlicerPatterns[5][4][16] = {
        // Basic
        {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15},
                {0, 1, 2, 3, 0, 1, 2, 3, 8, 9, 10, 11, 8, 9, 10, 11},
                {0, 1, 0, 1, 4, 5, 4, 5, 8, 9, 8, 9, 12, 13, 12, 13},
                {0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3, 4, 5, 6, 7}},
        // Swap
        {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15},
                {4, 5, 6, 7, 0, 1, 2, 3, 12, 13, 14, 15, 8, 9, 10, 11},
                {0, 1, 8, 9, 4, 5, 12, 13, 2, 3, 10, 11, 6, 7, 14, 15},
                {8, 9, 10, 11, 12, 13, 14, 15, 0, 1, 2, 3, 4, 5, 6, 7}},
        // Stutter
        {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15},
                {0, 0, 2, 2, 4, 4, 6, 6, 8, 8, 10, 10, 12, 12, 14, 14},
                {0, 1, 2, 3, 4, 4, 4, 4, 8, 9, 10, 11, 12, 12, 12, 12},
                {0, 0, 0, 0, 4, 4, 4, 4, 8, 8, 8, 8, 12, 12, 12, 12}},
        // Reverse
        {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15},
                {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 31, 30, 29, 28},
                {0, 1, 2, 3, 23, 22, 21, 20, 8, 9, 10, 11, 31, 30, 29, 28},
                {19, 18, 17, 16, 23, 22, 21, 20, 27, 26, 25, 24, 31, 30, 29, 28}},
        // Gaps
        {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15},
                {0, 1, -1, 3, 4, -1, 6, 7, 8, -1, 10, 11, -1, 13, 14, 15},
                {0, -1, 2, -1, 4, -1, 6, -1, 8, -1, 10, -1, 12, -1, 14, -1},
                {0, 1, 2, -1, -1, 5, 6, -1, 8, 9, -1, 11, 12, -1, 14, 15}},
};

const char* idFor(BufferVariant variant) {
    switch (variant) {
    case BufferVariant::Beatmasher:
        return "beatmasher2";
    case BufferVariant::BeatSlicer:
        return "beatslicer";
    case BufferVariant::AutoBouncer:
        return "auto_bouncer";
    case BufferVariant::Bouncer:
        return "bouncer";
    case BufferVariant::ReverseGrain:
        return "reverse_grain";
    case BufferVariant::Turntable:
        return "turntable_fx";
    case BufferVariant::Stretch:
        return "stretch";
    case BufferVariant::Transpose:
        return "transpose";
    }
    return "beatmasher2";
}

/// Hann window, the two voices half a grain apart sum to one
inline float hann(double phase) {
    const double s = std::sin(kPi * phase);
    return static_cast<float>(s * s);
}

} // namespace

QString Beatmasher2Effect::getId() {
    return effectId(idFor(BufferVariant::Beatmasher));
}
QString BeatSlicerEffect::getId() {
    return effectId(idFor(BufferVariant::BeatSlicer));
}
QString AutoBouncerEffect::getId() {
    return effectId(idFor(BufferVariant::AutoBouncer));
}
QString BouncerEffect::getId() {
    return effectId(idFor(BufferVariant::Bouncer));
}
QString ReverseGrainEffect::getId() {
    return effectId(idFor(BufferVariant::ReverseGrain));
}
QString TurntableFxEffect::getId() {
    return effectId(idFor(BufferVariant::Turntable));
}
QString StretchEffect::getId() {
    return effectId(idFor(BufferVariant::Stretch));
}
QString TransposeEffect::getId() {
    return effectId(idFor(BufferVariant::Transpose));
}

BufferState::BufferState(const mixxx::EngineParameters& engineParameters)
        : EffectState(engineParameters) {
    const int frames = static_cast<int>(kBufferSeconds * engineParameters.sampleRate());
    capture.allocate(frames);
    ring.allocate(frames);
}

// static
EffectManifestPointer BufferBase::manifest(BufferVariant variant) {
    EffectManifestPointer pManifest;
    switch (variant) {
    case BufferVariant::Beatmasher:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Beatmasher 2"),
                QObject::tr("Captures a bar and repeats a part of it, in time"));
        // LEVEL/DEPTH sets the speed of the effect
        addDryWet(pManifest, 1.0, false);
        addKnob(pManifest, "gate", QObject::tr("Gate"), QObject::tr("Shortens the repeated loop, a gated stutter to the right"), 0, 0, 1);
        addKnob(pManifest, "rotate", QObject::tr("Rot"), QObject::tr("Start of the loop in the bar, in 1/8 bar steps"), 0, 0, 1);
        addKnob(pManifest, "length", QObject::tr("Len"), QObject::tr("Loop length: 4, 2, 1, 1/2, 1/4, 1/8, 1/16, 1/32 beats"), 0, 0.3, 1, true);
        addButton(pManifest, "warp", QObject::tr("Wrp"), QObject::tr("Plays the loop at half speed"));
        addButton(pManifest, "reverse", QObject::tr("Rev"), QObject::tr("Plays the loop backwards"));
        break;
    case BufferVariant::BeatSlicer:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("BeatSlicer Buffer"),
                QObject::tr("Rearranges the 1/16 slices of the bar in 20 patterns"));
        addDryWet(pManifest, 1.0);
        addKnob(pManifest, "buzz", QObject::tr("Buzz"), QObject::tr("Rolls inside the slices"), 0, 0, 1);
        addKnob(pManifest, "style", QObject::tr("Style"), QObject::tr("Style: basic, swap, stutter, reverse, gaps"), 0, 0, 1);
        addKnob(pManifest, "pattern", QObject::tr("Pat"), QObject::tr("Pattern of the style, the first one is straight"), 0, 0.3, 1);
        addButton(pManifest, "go", QObject::tr("Go"), QObject::tr("Captures again and restarts the pattern on the next beat"));
        addButton(pManifest, "twobars", QObject::tr("2 Bar"), QObject::tr("Slices two bars instead of one"));
        break;
    case BufferVariant::AutoBouncer:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Auto Bouncer"),
                QObject::tr("Retriggers a one beat snippet in rhythmic patterns"));
        addDryWet(pManifest, 1.0);
        addKnob(pManifest, "transpose", QObject::tr("Trans"), QObject::tr("Each hit transposed down (left) or up (right)"), 0, 0.5, 1);
        addKnob(pManifest, "bend", QObject::tr("Bend"), QObject::tr("Bends each hit down"), 0, 0, 1);
        addKnob(pManifest, "pattern", QObject::tr("Pattern"), QObject::tr("Pattern 0 .. 4: from quarters to rolls"), 0, 0.3, 1);
        addButton(pManifest, "double", QObject::tr("X2"), QObject::tr("Twice as many hits"));
        addButton(pManifest, "alternate", QObject::tr("Alt"), QObject::tr("Every other hit backwards"));
        break;
    case BufferVariant::Bouncer:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Bouncer"),
                QObject::tr("Repeats a slice, each repeat transposed"));
        // LEVEL/DEPTH sets the speed of the effect
        addDryWet(pManifest, 1.0, false);
        addKnob(pManifest, "transpose", QObject::tr("Trans"), QObject::tr("Each repeat transposed down (left) or up (right), none in the middle"), 0, 0.5, 1);
        addKnob(pManifest, "filter", QObject::tr("Filter"), QObject::tr("Low pass, open fully right"), 0, 1, 1);
        addKnob(pManifest, "speed", QObject::tr("Speed"), QObject::tr("Slice length: 1, 1/2, 1/4, 1/8, 1/16 beat"), 0, 0.5, 1, true);
        addButton(pManifest, "auto", QObject::tr("Aut"), QObject::tr("Takes a new slice every 2 beats"));
        addButton(pManifest, "double", QObject::tr("X2"), QObject::tr("Half the slice length"));
        break;
    case BufferVariant::ReverseGrain:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Reverse Grain"),
                QObject::tr("Tempo synced grains played backwards"));
        addDryWet(pManifest, 1.0);
        addKnob(pManifest, "pitch", QObject::tr("Pitch"), QObject::tr("Pitch of the grains, one octave down to one up"), 0, 0.5, 1);
        addKnob(pManifest, "grain", QObject::tr("Grain"), QObject::tr("Grain size: 1, 1/2, 1/4, 1/8, 1/16 beat"), 0, 0.4, 1);
        addKnob(pManifest, "speed", QObject::tr("Speed"), QObject::tr("How fast the grains move through the recent past"), 0, 0.3, 1);
        addButton(pManifest, "invert", QObject::tr("Inv"), QObject::tr("Plays the grains forwards"));
        addButton(pManifest, "forward", QObject::tr("Fwd"), QObject::tr("The grains move forwards in time"));
        break;
    case BufferVariant::Turntable:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Turntable FX"),
                QObject::tr("Brake, rock and rewind like a record on a turntable"));
        // LEVEL/DEPTH sets the speed of the effect
        addDryWet(pManifest, 1.0, false);
        addKnob(pManifest, "brakespeed", QObject::tr("B.Spd"), QObject::tr("Brake time: slow left, fast right"), 0, 0.5, 1, true);
        addKnob(pManifest, "amount", QObject::tr("Amnt"), QObject::tr("Depth of the rocking"), 0, 0.5, 1);
        addKnob(pManifest, "rewindspeed", QObject::tr("R.Spd"), QObject::tr("Rewind speed"), 0, 0.5, 1);
        addButton(pManifest, "brake", QObject::tr("Brk"), QObject::tr("Brakes the record to a stop"), true);
        addButton(pManifest, "rock", QObject::tr("Rck"), QObject::tr("Rocks the record back and forth"));
        addButton(pManifest, "rewind", QObject::tr("Rew"), QObject::tr("Spins the record back"));
        break;
    case BufferVariant::Stretch:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Stretch"),
                QObject::tr("Plays a captured bar slower without changing its key"));
        // LEVEL/DEPTH sets the speed of the effect
        addDryWet(pManifest, 1.0, false);
        addKnob(pManifest, "stretch", QObject::tr("Strch"), QObject::tr("Stretch: normal left, four times slower right"), 0, 0.5, 1, true);
        addKnob(pManifest, "grainsize", QObject::tr("Grnsz"), QObject::tr("Grain size: 333 ms left, 5 ms right"), 0, 0.3, 1);
        addKnob(pManifest, "key", QObject::tr("Key"), QObject::tr("Key: two octaves down to one up, in semitones"), 0, 24.0 / 36.0, 1);
        addButton(pManifest, "twobars", QObject::tr("St.2"), QObject::tr("Stretches two bars"));
        break;
    case BufferVariant::Transpose:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Transpose"),
                QObject::tr("Changes the key of the music in semitones"));
        addDryWet(pManifest, 1.0);
        addKnob(pManifest, "key", QObject::tr("Key"), QObject::tr("One octave down to one up, none in the middle"), 0, 0.5, 1);
        addKnob(pManifest, "grainsize", QObject::tr("Grnsz"), QObject::tr("Grain size: smooth left, tight right"), 0, 0.5, 1);
        addButton(pManifest, "fine", QObject::tr("Fine"), QObject::tr("Continuous key instead of semitones"));
        break;
    }
    return pManifest;
}

void BufferBase::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pDryWet = parameters.value(QStringLiteral("dw"));
    m_pGate = parameters.value(QStringLiteral("gate"));
    m_pRotate = parameters.value(QStringLiteral("rotate"));
    m_pLength = parameters.value(QStringLiteral("length"));
    m_pWarp = parameters.value(QStringLiteral("warp"));
    m_pReverse = parameters.value(QStringLiteral("reverse"));
    m_pBuzz = parameters.value(QStringLiteral("buzz"));
    m_pStyle = parameters.value(QStringLiteral("style"));
    m_pPattern = parameters.value(QStringLiteral("pattern"));
    m_pGo = parameters.value(QStringLiteral("go"));
    m_pTwoBars = parameters.value(QStringLiteral("twobars"));
    m_pTranspose = parameters.value(QStringLiteral("transpose"));
    m_pBend = parameters.value(QStringLiteral("bend"));
    m_pDouble = parameters.value(QStringLiteral("double"));
    m_pAlternate = parameters.value(QStringLiteral("alternate"));
    m_pFilter = parameters.value(QStringLiteral("filter"));
    m_pSpeed = parameters.value(QStringLiteral("speed"));
    m_pAuto = parameters.value(QStringLiteral("auto"));
    m_pPitch = parameters.value(QStringLiteral("pitch"));
    m_pGrain = parameters.value(QStringLiteral("grain"));
    m_pInvert = parameters.value(QStringLiteral("invert"));
    m_pForward = parameters.value(QStringLiteral("forward"));
    m_pBrake = parameters.value(QStringLiteral("brake"));
    m_pBrakeSpeed = parameters.value(QStringLiteral("brakespeed"));
    m_pAmount = parameters.value(QStringLiteral("amount"));
    m_pRewindSpeed = parameters.value(QStringLiteral("rewindspeed"));
    m_pRock = parameters.value(QStringLiteral("rock"));
    m_pRewind = parameters.value(QStringLiteral("rewind"));
    m_pStretch = parameters.value(QStringLiteral("stretch"));
    m_pGrainSize = parameters.value(QStringLiteral("grainsize"));
    m_pKey = parameters.value(QStringLiteral("key"));
    m_pFine = parameters.value(QStringLiteral("fine"));
}

void BufferBase::processChannel(BufferState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    const double sampleRate = engineParameters.sampleRate();
    const int frames = static_cast<int>(engineParameters.framesPerBuffer());
    const bool firstBuffer = enableState == EffectEnableState::Enabling || !pState->started;
    if (firstBuffer) {
        pState->clock.reset();
        pState->ring.clear();
        pState->capture.start(1);
        for (int side = 0; side < 2; ++side) {
            pState->filter[side].reset();
        }
        pState->grainPhase[0] = 0.0;
        pState->grainPhase[1] = 0.5;
        pState->grainStart[0] = pState->grainStart[1] = 0.0;
        pState->head = 0.0;
        pState->turntableMode = -1;
        pState->speed = 1.0;
        pState->behind = 0.0;
        pState->modeFrames = 0.0;
        pState->dryWet = -1.0f;
        pState->started = true;
    }
    pState->clock.begin(groupFeatures, frames, sampleRate);
    if (firstBuffer) {
        arm(pState, frames);
    }
    const bool goPressed = button(m_pGo);
    if (goPressed && !pState->goWasPressed) {
        arm(pState, frames);
    }
    pState->goWasPressed = goPressed;

    switch (m_variant) {
    case BufferVariant::Beatmasher:
    case BufferVariant::BeatSlicer:
    case BufferVariant::AutoBouncer:
    case BufferVariant::Bouncer:
    case BufferVariant::Stretch:
        processLoops(pState, pInput, pOutput, frames, sampleRate);
        break;
    case BufferVariant::ReverseGrain:
    case BufferVariant::Transpose:
        processGrains(pState, pInput, pOutput, frames, sampleRate);
        break;
    case BufferVariant::Turntable:
        processTurntable(pState, pInput, pOutput, frames, sampleRate);
        break;
    }
    pState->clock.end(frames);

    mixDryWet(pInput,
            pOutput,
            static_cast<int>(engineParameters.samplesPerBuffer()),
            &pState->dryWet,
            knob(m_pDryWet, 1.0),
            false);
    rampFromDry(pInput,
            pOutput,
            static_cast<int>(engineParameters.samplesPerBuffer()),
            enableState);
    if (enableState == EffectEnableState::Disabling) {
        pState->started = false;
    }
}

void BufferBase::arm(BufferState* pState, int frames) const {
    Q_UNUSED(frames);
    // Starts on the next beat, or at once just after a beat
    const double now = pState->clock.at(0);
    const double intoBeat = now - std::floor(now);
    pState->startBeat = intoBeat < 0.06 ? now : std::ceil(now);
    pState->armed = true;
}

int BufferBase::captureFrames(const BufferState* pState) const {
    const double beatFrames = pState->clock.beatFrames;
    double beats = 4.0;
    switch (m_variant) {
    case BufferVariant::BeatSlicer:
    case BufferVariant::Stretch:
        beats = button(m_pTwoBars) ? 8.0 : 4.0;
        break;
    case BufferVariant::AutoBouncer:
    case BufferVariant::Bouncer:
        beats = 1.0;
        break;
    default:
        break;
    }
    return std::max(16, static_cast<int>(beats * beatFrames));
}

// static
void BufferBase::readCaptured(const BufferState* pState,
        double position,
        const CSAMPLE* pInput,
        int i,
        float* pLeft,
        float* pRight) {
    if (position >= 0.0 && position <= pState->capture.length - 2) {
        pState->capture.read(position, pLeft, pRight);
    } else {
        *pLeft = pInput[i];
        *pRight = pInput[i + 1];
    }
}

void BufferBase::processLoops(BufferState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        int frames,
        double sampleRate) {
    const double beatFrames = pState->clock.beatFrames;
    const double barFrames = 4.0 * beatFrames;

    // Beatmasher 2
    const double loopFrames = pickStep(kBeatmasherLengths, knob(m_pLength, 0.3)) * beatFrames;
    const double rotateFrames = std::floor(std::clamp(knob(m_pRotate, 0.0), 0.0, 0.999) * 8.0) / 8.0 * barFrames;
    const double gateOpen = 1.0 - 0.9 * knob(m_pGate, 0.0);
    const bool warp = button(m_pWarp);
    const bool reverse = button(m_pReverse);
    // BeatSlicer
    const int style = std::clamp(static_cast<int>(knob(m_pStyle, 0.0) * 5), 0, 4);
    const int pattern = std::clamp(static_cast<int>(knob(m_pPattern, 0.3) * 4), 0, 3);
    const bool twoBars = button(m_pTwoBars);
    const double stepFrames = beatFrames / 4.0;
    const double buzz = knob(m_pBuzz, 0.0);
    const int buzzDivisions = buzz < 0.05 ? 1 : 1 << std::clamp(static_cast<int>(buzz * 3.0) + 1, 1, 3);
    // Bouncers
    const double transpose = 2.0 * knob(m_pTranspose, 0.5) - 1.0;
    const double bend = knob(m_pBend, 0.0);
    const bool doubled = button(m_pDouble);
    const bool alternate = button(m_pAlternate);
    const int bouncerPattern = std::clamp(static_cast<int>(knob(m_pPattern, 0.3) * 5), 0, 4);
    const double sliceFrames = pickStep(kBouncerLengths, knob(m_pSpeed, 0.5)) * beatFrames * (doubled ? 0.5 : 1.0);
    const bool autoSlice = button(m_pAuto);
    const double filter = knob(m_pFilter, 1.0);
    if (m_variant == BufferVariant::Bouncer) {
        for (int side = 0; side < 2; ++side) {
            pState->filter[side].set(expMap(filter, 150.0, 21000.0), 0.2, sampleRate);
        }
    }
    // Stretch
    const double stretchRate = 1.0 / (1.0 + 3.0 * knob(m_pStretch, 0.5));
    const double grainFrames = expMap(1.0 - knob(m_pGrainSize, 0.3), 0.005, 0.333) * sampleRate;
    const double keyRatio = std::pow(2.0, std::round(-24.0 + 36.0 * knob(m_pKey, 24.0 / 36.0)) / 12.0);

    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        if (pState->armed) {
            if (pState->clock.locked && pState->clock.at(frame) < pState->startBeat) {
                pOutput[i] = pInput[i];
                pOutput[i + 1] = pInput[i + 1];
                continue;
            }
            pState->armed = false;
            pState->played = 0.0;
            pState->head = 0.0;
            pState->grainPhase[0] = 0.0;
            pState->grainPhase[1] = 0.5;
            pState->grainStart[0] = pState->grainStart[1] = 0.0;
            pState->capture.start(captureFrames(pState));
            pState->loopStart = 0.0;
            pState->loopFrames = m_variant == BufferVariant::Bouncer ? sliceFrames : loopFrames;
        }
        // A new loop or slice length waits for the end of the current one
        {
            const double wanted = m_variant == BufferVariant::Bouncer ? sliceFrames : loopFrames;
            if (pState->loopFrames <= 0.0) {
                pState->loopFrames = wanted;
            } else if (wanted != pState->loopFrames &&
                    pState->played - pState->loopStart >= pState->loopFrames) {
                const double loops = std::floor((pState->played - pState->loopStart) / pState->loopFrames);
                pState->loopStart += loops * pState->loopFrames;
                pState->loopFrames = wanted;
            }
        }
        if (m_variant == BufferVariant::Bouncer && autoSlice && pState->played >= 2.0 * beatFrames) {
            // A new slice every two beats
            pState->played = 0.0;
            pState->loopStart = 0.0;
            pState->capture.start(captureFrames(pState));
        }
        pState->capture.record(pInput[i], pInput[i + 1]);
        const double t = pState->played;
        const double captured = std::max(1.0, static_cast<double>(pState->capture.capacity));
        float left = 0.0f;
        float right = 0.0f;
        float window = 1.0f;

        switch (m_variant) {
        case BufferVariant::Beatmasher: {
            const double length = pState->loopFrames;
            const double inLoop = std::fmod(std::max(0.0, t - pState->loopStart), length);
            double offset = warp ? inLoop * 0.5 : inLoop;
            if (reverse) {
                offset = (warp ? length * 0.5 : length) - 1.0 - offset;
            }
            readCaptured(pState, std::fmod(rotateFrames + offset, captured), pInput, i, &left, &right);
            const double audible = length * gateOpen;
            // The live part of the first pass plays straight through
            window = (t < length && rotateFrames == 0.0 && !reverse && !warp && audible >= length)
                    ? 1.0f
                    : (inLoop < audible ? sliceWindow(inLoop, audible, kSliceFade) : 0.0f);
            break;
        }
        case BufferVariant::BeatSlicer: {
            const int steps = twoBars ? 32 : 16;
            const int step = static_cast<int>(t / stepFrames) % steps;
            double inStep = std::fmod(t, stepFrames);
            const double subFrames = stepFrames / buzzDivisions;
            inStep = std::fmod(inStep, subFrames);
            const int code = kSlicerPatterns[style][pattern][step % 16];
            if (code < 0) {
                window = 0.0f;
                break;
            }
            const int bar = step / 16;
            const bool backwards = code >= 16;
            const int slice = bar * 16 + (backwards ? code - 16 : code);
            const double offset = backwards ? subFrames - 1.0 - inStep : inStep;
            readCaptured(pState, slice * stepFrames + offset, pInput, i, &left, &right);
            window = (code == step % 16 && buzzDivisions == 1) ? 1.0f : sliceWindow(inStep, subFrames, kSliceFade);
            break;
        }
        case BufferVariant::AutoBouncer: {
            const int beat = static_cast<int>(t / beatFrames) % 4;
            const int hits = kBouncerPatterns[bouncerPattern][beat] * (doubled ? 2 : 1);
            const double hitFrames = beatFrames / hits;
            const double inBeat = std::fmod(t, beatFrames);
            const int hit = static_cast<int>(inBeat / hitFrames);
            const double inHit = inBeat - hit * hitFrames;
            const double ratio = std::clamp(std::pow(2.0, transpose * 2.0 * hit / 12.0), 0.25, 4.0);
            // The bend slows the hit down towards its end
            double offset = inHit * ratio * (1.0 - 0.35 * bend * inHit / hitFrames);
            if (alternate && (hit % 2) == 1) {
                offset = hitFrames * ratio - 1.0 - offset;
            }
            readCaptured(pState, offset, pInput, i, &left, &right);
            window = (hits == 1 && hit == 0 && transpose == 0.0 && bend == 0.0)
                    ? 1.0f
                    : sliceWindow(inHit, hitFrames, kSliceFade);
            break;
        }
        case BufferVariant::Bouncer: {
            const double length = pState->loopFrames;
            const int repeat = static_cast<int>(t / length);
            const double inSlice = std::fmod(std::max(0.0, t - pState->loopStart), length);
            const double ratio = std::clamp(std::pow(2.0, transpose * 3.0 * repeat / 12.0), 0.25, 4.0);
            readCaptured(pState, inSlice * ratio, pInput, i, &left, &right);
            // The live part of the first slice plays straight through
            window = (t < length && ratio == 1.0) ? 1.0f : sliceWindow(inSlice, length, kSliceFade);
            left = pState->filter[0].low(left);
            right = pState->filter[1].low(right);
            break;
        }
        case BufferVariant::Stretch: {
            // Two voices of grains read the bar at the key ratio while the
            // head moves through it at the stretch rate
            for (int voice = 0; voice < 2; ++voice) {
                double& phase = pState->grainPhase[voice];
                const double position = pState->grainStart[voice] + phase * grainFrames * keyRatio;
                float l, r;
                readCaptured(pState, std::fmod(position, captured), pInput, i, &l, &r);
                const float gain = hann(phase);
                left += l * gain;
                right += r * gain;
                phase += 1.0 / grainFrames;
                if (phase >= 1.0) {
                    phase -= 1.0;
                    pState->grainStart[voice] = pState->head;
                }
            }
            pState->head = std::fmod(pState->head + stretchRate, captured);
            break;
        }
        default:
            break;
        }
        pOutput[i] = left * window;
        pOutput[i + 1] = right * window;
        pState->played += 1.0;
    }
}

void BufferBase::processGrains(BufferState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        int frames,
        double sampleRate) {
    const bool transpose = m_variant == BufferVariant::Transpose;
    double ratio;
    double grainFrames;
    if (transpose) {
        const double semitones = 24.0 * knob(m_pKey, 0.5) - 12.0;
        ratio = std::pow(2.0, (button(m_pFine) ? semitones : std::round(semitones)) / 12.0);
        grainFrames = expMap(1.0 - knob(m_pGrainSize, 0.5), 0.02, 0.12) * sampleRate;
    } else {
        ratio = std::pow(2.0, (2.0 * knob(m_pPitch, 0.5) - 1.0));
        grainFrames = pickStep(kGrainLengths, knob(m_pGrain, 0.4)) * pState->clock.beatFrames;
    }
    grainFrames = std::clamp(grainFrames, 64.0, pState->ring.size() / 8.0);
    const bool reversed = !transpose && !button(m_pInvert);
    const double drift = transpose ? 0.0 : (button(m_pForward) ? -1.0 : 1.0) * knob(m_pSpeed, 0.3);
    // Delays the grains need to never read ahead of the recording
    const double minimum = grainFrames * std::max(1.0, ratio) + 4.0;
    const double maximum = pState->ring.size() - grainFrames * (1.0 + ratio) - 8.0;

    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        pState->ring.write(pInput[i], pInput[i + 1]);
        float left = 0.0f;
        float right = 0.0f;
        if (transpose) {
            // Two taps sweeping a window at the pitch ratio
            for (int voice = 0; voice < 2; ++voice) {
                double phase = pState->grainPhase[0] + 0.5 * voice;
                phase -= std::floor(phase);
                float l, r;
                pState->ring.read(2.0 + phase * grainFrames, &l, &r);
                const float gain = hann(phase);
                left += l * gain;
                right += r * gain;
            }
            pState->grainPhase[0] += (1.0 - ratio) / grainFrames;
            pState->grainPhase[0] -= std::floor(pState->grainPhase[0]);
        } else {
            for (int voice = 0; voice < 2; ++voice) {
                double& phase = pState->grainPhase[voice];
                const double elapsed = phase * grainFrames;
                // Backwards grains read further into the past as they play
                const double delay = reversed
                        ? pState->grainStart[voice] + elapsed * (1.0 + ratio)
                        : pState->grainStart[voice] + elapsed * (1.0 - ratio);
                float l, r;
                pState->ring.read(std::max(2.0, delay), &l, &r);
                const float gain = hann(phase);
                left += l * gain;
                right += r * gain;
                phase += 1.0 / grainFrames;
                if (phase >= 1.0) {
                    phase -= 1.0;
                    pState->grainStart[voice] = std::max(pState->head, minimum);
                }
            }
            pState->head += drift;
            if (pState->head > maximum) {
                pState->head = minimum;
            } else if (pState->head < minimum) {
                pState->head = drift < 0.0 ? std::min(maximum, minimum + 4.0 * grainFrames) : minimum;
            }
        }
        pOutput[i] = left;
        pOutput[i + 1] = right;
    }
}

void BufferBase::processTurntable(BufferState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        int frames,
        double sampleRate) {
    // Rewind first, then rock, then brake
    int mode = 0;
    if (button(m_pRewind)) {
        mode = 3;
    } else if (button(m_pRock)) {
        mode = 2;
    } else if (button(m_pBrake)) {
        mode = 1;
    }
    if (mode != pState->turntableMode) {
        pState->turntableMode = mode;
        pState->speed = 1.0;
        pState->behind = 0.0;
        pState->modeFrames = 0.0;
    }
    const double brakeFrames = expMap(1.0 - knob(m_pBrakeSpeed, 0.5), 0.15, 4.0) * sampleRate;
    const double rewindSpeed = 1.0 + 9.0 * knob(m_pRewindSpeed, 0.5);
    const double rockFrames = 0.25 * pState->clock.beatFrames * knob(m_pAmount, 0.5);
    const double rockPeriod = 0.5 * pState->clock.beatFrames;
    const double maximum = pState->ring.size() - 8.0;

    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        pState->ring.write(pInput[i], pInput[i + 1]);
        float gain = 1.0f;
        switch (mode) {
        case 1:
            // The platter slows down to a stop
            pState->speed = std::max(0.0, pState->speed - 1.0 / brakeFrames);
            pState->behind += 1.0 - pState->speed;
            gain = static_cast<float>(std::min(1.0, pState->speed / 0.03));
            break;
        case 2:
            // Back and forth around the live position
            pState->behind = rockFrames * 0.5 * (1.0 - std::cos(kTwoPi * pState->modeFrames / rockPeriod));
            break;
        case 3:
            // Spun back: the pitch starts high and the record runs backwards
            pState->behind += 1.0 + rewindSpeed * std::min(1.0, pState->modeFrames / (0.05 * sampleRate));
            gain = pState->behind < maximum - 1024.0 ? 1.0f : 0.0f;
            break;
        default:
            break;
        }
        pState->modeFrames += 1.0;
        if (mode == 0 || pState->behind < 1.0) {
            pOutput[i] = pInput[i] * gain;
            pOutput[i + 1] = pInput[i + 1] * gain;
        } else {
            float left, right;
            pState->ring.read(std::min(pState->behind, maximum), &left, &right);
            pOutput[i] = left * gain;
            pOutput[i + 1] = right * gain;
        }
    }
}

} // namespace djpro

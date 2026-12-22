#include "effects/backends/builtin/djpro/djpromodulation.h"

namespace djpro {

namespace {

// LFO periods in bars: 16 bars .. 1/16 bar in 11 steps
constexpr double kRateBars[] = {16.0, 8.0, 4.0, 2.0, 1.0, 3.0 / 4, 1.0 / 2, 3.0 / 8, 1.0 / 4, 1.0 / 8, 1.0 / 16};
// Flanger delay range (ms) and phaser sweep range (Hz)
constexpr double kFlangerShortMs = 0.25;
constexpr double kFlangerLongMs = 7.0;
constexpr double kPhaserLowHz = 120.0;
constexpr double kPhaserHighHz = 6000.0;
constexpr double kMaxFeedback = 0.92;

const char* idFor(ModulationVariant variant) {
    switch (variant) {
    case ModulationVariant::Flanger:
        return "flanger";
    case ModulationVariant::FlangerPulse:
        return "flanger_pulse";
    case ModulationVariant::FlangerFlux:
        return "flanger_flux";
    case ModulationVariant::Phaser:
        return "phaser";
    case ModulationVariant::PhaserPulse:
        return "phaser_pulse";
    case ModulationVariant::PhaserFlux:
        return "phaser_flux";
    }
    return "flanger";
}

} // namespace

QString FlangerEffect::getId() {
    return effectId(idFor(ModulationVariant::Flanger));
}
QString FlangerPulseEffect::getId() {
    return effectId(idFor(ModulationVariant::FlangerPulse));
}
QString FlangerFluxEffect::getId() {
    return effectId(idFor(ModulationVariant::FlangerFlux));
}
QString PhaserEffect::getId() {
    return effectId(idFor(ModulationVariant::Phaser));
}
QString PhaserPulseEffect::getId() {
    return effectId(idFor(ModulationVariant::PhaserPulse));
}
QString PhaserFluxEffect::getId() {
    return effectId(idFor(ModulationVariant::PhaserFlux));
}

ModulationState::ModulationState(const mixxx::EngineParameters& engineParameters)
        : EffectState(engineParameters) {
    line.allocate(static_cast<int>(0.02 * engineParameters.sampleRate()) + 8);
}

// static
EffectManifestPointer ModulationBase::manifest(ModulationVariant variant) {
    const bool phaser = variant == ModulationVariant::Phaser ||
            variant == ModulationVariant::PhaserPulse ||
            variant == ModulationVariant::PhaserFlux;
    EffectManifestPointer pManifest;
    switch (variant) {
    case ModulationVariant::Flanger:
    case ModulationVariant::Phaser:
        pManifest = makeManifest(effectId(idFor(variant)),
                phaser ? QObject::tr("Phaser") : QObject::tr("Flanger"),
                phaser ? QObject::tr("Phaser swept by a tempo synced LFO")
                       : QObject::tr("Flanger swept by a tempo synced LFO"));
        addDryWet(pManifest);
        addKnob(pManifest, "spread", QObject::tr("Sprd"), QObject::tr("Offset of the right LFO, up to half a period"), 0, 0, 1);
        linkRight(addKnob(pManifest, "feedback", QObject::tr("Feedb"), QObject::tr("Feedback: from soft to metallic"), 0, 0.5, 1));
        addKnob(pManifest, "rate", QObject::tr("Rate"), QObject::tr("LFO period: 16, 8, 4, 2, 1, 3/4, 1/2, 3/8, 1/4, 1/8, 1/16 bar"), 0, 0.4, 1);
        addButton(pManifest, "reset", QObject::tr("Rst"), QObject::tr("Restarts the LFO"));
        addButton(pManifest, "free", QObject::tr("Fr.R"), QObject::tr("Free rate: 30 s .. 1/30 s, not synced"));
        break;
    case ModulationVariant::FlangerPulse:
    case ModulationVariant::PhaserPulse:
        pManifest = makeManifest(effectId(idFor(variant)),
                phaser ? QObject::tr("Phaser Pulse") : QObject::tr("Flanger Pulse"),
                QObject::tr("Sweep started by the peaks of the music (kicks, snares)"));
        addDryWet(pManifest);
        addKnob(pManifest, "shape", QObject::tr("Shape"), QObject::tr("Length of the sweep after each peak"), 0, 0.5, 1);
        linkRight(addKnob(pManifest, "feedback", QObject::tr("Feedb"), QObject::tr("Feedback"), 0, 0.5, 1));
        addKnob(pManifest, "amount", QObject::tr("Amnt"), QObject::tr("Depth and direction of the sweep, none in the middle"), 0, 0.85, 1);
        addButton(pManifest, "negative", QObject::tr("FB-"), QObject::tr("Negative feedback: hollow sound"));
        addButton(pManifest, "stereo", QObject::tr("Spr"), QObject::tr("The right side sweeps the other way"));
        break;
    case ModulationVariant::FlangerFlux:
    case ModulationVariant::PhaserFlux:
        pManifest = makeManifest(effectId(idFor(variant)),
                phaser ? QObject::tr("Phaser Flux") : QObject::tr("Flanger Flux"),
                QObject::tr("Sweep played by hand with the PITCH knob"));
        // LEVEL/DEPTH plays the sweep
        addDryWet(pManifest, 1.0, false);
        linkRight(addKnob(pManifest, "feedback", QObject::tr("Feedb"), QObject::tr("Feedback"), 0, 0.6, 1));
        addKnob(pManifest, "pitch", QObject::tr("Pitch"), QObject::tr("Position of the sweep: lower to the left, higher to the right"), 0, 0.5, 1, true);
        addButton(pManifest, "negative", QObject::tr("FB-"), QObject::tr("Negative feedback"));
        addButton(pManifest, "stereo", QObject::tr("Spr"), QObject::tr("The right side moves the other way"));
        break;
    }
    if (phaser) {
        addButton(pManifest, "poles", QObject::tr("8PL"), QObject::tr("Eight all pass stages instead of six: more notches"));
    }
    return pManifest;
}

void ModulationBase::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pDryWet = parameters.value(QStringLiteral("dw"));
    m_pSpread = parameters.value(QStringLiteral("spread"));
    m_pFeedback = parameters.value(QStringLiteral("feedback"));
    m_pRate = parameters.value(QStringLiteral("rate"));
    m_pReset = parameters.value(QStringLiteral("reset"));
    m_pFreeRate = parameters.value(QStringLiteral("free"));
    m_pShape = parameters.value(QStringLiteral("shape"));
    m_pAmount = parameters.value(QStringLiteral("amount"));
    m_pPitch = parameters.value(QStringLiteral("pitch"));
    m_pNegative = parameters.value(QStringLiteral("negative"));
    m_pStereo = parameters.value(QStringLiteral("stereo"));
    m_pEightPoles = parameters.value(QStringLiteral("poles"));
}

void ModulationBase::processChannel(ModulationState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    const double sampleRate = engineParameters.sampleRate();
    const int frames = static_cast<int>(engineParameters.framesPerBuffer());
    const bool resetPressed = button(m_pReset);
    if (enableState == EffectEnableState::Enabling || !pState->started) {
        pState->line.clear();
        for (int side = 0; side < 2; ++side) {
            std::fill(std::begin(pState->allPass[side]), std::end(pState->allPass[side]), 0.0f);
            pState->last[side] = 0.0f;
            pState->position[side].setTime(0.03, sampleRate);
            pState->position[side].value = 0.5f;
        }
        pState->lfo.reset(0.0);
        pState->peak.set(0.5, sampleRate);
        pState->peak.sweep = 0.0f;
        pState->dryWet = -1.0f;
        pState->started = true;
    }
    if (resetPressed && !pState->resetWasPressed) {
        pState->lfo.reset(0.0);
    }
    pState->resetWasPressed = resetPressed;

    double feedback = std::clamp(knob(m_pFeedback, 0.5), 0.0, 1.0) * kMaxFeedback;
    if (button(m_pNegative)) {
        feedback = -feedback;
    }
    const float feedbackGain = static_cast<float>(feedback);
    const bool stereo = button(m_pStereo);
    const int stages = button(m_pEightPoles) ? 8 : 6;

    // LFO speed (cycles per frame)
    double cyclesPerFrame = 0.0;
    double spread = 0.0;
    if (!isPulse() && !isFlux()) {
        if (button(m_pFreeRate)) {
            cyclesPerFrame = 1.0 / (expMap(1.0 - knob(m_pRate, 0.4), 1.0 / 30, 30.0) * sampleRate);
        } else {
            const double barFrames = 4.0 * beatSeconds(groupFeatures) * sampleRate;
            cyclesPerFrame = 1.0 / (pickStep(kRateBars, knob(m_pRate, 0.4)) * barFrames);
        }
        spread = 0.5 * knob(m_pSpread, 0.0);
    }
    double amount = 0.0;
    if (isPulse()) {
        pState->peak.set(expMap(knob(m_pShape, 0.5), 0.06, 2.0), sampleRate);
        amount = 2.0 * knob(m_pAmount, 0.85) - 1.0;
    }
    const double pitch = knob(m_pPitch, 0.5);

    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        // Position of the sweep per side, 0 (low) .. 1 (high)
        double position[2];
        if (isPulse()) {
            const float sweep = pState->peak.process(0.5f * (pInput[i] + pInput[i + 1]), 1.6f);
            position[0] = 0.5 + 0.5 * amount * sweep;
            position[1] = stereo ? 0.5 - 0.5 * amount * sweep : position[0];
        } else if (isFlux()) {
            position[0] = pitch;
            position[1] = stereo ? 1.0 - pitch : pitch;
        } else {
            position[0] = Lfo::triangle(pState->lfo.phase);
            position[1] = Lfo::triangle(pState->lfo.phase + spread);
            pState->lfo.advance(cyclesPerFrame);
        }
        float wet[2];
        if (isPhaser()) {
            for (int side = 0; side < 2; ++side) {
                const double smoothed = pState->position[side].next(static_cast<float>(position[side]));
                const double w = std::tan(kPi * expMap(smoothed, kPhaserLowHz, kPhaserHighHz) / sampleRate);
                const float a = static_cast<float>((w - 1.0) / (w + 1.0));
                const float x = pInput[i + side];
                float y = x + feedbackGain * pState->last[side];
                for (int stage = 0; stage < stages; ++stage) {
                    float& z = pState->allPass[side][stage];
                    const float out = a * y + z;
                    z = y - a * out;
                    y = out;
                }
                if (!std::isfinite(y)) {
                    std::fill(std::begin(pState->allPass[side]), std::end(pState->allPass[side]), 0.0f);
                    y = 0.0f;
                }
                pState->last[side] = y;
                // The notches: the input plus its phase shifted copy
                wet[side] = softLimit(0.6f * (x + y));
            }
        } else {
            float delayed[2];
            for (int side = 0; side < 2; ++side) {
                // High position: short delay (the comb rises)
                const double smoothed = pState->position[side].next(static_cast<float>(position[side]));
                const double delayMs = expMap(1.0 - smoothed, kFlangerShortMs, kFlangerLongMs);
                float l, r;
                pState->line.read(delayMs * 0.001 * sampleRate + 1.0, &l, &r);
                delayed[side] = side == 0 ? l : r;
            }
            pState->line.write(softClip(pInput[i] + feedbackGain * delayed[0]),
                    softClip(pInput[i + 1] + feedbackGain * delayed[1]));
            for (int side = 0; side < 2; ++side) {
                wet[side] = 0.6f * (pInput[i + side] + delayed[side]);
            }
        }
        pOutput[i] = wet[0];
        pOutput[i + 1] = wet[1];
    }

    mixDryWet(pInput,
            pOutput,
            static_cast<int>(engineParameters.samplesPerBuffer()),
            &pState->dryWet,
            knob(m_pDryWet, 0.5),
            false);
    rampFromDry(pInput,
            pOutput,
            static_cast<int>(engineParameters.samplesPerBuffer()),
            enableState);
    if (enableState == EffectEnableState::Disabling) {
        pState->started = false;
    }
}

} // namespace djpro

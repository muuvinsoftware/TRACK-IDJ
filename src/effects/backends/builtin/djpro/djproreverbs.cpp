#include "effects/backends/builtin/djpro/djproreverbs.h"

namespace djpro {

namespace {

// Freeverb tunings at 44.1 kHz
constexpr int kCombTuning[ReverbTank::kCombs] = {1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617};
constexpr int kAllPassTuning[ReverbTank::kAllPasses] = {556, 441, 341, 225};
constexpr int kStereoSpread = 23;
constexpr float kInputGain = 0.015f;
constexpr float kWetGain = 2.0f;
constexpr double kMaxPreDelaySeconds = 0.08;

const char* idFor(ReverbVariant variant) {
    switch (variant) {
    case ReverbVariant::Reverb:
        return "reverb";
    case ReverbVariant::ReverbT3:
        return "reverb_t3";
    case ReverbVariant::Iceverb:
        return "iceverb";
    }
    return "reverb";
}

} // namespace

QString ReverbEffect::getId() {
    return effectId(idFor(ReverbVariant::Reverb));
}
QString ReverbT3Effect::getId() {
    return effectId(idFor(ReverbVariant::ReverbT3));
}
QString IceverbEffect::getId() {
    return effectId(idFor(ReverbVariant::Iceverb));
}

void ReverbTank::allocate(double sampleRate, int spread) {
    const double scale = sampleRate / 44100.0;
    for (int i = 0; i < kCombs; ++i) {
        comb[i].assign(static_cast<std::size_t>(std::max(8.0, (kCombTuning[i] + spread) * scale)), 0.0f);
    }
    for (int i = 0; i < kAllPasses; ++i) {
        allPass[i].assign(static_cast<std::size_t>(std::max(8.0, (kAllPassTuning[i] + spread) * scale)), 0.0f);
    }
    clear();
}

void ReverbTank::clear() {
    for (int i = 0; i < kCombs; ++i) {
        std::fill(comb[i].begin(), comb[i].end(), 0.0f);
        combIndex[i] = 0;
        combStore[i] = 0.0f;
    }
    for (int i = 0; i < kAllPasses; ++i) {
        std::fill(allPass[i].begin(), allPass[i].end(), 0.0f);
        allPassIndex[i] = 0;
    }
}

float ReverbTank::process(float input, float feedback, float damping) {
    float output = 0.0f;
    for (int i = 0; i < kCombs; ++i) {
        std::vector<float>& buffer = comb[i];
        int& index = combIndex[i];
        const float delayed = buffer[static_cast<std::size_t>(index)];
        combStore[i] = delayed * (1.0f - damping) + combStore[i] * damping;
        // Denormals and runaway values never stay in the tank
        if (!std::isfinite(combStore[i]) || std::fabs(combStore[i]) < 1e-20f) {
            combStore[i] = 0.0f;
        }
        buffer[static_cast<std::size_t>(index)] = input + combStore[i] * feedback;
        if (++index >= static_cast<int>(buffer.size())) {
            index = 0;
        }
        output += delayed;
    }
    for (int i = 0; i < kAllPasses; ++i) {
        std::vector<float>& buffer = allPass[i];
        int& index = allPassIndex[i];
        const float delayed = buffer[static_cast<std::size_t>(index)];
        buffer[static_cast<std::size_t>(index)] = output + delayed * 0.5f;
        output = delayed - output;
        if (++index >= static_cast<int>(buffer.size())) {
            index = 0;
        }
    }
    return output;
}

ReverbState::ReverbState(const mixxx::EngineParameters& engineParameters)
        : EffectState(engineParameters) {
    const double sampleRate = engineParameters.sampleRate();
    tank[0].allocate(sampleRate, 0);
    tank[1].allocate(sampleRate, kStereoSpread);
    preDelay.allocate(static_cast<int>(kMaxPreDelaySeconds * sampleRate) + 8);
    feedback.setTime(0.05, sampleRate);
    inputGain.setTime(0.01, sampleRate);
}

// static
EffectManifestPointer ReverbBase::manifest(ReverbVariant variant) {
    EffectManifestPointer pManifest;
    switch (variant) {
    case ReverbVariant::Reverb:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Reverb"),
                QObject::tr("Room reverb with high and low pass filters and freeze"));
        addDryWet(pManifest);
        addKnob(pManifest, "first", QObject::tr("HP"), QObject::tr("High pass of the reverb, open fully left"), 0, 0, 1);
        addKnob(pManifest, "second", QObject::tr("LP"), QObject::tr("Low pass of the reverb, open fully right"), 0, 1, 1);
        linkRight(addKnob(pManifest, "size", QObject::tr("Size"), QObject::tr("Size of the room, from a small room to a hall"), 0, 0.5, 1));
        addButton(pManifest, "freeze", QObject::tr("Frz"), QObject::tr("Freeze: holds the reverb tail and closes the input"));
        break;
    case ReverbVariant::ReverbT3:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Reverb T3"),
                QObject::tr("Reverb of Traktor 3 with low and high pass filters and freeze"));
        addDryWet(pManifest);
        addKnob(pManifest, "first", QObject::tr("LP"), QObject::tr("Low pass of the reverb, open fully left"), 0, 0, 1);
        addKnob(pManifest, "second", QObject::tr("HP"), QObject::tr("High pass of the reverb, open fully right"), 0, 1, 1);
        linkRight(addKnob(pManifest, "size", QObject::tr("Size"), QObject::tr("Size of the room"), 0, 0.5, 1));
        addButton(pManifest, "freeze", QObject::tr("Frz"), QObject::tr("Freeze"));
        break;
    case ReverbVariant::Iceverb:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Iceverb"),
                QObject::tr("Reverb through a self oscillating filter: metallic, icy tails"));
        addDryWet(pManifest);
        addKnob(pManifest, "first", QObject::tr("Icing"), QObject::tr("Resonance of the filter, it rings and oscillates fully right"), 0, 0.5, 1);
        addKnob(pManifest, "second", QObject::tr("Color"), QObject::tr("Frequency of the filter"), 0, 0.5, 1);
        linkRight(addKnob(pManifest, "size", QObject::tr("Size"), QObject::tr("Size of the room"), 0, 0.5, 1));
        addButton(pManifest, "freeze", QObject::tr("Frz"), QObject::tr("Freeze"));
        break;
    }
    return pManifest;
}

void ReverbBase::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pDryWet = parameters.value(QStringLiteral("dw"));
    m_pFirst = parameters.value(QStringLiteral("first"));
    m_pSecond = parameters.value(QStringLiteral("second"));
    m_pSize = parameters.value(QStringLiteral("size"));
    m_pFreeze = parameters.value(QStringLiteral("freeze"));
}

void ReverbBase::processChannel(ReverbState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Q_UNUSED(groupFeatures);
    const double sampleRate = engineParameters.sampleRate();
    const int frames = static_cast<int>(engineParameters.framesPerBuffer());
    // Switched on again while its tail still fades out: it goes on
    const bool resumed = enableState == EffectEnableState::Enabling && pState->tail;
    const bool tailing = enableState == EffectEnableState::Disabling ||
            enableState == EffectEnableState::Disabled;
    if (enableState == EffectEnableState::Enabling) {
        pState->tail = false;
    }
    if ((enableState == EffectEnableState::Enabling && !resumed) || !pState->started) {
        pState->tank[0].clear();
        pState->tank[1].clear();
        pState->preDelay.clear();
        for (int side = 0; side < 2; ++side) {
            pState->highPass[side].reset();
            pState->lowPass[side].reset();
            pState->ice[side].reset();
        }
        pState->dryWet = -1.0f;
        pState->started = true;
    }

    const double size = knob(m_pSize, 0.5);
    // The tail of a frozen reverb fades out too
    const bool freeze = button(m_pFreeze) && !tailing;
    const double first = knob(m_pFirst, 0.0);
    const double second = knob(m_pSecond, 1.0);
    // A small room has a short decay and dull walls, a hall a long, bright one
    const float feedbackTarget = freeze ? 1.0f : static_cast<float>(0.70 + 0.26 * size);
    const float damping = freeze ? 0.0f : static_cast<float>(0.45 - 0.3 * size);
    const float inputTarget = freeze ? 0.0f : kInputGain;
    const double preDelayFrames = (0.004 + 0.04 * size) * sampleRate;

    double highPass = 0.0;
    double lowPass = 0.0;
    bool ice = false;
    switch (m_variant) {
    case ReverbVariant::Reverb:
        highPass = first > 0.01 ? expMap(first, 20.0, 4000.0) : 0.0;
        lowPass = second < 0.99 ? expMap(second, 250.0, 20000.0) : 0.0;
        break;
    case ReverbVariant::ReverbT3:
        lowPass = first > 0.01 ? expMap(1.0 - first, 250.0, 20000.0) : 0.0;
        highPass = second < 0.99 ? expMap(1.0 - second, 20.0, 4000.0) : 0.0;
        break;
    case ReverbVariant::Iceverb:
        ice = true;
        break;
    }
    const double icing = std::clamp(first, 0.0, 1.0);
    for (int side = 0; side < 2; ++side) {
        if (highPass > 0.0) {
            pState->highPass[side].set(highPass, 0.15, sampleRate);
        }
        if (lowPass > 0.0) {
            pState->lowPass[side].set(lowPass, 0.15, sampleRate);
        }
        if (ice) {
            pState->ice[side].set(expMap(second, 150.0, 7000.0), 0.55 + 0.445 * icing, sampleRate);
        }
    }
    const float iceGain = ice ? pState->ice[0].k * static_cast<float>(1.0 + 2.5 * icing) : 1.0f;

    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        const float gain = pState->inputGain.next(inputTarget);
        const float feedback = pState->feedback.next(feedbackTarget);
        pState->preDelay.write(pInput[i], pInput[i + 1]);
        float left;
        float right;
        pState->preDelay.read(preDelayFrames, &left, &right);
        const float input = (left + right) * gain * tailInputGain(enableState, frame, frames);
        float wet[2] = {
                pState->tank[0].process(input, feedback, damping) * kWetGain,
                pState->tank[1].process(input, feedback, damping) * kWetGain,
        };
        for (int side = 0; side < 2; ++side) {
            if (highPass > 0.0) {
                wet[side] = pState->highPass[side].high(wet[side]);
            }
            if (lowPass > 0.0) {
                wet[side] = pState->lowPass[side].low(wet[side]);
            }
            if (ice) {
                wet[side] = softClip(pState->ice[side].band(wet[side]) * iceGain);
            }
        }
        pOutput[i] = softLimit(wet[0]);
        pOutput[i + 1] = softLimit(wet[1]);
        if (std::fabs(pOutput[i]) > kTailSilence || std::fabs(pOutput[i + 1]) > kTailSilence) {
            pState->quietFrames = 0;
        } else {
            ++pState->quietFrames;
        }
    }

    const int samples = static_cast<int>(engineParameters.samplesPerBuffer());
    if (tailing) {
        // Echo out: the reverb keeps sounding over the dry signal until its
        // tail has faded
        mixTail(pInput, pOutput, samples, knob(m_pDryWet, 0.5),
                enableState == EffectEnableState::Disabling);
        if (enableState == EffectEnableState::Disabling) {
            pState->tail = true;
            pState->tailFrames = 0;
        }
        pState->tailFrames += frames;
        if (pState->quietFrames > 0.25 * sampleRate ||
                pState->tailFrames > 30.0 * sampleRate) {
            pState->tail = false;
            pState->started = false;
        }
        pState->dryWet = -1.0f;
        return;
    }
    mixDryWet(pInput,
            pOutput,
            samples,
            &pState->dryWet,
            knob(m_pDryWet, 0.5),
            true);
    if (!resumed) {
        rampFromDry(pInput, pOutput, samples, enableState);
    }
}

} // namespace djpro

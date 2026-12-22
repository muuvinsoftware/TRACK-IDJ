#include "effects/backends/builtin/djpro/djpromisc.h"

namespace djpro {

namespace {

// Gate periods in beats: Off, 1/4, 1/8, 1/16, 1/32 notes
constexpr double kGaterRates[] = {0.0, 1.0, 0.5, 0.25, 0.125};
// Time Gater: faster as the knob turns
constexpr double kTimeGaterRates[] = {1.0, 0.5, 0.25, 0.125, 0.0625};
// The 3/16 stutter of STT
constexpr double kStutterBeats = 0.75;

const char* idFor(MiscVariant variant) {
    switch (variant) {
    case MiscVariant::Gater:
        return "gater";
    case MiscVariant::TimeGater:
        return "time_gater";
    case MiscVariant::RingModulator:
        return "ring_modulator";
    case MiscVariant::DigitalLoFi:
        return "digital_lofi";
    case MiscVariant::MulhollandDrive:
        return "mulholland_drive";
    case MiscVariant::Noise:
        return "noise";
    }
    return "gater";
}

/// Gate envelope over one period (phase 0..1): a hard gate open for the
/// first half, morphing into a hit that decays
float gateShape(double phase, double shape) {
    const double hard = phase < 0.5 ? 1.0 : 0.0;
    const double decay = std::exp(-phase * 10.0);
    return static_cast<float>(hard + shape * (decay - hard));
}

} // namespace

QString GaterEffect::getId() {
    return effectId(idFor(MiscVariant::Gater));
}
QString TimeGaterEffect::getId() {
    return effectId(idFor(MiscVariant::TimeGater));
}
QString RingModulatorEffect::getId() {
    return effectId(idFor(MiscVariant::RingModulator));
}
QString DigitalLoFiEffect::getId() {
    return effectId(idFor(MiscVariant::DigitalLoFi));
}
QString MulhollandDriveEffect::getId() {
    return effectId(idFor(MiscVariant::MulhollandDrive));
}
QString NoiseEffect::getId() {
    return effectId(idFor(MiscVariant::Noise));
}

MiscState::MiscState(const mixxx::EngineParameters& engineParameters)
        : EffectState(engineParameters) {
    feedbackLine.allocate(static_cast<int>(0.01 * engineParameters.sampleRate()) + 8);
}

// static
EffectManifestPointer MiscBase::manifest(MiscVariant variant) {
    EffectManifestPointer pManifest;
    switch (variant) {
    case MiscVariant::Gater:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Gater"),
                QObject::tr("Tempo synced volume gate with noise and stutter"));
        // LEVEL/DEPTH sets the speed: Off fully left, then 1/4 .. 1/32
        addDryWet(pManifest, 1.0, false);
        addKnob(pManifest, "noise", QObject::tr("Noise"), QObject::tr("White noise through the gate"), 0, 0, 1);
        addKnob(pManifest, "shape", QObject::tr("Shape"), QObject::tr("Hard gate left, short decaying hits right"), 0, 0, 1);
        addKnob(pManifest, "rate", QObject::tr("Rate"), QObject::tr("Gate rate: Off, 1/4, 1/8, 1/16, 1/32"), 0, 0.5, 1, true);
        addButton(pManifest, "mute", QObject::tr("Mte"), QObject::tr("Mutes the music: only the gated noise"));
        addButton(pManifest, "stutter", QObject::tr("Stt"), QObject::tr("3/16 stutter rhythm"));
        break;
    case MiscVariant::TimeGater:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Time Gater"),
                QObject::tr("One knob gate: faster and deeper as it turns"));
        addKnob(pManifest, "amount", QObject::tr("Amount"), QObject::tr("Off fully left, then from 1/4 to 1/64 notes"), 0, 0.5, 1, true);
        addKnob(pManifest, "shape", QObject::tr("Shape"), QObject::tr("Hard gate left, decaying hits right"), 0, 0.3, 1);
        break;
    case MiscVariant::RingModulator:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Ring Modulator"),
                QObject::tr("Amplitude and ring modulation: metallic, robotic tones"));
        addDryWet(pManifest, 1.0);
        addKnob(pManifest, "modulation", QObject::tr("AM-RM"), QObject::tr("Amplitude modulation left, ring modulation right"), 0, 1, 1);
        addKnob(pManifest, "raw", QObject::tr("Raw"), QObject::tr("Carrier: sine left, filtered square right"), 0, 0, 1);
        linkRight(addKnob(pManifest, "pitch", QObject::tr("Pitch"), QObject::tr("Carrier frequency, 100 .. 8371 Hz"), 0, 0.4, 1));
        break;
    case MiscVariant::DigitalLoFi:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Digital LoFi"),
                QObject::tr("Bit and sample rate reduction"));
        addDryWet(pManifest, 1.0);
        linkRight(addKnob(pManifest, "bits", QObject::tr("Bit"), QObject::tr("Bit depth, lower to the right"), 0, 0.5, 1));
        addKnob(pManifest, "smooth", QObject::tr("Smth"), QObject::tr("Smooths the harsh edges"), 0, 0, 1);
        linkRight(addKnob(pManifest, "srate", QObject::tr("Srte"), QObject::tr("Sample rate, down to 100 Hz to the right"), 0, 0.5, 1));
        addButton(pManifest, "spread", QObject::tr("Sprd"), QObject::tr("Different sample rates left and right"));
        break;
    case MiscVariant::MulhollandDrive:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Mulholland Drive"),
                QObject::tr("Overdrive with a feedback loop that self oscillates"));
        addDryWet(pManifest, 1.0);
        addKnob(pManifest, "tone", QObject::tr("Tone"), QObject::tr("Dark left, bright right"), 0, 0.6, 1);
        addKnob(pManifest, "feedback", QObject::tr("Feedb"), QObject::tr("Feedback, self oscillation near the maximum"), 0, 0, 1);
        linkRight(addKnob(pManifest, "drive", QObject::tr("Drive"), QObject::tr("Gain of the two drive stages"), 0, 0.5, 1));
        addButton(pManifest, "negative", QObject::tr("FB-"), QObject::tr("Negative feedback"));
        break;
    case MiscVariant::Noise:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Noise"),
                QObject::tr("Filtered white noise for build ups"));
        addKnob(pManifest, "amount", QObject::tr("Amount"), QObject::tr("Level and brightness of the noise"), 0, 0.5, 1, true);
        addKnob(pManifest, "color", QObject::tr("Color"), QObject::tr("Low pass left, high pass right"), 0, 0.5, 1);
        break;
    }
    return pManifest;
}

void MiscBase::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pDryWet = parameters.value(QStringLiteral("dw"));
    m_pAmount = parameters.value(QStringLiteral("amount"));
    m_pNoise = parameters.value(QStringLiteral("noise"));
    m_pShape = parameters.value(QStringLiteral("shape"));
    m_pRate = parameters.value(QStringLiteral("rate"));
    m_pMute = parameters.value(QStringLiteral("mute"));
    m_pStutter = parameters.value(QStringLiteral("stutter"));
    m_pModulation = parameters.value(QStringLiteral("modulation"));
    m_pRaw = parameters.value(QStringLiteral("raw"));
    m_pPitch = parameters.value(QStringLiteral("pitch"));
    m_pBits = parameters.value(QStringLiteral("bits"));
    m_pSmooth = parameters.value(QStringLiteral("smooth"));
    m_pSampleRate = parameters.value(QStringLiteral("srate"));
    m_pSpread = parameters.value(QStringLiteral("spread"));
    m_pTone = parameters.value(QStringLiteral("tone"));
    m_pFeedback = parameters.value(QStringLiteral("feedback"));
    m_pDrive = parameters.value(QStringLiteral("drive"));
    m_pNegative = parameters.value(QStringLiteral("negative"));
    m_pColor = parameters.value(QStringLiteral("color"));
}

void MiscBase::processChannel(MiscState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    const double sampleRate = engineParameters.sampleRate();
    const int frames = static_cast<int>(engineParameters.framesPerBuffer());
    if (enableState == EffectEnableState::Enabling || !pState->started) {
        pState->clock.reset();
        pState->gate.set(400.0, sampleRate);
        pState->gate.z = 1.0f;
        for (int side = 0; side < 2; ++side) {
            pState->filter[side].reset();
            pState->smooth[side].reset();
            pState->holdPhase[side] = 1.0;
            pState->held[side] = 0.0f;
        }
        pState->feedbackLine.clear();
        pState->first.setTime(0.01, sampleRate);
        pState->first.value = -1.0f;
        pState->carrierPhase = 0.0;
        pState->dryWet = -1.0f;
        pState->started = true;
    }
    pState->clock.begin(groupFeatures, frames, sampleRate);

    switch (m_variant) {
    case MiscVariant::Gater:
    case MiscVariant::TimeGater:
        processGater(pState, pInput, pOutput, frames, sampleRate);
        break;
    case MiscVariant::RingModulator:
        processRingModulator(pState, pInput, pOutput, frames, sampleRate);
        break;
    case MiscVariant::DigitalLoFi:
        processDigitalLoFi(pState, pInput, pOutput, frames, sampleRate);
        break;
    case MiscVariant::MulhollandDrive:
        processMulhollandDrive(pState, pInput, pOutput, frames, sampleRate);
        break;
    case MiscVariant::Noise:
        processNoise(pState, pInput, pOutput, frames, sampleRate);
        break;
    }
    pState->clock.end(frames);

    if (m_pDryWet) {
        mixDryWet(pInput,
                pOutput,
                static_cast<int>(engineParameters.samplesPerBuffer()),
                &pState->dryWet,
                knob(m_pDryWet, 1.0),
                false);
    }
    rampFromDry(pInput,
            pOutput,
            static_cast<int>(engineParameters.samplesPerBuffer()),
            enableState);
    if (enableState == EffectEnableState::Disabling) {
        pState->started = false;
    }
}

void MiscBase::processGater(MiscState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        int frames,
        double sampleRate) {
    Q_UNUSED(sampleRate);
    double period;
    double shape = knob(m_pShape, 0.0);
    double closedLevel = 0.0;
    float noiseLevel = 0.0f;
    bool mute = false;
    if (m_variant == MiscVariant::TimeGater) {
        const double amount = knob(m_pAmount, 0.5);
        if (amount < 0.02) {
            period = 0.0;
        } else {
            period = pickStep(kTimeGaterRates, (amount - 0.02) / 0.98);
            // The gate closes fully over the first half of the knob
            closedLevel = std::max(0.0, 1.0 - amount * 2.0);
        }
    } else {
        period = button(m_pStutter) ? kStutterBeats : pickStep(kGaterRates, knob(m_pRate, 0.5));
        noiseLevel = static_cast<float>(0.25 * knob(m_pNoise, 0.0));
        mute = button(m_pMute);
    }
    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        float target = 1.0f;
        if (period > 0.0) {
            double phase = pState->clock.at(frame) / period;
            phase -= std::floor(phase);
            target = static_cast<float>(closedLevel + (1.0 - closedLevel) * gateShape(phase, shape));
        }
        const float gain = pState->gate.low(target);
        const float noise = noiseLevel > 0.0f ? pState->noise.next() * noiseLevel : 0.0f;
        const float music = mute ? 0.0f : 1.0f;
        pOutput[i] = (pInput[i] * music + noise) * gain;
        pOutput[i + 1] = (pInput[i + 1] * music + noise) * gain;
    }
}

void MiscBase::processRingModulator(MiscState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        int frames,
        double sampleRate) {
    const double modulation = knob(m_pModulation, 1.0);
    const double raw = knob(m_pRaw, 0.0);
    const double pitch = knob(m_pPitch, 0.4);
    const double drive = 1.0 + raw * 20.0;
    const double driveNorm = 1.0 / std::tanh(drive);
    if (pState->first.value < 0.0f) {
        pState->first.value = static_cast<float>(pitch);
    }
    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        const double frequency = expMap(pState->first.next(static_cast<float>(pitch)), 100.0, 8371.0);
        const double sine = std::sin(kTwoPi * pState->carrierPhase);
        pState->carrierPhase += frequency / sampleRate;
        pState->carrierPhase -= std::floor(pState->carrierPhase);
        // Sine morphing into a soft edged square
        const double carrier = sine + raw * (std::tanh(sine * drive) * driveNorm - sine);
        const float gain = static_cast<float>((1.0 - modulation) * (0.5 + 0.5 * carrier) + modulation * carrier);
        pOutput[i] = pInput[i] * gain;
        pOutput[i + 1] = pInput[i + 1] * gain;
    }
}

void MiscBase::processDigitalLoFi(MiscState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        int frames,
        double sampleRate) {
    const double bits = 16.0 - 14.0 * knob(m_pBits, 0.5);
    const float step = static_cast<float>(2.0 / std::pow(2.0, bits));
    const double holdRate = expMap(1.0 - knob(m_pSampleRate, 0.5), 100.0, sampleRate) / sampleRate;
    const double holdRates[2] = {holdRate, button(m_pSpread) ? holdRate * 0.83 : holdRate};
    const double smooth = knob(m_pSmooth, 0.0);
    for (int side = 0; side < 2; ++side) {
        pState->smooth[side].set(expMap(1.0 - smooth, 400.0, 22000.0), sampleRate);
    }
    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        for (int side = 0; side < 2; ++side) {
            // Sample and hold at the reduced rate, then the bit depth
            pState->holdPhase[side] += holdRates[side];
            if (pState->holdPhase[side] >= 1.0) {
                pState->holdPhase[side] -= std::floor(pState->holdPhase[side]);
                pState->held[side] = std::round(pInput[i + side] / step) * step;
            }
            float y = pState->held[side];
            if (smooth > 0.01) {
                y = pState->smooth[side].low(y);
            }
            pOutput[i + side] = y;
        }
    }
}

void MiscBase::processMulhollandDrive(MiscState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        int frames,
        double sampleRate) {
    const float gain = static_cast<float>(expMap(knob(m_pDrive, 0.5), 1.0, 40.0));
    const float makeUp = 0.75f / (1.0f + 0.15f * std::log(gain));
    float feedback = static_cast<float>(1.05 * knob(m_pFeedback, 0.0));
    if (button(m_pNegative)) {
        feedback = -feedback;
    }
    const double tone = knob(m_pTone, 0.6);
    for (int side = 0; side < 2; ++side) {
        pState->filter[side].set(expMap(tone, 300.0, 9000.0), 0.6, sampleRate);
        pState->smooth[side].set(expMap(tone, 1500.0, 20000.0), sampleRate);
    }
    const double loopFrames = 0.004 * sampleRate;
    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        float back[2];
        pState->feedbackLine.read(loopFrames, &back[0], &back[1]);
        float y[2];
        for (int side = 0; side < 2; ++side) {
            const float x = pInput[i + side] + feedback * pState->filter[side].band(back[side]);
            // Two units: an asymmetric tube like stage, then a symmetric one
            const float first = std::tanh(gain * x + 0.15f) - std::tanh(0.15f);
            y[side] = std::tanh(1.6f * first);
        }
        pState->feedbackLine.write(y[0], y[1]);
        pOutput[i] = pState->smooth[0].low(y[0]) * makeUp;
        pOutput[i + 1] = pState->smooth[1].low(y[1]) * makeUp;
    }
}

void MiscBase::processNoise(MiscState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        int frames,
        double sampleRate) {
    const double amount = knob(m_pAmount, 0.5);
    const double color = knob(m_pColor, 0.5);
    const float level = static_cast<float>(0.3 * std::pow(amount, 1.5));
    const bool highPass = color > 0.5;
    const double cutoff = highPass
            ? expMap((color - 0.5) / 0.5, 20.0, 9000.0)
            : expMap(color / 0.5, 200.0, 20000.0);
    for (int side = 0; side < 2; ++side) {
        pState->filter[side].set(cutoff, 0.3, sampleRate);
        // The knob also opens the noise
        pState->smooth[side].set(expMap(amount, 600.0, 22000.0), sampleRate);
    }
    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        for (int side = 0; side < 2; ++side) {
            float noise = pState->noise.next();
            noise = highPass ? pState->filter[side].high(noise) : pState->filter[side].low(noise);
            noise = pState->smooth[side].low(noise);
            pOutput[i + side] = pInput[i + side] + noise * level;
        }
    }
}

} // namespace djpro

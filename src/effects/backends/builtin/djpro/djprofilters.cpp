#include "effects/backends/builtin/djpro/djprofilters.h"

namespace djpro {

namespace {

// LFO periods in bars: 16 bars .. 1/16 bar in 11 steps
constexpr double kRateBars[] = {16.0, 8.0, 4.0, 2.0, 1.0, 3.0 / 4, 1.0 / 2, 3.0 / 8, 1.0 / 4, 1.0 / 8, 1.0 / 16};

// Formants (F1, F2, F3 in Hz) of a e i o u, and of the German a ä ö ü u
constexpr double kVowels[5][3] = {
        {730, 1090, 2440},
        {530, 1840, 2480},
        {270, 2290, 3010},
        {570, 840, 2410},
        {300, 870, 2240},
};
constexpr double kGermanVowels[5][3] = {
        {730, 1090, 2440},
        {650, 1700, 2500},
        {450, 1500, 2400},
        {280, 1650, 2200},
        {300, 870, 2240},
};
constexpr float kFormantGain[3] = {1.0f, 0.7f, 0.45f};

const char* idFor(FilterVariant variant) {
    switch (variant) {
    case FilterVariant::Filter:
        return "filter";
    case FilterVariant::FilterLfo:
        return "filter_lfo";
    case FilterVariant::FilterPulse:
        return "filter_pulse";
    case FilterVariant::Filter92Lfo:
        return "filter92_lfo";
    case FilterVariant::Filter92Pulse:
        return "filter92_pulse";
    case FilterVariant::Formant:
        return "formant_filter";
    case FilterVariant::Peak:
        return "peak_filter";
    }
    return "filter";
}

} // namespace

QString FilterEffect::getId() {
    return effectId(idFor(FilterVariant::Filter));
}
QString FilterLfoEffect::getId() {
    return effectId(idFor(FilterVariant::FilterLfo));
}
QString FilterPulseEffect::getId() {
    return effectId(idFor(FilterVariant::FilterPulse));
}
QString Filter92LfoEffect::getId() {
    return effectId(idFor(FilterVariant::Filter92Lfo));
}
QString Filter92PulseEffect::getId() {
    return effectId(idFor(FilterVariant::Filter92Pulse));
}
QString FormantFilterEffect::getId() {
    return effectId(idFor(FilterVariant::Formant));
}
QString PeakFilterEffect::getId() {
    return effectId(idFor(FilterVariant::Peak));
}

FilterState::FilterState(const mixxx::EngineParameters& engineParameters)
        : EffectState(engineParameters) {
}

// static
EffectManifestPointer FilterBase::manifest(FilterVariant variant) {
    EffectManifestPointer pManifest;
    switch (variant) {
    case FilterVariant::Filter: {
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Filter"),
                QObject::tr("Ladder low and high pass filter (24 dB) with resonance"));
        addKnob(pManifest, "dw", QObject::tr("D/W"), QObject::tr("Dry/wet mix of the effect"), 0, 1, 1);
        addKnob(pManifest, "hp", QObject::tr("HP"), QObject::tr("High pass, open fully left"), 0, 0, 1);
        EffectManifestParameterPointer pLowPass = addKnob(pManifest, "lp", QObject::tr("LP"), QObject::tr("Low pass, open fully right (bipolar with DJM)"), 0, 1, 1);
        linkInverted(pLowPass);
        addKnob(pManifest, "res", QObject::tr("Res"), QObject::tr("Resonance"), 0, 0.3, 1);
        addButton(pManifest, "brj", QObject::tr("BRJ"), QObject::tr("Band reject: removes the band between HP and LP"));
        addButton(pManifest, "djm", QObject::tr("DJM"), QObject::tr("The LP knob becomes a bipolar mixer filter: low pass left, high pass right"));
        break;
    }
    case FilterVariant::FilterLfo:
    case FilterVariant::Filter92Lfo: {
        const bool xone = variant == FilterVariant::Filter92Lfo;
        pManifest = makeManifest(effectId(idFor(variant)),
                xone ? QObject::tr("Filter:92 LFO") : QObject::tr("Filter LFO"),
                xone ? QObject::tr("Xone:92 style filter swept by a tempo synced LFO")
                     : QObject::tr("Ladder filter swept by a tempo synced LFO"));
        addKnob(pManifest, "range", QObject::tr("D/Rng"), QObject::tr("Depth of the sweep, dry fully left"), 0, 0.5, 1, true);
        addKnob(pManifest, "shape", QObject::tr("Shape"), QObject::tr("LFO shape: triangle left, saw right"), 0, 0, 1);
        addKnob(pManifest, "res", QObject::tr("Res"), QObject::tr("Resonance"), 0, 0.5, 1);
        addKnob(pManifest, "rate", QObject::tr("Rate"), QObject::tr("LFO period: 16 bars .. 1/16 bar"), 0, 0.6, 1);
        addButton(pManifest, "reset", QObject::tr("Rst"), QObject::tr("Restarts the LFO"));
        addButton(pManifest, "free", QObject::tr("Fr.R"), QObject::tr("Free rate, not synced"));
        addButton(pManifest, "hpmode", QObject::tr("HP"), QObject::tr("High pass instead of low pass"));
        break;
    }
    case FilterVariant::FilterPulse:
    case FilterVariant::Filter92Pulse: {
        const bool xone = variant == FilterVariant::Filter92Pulse;
        pManifest = makeManifest(effectId(idFor(variant)),
                xone ? QObject::tr("Filter:92 Pulse") : QObject::tr("Filter Pulse"),
                QObject::tr("Filter opened or closed by the peaks of the music"));
        addDryWet(pManifest, 1.0);
        addKnob(pManifest, "soften", QObject::tr("Soften"), QObject::tr("Length of the filter movement after each peak"), 0, 0.4, 1);
        addKnob(pManifest, "res", QObject::tr("Res"), QObject::tr("Resonance"), 0, 0.5, 1);
        addKnob(pManifest, "amount", QObject::tr("Amt"), QObject::tr("Right: the peaks open the closed filter; left: the peaks close it"), 0, 0.85, 1);
        addButton(pManifest, "sens", QObject::tr("P.Sn"), QObject::tr("Pulse sensitivity: reacts to softer peaks"));
        addButton(pManifest, "band", QObject::tr("P.Md"), QObject::tr("Pulse mode: band pass instead of low pass"));
        break;
    }
    case FilterVariant::Formant:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Formant Filter"),
                QObject::tr("Vowel filter: makes the music talk (a e i o u)"));
        // LEVEL/DEPTH makes it talk
        addDryWet(pManifest, 1.0, false);
        addKnob(pManifest, "sharp", QObject::tr("Sharp"), QObject::tr("Resonance of the formants"), 0, 0.5, 1);
        addKnob(pManifest, "talk", QObject::tr("Talk"), QObject::tr("The vowel: a, e, i, o, u from left to right"), 0, 0, 1, true);
        addButton(pManifest, "german", QObject::tr("Typ"), QObject::tr("German vowels: a, ä, ö, ü, u"));
        break;
    case FilterVariant::Peak:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Peak Filter"),
                QObject::tr("A band boosted up to four times into a 0 dB limiter, or cut"));
        addDryWet(pManifest, 1.0);
        linkRight(addKnob(pManifest, "pump", QObject::tr("Pump"), QObject::tr("Boost of the band, the limiter pumps"), 0, 0.5, 1));
        addKnob(pManifest, "edge", QObject::tr("Edge"), QObject::tr("Narrowness of the band"), 0, 0.5, 1);
        addKnob(pManifest, "freq", QObject::tr("Freq"), QObject::tr("Frequency of the band"), 0, 0.5, 1);
        addButton(pManifest, "kill", QObject::tr("Kill"), QObject::tr("Notch: removes the band instead of boosting it"));
        break;
    }
    return pManifest;
}

void FilterBase::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pDryWet = parameters.value(QStringLiteral("dw"));
    m_pHighPass = parameters.value(QStringLiteral("hp"));
    m_pLowPass = parameters.value(QStringLiteral("lp"));
    m_pResonance = parameters.value(QStringLiteral("res"));
    m_pBandReject = parameters.value(QStringLiteral("brj"));
    m_pDjm = parameters.value(QStringLiteral("djm"));
    m_pRange = parameters.value(QStringLiteral("range"));
    m_pShape = parameters.value(QStringLiteral("shape"));
    m_pRate = parameters.value(QStringLiteral("rate"));
    m_pReset = parameters.value(QStringLiteral("reset"));
    m_pFreeRate = parameters.value(QStringLiteral("free"));
    m_pHighPassMode = parameters.value(QStringLiteral("hpmode"));
    m_pSoften = parameters.value(QStringLiteral("soften"));
    m_pAmount = parameters.value(QStringLiteral("amount"));
    m_pSensitive = parameters.value(QStringLiteral("sens"));
    m_pBandMode = parameters.value(QStringLiteral("band"));
    m_pSharp = parameters.value(QStringLiteral("sharp"));
    m_pTalk = parameters.value(QStringLiteral("talk"));
    m_pGerman = parameters.value(QStringLiteral("german"));
    m_pPump = parameters.value(QStringLiteral("pump"));
    m_pEdge = parameters.value(QStringLiteral("edge"));
    m_pFrequency = parameters.value(QStringLiteral("freq"));
    m_pKill = parameters.value(QStringLiteral("kill"));
}

void FilterBase::processChannel(FilterState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    const double sampleRate = engineParameters.sampleRate();
    const int frames = static_cast<int>(engineParameters.framesPerBuffer());
    if (enableState == EffectEnableState::Enabling || !pState->started) {
        for (int side = 0; side < 2; ++side) {
            pState->lowPass[side].reset();
            pState->highPass[side].reset();
            pState->svf[side].reset();
            for (Svf& band : pState->formant[side]) {
                band.reset();
            }
        }
        pState->first.setTime(0.005, sampleRate);
        pState->second.setTime(0.005, sampleRate);
        pState->third.setTime(0.02, sampleRate);
        // Start where the knobs are, not with a sweep from zero
        pState->first.value = -1.0f;
        pState->lfo.reset(0.0);
        pState->peak.sweep = 0.0f;
        pState->limiterGain = 1.0f;
        pState->dryWet = -1.0f;
        pState->started = true;
    }

    switch (m_variant) {
    case FilterVariant::Filter:
        processFilter(pState, pInput, pOutput, frames, sampleRate);
        break;
    case FilterVariant::FilterLfo:
    case FilterVariant::FilterPulse:
    case FilterVariant::Filter92Lfo:
    case FilterVariant::Filter92Pulse:
        processSweep(pState, pInput, pOutput, frames, sampleRate, groupFeatures);
        break;
    case FilterVariant::Formant:
        processFormant(pState, pInput, pOutput, frames, sampleRate);
        break;
    case FilterVariant::Peak:
        processPeak(pState, pInput, pOutput, frames, sampleRate);
        break;
    }

    // The LFO filters have no D/W: D/RNG fully left is dry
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

void FilterBase::processFilter(FilterState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        int frames,
        double sampleRate) {
    const double resonance = knob(m_pResonance, 0.3) * 0.95;
    const bool bandReject = button(m_pBandReject);
    double lowPassPosition = knob(m_pLowPass, 1.0);
    double highPassPosition = knob(m_pHighPass, 0.0);
    if (button(m_pDjm)) {
        // Mixer filter: low pass left of the middle, high pass right of it
        const double position = lowPassPosition;
        lowPassPosition = std::clamp(position / 0.48, 0.0, 1.0);
        highPassPosition = std::clamp((position - 0.52) / 0.48, 0.0, 1.0);
    }
    if (pState->first.value < 0.0f) {
        pState->first.value = static_cast<float>(lowPassPosition);
        pState->second.value = static_cast<float>(highPassPosition);
    }
    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        const double lowPassCutoff = expMap(pState->first.next(static_cast<float>(lowPassPosition)), 60.0, 21000.0);
        const double highPassCutoff = expMap(pState->second.next(static_cast<float>(highPassPosition)), 12.0, 8000.0);
        for (int side = 0; side < 2; ++side) {
            pState->lowPass[side].set(lowPassCutoff, resonance, sampleRate);
            pState->highPass[side].set(highPassCutoff, resonance, sampleRate);
            const float x = pInput[i + side];
            const float band = pState->highPass[side].highPass(pState->lowPass[side].lowPass(x));
            pOutput[i + side] = bandReject ? x - band : band;
        }
    }
}

void FilterBase::processSweep(FilterState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        int frames,
        double sampleRate,
        const GroupFeatureState& groupFeatures) {
    const bool xone = m_variant == FilterVariant::Filter92Lfo ||
            m_variant == FilterVariant::Filter92Pulse;
    const bool pulse = m_variant == FilterVariant::FilterPulse ||
            m_variant == FilterVariant::Filter92Pulse;
    const double resonance = knob(m_pResonance, 0.5);
    const bool resetPressed = button(m_pReset);
    if (resetPressed && !pState->resetWasPressed) {
        pState->lfo.reset(0.0);
    }
    pState->resetWasPressed = resetPressed;

    double cyclesPerFrame = 0.0;
    if (!pulse) {
        if (button(m_pFreeRate)) {
            cyclesPerFrame = 1.0 / (expMap(1.0 - knob(m_pRate, 0.6), 1.0 / 30, 30.0) * sampleRate);
        } else {
            const double barFrames = 4.0 * beatSeconds(groupFeatures) * sampleRate;
            cyclesPerFrame = 1.0 / (pickStep(kRateBars, knob(m_pRate, 0.6)) * barFrames);
        }
    } else {
        pState->peak.set(expMap(knob(m_pSoften, 0.4), 0.05, 1.5), sampleRate);
    }
    const double range = knob(m_pRange, 0.5);
    const double shape = knob(m_pShape, 0.0);
    const double amount = 2.0 * knob(m_pAmount, 0.85) - 1.0;
    const float threshold = button(m_pSensitive) ? 1.3f : 1.8f;
    const bool highPassMode = !pulse && button(m_pHighPassMode);
    const bool bandMode = pulse && button(m_pBandMode);

    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        // Openness of the filter, 0 (closed) .. 1 (open)
        double open;
        if (pulse) {
            const double sweep = pState->peak.process(0.5f * (pInput[i] + pInput[i + 1]), threshold);
            open = amount >= 0.0 ? (1.0 - amount) + amount * sweep : 1.0 + amount * sweep;
        } else {
            open = 1.0 - range * Lfo::shaped(pState->lfo.phase, shape);
            pState->lfo.advance(cyclesPerFrame);
        }
        if (pState->first.value < 0.0f) {
            pState->first.value = static_cast<float>(open);
        }
        open = pState->first.next(static_cast<float>(open));
        const double cutoff = highPassMode
                ? expMap(1.0 - open, 12.0, 9000.0)
                : expMap(open, 70.0, 21000.0);
        for (int side = 0; side < 2; ++side) {
            const float x = pInput[i + side];
            float y;
            if (xone) {
                // 2 pole state variable filter, driven like the mixer
                pState->svf[side].set(cutoff, 0.15 + 0.8 * resonance, sampleRate);
                float low, band, high;
                pState->svf[side].process(softClip(x * 1.1f) / 1.1f, &low, &band, &high);
                y = highPassMode ? high : (bandMode ? band * pState->svf[side].k * 1.5f : low);
            } else if (bandMode) {
                pState->lowPass[side].set(cutoff * 1.4, resonance * 0.9, sampleRate);
                pState->highPass[side].set(cutoff / 1.4, resonance * 0.9, sampleRate);
                y = pState->highPass[side].highPass(pState->lowPass[side].lowPass(x)) * 1.5f;
            } else if (highPassMode) {
                pState->highPass[side].set(cutoff, resonance * 0.95, sampleRate);
                y = pState->highPass[side].highPass(x);
            } else {
                pState->lowPass[side].set(cutoff, resonance * 0.95, sampleRate);
                y = pState->lowPass[side].lowPass(x);
            }
            pOutput[i + side] = y;
        }
    }
}

void FilterBase::processFormant(FilterState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        int frames,
        double sampleRate) {
    const auto& vowels = button(m_pGerman) ? kGermanVowels : kVowels;
    const double resonance = 0.55 + 0.42 * knob(m_pSharp, 0.5);
    const double talk = knob(m_pTalk, 0.0);
    if (pState->first.value < 0.0f) {
        pState->third.value = static_cast<float>(talk);
        pState->first.value = 0.0f;
    }
    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        const double position = pState->third.next(static_cast<float>(talk)) * 4.0;
        const int from = std::clamp(static_cast<int>(position), 0, 3);
        const double fraction = std::clamp(position - from, 0.0, 1.0);
        float y[2] = {0.0f, 0.0f};
        for (int formant = 0; formant < 3; ++formant) {
            // Glide between the vowels on a log scale
            const double frequency = vowels[from][formant] *
                    std::pow(vowels[from + 1][formant] / vowels[from][formant], fraction);
            for (int side = 0; side < 2; ++side) {
                Svf& band = pState->formant[side][formant];
                band.set(frequency, resonance, sampleRate);
                y[side] += band.band(pInput[i + side]) * band.k * kFormantGain[formant];
            }
        }
        pOutput[i] = y[0] * 1.6f;
        pOutput[i + 1] = y[1] * 1.6f;
    }
}

void FilterBase::processPeak(FilterState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        int frames,
        double sampleRate) {
    const float boost = static_cast<float>(3.0 * knob(m_pPump, 0.5));
    const double resonance = 0.3 + 0.65 * knob(m_pEdge, 0.5);
    const double frequency = knob(m_pFrequency, 0.5);
    const bool kill = button(m_pKill);
    const float release = static_cast<float>(1.0 - std::exp(-1.0 / (0.08 * sampleRate)));
    if (pState->first.value < 0.0f) {
        pState->first.value = static_cast<float>(frequency);
    }
    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        const double cutoff = expMap(pState->first.next(static_cast<float>(frequency)), 50.0, 12000.0);
        float y[2];
        for (int side = 0; side < 2; ++side) {
            Svf& filter = pState->svf[side];
            filter.set(cutoff, resonance, sampleRate);
            const float x = pInput[i + side];
            // Band output normalized to unity gain at its peak
            const float band = filter.band(x) * filter.k;
            y[side] = kill ? x - band : x + boost * band;
        }
        // Brickwall at 0 dB: instant attack, 80 ms release (the pumping)
        const float peak = std::max(std::fabs(y[0]), std::fabs(y[1]));
        if (peak * pState->limiterGain > 1.0f) {
            pState->limiterGain = 1.0f / peak;
        } else {
            pState->limiterGain += release * (1.0f - pState->limiterGain);
        }
        pOutput[i] = y[0] * pState->limiterGain;
        pOutput[i + 1] = y[1] * pState->limiterGain;
    }
}

} // namespace djpro

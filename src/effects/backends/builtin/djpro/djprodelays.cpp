#include "effects/backends/builtin/djpro/djprodelays.h"

#include "engine/effects/engineeffectparameter.h"
#include "util/sample.h"

namespace djpro {

namespace {

// Delay rates in bars (Traktor: 1/32 .. 4/4 in 7 steps)
constexpr double kRateBars[] = {1.0 / 32, 1.0 / 16, 1.0 / 8, 3.0 / 16, 1.0 / 4, 1.0 / 2, 1.0};
// Ramp durations in bars
constexpr double kDurationBars[] = {1.0 / 4, 2.0 / 4, 1.0, 2.0, 4.0, 8.0, 16.0};
// Longest delay: one bar at 40 BPM, plus the tape slow down
constexpr double kMaxDelaySeconds = 8.0;
// Crossfade between two delay times (no glitch when the rate changes)
constexpr int kCrossfadeFrames = 2048;

const char* idFor(DelayVariant variant) {
    switch (variant) {
    case DelayVariant::Delay:
        return "delay";
    case DelayVariant::DelayT3:
        return "delay_t3";
    case DelayVariant::TapeDelay:
        return "tape_delay";
    case DelayVariant::RampDelay:
        return "ramp_delay";
    }
    return "delay";
}

} // namespace

QString DelayEffect::getId() {
    return effectId(idFor(DelayVariant::Delay));
}
QString DelayT3Effect::getId() {
    return effectId(idFor(DelayVariant::DelayT3));
}
QString TapeDelayEffect::getId() {
    return effectId(idFor(DelayVariant::TapeDelay));
}
QString RampDelayEffect::getId() {
    return effectId(idFor(DelayVariant::RampDelay));
}

DelayState::DelayState(const mixxx::EngineParameters& engineParameters)
        : EffectState(engineParameters) {
    line.allocate(static_cast<int>(kMaxDelaySeconds * engineParameters.sampleRate()));
}

// static
EffectManifestPointer DelayBase::manifest(DelayVariant variant) {
    EffectManifestPointer pManifest;
    switch (variant) {
    case DelayVariant::Delay:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Delay"),
                QObject::tr("Tempo synced delay with freeze, following the beat grid"));
        addDryWet(pManifest);
        addKnob(pManifest, "filter", QObject::tr("Filter"), QObject::tr("Open fully left; to the right it cuts the lows and the highs progressively"), 0, 0, 1);
        linkRight(addKnob(pManifest, "feedback", QObject::tr("Feedb"), QObject::tr("Feedback, from low to strong"), 0, 0.5, 1));
        addKnob(pManifest, "rate", QObject::tr("Rate"), QObject::tr("Delay time: 1/32, 1/16, 1/8, 3/16, 1/4, 1/2, 4/4 bar"), 0, 0.6, 1);
        addButton(pManifest, "freeze", QObject::tr("Frz"), QObject::tr("Freeze: closes the input and sets the feedback to the maximum"));
        addButton(pManifest, "switch", QObject::tr("Sprd"), QObject::tr("Spread: offsets the left and right delay times"));
        break;
    case DelayVariant::DelayT3:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Delay T3"),
                QObject::tr("Delay with a bipolar filter and reversed rate"));
        addDryWet(pManifest);
        addKnob(pManifest, "filter", QObject::tr("Filter"), QObject::tr("Centered open: to the right it cuts the lows, to the left the highs"), 0, 0.5, 1);
        linkRight(addKnob(pManifest, "feedback", QObject::tr("Feedb"), QObject::tr("Feedback"), 0, 0.5, 1));
        addKnob(pManifest, "rate", QObject::tr("Rate"), QObject::tr("Delay time, reversed: 4/4 bar at the minimum, 1/32 at the maximum"), 0, 0.4, 1);
        addButton(pManifest, "freeze", QObject::tr("Frz"), QObject::tr("Freeze"));
        addButton(pManifest, "switch", QObject::tr("Fr.R"), QObject::tr("Free rate: unquantized delay time for continuous changes"));
        break;
    case DelayVariant::TapeDelay:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Tape Delay"),
                QObject::tr("Tempo synced analog tape delay with saturation"));
        addDryWet(pManifest);
        addKnob(pManifest, "filter", QObject::tr("Filt"), QObject::tr("High pass filter, open fully left"), 0, 0, 1);
        linkRight(addKnob(pManifest, "feedback", QObject::tr("Fbk"), QObject::tr("Feedback"), 0, 0.5, 1));
        addKnob(pManifest, "rate", QObject::tr("Speed"), QObject::tr("Tape speed: the delay time (and the pitch while it changes)"), 0, 0.5, 1);
        addButton(pManifest, "freeze", QObject::tr("Frz"), QObject::tr("Freeze: feedback to the maximum, the filter stays active"));
        addButton(pManifest, "switch", QObject::tr("Accl"), QObject::tr("Faster virtual tape acceleration"));
        break;
    case DelayVariant::RampDelay:
        pManifest = makeManifest(effectId(idFor(variant)),
                QObject::tr("Ramp Delay"),
                QObject::tr("Delay that glides from one bar to the rate over the duration"));
        addDryWet(pManifest);
        addKnob(pManifest, "filter", QObject::tr("Filter"), QObject::tr("Bipolar filter, centered open"), 0, 0.5, 1);
        addKnob(pManifest, "duration", QObject::tr("Duration"), QObject::tr("Length of the ramp: 1/4, 2/4, 4/4, 2, 4, 8, 16 bars"), 0, 0.5, 1);
        addKnob(pManifest, "rate", QObject::tr("Rate"), QObject::tr("Delay time at the end of the ramp: 1/32 .. 4/4 bar"), 0, 0.2, 1);
        addButton(pManifest, "freeze", QObject::tr("Frz"), QObject::tr("Freeze"));
        addButton(pManifest, "switch", QObject::tr("FB+"), QObject::tr("Raises the feedback to 90 %"));
        break;
    }
    return pManifest;
}

void DelayBase::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pDryWet = parameters.value(QStringLiteral("dw"));
    m_pFilter = parameters.value(QStringLiteral("filter"));
    m_pFeedback = parameters.value(QStringLiteral("feedback"));
    m_pRate = parameters.value(QStringLiteral("rate"));
    m_pDuration = parameters.value(QStringLiteral("duration"));
    m_pFreeze = parameters.value(QStringLiteral("freeze"));
    m_pSwitch = parameters.value(QStringLiteral("switch"));
}

void DelayBase::processChannel(DelayState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    const double sampleRate = engineParameters.sampleRate();
    const int frames = static_cast<int>(engineParameters.framesPerBuffer());
    const double beatFrames = beatSeconds(groupFeatures) * sampleRate;
    const double barFrames = 4.0 * beatFrames;
    const bool freeze = m_pFreeze && m_pFreeze->toBool();
    const bool switchOn = m_pSwitch && m_pSwitch->toBool();
    const double filter = m_pFilter ? m_pFilter->value() : 0.0;
    const double rateKnob = m_pRate ? m_pRate->value() : 0.5;
    double feedback = m_pFeedback ? m_pFeedback->value() : 0.5;

    // Switched on again while its repeats still fade out: they go on
    const bool resumed = enableState == EffectEnableState::Enabling && pState->tail;
    const bool tailing = enableState == EffectEnableState::Disabling ||
            enableState == EffectEnableState::Disabled;
    if (enableState == EffectEnableState::Enabling) {
        pState->tail = false;
    }
    if ((enableState == EffectEnableState::Enabling && !resumed) || !pState->started) {
        pState->line.clear();
        for (int side = 0; side < 2; ++side) {
            pState->lowCut[side].reset();
            pState->highCut[side].reset();
        }
        pState->rampProgress = 0.0;
        pState->crossfadeLeft = 0;
        pState->delay[0] = pState->delay[1] = 0.0;
        pState->glide[0] = pState->glide[1] = 0.0;
        pState->dryWet = -1.0f;
        pState->started = true;
    }

    // Delay time (frames) of the left side
    double target = 0.0;
    switch (m_variant) {
    case DelayVariant::Delay:
        target = pickStep(kRateBars, rateKnob) * barFrames;
        break;
    case DelayVariant::DelayT3:
        if (switchOn) {
            // Free rate: continuous from 4/4 down to 1/32 bar
            target = expMap(1.0 - rateKnob, 1.0 / 32, 1.0) * barFrames;
        } else {
            target = pickStep(kRateBars, 1.0 - rateKnob) * barFrames;
        }
        break;
    case DelayVariant::TapeDelay:
        // Slow tape (left) is a long delay, fast tape (right) a short one
        target = expMap(1.0 - rateKnob, 1.0 / 32, 1.0) * barFrames;
        break;
    case DelayVariant::RampDelay: {
        const double durationFrames =
                pickStep(kDurationBars, m_pDuration ? m_pDuration->value() : 0.5) * barFrames;
        const double endFrames = pickStep(kRateBars, rateKnob) * barFrames;
        pState->rampProgress = std::min(1.0, pState->rampProgress + frames / std::max(1.0, durationFrames));
        // Exponential glide from one bar to the rate
        target = barFrames * std::pow(endFrames / barFrames, pState->rampProgress);
        if (switchOn) {
            feedback = 0.9;
        }
        break;
    }
    }
    const double maxDelay = pState->line.size() - 4.0;
    target = std::clamp(target, 16.0, maxDelay);
    double targetRight = target;
    if (m_variant == DelayVariant::Delay && switchOn) {
        // Spread: the right side repeats three quarters of the left time
        targetRight = std::clamp(target * 0.75, 16.0, maxDelay);
    }
    if (freeze && !tailing) {
        feedback = 1.0;
    }
    feedback = std::clamp(feedback, 0.0, 1.0);

    // Filter of the repeats
    const bool bipolar = m_variant == DelayVariant::DelayT3 || m_variant == DelayVariant::RampDelay;
    double highPass = 0.0;
    double lowPass = 0.0;
    if (bipolar) {
        if (filter < 0.48) {
            lowPass = expMap(filter / 0.48, 250.0, 20000.0);
        } else if (filter > 0.52) {
            highPass = expMap((filter - 0.52) / 0.48, 20.0, 5000.0);
        }
    } else if (m_variant == DelayVariant::TapeDelay) {
        if (filter > 0.01) {
            highPass = expMap(filter, 20.0, 4000.0);
        }
        // Tape loses some top end
        lowPass = 9000.0;
    } else if (filter > 0.01) {
        highPass = expMap(filter, 20.0, 2500.0);
        lowPass = expMap(1.0 - filter, 1800.0, 20000.0);
    }
    for (int side = 0; side < 2; ++side) {
        if (highPass > 0.0) {
            pState->highCut[side].set(highPass, 0.1, sampleRate);
        }
        if (lowPass > 0.0) {
            pState->lowCut[side].set(lowPass, 0.1, sampleRate);
        }
    }

    // Time changes: crossfade (Delay, Delay T3 quantized) or glide (tape,
    // ramp, free rate)
    const bool glide = m_variant == DelayVariant::TapeDelay ||
            m_variant == DelayVariant::RampDelay ||
            (m_variant == DelayVariant::DelayT3 && switchOn);
    if (pState->delay[0] <= 0.0) {
        pState->delay[0] = pState->glide[0] = target;
        pState->delay[1] = pState->glide[1] = targetRight;
    }
    if (!glide && pState->crossfadeLeft == 0 &&
            (std::fabs(target - pState->delay[0]) > 1.0 ||
                    std::fabs(targetRight - pState->delay[1]) > 1.0)) {
        pState->nextDelay[0] = target;
        pState->nextDelay[1] = targetRight;
        pState->crossfadeLeft = kCrossfadeFrames;
    }
    // Tape acceleration: the time constant of the speed change
    const double glideSeconds = m_variant == DelayVariant::TapeDelay
            ? (switchOn ? 0.08 : 0.6)
            : 0.05;
    const double glideCoefficient = 1.0 - std::exp(-1.0 / (glideSeconds * sampleRate));
    const double wowRate = 0.6 / sampleRate;

    const CSAMPLE_GAIN inputGain = freeze ? 0.0f : 1.0f;
    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        float wet[2];
        for (int side = 0; side < 2; ++side) {
            float l, r;
            if (glide) {
                const double goal = side == 0 ? target : targetRight;
                pState->glide[side] += glideCoefficient * (goal - pState->glide[side]);
                double time = pState->glide[side];
                if (m_variant == DelayVariant::TapeDelay) {
                    // Wow: a slow tape speed wobble
                    time *= 1.0 + 0.0025 * std::sin(kTwoPi * pState->wowPhase);
                }
                pState->line.read(time, &l, &r);
            } else if (pState->crossfadeLeft > 0) {
                float l2, r2;
                pState->line.read(pState->delay[side], &l, &r);
                pState->line.read(pState->nextDelay[side], &l2, &r2);
                const float mix = 1.0f - static_cast<float>(pState->crossfadeLeft) / kCrossfadeFrames;
                l = l + mix * (l2 - l);
                r = r + mix * (r2 - r);
            } else {
                pState->line.read(pState->delay[side], &l, &r);
            }
            wet[side] = side == 0 ? l : r;
        }
        if (!glide && pState->crossfadeLeft > 0 && --pState->crossfadeLeft == 0) {
            pState->delay[0] = pState->nextDelay[0];
            pState->delay[1] = pState->nextDelay[1];
        }
        pState->wowPhase += wowRate;
        if (pState->wowPhase >= 1.0) {
            pState->wowPhase -= 1.0;
        }
        for (int side = 0; side < 2; ++side) {
            if (highPass > 0.0) {
                wet[side] = pState->highCut[side].high(wet[side]);
            }
            if (lowPass > 0.0) {
                wet[side] = pState->lowCut[side].low(wet[side]);
            }
        }
        const CSAMPLE_GAIN gain = inputGain * tailInputGain(enableState, frame, frames);
        float writeLeft = pInput[i] * gain + wet[0] * static_cast<float>(feedback);
        float writeRight = pInput[i + 1] * gain + wet[1] * static_cast<float>(feedback);
        if (m_variant == DelayVariant::TapeDelay) {
            // Tape saturation
            writeLeft = softClip(writeLeft * 1.2f) / 1.2f;
            writeRight = softClip(writeRight * 1.2f) / 1.2f;
        } else {
            writeLeft = SampleUtil::clampSample(writeLeft);
            writeRight = SampleUtil::clampSample(writeRight);
        }
        pState->line.write(writeLeft, writeRight);
        if (std::fabs(writeLeft) > kTailSilence || std::fabs(writeRight) > kTailSilence ||
                std::fabs(wet[0]) > kTailSilence || std::fabs(wet[1]) > kTailSilence) {
            pState->quietFrames = 0;
        } else {
            ++pState->quietFrames;
        }
        pOutput[i] = wet[0];
        pOutput[i + 1] = wet[1];
    }

    const int samples = static_cast<int>(engineParameters.samplesPerBuffer());
    if (tailing) {
        // Echo out: the repeats keep sounding over the dry signal and fade
        // with the feedback, until the delay line is silent
        mixTail(pInput, pOutput, samples, knob(m_pDryWet, 0.5),
                enableState == EffectEnableState::Disabling);
        if (enableState == EffectEnableState::Disabling) {
            pState->tail = true;
            pState->tailFrames = 0;
        }
        pState->tailFrames += frames;
        const double longest = std::max(pState->delay[0], pState->delay[1]) +
                std::max(pState->glide[0], pState->glide[1]);
        if (pState->quietFrames > longest + 1024.0 ||
                pState->tailFrames > 60.0 * sampleRate) {
            // Silent: the next activation starts with an empty delay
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

#include "effects/backends/builtin/djpro/djprobeatfx.h"

#include "util/sample.h"

namespace djpro {

namespace {

// Beat values of the echoes and of the Helix loop, BEAT ◀ ▶ of the mixer
constexpr double kEchoBeats[] = {1.0 / 8, 1.0 / 4, 1.0 / 2, 3.0 / 4, 1.0, 2.0, 4.0};
// Length of the vinyl brake in beats
constexpr double kBrakeBeats[] = {1.0 / 4, 1.0 / 2, 1.0, 2.0, 4.0, 8.0, 16.0};
// Longest echo: four beats at 40 BPM, plus the glide of the Spiral
constexpr double kEchoSeconds = 8.0;
constexpr double kHelixSeconds = 9.0;
constexpr double kBrakeSeconds = 12.0;
constexpr int kCrossfadeFrames = 2048;
// Edges of the Helix loop, against clicks
constexpr double kLoopFade = 96.0;
// Most the Helix climbs or falls
constexpr double kHelixMaxSemitones = 24.0;
// Input and output scaling of the Freeverb tank (as the Reverb)
constexpr float kShimmerInput = 0.015f;
constexpr float kShimmerWet = 2.0f;
// Share of the octave up shifted tail fed back into the reverb
constexpr float kShimmerFeedback = 0.45f;

const char* echoId(EchoVariant variant) {
    return variant == EchoVariant::PingPong ? "ping_pong" : "spiral";
}

/// The knob value that picks the given step of a table (its middle)
template<std::size_t N>
constexpr double stepKnob(int step) {
    return (step + 0.5) / N;
}

} // namespace

// ---------------------------------------------------------------------------
// Pitch shifter
// ---------------------------------------------------------------------------

void PitchShifter::read(double delay, float* pLeft, float* pRight) const {
    const int n = static_cast<int>(left.size());
    double position = writeIndex - delay;
    while (position < 0) {
        position += n;
    }
    const int i0 = static_cast<int>(position) % n;
    const int i1 = (i0 + 1) % n;
    const float frac = static_cast<float>(position - std::floor(position));
    *pLeft = left[static_cast<std::size_t>(i0)] +
            frac * (left[static_cast<std::size_t>(i1)] - left[static_cast<std::size_t>(i0)]);
    *pRight = right[static_cast<std::size_t>(i0)] +
            frac * (right[static_cast<std::size_t>(i1)] - right[static_cast<std::size_t>(i0)]);
}

void PitchShifter::process(float inLeft, float inRight, double ratio, float* pLeft, float* pRight) {
    left[static_cast<std::size_t>(writeIndex)] = inLeft;
    right[static_cast<std::size_t>(writeIndex)] = inRight;
    if (++writeIndex >= static_cast<int>(left.size())) {
        writeIndex = 0;
    }
    // The read heads move against the writing at (1 - ratio): faster than
    // the music raises the pitch. Two heads half a window apart, each faded
    // in and out (sin² + cos² = 1), hide the jumps back.
    phase += (1.0 - ratio) / window;
    phase -= std::floor(phase);
    const double phase2 = phase + 0.5 - std::floor(phase + 0.5);
    float l1, r1, l2, r2;
    read(2.0 + phase * window, &l1, &r1);
    read(2.0 + phase2 * window, &l2, &r2);
    const double s = std::sin(kPi * phase);
    const auto g1 = static_cast<float>(s * s);
    const float g2 = 1.0f - g1;
    *pLeft = l1 * g1 + l2 * g2;
    *pRight = r1 * g1 + r2 * g2;
}

// ---------------------------------------------------------------------------
// Ping Pong and Spiral
// ---------------------------------------------------------------------------

QString PingPongEffect::getId() {
    return effectId(echoId(EchoVariant::PingPong));
}
QString SpiralEffect::getId() {
    return effectId(echoId(EchoVariant::Spiral));
}

EchoState::EchoState(const mixxx::EngineParameters& engineParameters)
        : EffectState(engineParameters) {
    const double sampleRate = engineParameters.sampleRate();
    line.allocate(static_cast<int>(kEchoSeconds * sampleRate));
    // Prime lengths around 12 and 7 ms, a little different per side
    diffuser[0][0].allocate(static_cast<int>(0.0123 * sampleRate));
    diffuser[0][1].allocate(static_cast<int>(0.0071 * sampleRate));
    diffuser[1][0].allocate(static_cast<int>(0.0137 * sampleRate));
    diffuser[1][1].allocate(static_cast<int>(0.0063 * sampleRate));
}

// static
EffectManifestPointer EchoBase::manifest(EchoVariant variant) {
    EffectManifestPointer pManifest;
    if (variant == EchoVariant::PingPong) {
        pManifest = makeManifest(effectId(echoId(variant)),
                QObject::tr("Ping Pong"),
                QObject::tr("Echoes that bounce between left and right, synced to the beat"));
        addDryWet(pManifest);
        addKnob(pManifest, "beats", QObject::tr("Beat"), QObject::tr("Echo time: 1/8, 1/4, 1/2, 3/4, 1, 2, 4 beats"), 0, stepKnob<7>(3), 1);
        linkRight(addKnob(pManifest, "feedback", QObject::tr("Feedb"), QObject::tr("How long the echoes bounce"), 0, 0.55, 1));
        addKnob(pManifest, "filter", QObject::tr("Filter"), QObject::tr("Thins the echoes: open fully left"), 0, 0.25, 1);
    } else {
        pManifest = makeManifest(effectId(echoId(variant)),
                QObject::tr("Spiral"),
                QObject::tr("Dense echo that swirls; changing the beat glides the time and the pitch"));
        addDryWet(pManifest);
        addKnob(pManifest, "beats", QObject::tr("Beat"), QObject::tr("Echo time: 1/8, 1/4, 1/2, 3/4, 1, 2, 4 beats"), 0, stepKnob<7>(2), 1);
        linkRight(addKnob(pManifest, "feedback", QObject::tr("Feedb"), QObject::tr("How long the spiral lasts"), 0, 0.7, 1));
        addKnob(pManifest, "filter", QObject::tr("Filter"), QObject::tr("Thins the repeats: open fully left"), 0, 0.3, 1);
    }
    return pManifest;
}

void EchoBase::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pDryWet = parameters.value(QStringLiteral("dw"));
    m_pBeats = parameters.value(QStringLiteral("beats"));
    m_pFeedback = parameters.value(QStringLiteral("feedback"));
    m_pFilter = parameters.value(QStringLiteral("filter"));
}

void EchoBase::processChannel(EchoState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    const double sampleRate = engineParameters.sampleRate();
    const int frames = static_cast<int>(engineParameters.framesPerBuffer());
    const int samples = static_cast<int>(engineParameters.samplesPerBuffer());
    const bool spiral = m_variant == EchoVariant::Spiral;

    const bool resumed = enableState == EffectEnableState::Enabling && pState->tail;
    const bool tailing = enableState == EffectEnableState::Disabling ||
            enableState == EffectEnableState::Disabled;
    if (enableState == EffectEnableState::Enabling) {
        pState->tail = false;
    }
    if ((enableState == EffectEnableState::Enabling && !resumed) || !pState->started) {
        pState->line.clear();
        for (int side = 0; side < 2; ++side) {
            pState->highCut[side].reset();
            pState->lowCut[side].reset();
            pState->diffuser[side][0].clear();
            pState->diffuser[side][1].clear();
        }
        pState->delay = 0.0;
        pState->glide = 0.0;
        pState->crossfadeLeft = 0;
        pState->dryWet = -1.0f;
        pState->quietFrames = 0;
        pState->started = true;
    }

    const double beatFrames = beatSeconds(groupFeatures) * sampleRate;
    const double maxDelay = pState->line.size() - 4.0;
    const double target = std::clamp(
            pickStep(kEchoBeats, knob(m_pBeats, 0.5)) * beatFrames, 16.0, maxDelay);
    const float feedback = static_cast<float>(
            std::clamp(knob(m_pFeedback, 0.5), 0.0, 1.0) * (spiral ? 0.92 : 0.88));
    const double filter = knob(m_pFilter, 0.25);
    const double highPass = expMap(filter, 60.0, 2000.0);
    const double lowPass = expMap(1.0 - filter, 3000.0, 16000.0);
    for (int side = 0; side < 2; ++side) {
        pState->highCut[side].set(highPass, 0.1, sampleRate);
        pState->lowCut[side].set(lowPass, 0.1, sampleRate);
    }

    if (pState->delay <= 0.0) {
        pState->delay = pState->glide = target;
    }
    // Ping Pong: a change of the beat crossfades the time (no glitch);
    // Spiral: the time glides, so the repeats swoop in pitch
    if (!spiral && pState->crossfadeLeft == 0 && std::fabs(target - pState->delay) > 1.0) {
        pState->nextDelay = target;
        pState->crossfadeLeft = kCrossfadeFrames;
    }
    const double glideCoefficient = 1.0 - std::exp(-1.0 / (0.25 * sampleRate));

    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        float wet[2];
        if (spiral) {
            pState->glide += glideCoefficient * (target - pState->glide);
            pState->line.read(pState->glide, &wet[0], &wet[1]);
        } else if (pState->crossfadeLeft > 0) {
            float l2, r2;
            pState->line.read(pState->delay, &wet[0], &wet[1]);
            pState->line.read(pState->nextDelay, &l2, &r2);
            const float mix = 1.0f - static_cast<float>(pState->crossfadeLeft) / kCrossfadeFrames;
            wet[0] += mix * (l2 - wet[0]);
            wet[1] += mix * (r2 - wet[1]);
            if (--pState->crossfadeLeft == 0) {
                pState->delay = pState->nextDelay;
            }
        } else {
            pState->line.read(pState->delay, &wet[0], &wet[1]);
        }
        float repeat[2];
        for (int side = 0; side < 2; ++side) {
            float x = pState->highCut[side].high(wet[side]);
            x = pState->lowCut[side].low(x);
            if (spiral) {
                // Smear every repeat a little more: the swirl
                x = pState->diffuser[side][0].process(x, 0.55f);
                x = pState->diffuser[side][1].process(x, 0.5f);
            }
            repeat[side] = x;
        }
        const float gain = tailInputGain(enableState, frame, frames);
        float writeLeft;
        float writeRight;
        if (spiral) {
            // The sides swap with every repeat: the echo turns around
            writeLeft = pInput[i] * gain + repeat[1] * feedback;
            writeRight = pInput[i + 1] * gain + repeat[0] * feedback;
            writeLeft = softClip(writeLeft * 1.1f) / 1.1f;
            writeRight = softClip(writeRight * 1.1f) / 1.1f;
        } else {
            // The music enters on the left, every repeat crosses sides
            const float mono = 0.5f * (pInput[i] + pInput[i + 1]) * gain;
            writeLeft = SampleUtil::clampSample(mono + repeat[1] * feedback);
            writeRight = SampleUtil::clampSample(repeat[0] * feedback);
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

    if (tailing) {
        mixTail(pInput, pOutput, samples, knob(m_pDryWet, 0.5),
                enableState == EffectEnableState::Disabling);
        if (enableState == EffectEnableState::Disabling) {
            pState->tail = true;
            pState->tailFrames = 0;
        }
        pState->tailFrames += frames;
        const double longest = std::max({pState->delay, pState->glide, pState->nextDelay});
        if (pState->quietFrames > longest + 1024.0 ||
                pState->tailFrames > 60.0 * sampleRate) {
            pState->tail = false;
            pState->started = false;
        }
        pState->dryWet = -1.0f;
        return;
    }
    mixDryWet(pInput, pOutput, samples, &pState->dryWet, knob(m_pDryWet, 0.5), true);
    if (!resumed) {
        rampFromDry(pInput, pOutput, samples, enableState);
    }
}

// ---------------------------------------------------------------------------
// Helix
// ---------------------------------------------------------------------------

QString HelixEffect::getId() {
    return effectId("helix");
}

HelixState::HelixState(const mixxx::EngineParameters& engineParameters)
        : EffectState(engineParameters) {
    capture.allocate(static_cast<int>(kHelixSeconds * engineParameters.sampleRate()));
}

// static
EffectManifestPointer HelixEffect::getManifest() {
    EffectManifestPointer pManifest = makeManifest(getId(),
            QObject::tr("Helix"),
            QObject::tr("Captures a slice on the beat and repeats it, each repeat climbing or falling in pitch"));
    addDryWet(pManifest, 1.0, false);
    addKnob(pManifest, "beats", QObject::tr("Beat"), QObject::tr("Length of the repeated slice: 1/8, 1/4, 1/2, 3/4, 1, 2, 4 beats"), 0, stepKnob<7>(2), 1);
    addKnob(pManifest, "pitch", QObject::tr("Pitch"), QObject::tr("The repeats fall to the left and climb to the right, steady in the middle"), 0, 0.75, 1, true);
    return pManifest;
}

void HelixEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pDryWet = parameters.value(QStringLiteral("dw"));
    m_pBeats = parameters.value(QStringLiteral("beats"));
    m_pPitch = parameters.value(QStringLiteral("pitch"));
}

void HelixEffect::processChannel(HelixState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    const double sampleRate = engineParameters.sampleRate();
    const int frames = static_cast<int>(engineParameters.framesPerBuffer());
    const int samples = static_cast<int>(engineParameters.samplesPerBuffer());
    const double beatFrames = beatSeconds(groupFeatures) * sampleRate;
    const double beatsKnob = knob(m_pBeats, 0.3);
    const int step = std::clamp(static_cast<int>(beatsKnob * 7), 0, 6);

    // A new beat value captures a new slice from the music
    if (enableState == EffectEnableState::Enabling || !pState->started ||
            step != pState->step) {
        const double loopFrames = std::clamp(pickStep(kEchoBeats, beatsKnob) * beatFrames,
                256.0,
                static_cast<double>(pState->capture.left.size()));
        pState->capture.start(static_cast<int>(loopFrames));
        pState->loopFrames = loopFrames;
        pState->step = step;
        pState->readPosition = 0.0;
        pState->semitones = 0.0;
        if (!pState->started) {
            pState->dryWet = -1.0f;
        }
        pState->started = true;
    }

    // Semitones per beat: up to three either way
    const double pitch = knob(m_pPitch, 0.75);
    const double centered = std::fabs(pitch - 0.5) < 0.03 ? 0.0 : (pitch - 0.5) * 2.0;
    const double semitonesPerFrame = 3.0 * centered / beatFrames;
    const double loopFrames = std::max(2.0, static_cast<double>(pState->capture.capacity));

    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        if (!pState->capture.full()) {
            // The first pass is the music itself while it is captured
            pState->capture.record(pInput[i], pInput[i + 1]);
            pOutput[i] = pInput[i];
            pOutput[i + 1] = pInput[i + 1];
            continue;
        }
        pState->semitones = std::clamp(pState->semitones + semitonesPerFrame,
                -kHelixMaxSemitones,
                kHelixMaxSemitones);
        const double ratio = std::pow(2.0, pState->semitones / 12.0);
        float l, r;
        pState->capture.read(pState->readPosition, &l, &r);
        const float window = sliceWindow(pState->readPosition, loopFrames, kLoopFade);
        pOutput[i] = l * window;
        pOutput[i + 1] = r * window;
        pState->readPosition += ratio;
        if (pState->readPosition >= loopFrames) {
            pState->readPosition -= loopFrames;
        }
    }

    mixDryWet(pInput, pOutput, samples, &pState->dryWet, knob(m_pDryWet, 1.0), false);
    rampFromDry(pInput, pOutput, samples, enableState);
    if (enableState == EffectEnableState::Disabling) {
        pState->started = false;
    }
}

// ---------------------------------------------------------------------------
// Shimmer
// ---------------------------------------------------------------------------

QString ShimmerEffect::getId() {
    return effectId("shimmer");
}

ShimmerState::ShimmerState(const mixxx::EngineParameters& engineParameters)
        : EffectState(engineParameters) {
    const double sampleRate = engineParameters.sampleRate();
    tank[0].allocate(sampleRate, 0);
    tank[1].allocate(sampleRate, 23);
    shifter.allocate(sampleRate);
    inputGain.setTime(0.01, sampleRate);
}

// static
EffectManifestPointer ShimmerEffect::getManifest() {
    EffectManifestPointer pManifest = makeManifest(getId(),
            QObject::tr("Shimmer"),
            QObject::tr("Large reverb whose tail rises an octave as it fades"));
    addDryWet(pManifest);
    addKnob(pManifest, "size", QObject::tr("Size"), QObject::tr("Length of the reverb"), 0, 0.7, 1);
    linkRight(addKnob(pManifest, "shimmer", QObject::tr("Shim"), QObject::tr("How much of the tail rises an octave"), 0, 0.5, 1));
    addKnob(pManifest, "tone", QObject::tr("Tone"), QObject::tr("Brightness of the tail"), 0, 0.7, 1);
    return pManifest;
}

void ShimmerEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pDryWet = parameters.value(QStringLiteral("dw"));
    m_pSize = parameters.value(QStringLiteral("size"));
    m_pShimmer = parameters.value(QStringLiteral("shimmer"));
    m_pTone = parameters.value(QStringLiteral("tone"));
}

void ShimmerEffect::processChannel(ShimmerState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    Q_UNUSED(groupFeatures);
    const double sampleRate = engineParameters.sampleRate();
    const int frames = static_cast<int>(engineParameters.framesPerBuffer());
    const int samples = static_cast<int>(engineParameters.samplesPerBuffer());

    const bool resumed = enableState == EffectEnableState::Enabling && pState->tail;
    const bool tailing = enableState == EffectEnableState::Disabling ||
            enableState == EffectEnableState::Disabled;
    if (enableState == EffectEnableState::Enabling) {
        pState->tail = false;
    }
    if ((enableState == EffectEnableState::Enabling && !resumed) || !pState->started) {
        pState->tank[0].clear();
        pState->tank[1].clear();
        pState->shifter.clear();
        pState->feedbackHighPass.reset();
        pState->tone[0].reset();
        pState->tone[1].reset();
        pState->lastWet[0] = pState->lastWet[1] = 0.0f;
        pState->dryWet = -1.0f;
        pState->quietFrames = 0;
        pState->started = true;
    }

    const double size = knob(m_pSize, 0.7);
    const auto feedback = static_cast<float>(0.76 + 0.21 * size);
    const auto damping = static_cast<float>(0.35 - 0.25 * size);
    const auto shimmer = static_cast<float>(knob(m_pShimmer, 0.5)) * kShimmerFeedback;
    pState->feedbackHighPass.set(500.0, 0.1, sampleRate);
    const double toneHz = expMap(knob(m_pTone, 0.7), 1500.0, 16000.0);
    pState->tone[0].set(toneHz, 0.1, sampleRate);
    pState->tone[1].set(toneHz, 0.1, sampleRate);

    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        const float gain = pState->inputGain.next(kShimmerInput) *
                tailInputGain(enableState, frame, frames);
        // The tail an octave up goes back into the reverb
        float upLeft;
        float upRight;
        pState->shifter.process(pState->lastWet[0], pState->lastWet[1], 2.0, &upLeft, &upRight);
        const float up = pState->feedbackHighPass.high(0.5f * (upLeft + upRight));
        const float input = (pInput[i] + pInput[i + 1]) * gain + up * shimmer * kShimmerInput;
        float wet[2] = {
                pState->tank[0].process(input, feedback, damping) * kShimmerWet,
                pState->tank[1].process(input, feedback, damping) * kShimmerWet,
        };
        for (int side = 0; side < 2; ++side) {
            wet[side] = softLimit(pState->tone[side].low(wet[side]));
            if (!std::isfinite(wet[side])) {
                wet[side] = 0.0f;
            }
            pState->lastWet[side] = wet[side];
        }
        pOutput[i] = wet[0];
        pOutput[i + 1] = wet[1];
        if (std::fabs(wet[0]) > kTailSilence || std::fabs(wet[1]) > kTailSilence) {
            pState->quietFrames = 0;
        } else {
            ++pState->quietFrames;
        }
    }

    if (tailing) {
        mixTail(pInput, pOutput, samples, knob(m_pDryWet, 0.5),
                enableState == EffectEnableState::Disabling);
        if (enableState == EffectEnableState::Disabling) {
            pState->tail = true;
            pState->tailFrames = 0;
        }
        pState->tailFrames += frames;
        if (pState->quietFrames > 0.3 * sampleRate ||
                pState->tailFrames > 30.0 * sampleRate) {
            pState->tail = false;
            pState->started = false;
        }
        pState->dryWet = -1.0f;
        return;
    }
    mixDryWet(pInput, pOutput, samples, &pState->dryWet, knob(m_pDryWet, 0.5), true);
    if (!resumed) {
        rampFromDry(pInput, pOutput, samples, enableState);
    }
}

// ---------------------------------------------------------------------------
// Vinyl Brake
// ---------------------------------------------------------------------------

QString VinylBrakeEffect::getId() {
    return effectId("vinyl_brake");
}

VinylBrakeState::VinylBrakeState(const mixxx::EngineParameters& engineParameters)
        : EffectState(engineParameters) {
    line.allocate(static_cast<int>(kBrakeSeconds * engineParameters.sampleRate()));
}

// static
EffectManifestPointer VinylBrakeEffect::getManifest() {
    EffectManifestPointer pManifest = makeManifest(getId(),
            QObject::tr("Vinyl Brake"),
            QObject::tr("The music slows down to a stop like a turntable switched off"));
    addDryWet(pManifest, 1.0, false);
    addKnob(pManifest, "beats", QObject::tr("Beat"), QObject::tr("Time to stop: 1/4, 1/2, 1, 2, 4, 8, 16 beats"), 0, stepKnob<7>(3), 1);
    return pManifest;
}

void VinylBrakeEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pDryWet = parameters.value(QStringLiteral("dw"));
    m_pBeats = parameters.value(QStringLiteral("beats"));
}

void VinylBrakeEffect::processChannel(VinylBrakeState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    const double sampleRate = engineParameters.sampleRate();
    const int frames = static_cast<int>(engineParameters.framesPerBuffer());
    const int samples = static_cast<int>(engineParameters.samplesPerBuffer());
    if (enableState == EffectEnableState::Enabling || !pState->started) {
        pState->line.clear();
        pState->darken[0].reset();
        pState->darken[1].reset();
        pState->behind = 0.0;
        pState->elapsed = 0.0;
        pState->dryWet = -1.0f;
        pState->started = true;
    }
    const double brakeFrames = std::max(256.0,
            pickStep(kBrakeBeats, knob(m_pBeats, 0.5)) * beatSeconds(groupFeatures) * sampleRate);
    const double maxBehind = pState->line.size() - 8.0;

    for (int frame = 0; frame < frames; ++frame) {
        const int i = frame * 2;
        pState->line.write(pInput[i], pInput[i + 1]);
        // The platter slows down evenly, a little faster at the end
        const double progress = std::min(1.0, pState->elapsed / brakeFrames);
        const double speed = std::max(0.0, 1.0 - std::pow(progress, 0.85));
        pState->behind = std::min(maxBehind, pState->behind + (1.0 - speed));
        pState->elapsed += 1.0;
        float l, r;
        pState->line.read(pState->behind + 1.0, &l, &r);
        // The sound gets duller and fades as the record stops
        if (frame % 32 == 0) {
            const double cutoff = 400.0 + 17600.0 * speed * speed;
            pState->darken[0].set(cutoff, 0.1, sampleRate);
            pState->darken[1].set(cutoff, 0.1, sampleRate);
        }
        const auto level = static_cast<float>(std::min(1.0, speed / 0.12));
        pOutput[i] = pState->darken[0].low(l) * level;
        pOutput[i + 1] = pState->darken[1].low(r) * level;
    }

    mixDryWet(pInput, pOutput, samples, &pState->dryWet, knob(m_pDryWet, 1.0), false);
    rampFromDry(pInput, pOutput, samples, enableState);
    if (enableState == EffectEnableState::Disabling) {
        pState->started = false;
    }
}

} // namespace djpro

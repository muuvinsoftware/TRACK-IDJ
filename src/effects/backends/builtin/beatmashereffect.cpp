#include "effects/backends/builtin/beatmashereffect.h"

#include <algorithm>
#include <cmath>
#include <limits>

namespace {
// Short fade at the loop boundaries to avoid clicks
constexpr double kFadeSeconds = 0.002;
constexpr long long kNoSlot = std::numeric_limits<long long>::min();
} // namespace

// static
QString BeatmasherEffect::getId() {
    return "org.mixxx.effects.beatmasher";
}

// static
EffectManifestPointer BeatmasherEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    pManifest->setId(getId());
    pManifest->setName(QObject::tr("Beatmasher"));
    pManifest->setShortName(QObject::tr("Masher"));
    pManifest->setAuthor("The Mixxx Team");
    pManifest->setVersion("1.0");
    pManifest->setDescription(QObject::tr(
            "Grabs a beat-aligned slice of the music and repeats it while the "
            "track keeps playing in the background. Turn it off to drop back "
            "into the track."));

    EffectManifestParameterPointer length = pManifest->addParameter();
    length->setId("length");
    length->setName(QObject::tr("Length"));
    length->setShortName(QObject::tr("Length"));
    length->setDescription(QObject::tr(
            "Length of the repeated slice\n"
            "1/32 - 2 beats if tempo is detected\n"
            "1/32 - 2 * 0.5 seconds if no tempo is detected"));
    length->setValueScaler(EffectManifestParameter::ValueScaler::Logarithmic);
    length->setUnitsHint(EffectManifestParameter::UnitsHint::Beats);
    length->setDefaultLinkType(EffectManifestParameter::LinkType::Linked);
    length->setDefaultLinkInversion(EffectManifestParameter::LinkInversion::Inverted);
    length->setRange(1.0 / 32, 1.0 / 2, 2.0);

    EffectManifestParameterPointer mix = pManifest->addParameter();
    mix->setId("mix");
    mix->setName(QObject::tr("Mix"));
    mix->setShortName(QObject::tr("Mix"));
    mix->setDescription(QObject::tr(
            "Balance between the live track and the repeated slice"));
    mix->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    mix->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    mix->setRange(0, 1, 1);

    EffectManifestParameterPointer decay = pManifest->addParameter();
    decay->setId("decay");
    decay->setName(QObject::tr("Decay"));
    decay->setShortName(QObject::tr("Decay"));
    decay->setDescription(QObject::tr(
            "Volume reduction of each repetition\n"
            "Fully left: repetitions keep their volume"));
    decay->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    decay->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    decay->setRange(0, 0, 0.5);

    EffectManifestParameterPointer quantize = pManifest->addParameter();
    quantize->setId("quantize");
    quantize->setName(QObject::tr("Quantize"));
    quantize->setShortName(QObject::tr("Quantize"));
    quantize->setDescription(QObject::tr(
            "Round the Length parameter to the nearest whole division of a "
            "beat and start the slice on the beat grid."));
    quantize->setValueScaler(EffectManifestParameter::ValueScaler::Toggle);
    quantize->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    quantize->setRange(0, 1, 1);

    EffectManifestParameterPointer triplet = pManifest->addParameter();
    triplet->setId("triplet");
    triplet->setName(QObject::tr("Triplets"));
    triplet->setShortName(QObject::tr("Triplet"));
    triplet->setDescription(QObject::tr(
            "When the Quantize parameter is enabled, use triplet divisions."));
    triplet->setValueScaler(EffectManifestParameter::ValueScaler::Toggle);
    triplet->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    triplet->setRange(0, 0, 1);

    return pManifest;
}

void BeatmasherEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pLengthParameter = parameters.value("length");
    m_pMixParameter = parameters.value("mix");
    m_pDecayParameter = parameters.value("decay");
    m_pQuantizeParameter = parameters.value("quantize");
    m_pTripletParameter = parameters.value("triplet");
}

void BeatmasherEffect::processChannel(
        BeatmasherGroupState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    if (enableState == EffectEnableState::Enabling) {
        pState->clear();
        pState->lastSlot = kNoSlot;
    }

    const double sampleRate = engineParameters.sampleRate();
    const int frames = static_cast<int>(engineParameters.framesPerBuffer());
    const int channels = engineParameters.channelCount();
    const int bufferFrames = pState->buffer.size() / channels;

    double framesPerBeat = 0.0;
    const double startPosition = pState->clock.advance(
            groupFeatures, sampleRate, frames, &framesPerBeat);

    const bool quantize = m_pQuantizeParameter->toBool();
    double length = m_pLengthParameter->value();
    if (quantize) {
        length = BeatClock::quantizeLength(length, m_pTripletParameter->toBool());
    }
    length = std::max(length, 1.0 / 64);
    const int targetLoopFrames = std::clamp(
            static_cast<int>(std::lround(length * framesPerBeat)), 1, bufferFrames);
    // Slices longer than a beat start on the beat.
    const double grid = std::min(length, 1.0);

    const bool lengthChanged = std::abs(length - pState->lastLength) > 1e-9;
    pState->lastLength = length;
    // Re-capture with the new length at the next loop boundary
    bool recapturePending = lengthChanged && !pState->armed;

    const auto mix = static_cast<CSAMPLE>(m_pMixParameter->value());
    const double decay = m_pDecayParameter->value();
    const int fadeFrames = std::max(1, static_cast<int>(kFadeSeconds * sampleRate));
    CSAMPLE* const pBuffer = pState->buffer.data();

    for (int frame = 0; frame < frames; ++frame) {
        const int offset = frame * channels;
        const double position = startPosition + frame / framesPerBeat;

        if (pState->armed) {
            bool start = !quantize;
            if (quantize) {
                const auto slot = static_cast<long long>(std::floor(position / grid));
                if (pState->lastSlot == kNoSlot) {
                    // Start right away if we are (almost) on the grid already.
                    start = BeatClock::fract(position / grid) * grid * framesPerBeat <
                            fadeFrames;
                } else {
                    start = slot != pState->lastSlot;
                }
                pState->lastSlot = slot;
            }
            if (start) {
                pState->armed = false;
                pState->capturedFrames = 0;
                pState->loopFrames = targetLoopFrames;
            }
        }

        if (pState->armed || pState->capturedFrames < pState->loopFrames) {
            if (!pState->armed) {
                // Capturing: record the slice while it plays normally
                std::copy(pInput + offset,
                        pInput + offset + channels,
                        pBuffer + pState->capturedFrames * channels);
                ++pState->capturedFrames;
                if (pState->capturedFrames == pState->loopFrames) {
                    pState->readFrame = 0;
                    pState->repeatGain = 1.0;
                    pState->firstRepeat = true;
                }
            }
            // After a loop the wet part faded out, so fade the live signal
            // back in from the dry level.
            const auto liveGain = static_cast<CSAMPLE>((1 - mix) +
                    mix * std::min(1.0, static_cast<double>(pState->liveFadeFrames) / fadeFrames));
            if (pState->liveFadeFrames < std::numeric_limits<int>::max()) {
                ++pState->liveFadeFrames;
            }
            for (int channel = 0; channel < channels; ++channel) {
                pOutput[offset + channel] = pInput[offset + channel] * liveGain;
            }
            continue;
        }

        // Looping
        const int read = pState->readFrame;
        const int loopFrames = pState->loopFrames;
        const double envelope = std::min(
                {1.0,
                        static_cast<double>(read) / fadeFrames,
                        static_cast<double>(loopFrames - read) / fadeFrames});
        const auto wetGain = static_cast<CSAMPLE>(envelope * pState->repeatGain);
        // On the first repetition crossfade from the live signal instead of
        // fading in from silence.
        const auto bridgeGain = pState->firstRepeat
                ? static_cast<CSAMPLE>(1.0 - std::min(1.0, static_cast<double>(read) / fadeFrames))
                : CSAMPLE(0);
        for (int channel = 0; channel < channels; ++channel) {
            const CSAMPLE dry = pInput[offset + channel];
            const CSAMPLE wet = pBuffer[read * channels + channel] * wetGain + dry * bridgeGain;
            pOutput[offset + channel] = mix * wet + (1 - mix) * dry;
        }
        if (read >= fadeFrames) {
            pState->firstRepeat = false;
        }

        if (++pState->readFrame >= loopFrames) {
            pState->readFrame = 0;
            pState->repeatGain *= 1.0 - decay;
            if (recapturePending) {
                recapturePending = false;
                pState->armed = true;
                pState->lastSlot = kNoSlot;
                pState->loopFrames = 0;
                pState->capturedFrames = 0;
                pState->liveFadeFrames = 0;
            }
        }
    }
    if (recapturePending) {
        // Remember the old length until the loop boundary is reached
        pState->lastLength = -1.0;
    }
}

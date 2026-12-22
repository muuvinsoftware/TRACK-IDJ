#include "effects/backends/builtin/stuttereffect.h"

#include <algorithm>
#include <cmath>

namespace {
// Short fade at every segment boundary to avoid clicks
constexpr double kFadeSeconds = 0.0015;
} // namespace

// static
QString StutterEffect::getId() {
    return "org.mixxx.effects.stutter";
}

// static
EffectManifestPointer StutterEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    pManifest->setId(getId());
    pManifest->setName(QObject::tr("Stutter"));
    pManifest->setShortName(QObject::tr("Stutter"));
    pManifest->setAuthor("The Mixxx Team");
    pManifest->setVersion("1.0");
    pManifest->setDescription(QObject::tr(
            "Retriggers a short slice at the start of every beat window, "
            "creating a rhythmic stutter that follows the track."));

    EffectManifestParameterPointer slice = pManifest->addParameter();
    slice->setId("slice");
    slice->setName(QObject::tr("Slice"));
    slice->setShortName(QObject::tr("Slice"));
    slice->setDescription(QObject::tr(
            "Length of the retriggered slice\n"
            "1/32 - 1/2 beat if tempo is detected\n"
            "1/32 - 1/2 * 0.5 seconds if no tempo is detected"));
    slice->setValueScaler(EffectManifestParameter::ValueScaler::Logarithmic);
    slice->setUnitsHint(EffectManifestParameter::UnitsHint::Beats);
    slice->setDefaultLinkType(EffectManifestParameter::LinkType::Linked);
    slice->setDefaultLinkInversion(EffectManifestParameter::LinkInversion::Inverted);
    slice->setRange(1.0 / 32, 1.0 / 8, 1.0 / 2);

    EffectManifestParameterPointer window = pManifest->addParameter();
    window->setId("window");
    window->setName(QObject::tr("Window"));
    window->setShortName(QObject::tr("Window"));
    window->setDescription(QObject::tr(
            "How often a new slice is captured\n"
            "1/4 - 4 beats"));
    window->setValueScaler(EffectManifestParameter::ValueScaler::Logarithmic);
    window->setUnitsHint(EffectManifestParameter::UnitsHint::Beats);
    window->setRange(1.0 / 4, 1.0, 4.0);

    EffectManifestParameterPointer mix = pManifest->addParameter();
    mix->setId("mix");
    mix->setName(QObject::tr("Mix"));
    mix->setShortName(QObject::tr("Mix"));
    mix->setDescription(QObject::tr(
            "Balance between the live track and the stutter"));
    mix->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    mix->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    mix->setRange(0, 1, 1);

    EffectManifestParameterPointer quantize = pManifest->addParameter();
    quantize->setId("quantize");
    quantize->setName(QObject::tr("Quantize"));
    quantize->setShortName(QObject::tr("Quantize"));
    quantize->setDescription(QObject::tr(
            "Round Slice and Window to the nearest whole division of a beat."));
    quantize->setValueScaler(EffectManifestParameter::ValueScaler::Toggle);
    quantize->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    quantize->setRange(0, 1, 1);

    EffectManifestParameterPointer triplet = pManifest->addParameter();
    triplet->setId("triplet");
    triplet->setName(QObject::tr("Triplets"));
    triplet->setShortName(QObject::tr("Triplet"));
    triplet->setDescription(QObject::tr(
            "When the Quantize parameter is enabled, use triplet slices."));
    triplet->setValueScaler(EffectManifestParameter::ValueScaler::Toggle);
    triplet->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    triplet->setRange(0, 0, 1);

    return pManifest;
}

void StutterEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pSliceParameter = parameters.value("slice");
    m_pWindowParameter = parameters.value("window");
    m_pMixParameter = parameters.value("mix");
    m_pQuantizeParameter = parameters.value("quantize");
    m_pTripletParameter = parameters.value("triplet");
}

void StutterEffect::processChannel(
        StutterGroupState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    if (enableState == EffectEnableState::Enabling) {
        pState->clear();
    }

    const double sampleRate = engineParameters.sampleRate();
    const int frames = static_cast<int>(engineParameters.framesPerBuffer());
    const int channels = engineParameters.channelCount();
    const int bufferFrames = pState->buffer.size() / channels;

    double framesPerBeat = 0.0;
    const double startPosition = pState->clock.advance(
            groupFeatures, sampleRate, frames, &framesPerBeat);

    double slice = m_pSliceParameter->value();
    double window = m_pWindowParameter->value();
    if (m_pQuantizeParameter->toBool()) {
        slice = BeatClock::quantizeLength(slice, m_pTripletParameter->toBool());
        window = BeatClock::quantizeLength(window, false);
    }
    window = std::max(window, 1.0 / 16);
    slice = std::clamp(slice, 1.0 / 64, window);

    const double windowFrames = window * framesPerBeat;
    const int sliceFrames = std::clamp(
            static_cast<int>(std::lround(slice * framesPerBeat)), 1, bufferFrames);
    const double fadeFrames = std::max(1.0, kFadeSeconds * sampleRate);
    const auto mix = static_cast<CSAMPLE>(m_pMixParameter->value());
    CSAMPLE* const pBuffer = pState->buffer.data();

    for (int frame = 0; frame < frames; ++frame) {
        const int offset = frame * channels;
        const double position = startPosition + frame / framesPerBeat;
        const auto windowIndex = static_cast<long long>(std::floor(position / window));
        const double windowPosition = BeatClock::fract(position / window) * windowFrames;
        const double toWindowEnd = windowFrames - windowPosition;

        // Segment: either the live slice at the window start or one of the
        // repetitions that follow it.
        const CSAMPLE* pSegment;
        double segmentPosition;
        if (windowPosition < sliceFrames) {
            const auto writeFrame = static_cast<int>(windowPosition);
            if (pState->recordedWindow != windowIndex) {
                pState->recordedWindow = windowIndex;
                pState->recordedFrames = 0;
            }
            std::copy(pInput + offset,
                    pInput + offset + channels,
                    pBuffer + writeFrame * channels);
            pState->recordedFrames = std::max(pState->recordedFrames, writeFrame + 1);
            pSegment = pInput + offset;
            segmentPosition = windowPosition;
        } else if (pState->recordedWindow == windowIndex &&
                pState->recordedFrames >= sliceFrames) {
            segmentPosition = std::fmod(windowPosition - sliceFrames, sliceFrames);
            const auto readFrame = std::min(static_cast<int>(segmentPosition), sliceFrames - 1);
            pSegment = pBuffer + readFrame * channels;
        } else {
            // Enabled in the middle of a window: nothing captured yet
            pSegment = pInput + offset;
            segmentPosition = sliceFrames;
        }

        const double envelope = std::min({1.0,
                segmentPosition / fadeFrames,
                (sliceFrames - segmentPosition) / fadeFrames,
                toWindowEnd / fadeFrames});
        const bool passthrough = segmentPosition >= sliceFrames;
        const auto segmentGain = static_cast<CSAMPLE>(
                passthrough ? std::min(1.0, toWindowEnd / fadeFrames) : envelope);

        for (int channel = 0; channel < channels; ++channel) {
            const CSAMPLE dry = pInput[offset + channel];
            const CSAMPLE wet = pSegment[channel] * segmentGain;
            pOutput[offset + channel] = mix * wet + (1 - mix) * dry;
        }
    }
}

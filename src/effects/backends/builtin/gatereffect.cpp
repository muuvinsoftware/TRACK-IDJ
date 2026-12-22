#include "effects/backends/builtin/gatereffect.h"

#include <cmath>

namespace {
// Attack time of the gate when it opens. Kept short so the gate sounds
// punchy but without clicks.
constexpr double kAttackSeconds = 0.001;
// Range of the release time controlled by the Smooth parameter
constexpr double kMinReleaseSeconds = 0.001;
constexpr double kMaxReleaseSeconds = 0.060;

double onePoleCoefficient(double seconds, double sampleRate) {
    return 1.0 - std::exp(-1.0 / (seconds * sampleRate));
}
} // namespace

// static
QString GaterEffect::getId() {
    return "org.mixxx.effects.gater";
}

// static
EffectManifestPointer GaterEffect::getManifest() {
    EffectManifestPointer pManifest(new EffectManifest());
    pManifest->setId(getId());
    pManifest->setName(QObject::tr("Gater"));
    pManifest->setShortName(QObject::tr("Gater"));
    pManifest->setAuthor("The Mixxx Team");
    pManifest->setVersion("1.0");
    pManifest->setDescription(QObject::tr(
            "Rhythmically opens and closes the volume in sync with the beat "
            "grid (trance gate)."));

    EffectManifestParameterPointer rate = pManifest->addParameter();
    rate->setId("rate");
    rate->setName(QObject::tr("Length"));
    rate->setShortName(QObject::tr("Length"));
    rate->setDescription(QObject::tr(
            "Length of one gate cycle\n"
            "1/32 - 1 beat if tempo is detected\n"
            "1/32 - 1 * 0.5 seconds if no tempo is detected"));
    rate->setValueScaler(EffectManifestParameter::ValueScaler::Logarithmic);
    rate->setUnitsHint(EffectManifestParameter::UnitsHint::Beats);
    rate->setDefaultLinkType(EffectManifestParameter::LinkType::Linked);
    rate->setDefaultLinkInversion(EffectManifestParameter::LinkInversion::Inverted);
    rate->setRange(1.0 / 32, 1.0 / 4, 1.0);

    EffectManifestParameterPointer width = pManifest->addParameter();
    width->setId("width");
    width->setName(QObject::tr("Width"));
    width->setShortName(QObject::tr("Width"));
    width->setDescription(QObject::tr(
            "How long the gate stays open within a cycle\n"
            "10% - 90% of the cycle"));
    width->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    width->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    width->setRange(0.1, 0.5, 0.9);

    EffectManifestParameterPointer depth = pManifest->addParameter();
    depth->setId("depth");
    depth->setName(QObject::tr("Depth"));
    depth->setShortName(QObject::tr("Depth"));
    depth->setDescription(QObject::tr(
            "How much the volume is reduced while the gate is closed"));
    depth->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    depth->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    depth->setRange(0, 1, 1);

    EffectManifestParameterPointer smooth = pManifest->addParameter();
    smooth->setId("smooth");
    smooth->setName(QObject::tr("Smooth"));
    smooth->setShortName(QObject::tr("Smooth"));
    smooth->setDescription(QObject::tr(
            "Release time of the gate\n"
            "Fully left: hard, choppy gate\n"
            "Fully right: soft, pumping gate"));
    smooth->setValueScaler(EffectManifestParameter::ValueScaler::Linear);
    smooth->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    smooth->setRange(0, 0.2, 1);

    EffectManifestParameterPointer quantize = pManifest->addParameter();
    quantize->setId("quantize");
    quantize->setName(QObject::tr("Quantize"));
    quantize->setShortName(QObject::tr("Quantize"));
    quantize->setDescription(QObject::tr(
            "Round the Length parameter to the nearest whole division of a beat."));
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

void GaterEffect::loadEngineEffectParameters(
        const QMap<QString, EngineEffectParameterPointer>& parameters) {
    m_pRateParameter = parameters.value("rate");
    m_pWidthParameter = parameters.value("width");
    m_pDepthParameter = parameters.value("depth");
    m_pSmoothParameter = parameters.value("smooth");
    m_pQuantizeParameter = parameters.value("quantize");
    m_pTripletParameter = parameters.value("triplet");
}

void GaterEffect::processChannel(
        GaterGroupState* pState,
        const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        const mixxx::EngineParameters& engineParameters,
        const EffectEnableState enableState,
        const GroupFeatureState& groupFeatures) {
    if (enableState == EffectEnableState::Enabling) {
        pState->clock.reset();
        pState->gain = 1.0;
    }

    const double sampleRate = engineParameters.sampleRate();
    const int frames = static_cast<int>(engineParameters.framesPerBuffer());
    const int channels = engineParameters.channelCount();

    double framesPerBeat = 0.0;
    const double startPosition = pState->clock.advance(
            groupFeatures, sampleRate, frames, &framesPerBeat);

    double length = m_pRateParameter->value();
    if (m_pQuantizeParameter->toBool()) {
        length = BeatClock::quantizeLength(length, m_pTripletParameter->toBool());
    }
    length = std::max(length, 1.0 / 64);

    const double width = m_pWidthParameter->value();
    const double closedGain = 1.0 - m_pDepthParameter->value();
    const double releaseSeconds = kMinReleaseSeconds +
            m_pSmoothParameter->value() * (kMaxReleaseSeconds - kMinReleaseSeconds);
    const double attackCoefficient = onePoleCoefficient(kAttackSeconds, sampleRate);
    const double releaseCoefficient = onePoleCoefficient(releaseSeconds, sampleRate);

    double gain = pState->gain;
    for (int frame = 0; frame < frames; ++frame) {
        const double position = startPosition + frame / framesPerBeat;
        const double phase = BeatClock::fract(position / length);
        const double target = phase < width ? 1.0 : closedGain;
        const double coefficient = target > gain ? attackCoefficient : releaseCoefficient;
        gain += (target - gain) * coefficient;

        const int offset = frame * channels;
        for (int channel = 0; channel < channels; ++channel) {
            pOutput[offset + channel] =
                    static_cast<CSAMPLE>(gain * pInput[offset + channel]);
        }
    }
    pState->gain = gain;
}

#pragma once

#include <QMap>

#include "effects/backends/builtin/djpro/djprodsp.h"
#include "effects/backends/effectprocessor.h"
#include "util/class.h"

namespace djpro {

/// The filters of the set, after the Traktor effect reference:
///  - Filter: ladder low and high pass, HP, LP, RES, BRJ (band reject
///    between the two), DJM (one bipolar knob: low pass left, high pass
///    right)
///  - Filter LFO / Filter:92 LFO: a filter swept by an LFO, D/RNG (sweep
///    depth), SHAPE (triangle .. saw), RES, RATE, RST, FR.R, HP; the :92
///    has the 2 pole state variable filter of the Xone:92 mixer
///  - Filter Pulse / Filter:92 Pulse: a filter opened (or closed) by the
///    peaks of the music, SOFTEN, RES, AMT (bipolar), P.SN (more peaks),
///    P.MD (band pass)
///  - Formant Filter: three band passes on the formants of the vowels, TALK
///    (a e i o u), SHARP, TYP (German vowels)
///  - Peak Filter: a band boosted up to four times into a 0 dB limiter,
///    PUMP, EDGE, FREQ, KILL (notch instead of boost)
enum class FilterVariant {
    Filter,
    FilterLfo,
    FilterPulse,
    Filter92Lfo,
    Filter92Pulse,
    Formant,
    Peak,
};

class FilterState : public EffectState {
  public:
    explicit FilterState(const mixxx::EngineParameters& engineParameters);

    Ladder lowPass[2];
    Ladder highPass[2];
    Svf svf[2];
    Svf formant[2][3];
    Smoother first;
    Smoother second;
    Smoother third;
    Lfo lfo;
    PeakSweep peak;
    float limiterGain = 1.0f;
    float dryWet = -1.0f;
    bool resetWasPressed = false;
    bool started = false;
};

class FilterBase : public EffectProcessorImpl<FilterState> {
  public:
    explicit FilterBase(FilterVariant variant)
            : m_variant(variant) {
    }
    ~FilterBase() override = default;

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;
    void processChannel(FilterState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  protected:
    static EffectManifestPointer manifest(FilterVariant variant);

  private:
    void processFilter(FilterState* pState, const CSAMPLE* pInput, CSAMPLE* pOutput, int frames, double sampleRate);
    void processSweep(FilterState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            int frames,
            double sampleRate,
            const GroupFeatureState& groupFeatures);
    void processFormant(FilterState* pState, const CSAMPLE* pInput, CSAMPLE* pOutput, int frames, double sampleRate);
    void processPeak(FilterState* pState, const CSAMPLE* pInput, CSAMPLE* pOutput, int frames, double sampleRate);

    const FilterVariant m_variant;
    EngineEffectParameterPointer m_pDryWet;
    EngineEffectParameterPointer m_pHighPass;
    EngineEffectParameterPointer m_pLowPass;
    EngineEffectParameterPointer m_pResonance;
    EngineEffectParameterPointer m_pBandReject;
    EngineEffectParameterPointer m_pDjm;
    EngineEffectParameterPointer m_pRange;
    EngineEffectParameterPointer m_pShape;
    EngineEffectParameterPointer m_pRate;
    EngineEffectParameterPointer m_pReset;
    EngineEffectParameterPointer m_pFreeRate;
    EngineEffectParameterPointer m_pHighPassMode;
    EngineEffectParameterPointer m_pSoften;
    EngineEffectParameterPointer m_pAmount;
    EngineEffectParameterPointer m_pSensitive;
    EngineEffectParameterPointer m_pBandMode;
    EngineEffectParameterPointer m_pSharp;
    EngineEffectParameterPointer m_pTalk;
    EngineEffectParameterPointer m_pGerman;
    EngineEffectParameterPointer m_pPump;
    EngineEffectParameterPointer m_pEdge;
    EngineEffectParameterPointer m_pFrequency;
    EngineEffectParameterPointer m_pKill;

    DISALLOW_COPY_AND_ASSIGN(FilterBase);
};

#define DJPRO_FILTER_EFFECT(ClassName, Variant)        \
    class ClassName : public FilterBase {              \
      public:                                          \
        ClassName()                                    \
                : FilterBase(FilterVariant::Variant) { \
        }                                              \
        static QString getId();                        \
        static EffectManifestPointer getManifest() {   \
            return manifest(FilterVariant::Variant);   \
        }                                              \
    };

DJPRO_FILTER_EFFECT(FilterEffect, Filter)
DJPRO_FILTER_EFFECT(FilterLfoEffect, FilterLfo)
DJPRO_FILTER_EFFECT(FilterPulseEffect, FilterPulse)
DJPRO_FILTER_EFFECT(Filter92LfoEffect, Filter92Lfo)
DJPRO_FILTER_EFFECT(Filter92PulseEffect, Filter92Pulse)
DJPRO_FILTER_EFFECT(FormantFilterEffect, Formant)
DJPRO_FILTER_EFFECT(PeakFilterEffect, Peak)

#undef DJPRO_FILTER_EFFECT

} // namespace djpro

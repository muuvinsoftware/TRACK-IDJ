#pragma once

#include <QMap>

#include "effects/backends/builtin/djpro/djprodsp.h"
#include "effects/backends/effectprocessor.h"
#include "util/class.h"

namespace djpro {

/// The delays of the set, after the Traktor effect reference:
///  - Delay: FILTER (open left, narrows to a band to the right), FEEDB,
///    RATE (1/32 .. 4/4 bar, 7 steps, changes without glitches), FRZ, SPRD
///  - Delay T3: FILTER centered open (left LP, right HP), FEEDB, RATE
///    reversed (4/4 .. 1/32), FRZ, FR.R (continuous, unquantized time)
///  - Tape Delay: FILT (high pass), FBK, SPEED (tape speed, the pitch glides
///    with it), FRZ, ACCL (faster tape acceleration), saturation and wow
///  - Ramp Delay: FILTER (bipolar), DURATION (1/4 .. 16 bars), RATE
///    (1/32 .. 4/4), FRZ, FB+ (90 % feedback): the delay time glides from
///    one bar to RATE over DURATION
enum class DelayVariant {
    Delay,
    DelayT3,
    TapeDelay,
    RampDelay,
};

class DelayState : public EffectState {
  public:
    explicit DelayState(const mixxx::EngineParameters& engineParameters);

    StereoDelayLine line;
    Svf lowCut[2];
    Svf highCut[2];
    // Current and next delay time (frames) per side, crossfaded on change
    double delay[2] = {0.0, 0.0};
    double nextDelay[2] = {0.0, 0.0};
    int crossfadeLeft = 0;
    // Glide of the tape and ramp delays
    double glide[2] = {0.0, 0.0};
    double rampProgress = 0.0;
    double wowPhase = 0.0;
    float dryWet = -1.0f;
    bool started = false;
    // Switched off, the repeats fade out (echo out)
    bool tail = false;
    int quietFrames = 0;
    int tailFrames = 0;

    bool tailActive() const override {
        return tail;
    }
};

class DelayBase : public EffectProcessorImpl<DelayState> {
  public:
    explicit DelayBase(DelayVariant variant)
            : m_variant(variant) {
    }
    ~DelayBase() override = default;

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;
    void processChannel(DelayState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  protected:
    static EffectManifestPointer manifest(DelayVariant variant);

  private:
    const DelayVariant m_variant;
    EngineEffectParameterPointer m_pDryWet;
    EngineEffectParameterPointer m_pFilter;
    EngineEffectParameterPointer m_pFeedback;
    EngineEffectParameterPointer m_pRate;
    EngineEffectParameterPointer m_pDuration;
    EngineEffectParameterPointer m_pFreeze;
    EngineEffectParameterPointer m_pSwitch; // SPRD, FR.R, ACCL or FB+

    DISALLOW_COPY_AND_ASSIGN(DelayBase);
};

#define DJPRO_DELAY_EFFECT(ClassName, Variant)                     \
    class ClassName : public DelayBase {                           \
      public:                                                      \
        ClassName()                                                \
                : DelayBase(DelayVariant::Variant) {               \
        }                                                          \
        static QString getId();                                    \
        static EffectManifestPointer getManifest() {               \
            return manifest(DelayVariant::Variant);                \
        }                                                          \
    };

DJPRO_DELAY_EFFECT(DelayEffect, Delay)
DJPRO_DELAY_EFFECT(DelayT3Effect, DelayT3)
DJPRO_DELAY_EFFECT(TapeDelayEffect, TapeDelay)
DJPRO_DELAY_EFFECT(RampDelayEffect, RampDelay)

#undef DJPRO_DELAY_EFFECT

} // namespace djpro

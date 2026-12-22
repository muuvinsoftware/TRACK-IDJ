#pragma once

#include <QMap>

#include "effects/backends/builtin/djpro/djprodsp.h"
#include "effects/backends/effectprocessor.h"
#include "util/class.h"

namespace djpro {

/// The reverbs of the set, after the Traktor effect reference:
///  - Reverb: HP (open fully left), LP (open fully right), SIZE, FRZ
///  - Reverb T3: LP (open fully left), HP (open fully right), SIZE, FRZ
///  - Iceverb: a self oscillating band pass after the reverb, ICING (its
///    resonance), COLOR (its frequency), SIZE, FRZ
enum class ReverbVariant {
    Reverb,
    ReverbT3,
    Iceverb,
};

/// Comb and all pass network of one side (Schroeder / Moorer, the Freeverb
/// topology), lengths scaled to the sample rate
struct ReverbTank {
    static constexpr int kCombs = 8;
    static constexpr int kAllPasses = 4;

    std::vector<float> comb[kCombs];
    int combIndex[kCombs] = {};
    float combStore[kCombs] = {};
    std::vector<float> allPass[kAllPasses];
    int allPassIndex[kAllPasses] = {};

    void allocate(double sampleRate, int spread);
    void clear();
    float process(float input, float feedback, float damping);
};

class ReverbState : public EffectState {
  public:
    explicit ReverbState(const mixxx::EngineParameters& engineParameters);

    ReverbTank tank[2];
    StereoDelayLine preDelay;
    Svf highPass[2];
    Svf lowPass[2];
    Svf ice[2];
    Smoother feedback;
    Smoother inputGain;
    float dryWet = -1.0f;
    bool started = false;
    // Switched off, the reverb fades out (echo out)
    bool tail = false;
    int quietFrames = 0;
    int tailFrames = 0;

    bool tailActive() const override {
        return tail;
    }
};

class ReverbBase : public EffectProcessorImpl<ReverbState> {
  public:
    explicit ReverbBase(ReverbVariant variant)
            : m_variant(variant) {
    }
    ~ReverbBase() override = default;

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;
    void processChannel(ReverbState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  protected:
    static EffectManifestPointer manifest(ReverbVariant variant);

  private:
    const ReverbVariant m_variant;
    EngineEffectParameterPointer m_pDryWet;
    EngineEffectParameterPointer m_pFirst;  // HP, LP or ICING
    EngineEffectParameterPointer m_pSecond; // LP, HP or COLOR
    EngineEffectParameterPointer m_pSize;
    EngineEffectParameterPointer m_pFreeze;

    DISALLOW_COPY_AND_ASSIGN(ReverbBase);
};

#define DJPRO_REVERB_EFFECT(ClassName, Variant)        \
    class ClassName : public ReverbBase {              \
      public:                                          \
        ClassName()                                    \
                : ReverbBase(ReverbVariant::Variant) { \
        }                                              \
        static QString getId();                        \
        static EffectManifestPointer getManifest() {   \
            return manifest(ReverbVariant::Variant);   \
        }                                              \
    };

DJPRO_REVERB_EFFECT(ReverbEffect, Reverb)
DJPRO_REVERB_EFFECT(ReverbT3Effect, ReverbT3)
DJPRO_REVERB_EFFECT(IceverbEffect, Iceverb)

#undef DJPRO_REVERB_EFFECT

} // namespace djpro

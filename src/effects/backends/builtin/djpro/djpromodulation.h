#pragma once

#include <QMap>

#include "effects/backends/builtin/djpro/djprodsp.h"
#include "effects/backends/effectprocessor.h"
#include "util/class.h"

namespace djpro {

/// Flangers and phasers of the set, after the Traktor effect reference:
///  - Flanger / Phaser: SPRD (stereo offset of the LFO), FEEDB, RATE (11
///    steps, 16 bars .. 1/16 bar), RST (restarts the LFO), FR.R (free
///    rate, 30 s .. 1/30 s)
///  - Flanger Pulse / Phaser Pulse: a sweep started by the peaks of the
///    music, SHAPE (length of the sweep), FEEDB, AMNT (bipolar, direction
///    and depth), FB- (negative feedback), SPR (stereo)
///  - Flanger Flux / Phaser Flux: the sweep played by hand, FEEDB, PITCH,
///    FB-, SPR
///  The phasers have 6 all pass stages, or 8 with 8PL.
enum class ModulationVariant {
    Flanger,
    FlangerPulse,
    FlangerFlux,
    Phaser,
    PhaserPulse,
    PhaserFlux,
};

class ModulationState : public EffectState {
  public:
    static constexpr int kMaxStages = 8;

    explicit ModulationState(const mixxx::EngineParameters& engineParameters);

    StereoDelayLine line;
    float allPass[2][kMaxStages] = {};
    float last[2] = {0.0f, 0.0f};
    Lfo lfo;
    PeakSweep peak;
    Smoother position[2];
    float dryWet = -1.0f;
    bool resetWasPressed = false;
    bool started = false;
};

class ModulationBase : public EffectProcessorImpl<ModulationState> {
  public:
    explicit ModulationBase(ModulationVariant variant)
            : m_variant(variant) {
    }
    ~ModulationBase() override = default;

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;
    void processChannel(ModulationState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  protected:
    static EffectManifestPointer manifest(ModulationVariant variant);

  private:
    bool isPhaser() const {
        return m_variant == ModulationVariant::Phaser ||
                m_variant == ModulationVariant::PhaserPulse ||
                m_variant == ModulationVariant::PhaserFlux;
    }
    bool isPulse() const {
        return m_variant == ModulationVariant::FlangerPulse ||
                m_variant == ModulationVariant::PhaserPulse;
    }
    bool isFlux() const {
        return m_variant == ModulationVariant::FlangerFlux ||
                m_variant == ModulationVariant::PhaserFlux;
    }

    const ModulationVariant m_variant;
    EngineEffectParameterPointer m_pDryWet;
    EngineEffectParameterPointer m_pSpread;
    EngineEffectParameterPointer m_pFeedback;
    EngineEffectParameterPointer m_pRate;
    EngineEffectParameterPointer m_pReset;
    EngineEffectParameterPointer m_pFreeRate;
    EngineEffectParameterPointer m_pShape;
    EngineEffectParameterPointer m_pAmount;
    EngineEffectParameterPointer m_pPitch;
    EngineEffectParameterPointer m_pNegative;
    EngineEffectParameterPointer m_pStereo;
    EngineEffectParameterPointer m_pEightPoles;

    DISALLOW_COPY_AND_ASSIGN(ModulationBase);
};

#define DJPRO_MODULATION_EFFECT(ClassName, Variant)            \
    class ClassName : public ModulationBase {                  \
      public:                                                  \
        ClassName()                                            \
                : ModulationBase(ModulationVariant::Variant) { \
        }                                                      \
        static QString getId();                                \
        static EffectManifestPointer getManifest() {           \
            return manifest(ModulationVariant::Variant);       \
        }                                                      \
    };

DJPRO_MODULATION_EFFECT(FlangerEffect, Flanger)
DJPRO_MODULATION_EFFECT(FlangerPulseEffect, FlangerPulse)
DJPRO_MODULATION_EFFECT(FlangerFluxEffect, FlangerFlux)
DJPRO_MODULATION_EFFECT(PhaserEffect, Phaser)
DJPRO_MODULATION_EFFECT(PhaserPulseEffect, PhaserPulse)
DJPRO_MODULATION_EFFECT(PhaserFluxEffect, PhaserFlux)

#undef DJPRO_MODULATION_EFFECT

} // namespace djpro

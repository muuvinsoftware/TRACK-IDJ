#pragma once

#include <QMap>

#include "effects/backends/builtin/djpro/djprodsp.h"
#include "effects/backends/effectprocessor.h"
#include "util/class.h"

namespace djpro {

/// Gates and sound shapers of the set, after the Traktor effect reference:
///  - Gater: a tempo synced gate, NOISE (white noise through the gate),
///    SHAPE (hard gate .. decaying hits), RATE (Off, 1/4, 1/8, 1/16, 1/32),
///    MTE (mutes the music, only the gated noise), STT (3/16 stutter)
///  - Time Gater (Mixer FX): one knob, the gate gets faster and deeper
///  - Ring Modulator: AM-RM, RAW (sine .. filtered square carrier), PITCH
///    (100 .. 8371 Hz)
///  - Digital LoFi: BIT (bit depth), SMTH (smoothing), SRTE (sample rate
///    down to 100 Hz), SPRD (different rates left and right)
///  - Mulholland Drive: two drive stages with a resonant feedback loop that
///    self oscillates, TONE, FEEDB, DRIVE, FB-
///  - Noise (Mixer FX): filtered white noise, the knob raises and opens it
enum class MiscVariant {
    Gater,
    TimeGater,
    RingModulator,
    DigitalLoFi,
    MulhollandDrive,
    Noise,
};

class MiscState : public EffectState {
  public:
    explicit MiscState(const mixxx::EngineParameters& engineParameters);

    BeatClock clock;
    OnePole gate;
    Noise noise;
    Svf filter[2];
    OnePole smooth[2];
    StereoDelayLine feedbackLine;
    Smoother first;
    double carrierPhase = 0.0;
    double holdPhase[2] = {1.0, 1.0};
    float held[2] = {0.0f, 0.0f};
    float dryWet = -1.0f;
    bool started = false;
};

class MiscBase : public EffectProcessorImpl<MiscState> {
  public:
    explicit MiscBase(MiscVariant variant)
            : m_variant(variant) {
    }
    ~MiscBase() override = default;

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;
    void processChannel(MiscState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  protected:
    static EffectManifestPointer manifest(MiscVariant variant);

  private:
    void processGater(MiscState* pState, const CSAMPLE* pInput, CSAMPLE* pOutput, int frames, double sampleRate);
    void processRingModulator(MiscState* pState, const CSAMPLE* pInput, CSAMPLE* pOutput, int frames, double sampleRate);
    void processDigitalLoFi(MiscState* pState, const CSAMPLE* pInput, CSAMPLE* pOutput, int frames, double sampleRate);
    void processMulhollandDrive(MiscState* pState, const CSAMPLE* pInput, CSAMPLE* pOutput, int frames, double sampleRate);
    void processNoise(MiscState* pState, const CSAMPLE* pInput, CSAMPLE* pOutput, int frames, double sampleRate);

    const MiscVariant m_variant;
    EngineEffectParameterPointer m_pDryWet;
    EngineEffectParameterPointer m_pAmount;
    EngineEffectParameterPointer m_pNoise;
    EngineEffectParameterPointer m_pShape;
    EngineEffectParameterPointer m_pRate;
    EngineEffectParameterPointer m_pMute;
    EngineEffectParameterPointer m_pStutter;
    EngineEffectParameterPointer m_pModulation;
    EngineEffectParameterPointer m_pRaw;
    EngineEffectParameterPointer m_pPitch;
    EngineEffectParameterPointer m_pBits;
    EngineEffectParameterPointer m_pSmooth;
    EngineEffectParameterPointer m_pSampleRate;
    EngineEffectParameterPointer m_pSpread;
    EngineEffectParameterPointer m_pTone;
    EngineEffectParameterPointer m_pFeedback;
    EngineEffectParameterPointer m_pDrive;
    EngineEffectParameterPointer m_pNegative;
    EngineEffectParameterPointer m_pColor;

    DISALLOW_COPY_AND_ASSIGN(MiscBase);
};

#define DJPRO_MISC_EFFECT(ClassName, Variant)        \
    class ClassName : public MiscBase {              \
      public:                                        \
        ClassName()                                  \
                : MiscBase(MiscVariant::Variant) {   \
        }                                            \
        static QString getId();                      \
        static EffectManifestPointer getManifest() { \
            return manifest(MiscVariant::Variant);   \
        }                                            \
    };

DJPRO_MISC_EFFECT(GaterEffect, Gater)
DJPRO_MISC_EFFECT(TimeGaterEffect, TimeGater)
DJPRO_MISC_EFFECT(RingModulatorEffect, RingModulator)
DJPRO_MISC_EFFECT(DigitalLoFiEffect, DigitalLoFi)
DJPRO_MISC_EFFECT(MulhollandDriveEffect, MulhollandDrive)
DJPRO_MISC_EFFECT(NoiseEffect, Noise)

#undef DJPRO_MISC_EFFECT

} // namespace djpro

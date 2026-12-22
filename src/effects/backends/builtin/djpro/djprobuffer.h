#pragma once

#include <QMap>

#include "effects/backends/builtin/djpro/djprodsp.h"
#include "effects/backends/effectprocessor.h"
#include "util/class.h"

namespace djpro {

/// The buffer effects of the set, after the Traktor effect reference. The
/// beat synced ones start on the next beat of the grid (quantized) and play
/// the live signal until then:
///  - Beatmasher 2: captures a bar and repeats a part of it, GATE, ROT
///    (start of the loop in 1/8 bar steps), LEN (4 beats .. 1/32), WRP
///    (half speed), REV (reversed)
///  - BeatSlicer Buffer: captures one or two bars and plays their 1/16
///    slices in 20 patterns of 5 styles, BUZZ, STYLE, PAT (the first
///    pattern of each style is straight), GO (restarts), 2 BAR
///  - Auto Bouncer: retriggers a one beat snippet in 5 patterns, TRANS,
///    BEND, PATTERN, X2, ALT (every other hit reversed)
///  - Bouncer: repeats a slice, each repeat transposed, TRANS (bipolar),
///    FILTER (low pass, open right), SPEED, AUT (new slice every 2 beats), X2
///  - Reverse Grain: tempo synced grains played backwards, PITCH, GRAIN,
///    SPEED (how fast the grains move through the past), INV (forward
///    grains), FWD (moves forward)
///  - Turntable FX: BRK (brake to a stop, on when the effect starts), B.SPD,
///    AMNT (of the rocking), R.SPD, RCK (rocks the record back and forth),
///    REW (spins it back)
///  - Stretch: plays a captured bar slower without changing the key, STRCH,
///    GRNSZ (333 .. 5 ms), KEY, ST.2 (two bars)
///  - Transpose: changes the key of the live signal, KEY, GRNSZ, FINE
enum class BufferVariant {
    Beatmasher,
    BeatSlicer,
    AutoBouncer,
    Bouncer,
    ReverseGrain,
    Turntable,
    Stretch,
    Transpose,
};

class BufferState : public EffectState {
  public:
    explicit BufferState(const mixxx::EngineParameters& engineParameters);

    BeatClock clock;
    CaptureBuffer capture;
    StereoDelayLine ring;
    Svf filter[2];
    // Quantized start: waits for this beat, then counts the frames played
    bool armed = false;
    double startBeat = 0.0;
    double played = 0.0;
    // Grains: phase and start position of two overlapping voices
    double grainPhase[2] = {0.0, 0.5};
    double grainStart[2] = {0.0, 0.0};
    double head = 0.0;
    // Loop and slice lengths in use: a new length starts at the end of the
    // current loop, so turning LEVEL/DEPTH never cuts a loop in the middle
    double loopFrames = 0.0;
    double loopStart = 0.0;
    // Turntable
    int turntableMode = 0;
    double speed = 1.0;
    double behind = 0.0;
    double modeFrames = 0.0;
    bool goWasPressed = false;
    float dryWet = -1.0f;
    bool started = false;
};

class BufferBase : public EffectProcessorImpl<BufferState> {
  public:
    explicit BufferBase(BufferVariant variant)
            : m_variant(variant) {
    }
    ~BufferBase() override = default;

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;
    void processChannel(BufferState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  protected:
    static EffectManifestPointer manifest(BufferVariant variant);

  private:
    void arm(BufferState* pState, int frames) const;
    int captureFrames(const BufferState* pState) const;
    /// Frame of the captured audio, or the live input where nothing is
    /// captured yet
    static void readCaptured(const BufferState* pState,
            double position,
            const CSAMPLE* pInput,
            int i,
            float* pLeft,
            float* pRight);
    void processLoops(BufferState* pState, const CSAMPLE* pInput, CSAMPLE* pOutput, int frames, double sampleRate);
    void processGrains(BufferState* pState, const CSAMPLE* pInput, CSAMPLE* pOutput, int frames, double sampleRate);
    void processTurntable(BufferState* pState, const CSAMPLE* pInput, CSAMPLE* pOutput, int frames, double sampleRate);

    const BufferVariant m_variant;
    EngineEffectParameterPointer m_pDryWet;
    EngineEffectParameterPointer m_pGate;
    EngineEffectParameterPointer m_pRotate;
    EngineEffectParameterPointer m_pLength;
    EngineEffectParameterPointer m_pWarp;
    EngineEffectParameterPointer m_pReverse;
    EngineEffectParameterPointer m_pBuzz;
    EngineEffectParameterPointer m_pStyle;
    EngineEffectParameterPointer m_pPattern;
    EngineEffectParameterPointer m_pGo;
    EngineEffectParameterPointer m_pTwoBars;
    EngineEffectParameterPointer m_pTranspose;
    EngineEffectParameterPointer m_pBend;
    EngineEffectParameterPointer m_pDouble;
    EngineEffectParameterPointer m_pAlternate;
    EngineEffectParameterPointer m_pFilter;
    EngineEffectParameterPointer m_pSpeed;
    EngineEffectParameterPointer m_pAuto;
    EngineEffectParameterPointer m_pPitch;
    EngineEffectParameterPointer m_pGrain;
    EngineEffectParameterPointer m_pInvert;
    EngineEffectParameterPointer m_pForward;
    EngineEffectParameterPointer m_pBrake;
    EngineEffectParameterPointer m_pBrakeSpeed;
    EngineEffectParameterPointer m_pAmount;
    EngineEffectParameterPointer m_pRewindSpeed;
    EngineEffectParameterPointer m_pRock;
    EngineEffectParameterPointer m_pRewind;
    EngineEffectParameterPointer m_pStretch;
    EngineEffectParameterPointer m_pGrainSize;
    EngineEffectParameterPointer m_pKey;
    EngineEffectParameterPointer m_pFine;

    DISALLOW_COPY_AND_ASSIGN(BufferBase);
};

#define DJPRO_BUFFER_EFFECT(ClassName, Variant)        \
    class ClassName : public BufferBase {              \
      public:                                          \
        ClassName()                                    \
                : BufferBase(BufferVariant::Variant) { \
        }                                              \
        static QString getId();                        \
        static EffectManifestPointer getManifest() {   \
            return manifest(BufferVariant::Variant);   \
        }                                              \
    };

DJPRO_BUFFER_EFFECT(Beatmasher2Effect, Beatmasher)
DJPRO_BUFFER_EFFECT(BeatSlicerEffect, BeatSlicer)
DJPRO_BUFFER_EFFECT(AutoBouncerEffect, AutoBouncer)
DJPRO_BUFFER_EFFECT(BouncerEffect, Bouncer)
DJPRO_BUFFER_EFFECT(ReverseGrainEffect, ReverseGrain)
DJPRO_BUFFER_EFFECT(TurntableFxEffect, Turntable)
DJPRO_BUFFER_EFFECT(StretchEffect, Stretch)
DJPRO_BUFFER_EFFECT(TransposeEffect, Transpose)

#undef DJPRO_BUFFER_EFFECT

} // namespace djpro

#pragma once

#include <QMap>
#include <limits>

#include "effects/backends/builtin/beatclock.h"
#include "effects/backends/effectmanifest.h"
#include "effects/backends/effectprocessor.h"
#include "engine/effects/engineeffectparameter.h"
#include "engine/engine.h"
#include "util/class.h"
#include "util/samplebuffer.h"
#include "util/types.h"

class BeatmasherGroupState : public EffectState {
  public:
    // Supports the maximum length of 2 beats down to 40 BPM.
    static constexpr int kMaxSeconds = 3;

    BeatmasherGroupState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        audioParametersChanged(engineParameters);
        clear();
    }
    ~BeatmasherGroupState() override = default;

    void audioParametersChanged(const mixxx::EngineParameters& engineParameters) {
        buffer = mixxx::SampleBuffer(kMaxSeconds *
                engineParameters.sampleRate() *
                engineParameters.channelCount());
    }

    void clear() {
        buffer.clear();
        clock.reset();
        armed = true;
        capturedFrames = 0;
        loopFrames = 0;
        readFrame = 0;
        repeatGain = 1.0;
        lastLength = 0.0;
        lastSlot = 0;
        firstRepeat = true;
        liveFadeFrames = std::numeric_limits<int>::max();
    }

    mixxx::SampleBuffer buffer;
    BeatClock clock;
    // Waiting for the next grid position to start capturing
    bool armed;
    int capturedFrames;
    int loopFrames;
    int readFrame;
    double repeatGain;
    double lastLength;
    long long lastSlot;
    // The first repetition fades in from the live signal
    bool firstRepeat;
    // Frames since returning from the loop to the live signal
    int liveFadeFrames;
};

/// Captures a beat-aligned slice of the playing audio and repeats it while
/// the effect is enabled (similar to Traktor's Beatmasher or a beat roll that
/// does not move the play position).
class BeatmasherEffect : public EffectProcessorImpl<BeatmasherGroupState> {
  public:
    BeatmasherEffect() = default;
    ~BeatmasherEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(
            BeatmasherGroupState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  private:
    QString debugString() const {
        return getId();
    }

    EngineEffectParameterPointer m_pLengthParameter;
    EngineEffectParameterPointer m_pMixParameter;
    EngineEffectParameterPointer m_pDecayParameter;
    EngineEffectParameterPointer m_pQuantizeParameter;
    EngineEffectParameterPointer m_pTripletParameter;

    DISALLOW_COPY_AND_ASSIGN(BeatmasherEffect);
};

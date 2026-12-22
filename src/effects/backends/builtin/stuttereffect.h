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

class StutterGroupState : public EffectState {
  public:
    // Supports the maximum slice length of 1/2 beat down to 20 BPM.
    static constexpr int kMaxSeconds = 2;

    StutterGroupState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters) {
        audioParametersChanged(engineParameters);
        clear();
    }
    ~StutterGroupState() override = default;

    void audioParametersChanged(const mixxx::EngineParameters& engineParameters) {
        buffer = mixxx::SampleBuffer(kMaxSeconds *
                engineParameters.sampleRate() *
                engineParameters.channelCount());
    }

    void clear() {
        buffer.clear();
        clock.reset();
        recordedWindow = std::numeric_limits<long long>::min();
        recordedFrames = 0;
    }

    mixxx::SampleBuffer buffer;
    BeatClock clock;
    // Index of the window whose slice is stored in buffer
    long long recordedWindow;
    int recordedFrames;
};

/// Rhythmic stutter: at the start of every window (e.g. each beat) a short
/// slice of the live audio is captured and then retriggered until the end
/// of the window, so the stutter follows the track instead of freezing it.
class StutterEffect : public EffectProcessorImpl<StutterGroupState> {
  public:
    StutterEffect() = default;
    ~StutterEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(
            StutterGroupState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  private:
    QString debugString() const {
        return getId();
    }

    EngineEffectParameterPointer m_pSliceParameter;
    EngineEffectParameterPointer m_pWindowParameter;
    EngineEffectParameterPointer m_pMixParameter;
    EngineEffectParameterPointer m_pQuantizeParameter;
    EngineEffectParameterPointer m_pTripletParameter;

    DISALLOW_COPY_AND_ASSIGN(StutterEffect);
};

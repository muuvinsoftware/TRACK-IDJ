#pragma once

#include <QMap>

#include "effects/backends/builtin/beatclock.h"
#include "effects/backends/effectmanifest.h"
#include "effects/backends/effectprocessor.h"
#include "engine/effects/engineeffectparameter.h"
#include "util/class.h"
#include "util/types.h"

class GaterGroupState : public EffectState {
  public:
    GaterGroupState(const mixxx::EngineParameters& engineParameters)
            : EffectState(engineParameters),
              gain(1.0) {
    }
    ~GaterGroupState() override = default;

    BeatClock clock;
    double gain;
};

/// Beat-synced rhythmic volume gate ("trance gate"). Unlike the Tremolo
/// effect the gate pattern is always locked to the beat grid of the deck.
class GaterEffect : public EffectProcessorImpl<GaterGroupState> {
  public:
    GaterEffect() = default;
    ~GaterEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;

    void processChannel(
            GaterGroupState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  private:
    QString debugString() const {
        return getId();
    }

    EngineEffectParameterPointer m_pRateParameter;
    EngineEffectParameterPointer m_pWidthParameter;
    EngineEffectParameterPointer m_pDepthParameter;
    EngineEffectParameterPointer m_pSmoothParameter;
    EngineEffectParameterPointer m_pQuantizeParameter;
    EngineEffectParameterPointer m_pTripletParameter;

    DISALLOW_COPY_AND_ASSIGN(GaterEffect);
};

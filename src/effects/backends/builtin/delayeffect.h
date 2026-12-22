#pragma once

#include "effects/backends/builtin/echoeffect.h"

/// Delay: the echo engine tuned like a DJ delay, rhythmic repeats every
/// 3/4 beat that fade out after a few times and spread over the stereo
/// field. Same parameters as the echo, other defaults.
class DelayEffect : public EchoEffect {
  public:
    DelayEffect() = default;
    ~DelayEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();
};

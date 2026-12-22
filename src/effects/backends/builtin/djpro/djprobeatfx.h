#pragma once

#include <QMap>

#include "effects/backends/builtin/djpro/djprodsp.h"
#include "effects/backends/builtin/djpro/djproreverbs.h"
#include "effects/backends/effectprocessor.h"
#include "util/class.h"

namespace djpro {

// Beat FX of a club mixer that the Traktor set does not have:
//  - Ping Pong: echoes that bounce between left and right, synced to the beat
//  - Spiral: a dense echo whose repeats smear into a swirl; changing the beat
//    glides the time, so the pitch swoops
//  - Helix: captures a slice at the beat and repeats it, each repeat climbing
//    (or falling) in pitch
//  - Shimmer: a large reverb whose tail rises an octave as it decays
//  - Vinyl Brake: the music slows down to a stop over the beats, like a
//    turntable switched off
// The echoes and reverbs fade out when they are switched off (echo out).

/// Pitch shifter with two crossfaded read heads over a short delay line
struct PitchShifter {
    std::vector<float> left;
    std::vector<float> right;
    int writeIndex = 0;
    double phase = 0.0;
    double window = 2048.0;

    void allocate(double sampleRate) {
        window = std::max(256.0, 0.06 * sampleRate);
        const auto frames = static_cast<std::size_t>(window) + 16;
        left.assign(frames, 0.0f);
        right.assign(frames, 0.0f);
        clear();
    }
    void clear() {
        std::fill(left.begin(), left.end(), 0.0f);
        std::fill(right.begin(), right.end(), 0.0f);
        writeIndex = 0;
        phase = 0.0;
    }
    void process(float inLeft, float inRight, double ratio, float* pLeft, float* pRight);

  private:
    void read(double delay, float* pLeft, float* pRight) const;
};

/// Schroeder all pass, the smear of the Spiral repeats
struct AllPass {
    std::vector<float> buffer;
    int index = 0;

    void allocate(int frames) {
        buffer.assign(static_cast<std::size_t>(std::max(frames, 4)), 0.0f);
        index = 0;
    }
    void clear() {
        std::fill(buffer.begin(), buffer.end(), 0.0f);
        index = 0;
    }
    float process(float x, float gain) {
        const float delayed = buffer[static_cast<std::size_t>(index)];
        const float y = delayed - gain * x;
        float stored = x + gain * y;
        if (!std::isfinite(stored) || std::fabs(stored) < 1e-20f) {
            stored = 0.0f;
        }
        buffer[static_cast<std::size_t>(index)] = stored;
        if (++index >= static_cast<int>(buffer.size())) {
            index = 0;
        }
        return y;
    }
};

// ---------------------------------------------------------------------------
// Echoes: Ping Pong and Spiral
// ---------------------------------------------------------------------------

enum class EchoVariant {
    PingPong,
    Spiral,
};

class EchoState : public EffectState {
  public:
    explicit EchoState(const mixxx::EngineParameters& engineParameters);

    StereoDelayLine line;
    Svf highCut[2];
    Svf lowCut[2];
    AllPass diffuser[2][2];
    double delay = 0.0;
    double nextDelay = 0.0;
    double glide = 0.0;
    int crossfadeLeft = 0;
    float dryWet = -1.0f;
    bool started = false;
    bool tail = false;
    int quietFrames = 0;
    int tailFrames = 0;

    bool tailActive() const override {
        return tail;
    }
};

class EchoBase : public EffectProcessorImpl<EchoState> {
  public:
    explicit EchoBase(EchoVariant variant)
            : m_variant(variant) {
    }
    ~EchoBase() override = default;

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;
    void processChannel(EchoState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  protected:
    static EffectManifestPointer manifest(EchoVariant variant);

  private:
    const EchoVariant m_variant;
    EngineEffectParameterPointer m_pDryWet;
    EngineEffectParameterPointer m_pBeats;
    EngineEffectParameterPointer m_pFeedback;
    EngineEffectParameterPointer m_pFilter;

    DISALLOW_COPY_AND_ASSIGN(EchoBase);
};

class PingPongEffect : public EchoBase {
  public:
    PingPongEffect()
            : EchoBase(EchoVariant::PingPong) {
    }
    static QString getId();
    static EffectManifestPointer getManifest() {
        return manifest(EchoVariant::PingPong);
    }
};

class SpiralEffect : public EchoBase {
  public:
    SpiralEffect()
            : EchoBase(EchoVariant::Spiral) {
    }
    static QString getId();
    static EffectManifestPointer getManifest() {
        return manifest(EchoVariant::Spiral);
    }
};

// ---------------------------------------------------------------------------
// Helix
// ---------------------------------------------------------------------------

class HelixState : public EffectState {
  public:
    explicit HelixState(const mixxx::EngineParameters& engineParameters);

    CaptureBuffer capture;
    double readPosition = 0.0;
    double semitones = 0.0;
    double loopFrames = 0.0;
    int step = -1;
    float dryWet = -1.0f;
    bool started = false;
};

class HelixEffect : public EffectProcessorImpl<HelixState> {
  public:
    HelixEffect() = default;
    ~HelixEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;
    void processChannel(HelixState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  private:
    EngineEffectParameterPointer m_pDryWet;
    EngineEffectParameterPointer m_pBeats;
    EngineEffectParameterPointer m_pPitch;

    DISALLOW_COPY_AND_ASSIGN(HelixEffect);
};

// ---------------------------------------------------------------------------
// Shimmer
// ---------------------------------------------------------------------------

class ShimmerState : public EffectState {
  public:
    explicit ShimmerState(const mixxx::EngineParameters& engineParameters);

    ReverbTank tank[2];
    PitchShifter shifter;
    Svf feedbackHighPass;
    Svf tone[2];
    Smoother inputGain;
    float lastWet[2] = {0.0f, 0.0f};
    float dryWet = -1.0f;
    bool started = false;
    bool tail = false;
    int quietFrames = 0;
    int tailFrames = 0;

    bool tailActive() const override {
        return tail;
    }
};

class ShimmerEffect : public EffectProcessorImpl<ShimmerState> {
  public:
    ShimmerEffect() = default;
    ~ShimmerEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;
    void processChannel(ShimmerState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  private:
    EngineEffectParameterPointer m_pDryWet;
    EngineEffectParameterPointer m_pSize;
    EngineEffectParameterPointer m_pShimmer;
    EngineEffectParameterPointer m_pTone;

    DISALLOW_COPY_AND_ASSIGN(ShimmerEffect);
};

// ---------------------------------------------------------------------------
// Vinyl Brake
// ---------------------------------------------------------------------------

class VinylBrakeState : public EffectState {
  public:
    explicit VinylBrakeState(const mixxx::EngineParameters& engineParameters);

    StereoDelayLine line;
    Svf darken[2];
    double behind = 0.0;  // frames behind the live music
    double elapsed = 0.0; // frames since the brake started
    float dryWet = -1.0f;
    bool started = false;
};

class VinylBrakeEffect : public EffectProcessorImpl<VinylBrakeState> {
  public:
    VinylBrakeEffect() = default;
    ~VinylBrakeEffect() override = default;

    static QString getId();
    static EffectManifestPointer getManifest();

    void loadEngineEffectParameters(
            const QMap<QString, EngineEffectParameterPointer>& parameters) override;
    void processChannel(VinylBrakeState* pState,
            const CSAMPLE* pInput,
            CSAMPLE* pOutput,
            const mixxx::EngineParameters& engineParameters,
            const EffectEnableState enableState,
            const GroupFeatureState& groupFeatures) override;

  private:
    EngineEffectParameterPointer m_pDryWet;
    EngineEffectParameterPointer m_pBeats;

    DISALLOW_COPY_AND_ASSIGN(VinylBrakeEffect);
};

} // namespace djpro

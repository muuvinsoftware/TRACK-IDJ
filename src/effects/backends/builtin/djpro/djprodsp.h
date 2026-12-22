#pragma once

// Building blocks of the DJ Pro effects (the Traktor style effect set):
// manifest helpers, tempo helpers, filters, LFOs, delay lines and envelope
// followers. Everything that runs in the audio thread works on memory
// allocated beforehand, so the effects never allocate while processing.

#include <QObject>
#include <QString>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

#include "effects/backends/effectmanifest.h"
#include "effects/backends/effectmanifestparameter.h"
#include "effects/defs.h"
#include "engine/effects/engineeffectparameter.h"
#include "engine/effects/groupfeaturestate.h"
#include "util/types.h"

namespace djpro {

constexpr double kPi = 3.14159265358979323846;
constexpr double kTwoPi = 2.0 * kPi;

// ---------------------------------------------------------------------------
// Manifests
// ---------------------------------------------------------------------------

inline QString effectId(const char* pName) {
    return QStringLiteral("org.mixxx.djpro.") + QString::fromLatin1(pName);
}

/// A manifest for an effect of the set. The effects output the whole
/// signal (their own D/W mixes the dry signal in) and fade in from and out
/// to the dry signal themselves when they are switched on or off
/// (rampFromDry).
inline EffectManifestPointer makeManifest(const QString& id,
        const QString& name,
        const QString& description) {
    EffectManifestPointer pManifest(new EffectManifest());
    pManifest->setId(id);
    pManifest->setName(name);
    pManifest->setShortName(name);
    pManifest->setAuthor(QStringLiteral("TRACK IDJ"));
    pManifest->setVersion(QStringLiteral("1.0"));
    pManifest->setDescription(description);
    pManifest->setAddDryToWet(false);
    pManifest->setEffectRampsFromDry(true);
    return pManifest;
}

/// A knob from minimum to maximum. The linked knob follows the meta knob
/// (the LEVEL/DEPTH of the controller for the Pad FX).
inline EffectManifestParameterPointer addKnob(const EffectManifestPointer& pManifest,
        const char* pId,
        const QString& name,
        const QString& description,
        double minimum,
        double defaultValue,
        double maximum,
        bool linked = false,
        EffectManifestParameter::ValueScaler scaler =
                EffectManifestParameter::ValueScaler::Linear) {
    EffectManifestParameterPointer pParameter = pManifest->addParameter();
    pParameter->setId(QString::fromLatin1(pId));
    pParameter->setName(name);
    pParameter->setShortName(name);
    pParameter->setDescription(description);
    pParameter->setValueScaler(scaler);
    pParameter->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    pParameter->setRange(minimum, defaultValue, maximum);
    if (linked) {
        pParameter->setDefaultLinkType(EffectManifestParameter::LinkType::Linked);
    }
    return pParameter;
}

/// An on/off button
inline EffectManifestParameterPointer addButton(const EffectManifestPointer& pManifest,
        const char* pId,
        const QString& name,
        const QString& description,
        bool defaultOn = false) {
    EffectManifestParameterPointer pParameter = pManifest->addParameter();
    pParameter->setId(QString::fromLatin1(pId));
    pParameter->setName(name);
    pParameter->setShortName(name);
    pParameter->setDescription(description);
    pParameter->setValueScaler(EffectManifestParameter::ValueScaler::Toggle);
    pParameter->setUnitsHint(EffectManifestParameter::UnitsHint::Unknown);
    pParameter->setRange(0, defaultOn ? 1 : 0, 1);
    return pParameter;
}

/// The D/W knob of an effect, linked to the meta knob (the strength of the
/// Pad FX, set with LEVEL/DEPTH of the controller)
inline EffectManifestParameterPointer addDryWet(const EffectManifestPointer& pManifest,
        double defaultValue = 0.5,
        bool linked = true) {
    return addKnob(pManifest,
            "dw",
            QObject::tr("D/W"),
            QObject::tr("Dry/wet mix of the effect"),
            0,
            defaultValue,
            1,
            linked);
}

/// Follows the right half of the meta knob: unchanged up to the middle,
/// then up to its maximum (LEVEL/DEPTH past the middle adds feedback, size,
/// drive ... on top of the D/W)
inline void linkRight(const EffectManifestParameterPointer& pParameter) {
    pParameter->setDefaultLinkType(EffectManifestParameter::LinkType::LinkedRight);
}

/// Linked to the meta knob in reverse: a higher meta closes the knob (a low
/// pass that closes as the strength rises)
inline void linkInverted(const EffectManifestParameterPointer& pParameter) {
    pParameter->setDefaultLinkType(EffectManifestParameter::LinkType::Linked);
    pParameter->setDefaultLinkInversion(EffectManifestParameter::LinkInversion::Inverted);
}

// ---------------------------------------------------------------------------
// Parameters
// ---------------------------------------------------------------------------

inline double knob(const EngineEffectParameterPointer& pParameter, double fallback) {
    return pParameter ? pParameter->value() : fallback;
}

inline bool button(const EngineEffectParameterPointer& pParameter) {
    return pParameter && pParameter->toBool();
}

/// Mixes the dry input into the wet signal of the output buffer, ramping the
/// D/W over the buffer. keepDry: the Traktor curve of the delays and reverbs,
/// the dry signal stays at full level up to the middle of the knob while the
/// wet signal rises, then the dry signal fades out. Otherwise a crossfade
/// (filters, modulation and buffer effects, whose wet signal is the whole
/// sound).
inline void mixDryWet(const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        int samples,
        float* pPrevious,
        double dryWet,
        bool keepDry) {
    const float target = static_cast<float>(std::clamp(dryWet, 0.0, 1.0));
    const float start = *pPrevious < 0.0f ? target : *pPrevious;
    const float step = samples > 0 ? (target - start) / samples : 0.0f;
    float mix = start;
    for (int i = 0; i < samples; i += 2) {
        float dry;
        float wet;
        if (keepDry) {
            dry = std::min(1.0f, 2.0f - 2.0f * mix);
            wet = std::min(1.0f, 2.0f * mix);
        } else {
            dry = 1.0f - mix;
            wet = mix;
        }
        pOutput[i] = pInput[i] * dry + pOutput[i] * wet;
        pOutput[i + 1] = pInput[i + 1] * dry + pOutput[i + 1] * wet;
        mix += 2.0f * step;
    }
    *pPrevious = target;
}

/// Fades the effect in from the dry signal over the buffer in which it is
/// switched on, and out to the dry signal in the one it is switched off, so
/// switching never clicks
inline void rampFromDry(const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        int samples,
        EffectEnableState enableState) {
    const bool fadeIn = enableState == EffectEnableState::Enabling;
    if (!fadeIn && enableState != EffectEnableState::Disabling) {
        return;
    }
    const int frames = samples / 2;
    for (int frame = 0; frame < frames; ++frame) {
        const float position = frames > 1 ? static_cast<float>(frame) / (frames - 1) : 1.0f;
        const float wet = fadeIn ? position : 1.0f - position;
        const int i = frame * 2;
        pOutput[i] = pInput[i] + wet * (pOutput[i] - pInput[i]);
        pOutput[i + 1] = pInput[i + 1] + wet * (pOutput[i + 1] - pInput[i + 1]);
    }
}

/// Echo out: once the effect is switched off its wet signal (in pOutput)
/// keeps sounding over the full dry signal, like the delays and reverbs of a
/// club mixer. In the buffer in which it is switched off the dry signal rises
/// from its D/W level to full, so nothing jumps.
inline void mixTail(const CSAMPLE* pInput,
        CSAMPLE* pOutput,
        int samples,
        double dryWet,
        bool switchingOff) {
    const float mix = static_cast<float>(std::clamp(dryWet, 0.0, 1.0));
    const float wet = std::min(1.0f, 2.0f * mix);
    const float dryStart = switchingOff ? std::min(1.0f, 2.0f - 2.0f * mix) : 1.0f;
    const int frames = samples / 2;
    for (int frame = 0; frame < frames; ++frame) {
        const float position = frames > 1 ? static_cast<float>(frame) / (frames - 1) : 1.0f;
        const float dry = dryStart + (1.0f - dryStart) * position;
        const int i = frame * 2;
        pOutput[i] = pInput[i] * dry + pOutput[i] * wet;
        pOutput[i + 1] = pInput[i + 1] * dry + pOutput[i + 1] * wet;
    }
}

/// Below this a tail is silent (-80 dB)
constexpr float kTailSilence = 1e-4f;

/// Gain of the input of an effect that is being switched off: it closes over
/// the buffer in which it is switched off and stays closed for its tail
inline float tailInputGain(EffectEnableState enableState, int frame, int frames) {
    if (enableState == EffectEnableState::Disabled) {
        return 0.0f;
    }
    if (enableState == EffectEnableState::Disabling) {
        return 1.0f - static_cast<float>(frame) / std::max(1, frames);
    }
    return 1.0f;
}

// ---------------------------------------------------------------------------
// Tempo
// ---------------------------------------------------------------------------

/// Length of a beat in seconds (120 BPM without a beat grid)
inline double beatSeconds(const GroupFeatureState& features) {
    if (features.beat_length.has_value() && features.beat_length->seconds > 0.05) {
        return features.beat_length->seconds;
    }
    return 0.5;
}

/// Position inside the beat (0..1) at the first frame of the buffer, when
/// the deck has a beat grid; otherwise -1
inline double beatFractionAtBufferStart(const GroupFeatureState& features,
        int framesPerBuffer,
        double sampleRate) {
    if (!features.beat_fraction_buffer_end.has_value()) {
        return -1.0;
    }
    const double beatFrames = beatSeconds(features) * sampleRate;
    double fraction = *features.beat_fraction_buffer_end - framesPerBuffer / beatFrames;
    fraction -= std::floor(fraction);
    return fraction;
}

/// Picks one of the values by a 0..1 knob, equally spaced over the knob
template<typename T, std::size_t N>
inline T pickStep(const T (&values)[N], double knob) {
    const int index = std::clamp(static_cast<int>(knob * N), 0, static_cast<int>(N) - 1);
    return values[index];
}

/// Exponential mapping of a 0..1 knob between two positive values
inline double expMap(double knob, double low, double high) {
    return low * std::pow(high / low, std::clamp(knob, 0.0, 1.0));
}

/// Beats played since the effect started, locked to the beat grid of the
/// deck when it has one (so gates and slices fall on the beats)
struct BeatClock {
    double beats = 0.0; // at the first frame of the buffer
    double beatFrames = 22050.0;
    bool locked = false; // the deck has a beat grid
    bool started = false;

    void reset() {
        beats = 0.0;
        started = false;
    }
    /// Call once per buffer, before the frames
    void begin(const GroupFeatureState& features, int framesPerBuffer, double sampleRate) {
        beatFrames = beatSeconds(features) * sampleRate;
        const double fraction = beatFractionAtBufferStart(features, framesPerBuffer, sampleRate);
        locked = fraction >= 0.0;
        if (fraction < 0.0) {
            started = true;
            return;
        }
        if (!started) {
            beats = fraction;
            started = true;
            return;
        }
        // The grid position nearest to the running count
        const double whole = std::floor(beats);
        double best = whole + fraction;
        for (double candidate : {whole - 1.0 + fraction, whole + 1.0 + fraction}) {
            if (std::fabs(candidate - beats) < std::fabs(best - beats)) {
                best = candidate;
            }
        }
        beats = std::max(0.0, best);
    }
    /// Beats at a frame of the buffer
    double at(int frame) const {
        return beats + frame / beatFrames;
    }
    /// Call once per buffer, after the frames
    void end(int framesPerBuffer) {
        beats += framesPerBuffer / beatFrames;
    }
};

/// Fast white noise (xorshift), -1 .. 1
struct Noise {
    uint32_t state = 0x9E3779B9u;

    float next() {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        return static_cast<float>(static_cast<int32_t>(state)) * (1.0f / 2147483648.0f);
    }
};

// ---------------------------------------------------------------------------
// Smoothing
// ---------------------------------------------------------------------------

/// One pole smoother towards a target, time constant in seconds
struct Smoother {
    float value = 0.0f;
    float coefficient = 1.0f;

    void setTime(double seconds, double sampleRate) {
        coefficient = static_cast<float>(1.0 - std::exp(-1.0 / std::max(1.0, seconds * sampleRate)));
    }
    float next(float target) {
        value += coefficient * (target - value);
        return value;
    }
};

// ---------------------------------------------------------------------------
// Filters
// ---------------------------------------------------------------------------

/// Soft clip that keeps the effects from exploding with feedback
inline float softClip(float x) {
    return std::tanh(x);
}

/// Transparent at normal levels (-0.3 dB at 0.5), rounds off the peaks of a
/// resonance or a long reverb below about 1.4
inline float softLimit(float x) {
    return std::tanh(x * 0.7f) / 0.7f;
}


/// Topology preserving state variable filter (Zavalishin / Cytomic), 12 dB
struct Svf {
    float ic1 = 0.0f;
    float ic2 = 0.0f;
    float g = 0.0f;
    float k = 1.0f;
    float a1 = 0.0f;
    float a2 = 0.0f;
    float a3 = 0.0f;

    void reset() {
        ic1 = ic2 = 0.0f;
    }
    /// resonance 0..1 (self oscillation near 1)
    void set(double cutoff, double resonance, double sampleRate) {
        cutoff = std::clamp(cutoff, 10.0, sampleRate * 0.45);
        g = static_cast<float>(std::tan(kPi * cutoff / sampleRate));
        k = static_cast<float>(2.0 - 1.98 * std::clamp(resonance, 0.0, 1.0));
        a1 = 1.0f / (1.0f + g * (g + k));
        a2 = g * a1;
        a3 = g * a2;
    }
    void process(float x, float* pLow, float* pBand, float* pHigh) {
        const float v3 = x - ic2;
        const float v1 = a1 * ic1 + a2 * v3;
        const float v2 = ic2 + a2 * ic1 + a3 * v3;
        ic1 = 2.0f * v1 - ic1;
        ic2 = 2.0f * v2 - ic2;
        // Keep the state finite with extreme resonance
        if (!std::isfinite(ic1) || !std::isfinite(ic2)) {
            reset();
        }
        *pLow = v2;
        *pBand = v1;
        *pHigh = x - k * v1 - v2;
    }
    float low(float x) {
        float l, b, h;
        process(x, &l, &b, &h);
        return l;
    }
    float high(float x) {
        float l, b, h;
        process(x, &l, &b, &h);
        return h;
    }
    float band(float x) {
        float l, b, h;
        process(x, &l, &b, &h);
        return b;
    }
};

/// Four pole ladder filter (24 dB), low pass or high pass, with a saturating
/// feedback path (Huovilainen style, simplified)
struct Ladder {
    float s[4] = {0.0f, 0.0f, 0.0f, 0.0f};
    float g = 0.0f;
    float feedback = 0.0f;

    void reset() {
        s[0] = s[1] = s[2] = s[3] = 0.0f;
    }
    void set(double cutoff, double resonance, double sampleRate) {
        cutoff = std::clamp(cutoff, 10.0, sampleRate * 0.45);
        const double wc = std::tan(kPi * cutoff / sampleRate);
        g = static_cast<float>(wc / (1.0 + wc));
        // Up to just below self oscillation: a strong peak that never runs
        // away on its own
        feedback = static_cast<float>(3.3 * std::clamp(resonance, 0.0, 1.0));
    }
    float lowPass(float x) {
        const float input = std::tanh(x - feedback * s[3]);
        float y = input;
        for (float& stage : s) {
            const float v = g * (y - stage);
            const float out = v + stage;
            stage = out + v;
            y = out;
        }
        if (!std::isfinite(y)) {
            reset();
            return 0.0f;
        }
        // Make up most of the pass band gain the resonance takes (1 / (1 + k)),
        // keeping a little of the bass loss of a resonant ladder
        return softLimit(y * (1.0f + feedback * 0.8f));
    }
    float highPass(float x) {
        // Four one pole high passes with the same resonant feedback
        const float input = std::tanh(x - feedback * 0.25f * s[3]);
        float y = input;
        for (float& stage : s) {
            const float v = g * (y - stage);
            const float lp = v + stage;
            stage = lp + v;
            y = y - lp;
        }
        if (!std::isfinite(y)) {
            reset();
            return 0.0f;
        }
        return y;
    }
};

/// One pole low pass / high pass
struct OnePole {
    float z = 0.0f;
    float a = 0.0f;

    void reset() {
        z = 0.0f;
    }
    void set(double cutoff, double sampleRate) {
        a = static_cast<float>(1.0 - std::exp(-kTwoPi * std::clamp(cutoff, 5.0, sampleRate * 0.45) / sampleRate));
    }
    float low(float x) {
        z += a * (x - z);
        return z;
    }
    float high(float x) {
        return x - low(x);
    }
};

// ---------------------------------------------------------------------------
// Modulation
// ---------------------------------------------------------------------------

/// Phase oscillator 0..1
struct Lfo {
    double phase = 0.0;

    void reset(double startPhase = 0.0) {
        phase = startPhase;
    }
    void advance(double cyclesPerSample) {
        phase += cyclesPerSample;
        phase -= std::floor(phase);
    }
    static double triangle(double phase) {
        phase -= std::floor(phase);
        return phase < 0.5 ? phase * 2.0 : 2.0 - phase * 2.0;
    }
    static double sine(double phase) {
        return 0.5 - 0.5 * std::cos(kTwoPi * phase);
    }
    /// Morphs from triangle (0) to rising saw (1)
    static double shaped(double phase, double shape) {
        phase -= std::floor(phase);
        const double peak = 0.5 + 0.5 * std::clamp(shape, 0.0, 0.999);
        return phase < peak ? phase / peak : (1.0 - phase) / (1.0 - peak);
    }
};

/// Peak follower with separate attack and release times
struct EnvelopeFollower {
    float envelope = 0.0f;
    float attack = 0.0f;
    float release = 0.0f;

    void set(double attackSeconds, double releaseSeconds, double sampleRate) {
        attack = static_cast<float>(1.0 - std::exp(-1.0 / std::max(1.0, attackSeconds * sampleRate)));
        release = static_cast<float>(1.0 - std::exp(-1.0 / std::max(1.0, releaseSeconds * sampleRate)));
    }
    float process(float x) {
        const float level = std::fabs(x);
        envelope += (level > envelope ? attack : release) * (level - envelope);
        return envelope;
    }
};

/// Transient (peak) trigger: starts a sweep envelope when the signal jumps
/// above its own average, then the sweep decays
struct PeakSweep {
    EnvelopeFollower fast;
    EnvelopeFollower slow;
    float sweep = 0.0f;
    float decay = 0.0f;
    bool armed = true;

    void set(double decaySeconds, double sampleRate) {
        fast.set(0.001, 0.03, sampleRate);
        slow.set(0.05, 0.4, sampleRate);
        decay = static_cast<float>(std::exp(-1.0 / std::max(1.0, decaySeconds * sampleRate)));
    }
    /// threshold: ratio of fast over slow level that counts as a peak
    float process(float x, float threshold) {
        const float f = fast.process(x);
        const float sl = slow.process(x);
        if (armed && f > 0.02f && f > sl * threshold) {
            sweep = 1.0f;
            armed = false;
        } else if (f < sl * 1.05f) {
            armed = true;
        }
        sweep *= decay;
        return sweep;
    }
};

// ---------------------------------------------------------------------------
// Buffers
// ---------------------------------------------------------------------------

/// Stereo ring buffer with fractional (interpolated) reads
struct StereoDelayLine {
    std::vector<float> left;
    std::vector<float> right;
    int writeIndex = 0;
    int filled = 0; // frames written since the last clear

    void allocate(int frames) {
        left.assign(static_cast<std::size_t>(std::max(frames, 4)), 0.0f);
        right.assign(static_cast<std::size_t>(std::max(frames, 4)), 0.0f);
        writeIndex = 0;
        filled = 0;
    }
    /// Instant: the audio thread never zeroes seconds of samples, what was
    /// not written since reads as silence
    void clear() {
        filled = 0;
    }
    int size() const {
        return static_cast<int>(left.size());
    }
    void write(float l, float r) {
        left[static_cast<std::size_t>(writeIndex)] = l;
        right[static_cast<std::size_t>(writeIndex)] = r;
        if (++writeIndex >= size()) {
            writeIndex = 0;
        }
        if (filled < size()) {
            ++filled;
        }
    }
    /// Reads delayFrames before the next write position (linear interpolation)
    void read(double delayFrames, float* pLeft, float* pRight) const {
        const int n = size();
        delayFrames = std::clamp(delayFrames, 1.0, static_cast<double>(n - 2));
        if (delayFrames + 1.0 > filled) {
            *pLeft = *pRight = 0.0f;
            return;
        }
        double position = writeIndex - delayFrames;
        while (position < 0) {
            position += n;
        }
        const int i0 = static_cast<int>(position) % n;
        const int i1 = (i0 + 1) % n;
        const float frac = static_cast<float>(position - std::floor(position));
        *pLeft = left[static_cast<std::size_t>(i0)] +
                frac * (left[static_cast<std::size_t>(i1)] - left[static_cast<std::size_t>(i0)]);
        *pRight = right[static_cast<std::size_t>(i0)] +
                frac * (right[static_cast<std::size_t>(i1)] - right[static_cast<std::size_t>(i0)]);
    }
};

/// Captured stereo audio (a bar or two) that buffer effects play back
struct CaptureBuffer {
    std::vector<float> left;
    std::vector<float> right;
    int length = 0;   // frames captured so far
    int capacity = 0; // frames to capture

    void allocate(int frames) {
        left.assign(static_cast<std::size_t>(std::max(frames, 4)), 0.0f);
        right.assign(static_cast<std::size_t>(std::max(frames, 4)), 0.0f);
        length = 0;
        capacity = 0;
    }
    void start(int frames) {
        capacity = std::clamp(frames, 1, static_cast<int>(left.size()));
        length = 0;
    }
    bool full() const {
        return capacity > 0 && length >= capacity;
    }
    void record(float l, float r) {
        if (length < capacity) {
            left[static_cast<std::size_t>(length)] = l;
            right[static_cast<std::size_t>(length)] = r;
            ++length;
        }
    }
    /// Interpolated read inside the captured part (position in frames)
    void read(double position, float* pLeft, float* pRight) const {
        if (length < 2) {
            *pLeft = *pRight = 0.0f;
            return;
        }
        position = std::fmod(position, static_cast<double>(length));
        if (position < 0) {
            position += length;
        }
        const int i0 = static_cast<int>(position);
        const int i1 = (i0 + 1) % length;
        const float frac = static_cast<float>(position - i0);
        *pLeft = left[static_cast<std::size_t>(i0)] +
                frac * (left[static_cast<std::size_t>(i1)] - left[static_cast<std::size_t>(i0)]);
        *pRight = right[static_cast<std::size_t>(i0)] +
                frac * (right[static_cast<std::size_t>(i1)] - right[static_cast<std::size_t>(i0)]);
    }
};

/// Short fade at the edges of a repeated slice, against clicks (0..1)
inline float sliceWindow(double positionInSlice, double sliceFrames, double fadeFrames) {
    if (sliceFrames <= 2.0 * fadeFrames) {
        return 1.0f;
    }
    if (positionInSlice < fadeFrames) {
        return static_cast<float>(positionInSlice / fadeFrames);
    }
    if (positionInSlice > sliceFrames - fadeFrames) {
        return static_cast<float>(std::max(0.0, (sliceFrames - positionInSlice) / fadeFrames));
    }
    return 1.0f;
}

} // namespace djpro

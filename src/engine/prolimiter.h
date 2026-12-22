#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>

#include "util/types.h"

namespace mixxx {

/// Maximizer of the main mix (TRACK IDJ LIMITER), in the class of the mastering
/// limiters: it raises the set by GANHO and holds every peak under TETO
/// without the pumping and the distortion of a simple limiter.
///
///  - True peak: the peaks between the samples are found at 4x (a windowed
///    sinc interpolation, like a meter of ITU-R BS.1770), so the set does not
///    clip after the conversion to analog or to MP3 / AAC.
///  - Look-ahead of 3 ms: the gain goes down before the peak arrives along a
///    smooth curve (hold of the lowest gain, then a moving average over the
///    look-ahead), reaching the exact gain of the peak when it comes out.
///    No sample is ever over the ceiling and the attack makes no click.
///  - Release that follows the music: the gain comes back fast after a short
///    transient (the kick keeps its punch) and slowly while the music stays
///    dense (no pumping, no distortion of the lows). CARÁTER goes from
///    transparent (slow) to aggressive (fast, louder).
///  - Both channels share the gain, so the stereo image never moves.
///
/// Off it only delays the sound by the look-ahead (the gain stays 1), so it
/// can be switched on and off during a set without a click.
/// Engine thread: no allocations, no locks.
class ProLimiter {
  public:
    static constexpr double kLookaheadSeconds = 0.003;
    // Frames of the rings: the look-ahead at 192 kHz and the interpolation
    static constexpr std::size_t kMaxFrames = 1024;

    struct Settings {
        bool enabled = true;
        double gainDb = 0.0;      // 0 .. 12
        double ceilingDb = -1.0;  // -3 .. -0.1 (true peak)
        double character = 0.5;   // 0 transparent .. 1 aggressive
    };

    void setSampleRate(double sampleRate) {
        if (sampleRate <= 0.0 || sampleRate == m_sampleRate) {
            return;
        }
        m_sampleRate = sampleRate;
        m_lookahead = std::clamp<std::size_t>(
                static_cast<std::size_t>(std::lround(kLookaheadSeconds * sampleRate)),
                8,
                kMaxFrames / 2);
        // The sound comes out with the peak it was measured for:
        // look-ahead - 1 frames, plus the delay of the interpolation
        m_delayFrames = m_lookahead - 1 + kTruePeakDelay;
        setupTruePeak();
        setupKWeighting();
        reset();
    }

    void reset() {
        m_delay.fill(0.0f);
        m_delayPos = 0;
        for (auto& history : m_history) {
            history.fill(0.0);
        }
        m_historyPos = 0;
        m_minHead = 0;
        m_minTail = 0;
        m_frame = 0;
        m_boxRing.fill(1.0);
        m_boxPos = 0;
        m_boxSum = static_cast<double>(m_lookahead);
        m_envelope = 1.0;
        m_sustainedDb = 0.0;
        m_driveGain = -1.0;
        for (auto& stage : m_kState) {
            stage = {};
        }
        m_loudnessPower = 0.0;
    }

    /// Processes an interleaved stereo buffer in place
    void process(CSAMPLE* pBuffer, std::size_t bufferSize, const Settings& settings) {
        if (m_sampleRate <= 0.0) {
            return;
        }
        const std::size_t frames = bufferSize / 2;
        if (frames == 0) {
            return;
        }
        const double ceiling = std::pow(10.0,
                std::clamp(settings.ceilingDb, -12.0, 0.0) / 20.0);
        const double targetDrive = settings.enabled
                ? std::pow(10.0, std::clamp(settings.gainDb, 0.0, 24.0) / 20.0)
                : 1.0;
        if (m_driveGain < 0.0) {
            m_driveGain = targetDrive;
        }
        const double driveStep = (targetDrive - m_driveGain) / static_cast<double>(frames);

        // Release (seconds) between a fast and a slow time, by how long the
        // limiting has been going on (dense music) and by the character
        const double character = std::clamp(settings.character, 0.0, 1.0);
        const double fastRelease = 0.080 + (0.012 - 0.080) * character;
        const double slowRelease = 0.700 + (0.160 - 0.700) * character;
        const double density = std::clamp(m_sustainedDb / 4.0, 0.0, 1.0);
        const double release = fastRelease + (slowRelease - fastRelease) * density;
        const double releaseCoef = 1.0 - std::exp(-1.0 / (release * m_sampleRate));
        // ~1.5 s memory of the gain reduction
        const double sustainCoef = 1.0 - std::exp(-1.0 / (1.5 * m_sampleRate));
        // Short term loudness, ~3 s
        const double loudnessCoef = 1.0 - std::exp(-1.0 / (3.0 * m_sampleRate));

        double maxReductionDb = 0.0;
        for (std::size_t frame = 0; frame < frames; ++frame) {
            m_driveGain += driveStep;
            const double inLeft = pBuffer[frame * 2] * m_driveGain;
            const double inRight = pBuffer[frame * 2 + 1] * m_driveGain;

            // Peak of the frame that the interpolation is centred on,
            // including the peaks between it and its neighbour
            const double peak = std::max(truePeak(0, inLeft), truePeak(1, inRight));
            m_historyPos = (m_historyPos + 1) % kTruePeakTaps;
            const double needed = (settings.enabled && peak > ceiling) ? ceiling / peak : 1.0;

            // Lowest needed gain of the last look-ahead frames
            pushMin(needed);
            const double held = m_minValue[m_minHead];
            // Smooth attack: average of the held gains over the look-ahead
            m_boxSum += held - m_boxRing[m_boxPos];
            m_boxRing[m_boxPos] = held;
            m_boxPos = (m_boxPos + 1) % m_lookahead;
            const double attackGain = std::min(1.0, m_boxSum / static_cast<double>(m_lookahead));

            if (attackGain < m_envelope) {
                m_envelope = attackGain;
            } else {
                m_envelope += (attackGain - m_envelope) * releaseCoef;
                m_envelope = std::min(m_envelope, attackGain);
            }
            ++m_frame;

            // The delayed sound comes out with its gain
            const std::size_t writePos = m_delayPos;
            const std::size_t readPos = (m_delayPos + kMaxFrames - m_delayFrames) % kMaxFrames;
            m_delay[writePos * 2] = static_cast<CSAMPLE>(inLeft);
            m_delay[writePos * 2 + 1] = static_cast<CSAMPLE>(inRight);
            m_delayPos = (m_delayPos + 1) % kMaxFrames;
            double outLeft = m_delay[readPos * 2] * m_envelope;
            double outRight = m_delay[readPos * 2 + 1] * m_envelope;
            if (settings.enabled) {
                // Last guard: no sample over the ceiling, whatever happens
                outLeft = std::clamp(outLeft, -ceiling, ceiling);
                outRight = std::clamp(outRight, -ceiling, ceiling);
            }
            pBuffer[frame * 2] = static_cast<CSAMPLE>(outLeft);
            pBuffer[frame * 2 + 1] = static_cast<CSAMPLE>(outRight);

            const double reductionDb = m_envelope < 0.99999 ? -20.0 * std::log10(m_envelope) : 0.0;
            maxReductionDb = std::max(maxReductionDb, reductionDb);
            m_sustainedDb += (reductionDb - m_sustainedDb) * sustainCoef;

            const double kl = kWeighted(0, outLeft);
            const double kr = kWeighted(1, outRight);
            m_loudnessPower += (kl * kl + kr * kr - m_loudnessPower) * loudnessCoef;
        }
        m_reductionDb = maxReductionDb;
    }

    /// Largest gain reduction of the last buffer, in dB (0 = untouched)
    double reductionDb() const {
        return m_reductionDb;
    }
    /// Short term loudness of the output (LUFS, ~3 s)
    double loudnessLufs() const {
        return m_loudnessPower > 1e-10 ? -0.691 + 10.0 * std::log10(m_loudnessPower) : -70.0;
    }

  private:
    static constexpr int kTruePeakTaps = 16;
    static constexpr int kTruePeakPhases = 3; // between two samples, at 4x
    static constexpr std::size_t kTruePeakDelay = kTruePeakTaps / 2;

    struct Biquad {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
    };
    struct BiquadState {
        double z1 = 0.0, z2 = 0.0;
    };

    void setupTruePeak() {
        // Windowed sinc (Kaiser-like Blackman window), 4 phases of 16 taps;
        // phase 0 is the sample itself, phases 1..3 the points between
        for (int phase = 0; phase < kTruePeakPhases; ++phase) {
            const double fraction = (phase + 1) / 4.0;
            double sum = 0.0;
            for (int tap = 0; tap < kTruePeakTaps; ++tap) {
                // Taps from the oldest to the newest sample; the point lies
                // between the samples kTruePeakDelay-1 and kTruePeakDelay
                const double x = (tap - (kTruePeakTaps / 2 - 1)) - fraction;
                const double sinc = std::abs(x) < 1e-9 ? 1.0 : std::sin(M_PI * x) / (M_PI * x);
                const double position = (tap + 1.0 - fraction) / (kTruePeakTaps + 1.0);
                const double window = 0.42 - 0.5 * std::cos(2.0 * M_PI * position) +
                        0.08 * std::cos(4.0 * M_PI * position);
                m_truePeakCoefs[phase][tap] = sinc * window;
                sum += m_truePeakCoefs[phase][tap];
            }
            for (int tap = 0; tap < kTruePeakTaps; ++tap) {
                m_truePeakCoefs[phase][tap] /= sum;
            }
        }
    }

    // Stores the new sample and returns the largest of the sample
    // kTruePeakDelay-1 frames back and the 3 points after it
    double truePeak(int channel, double sample) {
        auto& history = m_history[channel];
        history[m_historyPos] = sample;
        const std::size_t oldest = (m_historyPos + 1) % kTruePeakTaps;
        double peak = std::abs(history[(oldest + kTruePeakTaps / 2 - 1) % kTruePeakTaps]);
        for (int phase = 0; phase < kTruePeakPhases; ++phase) {
            double value = 0.0;
            for (int tap = 0; tap < kTruePeakTaps; ++tap) {
                value += m_truePeakCoefs[phase][tap] * history[(oldest + tap) % kTruePeakTaps];
            }
            peak = std::max(peak, std::abs(value));
        }
        return peak;
    }

    // Sliding minimum of the last look-ahead values (monotonic queue)
    void pushMin(double value) {
        while (m_minTail != m_minHead &&
                m_minValue[(m_minTail + kMaxFrames - 1) % kMaxFrames] >= value) {
            m_minTail = (m_minTail + kMaxFrames - 1) % kMaxFrames;
        }
        m_minValue[m_minTail] = value;
        m_minFrame[m_minTail] = m_frame;
        m_minTail = (m_minTail + 1) % kMaxFrames;
        while (m_minFrame[m_minHead] + m_lookahead <= m_frame) {
            m_minHead = (m_minHead + 1) % kMaxFrames;
        }
    }

    void setupKWeighting() {
        // ITU-R BS.1770: high shelf (+4 dB at 1.5 kHz), then high pass (38 Hz)
        const double fs = m_sampleRate;
        {
            const double f0 = 1681.974450955533;
            const double gainDb = 3.999843853973347;
            const double q = 0.7071752369554196;
            const double k = std::tan(M_PI * f0 / fs);
            const double vh = std::pow(10.0, gainDb / 20.0);
            const double vb = std::pow(vh, 0.4996667741545416);
            const double a0 = 1.0 + k / q + k * k;
            m_kShelf.b0 = (vh + vb * k / q + k * k) / a0;
            m_kShelf.b1 = 2.0 * (k * k - vh) / a0;
            m_kShelf.b2 = (vh - vb * k / q + k * k) / a0;
            m_kShelf.a1 = 2.0 * (k * k - 1.0) / a0;
            m_kShelf.a2 = (1.0 - k / q + k * k) / a0;
        }
        {
            const double f0 = 38.13547087602444;
            const double q = 0.5003270373238773;
            const double k = std::tan(M_PI * f0 / fs);
            const double a0 = 1.0 + k / q + k * k;
            m_kHighPass.b0 = 1.0 / a0;
            m_kHighPass.b1 = -2.0 / a0;
            m_kHighPass.b2 = 1.0 / a0;
            m_kHighPass.a1 = 2.0 * (k * k - 1.0) / a0;
            m_kHighPass.a2 = (1.0 - k / q + k * k) / a0;
        }
    }

    static double runBiquad(const Biquad& f, BiquadState& s, double in) {
        const double out = f.b0 * in + s.z1;
        s.z1 = f.b1 * in - f.a1 * out + s.z2;
        s.z2 = f.b2 * in - f.a2 * out;
        return out;
    }

    double kWeighted(int channel, double sample) {
        const double shelved = runBiquad(m_kShelf, m_kState[channel * 2], sample);
        return runBiquad(m_kHighPass, m_kState[channel * 2 + 1], shelved);
    }

    double m_sampleRate = 0.0;
    std::size_t m_lookahead = 64;
    std::size_t m_delayFrames = 64;

    std::array<CSAMPLE, kMaxFrames * 2> m_delay{};
    std::size_t m_delayPos = 0;

    std::array<std::array<double, kTruePeakTaps>, 2> m_history{};
    std::size_t m_historyPos = 0;
    double m_truePeakCoefs[kTruePeakPhases][kTruePeakTaps] = {};

    std::array<double, kMaxFrames> m_minValue{};
    std::array<unsigned long long, kMaxFrames> m_minFrame{};
    std::size_t m_minHead = 0;
    std::size_t m_minTail = 0;
    unsigned long long m_frame = 0;

    std::array<double, kMaxFrames> m_boxRing{};
    std::size_t m_boxPos = 0;
    double m_boxSum = 0.0;

    double m_envelope = 1.0;
    double m_sustainedDb = 0.0;
    double m_driveGain = -1.0;
    double m_reductionDb = 0.0;

    Biquad m_kShelf;
    Biquad m_kHighPass;
    std::array<BiquadState, 4> m_kState{};
    double m_loudnessPower = 0.0;
};

} // namespace mixxx

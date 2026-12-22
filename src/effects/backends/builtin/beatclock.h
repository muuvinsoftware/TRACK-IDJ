#pragma once

#include <cmath>

#include "engine/effects/groupfeaturestate.h"

/// Tracks a continuous beat position (in beats) for beat-synced effects.
///
/// GroupFeatureState only reports the beat fraction at the end of each
/// buffer, so this counts beat wraps to provide a monotonic position that
/// allows patterns longer than one beat. Without beat information a free
/// running clock at kFallbackBpm is used.
class BeatClock {
  public:
    static constexpr double kFallbackBpm = 120.0;

    void reset() {
        m_lastFraction = -1.0;
        m_beatIndex = 0;
        m_freeRunningPosition = 0.0;
    }

    /// Advances the clock by one buffer. Returns the beat position of the
    /// first frame and stores the frame count per beat in pFramesPerBeat.
    double advance(const GroupFeatureState& groupFeatures,
            double sampleRate,
            int frames,
            double* pFramesPerBeat) {
        if (groupFeatures.beat_length.has_value() &&
                groupFeatures.beat_fraction_buffer_end.has_value() &&
                groupFeatures.beat_length->seconds > 0.0) {
            const double framesPerBeat = groupFeatures.beat_length->seconds * sampleRate;
            const double fraction = *groupFeatures.beat_fraction_buffer_end;
            if (m_lastFraction >= 0.0) {
                if (fraction < m_lastFraction - 0.5) {
                    // Wrapped forward into the next beat
                    ++m_beatIndex;
                } else if (fraction > m_lastFraction + 0.5) {
                    // Playing in reverse
                    --m_beatIndex;
                }
            }
            m_lastFraction = fraction;
            *pFramesPerBeat = framesPerBeat;
            const double endPosition = static_cast<double>(m_beatIndex) + fraction;
            m_freeRunningPosition = endPosition;
            return endPosition - frames / framesPerBeat;
        }
        const double framesPerBeat = sampleRate * 60.0 / kFallbackBpm;
        *pFramesPerBeat = framesPerBeat;
        const double startPosition = m_freeRunningPosition;
        m_freeRunningPosition += frames / framesPerBeat;
        m_lastFraction = -1.0;
        return startPosition;
    }

    /// Fractional part in [0, 1) that also works for negative positions.
    static double fract(double value) {
        return value - std::floor(value);
    }

    /// Rounds a length in beats to the nearest power-of-two division
    /// (…, 1/8, 1/4, 1/2, 1, 2, …) and optionally converts it to triplets.
    static double quantizeLength(double beats, bool triplet) {
        double quantized = std::pow(2.0, std::round(std::log2(beats)));
        if (triplet) {
            quantized *= 2.0 / 3.0;
        }
        return quantized;
    }

  private:
    double m_lastFraction = -1.0;
    long long m_beatIndex = 0;
    double m_freeRunningPosition = 0.0;
};

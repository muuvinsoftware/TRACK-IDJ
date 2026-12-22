#pragma once

#include <cmath>
#include <cstddef>

#include "util/types.h"

namespace mixxx {

// Mono bass of the main mix: below the corner frequency the difference
// between left and right (the "side" of the lows) is taken out, so the lows
// of two tracks played together sum in the center instead of reinforcing
// and cancelling each other (wide synths, reverbs). The center (mid) of the
// mix is never touched, and above the corner everything stays stereo: no
// frequency is cut and no level is lowered.
//
// It fades in and out smoothly (amount 0 .. 1). Engine thread: no
// allocations, no locks.
class MonoBass {
  public:
    // Lows below this are made mono (the range of kicks and sub basses)
    static constexpr double kCornerHz = 120.0;
    // Time to fade fully in or out
    static constexpr double kFadeSeconds = 0.8;

    void setSampleRate(double sampleRate) {
        if (sampleRate <= 0.0 || sampleRate == m_sampleRate) {
            return;
        }
        m_sampleRate = sampleRate;
        // The high pass of a Linkwitz-Riley crossover of 4th order (two
        // second order Butterworth high passes): what it lets through of the
        // side is exactly the side above the corner, with no bump around it
        const double k = std::tan(M_PI * kCornerHz / sampleRate);
        const double q = M_SQRT1_2;
        const double norm = 1.0 / (1.0 + k / q + k * k);
        m_b0 = norm;
        m_b1 = -2.0 * m_b0;
        m_b2 = m_b0;
        m_a1 = 2.0 * (k * k - 1.0) * norm;
        m_a2 = (1.0 - k / q + k * k) * norm;
        m_step = 1.0 / (kFadeSeconds * sampleRate);
        reset();
    }

    // Processes an interleaved stereo buffer in place. On: fades in;
    // off: fades out and then does nothing at all
    void process(CSAMPLE* pBuffer, std::size_t bufferSize, bool on) {
        if (m_sampleRate <= 0.0) {
            return;
        }
        if (!on && m_amount <= 0.0) {
            return;
        }
        const double target = on ? 1.0 : 0.0;
        for (std::size_t i = 0; i + 1 < bufferSize; i += 2) {
            if (m_amount < target) {
                m_amount = std::fmin(target, m_amount + m_step);
            } else if (m_amount > target) {
                m_amount = std::fmax(target, m_amount - m_step);
            }
            const double left = pBuffer[i];
            const double right = pBuffer[i + 1];
            const double mid = 0.5 * (left + right);
            const double side = 0.5 * (left - right);
            // The side above the corner only: the lows keep only their
            // center (what a mono club sub plays anyway); the mid, where
            // the kicks and basses are, is untouched
            const double highSide = stage(side, m_z1a, m_z2a, m_z1b, m_z2b);
            const double newSide = side + (highSide - side) * m_amount;
            pBuffer[i] = static_cast<CSAMPLE>(mid + newSide);
            pBuffer[i + 1] = static_cast<CSAMPLE>(mid - newSide);
        }
        if (m_amount <= 0.0) {
            reset();
        }
    }

  private:
    double stage(double in, double& z1a, double& z2a, double& z1b, double& z2b) const {
        // Transposed direct form II, two biquads in a row
        const double a = m_b0 * in + z1a;
        z1a = m_b1 * in - m_a1 * a + z2a;
        z2a = m_b2 * in - m_a2 * a;
        const double b = m_b0 * a + z1b;
        z1b = m_b1 * a - m_a1 * b + z2b;
        z2b = m_b2 * a - m_a2 * b;
        return b;
    }
    void reset() {
        m_z1a = m_z2a = m_z1b = m_z2b = 0.0;
    }

    double m_sampleRate = 0.0;
    double m_b0 = 0.0;
    double m_b1 = 0.0;
    double m_b2 = 0.0;
    double m_a1 = 0.0;
    double m_a2 = 0.0;
    double m_z1a = 0.0;
    double m_z2a = 0.0;
    double m_z1b = 0.0;
    double m_z2b = 0.0;
    double m_amount = 0.0;
    double m_step = 0.0;
};

} // namespace mixxx

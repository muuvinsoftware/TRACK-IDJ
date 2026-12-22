#include "engine/channels/trackidjstemfx.h"

#include <algorithm>
#include <cmath>

#include "util/math.h"
#include "util/sample.h"

namespace {

// Buffers are sized for 48 kHz; at higher rates the times are clamped
constexpr SINT kEchoMaxFrames = 48000;      // 1 s
constexpr SINT kRollMaxFrames = 24000;      // 0.5 s
constexpr double kEchoBeats = 0.75;         // dotted eighth
constexpr double kEchoFallbackSeconds = 0.375;
constexpr CSAMPLE_GAIN kEchoFeedback = 0.5f;
constexpr CSAMPLE_GAIN kEchoWet = 0.7f;
constexpr double kRollBeats = 0.25;
constexpr double kRollFallbackSeconds = 0.125;
constexpr SINT kRollFadeFrames = 64;
constexpr double kFilterCutoffHz = 500.0;
constexpr double kFilterQ = 1.6;
constexpr CSAMPLE_GAIN kReverbWet = 0.8f;
constexpr double kReverbTailSeconds = 5.0;

// Linear ramp from a to b over the buffer, value at frame i of n
inline CSAMPLE_GAIN ramp(CSAMPLE_GAIN a, CSAMPLE_GAIN b, SINT i, SINT n) {
    return a + (b - a) * static_cast<CSAMPLE_GAIN>(i + 1) / static_cast<CSAMPLE_GAIN>(n);
}

} // namespace

TrackIdjStemFx::TrackIdjStemFx()
        : m_echoBuffer(kEchoMaxFrames * 2),
          m_echoWrite(0),
          m_echoSend(0.0f),
          m_echoTailFrames(0),
          m_rollBuffer(kRollMaxFrames * 2),
          m_rollActive(false),
          m_rollLength(0),
          m_rollRecorded(0),
          m_rollPos(0),
          m_rollMix(0.0f),
          m_filterRate(0.0),
          m_b0(1.0),
          m_b1(0.0),
          m_b2(0.0),
          m_a1(0.0),
          m_a2(0.0),
          m_filterMix(0.0f),
          m_reverbRate(48000.0f),
          m_reverbSend(0.0f),
          m_reverbTailFrames(0),
          m_wet(kMaxEngineFrames * 2) {
    m_reverb.init(m_reverbRate);
    reset();
}

void TrackIdjStemFx::reset() {
    m_echoBuffer.clear();
    m_echoWrite = 0;
    m_echoSend = 0.0f;
    m_echoTailFrames = 0;
    m_rollActive = false;
    m_rollMix = 0.0f;
    for (int ch = 0; ch < 2; ++ch) {
        m_x1[ch] = m_x2[ch] = m_y1[ch] = m_y2[ch] = 0.0;
    }
    m_filterMix = 0.0f;
    m_reverbSend = 0.0f;
    m_reverbTailFrames = 0;
    m_reverb.activate();
}

void TrackIdjStemFx::process(CSAMPLE* pStereo,
        SINT numFrames,
        Type type,
        mixxx::audio::SampleRate sampleRate,
        double beatFrames) {
    if (numFrames <= 0 || !sampleRate.isValid() ||
            numFrames > static_cast<SINT>(kMaxEngineFrames)) {
        return;
    }
    const double rate = sampleRate.toDouble();
    // Order of a DJ chain: roll and filter shape the stem, echo and reverb
    // are sends added to it
    processRoll(pStereo, numFrames, type == Type::Roll, beatFrames, rate);
    processFilter(pStereo, numFrames, type == Type::Filter, rate);
    processEcho(pStereo, numFrames, type == Type::Echo, beatFrames, rate);
    processReverb(pStereo, numFrames, type == Type::Reverb, rate);
}

void TrackIdjStemFx::processEcho(
        CSAMPLE* pStereo, SINT numFrames, bool on, double beatFrames, double rate) {
    const CSAMPLE_GAIN sendNew = on ? 1.0f : 0.0f;
    if (sendNew == 0.0f && m_echoSend == 0.0f && m_echoTailFrames <= 0) {
        return;
    }
    const double delaySeconds = beatFrames > 0.0
            ? beatFrames * kEchoBeats / rate
            : kEchoFallbackSeconds;
    const SINT delay = std::clamp<SINT>(
            static_cast<SINT>(std::lround(delaySeconds * rate)), 1, kEchoMaxFrames - 1);
    CSAMPLE* pBuf = m_echoBuffer.data();
    for (SINT i = 0; i < numFrames; ++i) {
        const CSAMPLE_GAIN send = ramp(m_echoSend, sendNew, i, numFrames);
        SINT read = m_echoWrite - delay;
        if (read < 0) {
            read += kEchoMaxFrames;
        }
        for (int ch = 0; ch < 2; ++ch) {
            const CSAMPLE in = pStereo[2 * i + ch];
            const CSAMPLE echo = pBuf[2 * read + ch];
            pBuf[2 * m_echoWrite + ch] = in * send + echo * kEchoFeedback;
            pStereo[2 * i + ch] = in + echo * kEchoWet;
        }
        if (++m_echoWrite >= kEchoMaxFrames) {
            m_echoWrite = 0;
        }
    }
    m_echoSend = sendNew;
    if (on) {
        // 0.5^12: the repeats ring out below -70 dB
        m_echoTailFrames = 12 * delay;
    } else {
        m_echoTailFrames -= numFrames;
    }
}

void TrackIdjStemFx::processRoll(
        CSAMPLE* pStereo, SINT numFrames, bool on, double beatFrames, double rate) {
    if (on && !m_rollActive) {
        const double seconds = beatFrames > 0.0
                ? beatFrames * kRollBeats / rate
                : kRollFallbackSeconds;
        m_rollLength = std::clamp<SINT>(static_cast<SINT>(std::lround(seconds * rate)),
                4 * kRollFadeFrames,
                kRollMaxFrames);
        m_rollRecorded = 0;
        m_rollPos = 0;
        m_rollActive = true;
        m_rollMix = 1.0f;
    }
    if (!m_rollActive) {
        return;
    }
    const CSAMPLE_GAIN mixNew = on ? 1.0f : 0.0f;
    CSAMPLE* pBuf = m_rollBuffer.data();
    for (SINT i = 0; i < numFrames; ++i) {
        const CSAMPLE_GAIN mix = ramp(m_rollMix, mixNew, i, numFrames);
        for (int ch = 0; ch < 2; ++ch) {
            const CSAMPLE live = pStereo[2 * i + ch];
            CSAMPLE roll;
            if (m_rollRecorded < m_rollLength) {
                // First pass: the stem itself, stored with its end faded so
                // the loop joins without a click
                const SINT toEnd = m_rollLength - m_rollRecorded;
                const CSAMPLE_GAIN fadeOut = toEnd < kRollFadeFrames
                        ? static_cast<CSAMPLE_GAIN>(toEnd) / kRollFadeFrames
                        : 1.0f;
                roll = live * fadeOut;
                const CSAMPLE_GAIN fadeIn = m_rollRecorded < kRollFadeFrames
                        ? static_cast<CSAMPLE_GAIN>(m_rollRecorded) / kRollFadeFrames
                        : 1.0f;
                pBuf[2 * m_rollRecorded + ch] = live * fadeOut * fadeIn;
            } else {
                roll = pBuf[2 * m_rollPos + ch];
            }
            pStereo[2 * i + ch] = live * (1.0f - mix) + roll * mix;
        }
        if (m_rollRecorded < m_rollLength) {
            ++m_rollRecorded;
        } else if (++m_rollPos >= m_rollLength) {
            m_rollPos = 0;
        }
    }
    m_rollMix = mixNew;
    if (!on) {
        m_rollActive = false;
    }
}

void TrackIdjStemFx::processFilter(CSAMPLE* pStereo, SINT numFrames, bool on, double rate) {
    const CSAMPLE_GAIN mixNew = on ? 1.0f : 0.0f;
    if (mixNew == 0.0f && m_filterMix == 0.0f) {
        return;
    }
    if (rate != m_filterRate) {
        // RBJ cookbook low pass
        const double w0 = 2.0 * M_PI * std::min(kFilterCutoffHz, rate * 0.45) / rate;
        const double alpha = std::sin(w0) / (2.0 * kFilterQ);
        const double cosw = std::cos(w0);
        const double a0 = 1.0 + alpha;
        m_b0 = (1.0 - cosw) / 2.0 / a0;
        m_b1 = (1.0 - cosw) / a0;
        m_b2 = m_b0;
        m_a1 = -2.0 * cosw / a0;
        m_a2 = (1.0 - alpha) / a0;
        m_filterRate = rate;
    }
    if (m_filterMix == 0.0f) {
        // Starts from silence, never from an old state
        for (int ch = 0; ch < 2; ++ch) {
            m_x1[ch] = m_x2[ch] = m_y1[ch] = m_y2[ch] = 0.0;
        }
    }
    for (SINT i = 0; i < numFrames; ++i) {
        const CSAMPLE_GAIN mix = ramp(m_filterMix, mixNew, i, numFrames);
        for (int ch = 0; ch < 2; ++ch) {
            const double x = pStereo[2 * i + ch];
            const double y = m_b0 * x + m_b1 * m_x1[ch] + m_b2 * m_x2[ch] -
                    m_a1 * m_y1[ch] - m_a2 * m_y2[ch];
            m_x2[ch] = m_x1[ch];
            m_x1[ch] = x;
            m_y2[ch] = m_y1[ch];
            m_y1[ch] = y;
            pStereo[2 * i + ch] = static_cast<CSAMPLE>(x * (1.0 - mix) + y * mix);
        }
    }
    m_filterMix = mixNew;
}

void TrackIdjStemFx::processReverb(CSAMPLE* pStereo, SINT numFrames, bool on, double rate) {
    const CSAMPLE_GAIN sendNew = on ? 1.0f : 0.0f;
    if (sendNew == 0.0f && m_reverbSend == 0.0f && m_reverbTailFrames <= 0) {
        return;
    }
    if (static_cast<float>(rate) != m_reverbRate) {
        m_reverbRate = static_cast<float>(rate);
        m_reverb.setSamplerate(m_reverbRate);
    }
    // bandwidth, decay, damping like a medium plate
    m_reverb.processBuffer(pStereo,
            m_wet.data(),
            static_cast<uint>(numFrames * 2),
            0.9f,
            0.6f,
            0.35f,
            sendNew,
            m_reverbSend);
    SampleUtil::addWithGain(pStereo, m_wet.data(), kReverbWet, numFrames * 2);
    m_reverbSend = sendNew;
    if (on) {
        m_reverbTailFrames = static_cast<SINT>(kReverbTailSeconds * rate);
    } else {
        m_reverbTailFrames -= numFrames;
    }
}

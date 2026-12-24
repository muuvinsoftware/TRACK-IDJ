#include "engine/bufferscalers/enginebufferscalesinc.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

#include "engine/readaheadmanager.h"
#include "moc_enginebufferscalesinc.cpp"
#include "util/sample.h"

namespace {

// Half length of the kernel at normal speed, in source frames (32 taps)
constexpr int kHalfTaps = 16;
// Table points per source frame (the kernel is read between them linearly)
constexpr int kTableResolution = 512;
// Kaiser window shape: about 90 dB of stop band
constexpr double kKaiserBeta = 8.6;
// Cut-off as a share of the Nyquist frequency: keeps the transition band of
// the kernel below Nyquist (at 44.1 kHz the band is flat to about 21 kHz)
constexpr double kCutoff = 0.955;
// Widest kernel radius, at the highest speed
const int kMaxRadius = static_cast<int>(
        std::ceil(kHalfTaps * EngineBufferScaleSinc::kMaxRate / kCutoff)) + 1;
// Frames asked from the read ahead manager at a time
constexpr SINT kReadChunkFrames = 1024;
// Room in the input buffer, in frames: the largest engine buffer at the
// highest speed, plus the kernel on both sides
constexpr SINT kInputCapacityFrames = 16384 * 3 + 512;

// Zeroth order modified Bessel function of the first kind (for the window)
double besselI0(double x) {
    double sum = 1.0;
    double term = 1.0;
    const double halfX = x / 2.0;
    for (int k = 1; k < 40; ++k) {
        term *= (halfX / k) * (halfX / k);
        sum += term;
        if (term < sum * 1e-12) {
            break;
        }
    }
    return sum;
}

// The prototype kernel h(t) = sinc(t) * kaiser(t / kHalfTaps), sampled from
// t = 0 to kHalfTaps (it is symmetric). Built once, outside the audio thread.
struct KernelTable {
    std::array<float, kHalfTaps * kTableResolution + 2> values{};

    KernelTable() {
        const double norm = besselI0(kKaiserBeta);
        for (std::size_t i = 0; i < values.size(); ++i) {
            const double t = static_cast<double>(i) / kTableResolution;
            if (t >= kHalfTaps) {
                values[i] = 0.0f;
                continue;
            }
            const double sinc = t == 0.0 ? 1.0 : std::sin(M_PI * t) / (M_PI * t);
            const double r = t / kHalfTaps;
            const double window = besselI0(kKaiserBeta * std::sqrt(1.0 - r * r)) / norm;
            values[i] = static_cast<float>(sinc * window);
        }
    }

    // h(|t|), t in table units of source frames
    inline float at(double t) const {
        t = std::fabs(t) * kTableResolution;
        const auto index = static_cast<std::size_t>(t);
        if (index + 1 >= values.size()) {
            return 0.0f;
        }
        const auto frac = static_cast<float>(t - static_cast<double>(index));
        return values[index] + frac * (values[index + 1] - values[index]);
    }
};

const KernelTable& kernelTable() {
    static const KernelTable s_table;
    return s_table;
}

} // namespace

EngineBufferScaleSinc::EngineBufferScaleSinc(ReadAheadManager* pReadAheadManager)
        : m_pReadAheadManager(pReadAheadManager),
          m_inputFrames(0),
          m_position(0.0),
          m_weights(static_cast<std::size_t>(2 * kMaxRadius + 2), 0.0f),
          m_bClear(true),
          m_dRate(1.0),
          m_dOldRate(1.0) {
    // The table is built here, never in the audio thread
    kernelTable();
    onSignalChanged();
    clear();
}

EngineBufferScaleSinc::~EngineBufferScaleSinc() = default;

void EngineBufferScaleSinc::onSignalChanged() {
    // Only grows (stems need 8 channels): no allocation in the audio thread
    // once the largest signal was seen
    const auto channels = static_cast<std::size_t>(getOutputSignal().getChannelCount());
    const std::size_t needed = static_cast<std::size_t>(kInputCapacityFrames) *
            std::max<std::size_t>(channels, 2);
    if (m_input.size() < needed) {
        m_input.assign(needed, 0.0f);
    }
}

void EngineBufferScaleSinc::setScaleParameters(double base_rate,
        double* pTempoRatio,
        double* pPitchRatio) {
    Q_UNUSED(pPitchRatio);
    m_dOldRate = m_dRate;
    m_dRate = base_rate * *pTempoRatio;
}

void EngineBufferScaleSinc::clear() {
    m_bClear = true;
    // Silence before the first frame: the kernel needs history
    const int channels = getOutputSignal().getChannelCount();
    m_inputFrames = kMaxRadius;
    std::fill(m_input.begin(),
            m_input.begin() + static_cast<std::ptrdiff_t>(m_inputFrames) * channels,
            0.0f);
    m_position = static_cast<double>(kMaxRadius);
}

void EngineBufferScaleSinc::fillInput(SINT lastFrame, double rate) {
    const int channels = getOutputSignal().getChannelCount();
    const SINT capacityFrames = static_cast<SINT>(m_input.size()) / channels;
    int failedReads = 0;
    while (m_inputFrames <= lastFrame) {
        const SINT room = capacityFrames - m_inputFrames;
        if (room <= 0) {
            break;
        }
        const SINT frames = std::min<SINT>(kReadChunkFrames, room);
        CSAMPLE* pDest = m_input.data() + static_cast<std::ptrdiff_t>(m_inputFrames) * channels;
        const SINT samples = m_pReadAheadManager->getNextSamples(
                rate, pDest, frames * channels, getOutputSignal().getChannelCount());
        if (samples <= 0) {
            // A loop or the end of the track may deliver nothing once; after
            // that the missing frames are silence (never an endless loop)
            if (++failedReads > 1) {
                const SINT missing = std::min<SINT>(lastFrame + 1 - m_inputFrames, room);
                std::fill(pDest, pDest + static_cast<std::ptrdiff_t>(missing) * channels, 0.0f);
                m_inputFrames += missing;
                return;
            }
            continue;
        }
        m_inputFrames += samples / channels;
    }
}

void EngineBufferScaleSinc::compact() {
    const int channels = getOutputSignal().getChannelCount();
    const SINT keepFrom = static_cast<SINT>(std::floor(m_position)) - kMaxRadius;
    if (keepFrom <= 0) {
        return;
    }
    const SINT drop = std::min(keepFrom, m_inputFrames);
    const SINT remaining = m_inputFrames - drop;
    if (remaining > 0) {
        std::memmove(m_input.data(),
                m_input.data() + static_cast<std::ptrdiff_t>(drop) * channels,
                static_cast<std::size_t>(remaining) * channels * sizeof(CSAMPLE));
    }
    m_inputFrames = remaining;
    m_position -= static_cast<double>(drop);
}

double EngineBufferScaleSinc::scaleBuffer(
        CSAMPLE* pOutputBuffer,
        SINT iOutputBufferSize) {
    const int channels = getOutputSignal().getChannelCount();
    const SINT outputFrames = iOutputBufferSize / channels;
    if (outputFrames <= 0) {
        return 0.0;
    }
    if (m_bClear) {
        // A fresh start does not ramp the speed
        m_dOldRate = m_dRate;
        m_bClear = false;
    }
    // Forward only (EngineBuffer never gives this scaler another rate)
    const double rateOld = std::clamp(std::fabs(m_dOldRate), 0.0, kMaxRate);
    const double rateNew = std::clamp(std::fabs(m_dRate), 0.0, kMaxRate);
    m_dOldRate = m_dRate;
    const double rateStep = (rateNew - rateOld) / static_cast<double>(outputFrames);
    // Source frames played by this buffer. Not taken from m_position:
    // compact() moves it back when it drops the frames already played
    double framesRead = 0.0;
    const KernelTable& table = kernelTable();

    // Exactly 1.0 on a whole frame: the source is copied bit for bit
    if (rateOld == 1.0 && rateNew == 1.0 && m_position == std::floor(m_position)) {
        const auto first = static_cast<SINT>(m_position);
        fillInput(first + outputFrames - 1, 1.0);
        const SINT available = std::max<SINT>(0, std::min(outputFrames, m_inputFrames - first));
        std::memcpy(pOutputBuffer,
                m_input.data() + static_cast<std::ptrdiff_t>(first) * channels,
                static_cast<std::size_t>(available) * channels * sizeof(CSAMPLE));
        SampleUtil::clear(pOutputBuffer + available * channels,
                (outputFrames - available) * channels);
        m_position += static_cast<double>(outputFrames);
        compact();
        return static_cast<double>(outputFrames);
    }

    double rate = rateOld;
    for (SINT frame = 0; frame < outputFrames; ++frame) {
        // Faster than the source: the cut-off follows the speed, so nothing
        // above the new Nyquist frequency folds back into the audio
        const double cutoff = rate > 1.0 ? kCutoff / rate : kCutoff;
        const int radius = std::min(kMaxRadius,
                static_cast<int>(std::ceil(kHalfTaps / cutoff)));
        const double floorPosition = std::floor(m_position);
        const auto center = static_cast<SINT>(floorPosition);
        const double frac = m_position - floorPosition;
        fillInput(center + radius, std::max(rate, 0.01));

        // Weights of the taps center - radius + 1 .. center + radius
        float weightSum = 0.0f;
        const int taps = 2 * radius;
        for (int k = 0; k < taps; ++k) {
            const double distance = (static_cast<double>(k - radius + 1) - frac) * cutoff;
            const float weight = table.at(distance);
            m_weights[static_cast<std::size_t>(k)] = weight;
            weightSum += weight;
        }
        const float normalize = weightSum != 0.0f ? 1.0f / weightSum : 0.0f;

        const CSAMPLE* pFirst = m_input.data() +
                static_cast<std::ptrdiff_t>(center - radius + 1) * channels;
        CSAMPLE* pOut = pOutputBuffer + static_cast<std::ptrdiff_t>(frame) * channels;
        if (channels == 2) {
            float left = 0.0f;
            float right = 0.0f;
            for (int k = 0; k < taps; ++k) {
                const float weight = m_weights[static_cast<std::size_t>(k)];
                left += weight * pFirst[2 * k];
                right += weight * pFirst[2 * k + 1];
            }
            pOut[0] = left * normalize;
            pOut[1] = right * normalize;
        } else {
            for (int channel = 0; channel < channels; ++channel) {
                float sum = 0.0f;
                for (int k = 0; k < taps; ++k) {
                    sum += m_weights[static_cast<std::size_t>(k)] *
                            pFirst[static_cast<std::ptrdiff_t>(k) * channels + channel];
                }
                pOut[channel] = sum * normalize;
            }
        }

        m_position += rate;
        framesRead += rate;
        rate += rateStep;
        // Drop what is not needed before the buffer fills up
        if (m_inputFrames > kInputCapacityFrames - 4 * kReadChunkFrames) {
            compact();
        }
    }
    compact();
    return framesRead;
}

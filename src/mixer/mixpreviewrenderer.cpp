#include "mixer/mixpreviewrenderer.h"

#include <rubberband/RubberBandStretcher.h>

#include <QFile>
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <cstring>

#include "sources/audiosourcestereoproxy.h"
#include "sources/soundsourceproxy.h"
#include "track/track.h"
#include "util/samplebuffer.h"

namespace mixxx {
namespace mixpreview {

namespace {

constexpr SINT kChunkFrames = 8192;
// Beats of the preview: before, both together, after
constexpr double kBefore = 16.0;
constexpr double kTogether = 32.0;
constexpr double kAfter = 16.0;
constexpr double kBeats = kBefore + kTogether + kAfter;

struct Audio {
    std::vector<float> left;
    std::vector<float> right;
    double sampleRate = 0.0;
};

AudioSourcePointer openStereo(const TrackPointer& pTrack) {
    AudioSource::OpenParams params;
    params.setChannelCount(audio::ChannelCount::stereo());
    AudioSourcePointer pSource = SoundSourceProxy(pTrack).openAudioSource(params);
    if (pSource && pSource->getSignalInfo().getChannelCount() != 2) {
        pSource = AudioSourceStereoProxy::create(pSource, kChunkFrames);
    }
    return pSource;
}

/// A piece of a track, silent where the file has no audio
Audio read(const Side& side) {
    Audio audio;
    const AudioSourcePointer pSource = openStereo(side.pTrack);
    if (!pSource || side.lengthFrames < 1) {
        return audio;
    }
    const SINT start = static_cast<SINT>(std::llround(side.startFrame));
    const SINT length = static_cast<SINT>(std::llround(side.lengthFrames));
    audio.left.assign(length, 0.0f);
    audio.right.assign(length, 0.0f);
    IndexRange remaining = intersect(
            IndexRange::forward(start, length), pSource->frameIndexRange());
    SampleBuffer buffer(kChunkFrames * 2);
    while (!remaining.empty()) {
        const IndexRange chunk = remaining.splitAndShrinkFront(
                std::min(kChunkFrames, remaining.length()));
        const auto frames = pSource->readSampleFrames(
                WritableSampleFrames(chunk, SampleBuffer::WritableSlice(buffer)));
        const SINT count = frames.frameIndexRange().length();
        if (count <= 0) {
            break;
        }
        const SINT offset = frames.frameIndexRange().start() - start;
        for (SINT i = 0; i < count; ++i) {
            audio.left[offset + i] = frames.readableData()[2 * i];
            audio.right[offset + i] = frames.readableData()[2 * i + 1];
        }
    }
    audio.sampleRate = pSource->getSignalInfo().getSampleRate().toDouble();
    return audio;
}

/// Exactly `length` frames long at `sampleRate`, in the original key
Audio stretch(const Audio& in, std::size_t length, double sampleRate) {
    using RubberBand::RubberBandStretcher;
    Audio out;
    out.sampleRate = sampleRate;
    const double ratio = static_cast<double>(length) / in.left.size();
    const double pitch = in.sampleRate / sampleRate;
    if (std::abs(ratio - 1.0) < 1e-6 && std::abs(pitch - 1.0) < 1e-6) {
        out.left = in.left;
        out.right = in.right;
    } else {
        RubberBandStretcher stretcher(static_cast<std::size_t>(sampleRate),
                2,
                RubberBandStretcher::OptionProcessOffline |
                        RubberBandStretcher::OptionEngineFiner |
                        RubberBandStretcher::OptionWindowShort |
                        RubberBandStretcher::OptionThreadingNever |
                        RubberBandStretcher::OptionChannelsTogether,
                ratio,
                pitch);
        stretcher.setExpectedInputDuration(in.left.size());
        stretcher.setMaxProcessSize(kChunkFrames);
        const auto feed = [&](bool study) {
            for (std::size_t at = 0; at < in.left.size(); at += kChunkFrames) {
                const std::size_t count =
                        std::min<std::size_t>(kChunkFrames, in.left.size() - at);
                const float* channels[2] = {in.left.data() + at, in.right.data() + at};
                const bool last = at + count >= in.left.size();
                if (study) {
                    stretcher.study(channels, count, last);
                    continue;
                }
                stretcher.process(channels, count, last);
                while (stretcher.available() > 0) {
                    const std::size_t ready = stretcher.available();
                    const std::size_t old = out.left.size();
                    out.left.resize(old + ready);
                    out.right.resize(old + ready);
                    float* target[2] = {out.left.data() + old, out.right.data() + old};
                    const std::size_t got = stretcher.retrieve(target, ready);
                    out.left.resize(old + got);
                    out.right.resize(old + got);
                }
            }
        };
        feed(true);
        feed(false);
    }
    out.left.resize(length, 0.0f);
    out.right.resize(length, 0.0f);
    return out;
}

/// The lows of a channel (two one-pole filters), the rest is what is left
class LowSplit {
  public:
    explicit LowSplit(double sampleRate)
            : m_k(static_cast<float>(1.0 - std::exp(-2.0 * M_PI * 220.0 / sampleRate))) {
    }
    float low(float in) {
        m_a += m_k * (in - m_a);
        m_b += m_k * (m_a - m_b);
        return m_b;
    }

  private:
    const float m_k;
    float m_a = 0.0f;
    float m_b = 0.0f;
};

} // namespace

QString render(const Side& out, const Side& in, const QString& wavPath) {
    const Audio first = read(out);
    const Audio nextRaw = read(in);
    if (first.left.empty() || first.sampleRate <= 0 || nextRaw.left.empty() ||
            nextRaw.sampleRate <= 0) {
        return QStringLiteral("File not found");
    }
    const std::size_t total = first.left.size();
    const double beat = total / kBeats;
    const std::size_t entry = static_cast<std::size_t>(std::llround(kBefore * beat));
    const Audio next = stretch(nextRaw, total - entry, first.sampleRate);

    const float gainOut = static_cast<float>(
            std::clamp(out.pTrack->getReplayGain().getRatio(), 0.25, 4.0));
    const float gainIn = static_cast<float>(
            std::clamp(in.pTrack->getReplayGain().getRatio(), 0.25, 4.0));
    std::vector<float> mix(total * 2);
    LowSplit lowOut[2] = {LowSplit(first.sampleRate), LowSplit(first.sampleRate)};
    LowSplit lowIn[2] = {LowSplit(first.sampleRate), LowSplit(first.sampleRate)};
    float peak = 0.0f;
    for (std::size_t i = 0; i < total; ++i) {
        const double b = i / beat;
        // The next track comes up in 16 beats, the bass changes hands in
        // one beat, the track playing leaves in the last 16
        const double up = std::clamp((b - kBefore) / 16.0, 0.0, 1.0);
        const double down = 1.0 -
                std::clamp((b - kBefore - kTogether / 2) / (kTogether / 2), 0.0, 1.0);
        const double swap = std::clamp(b - (kBefore + kTogether / 2) + 0.5, 0.0, 1.0);
        const float levelIn = gainIn * static_cast<float>(std::sin(up * M_PI_2));
        const float levelOut = gainOut * static_cast<float>(std::sin(down * M_PI_2));
        for (int channel = 0; channel < 2; ++channel) {
            const float a = channel == 0 ? first.left[i] : first.right[i];
            const float c = i < entry ? 0.0f
                                      : (channel == 0 ? next.left[i - entry]
                                                      : next.right[i - entry]);
            const float aLow = lowOut[channel].low(a);
            const float cLow = lowIn[channel].low(c);
            const float sample = levelOut * (a - static_cast<float>(swap) * aLow) +
                    levelIn * (c - static_cast<float>(1.0 - swap) * cLow);
            mix[2 * i + channel] = sample;
            peak = std::max(peak, std::abs(sample));
        }
    }
    const float scale = peak > 0.97f ? 0.97f / peak : 1.0f;
    // 5 ms at both ends without a click
    const std::size_t edge = static_cast<std::size_t>(first.sampleRate * 0.005);

    const quint32 dataSize = static_cast<quint32>(total * 4);
    QByteArray bytes(44 + static_cast<int>(dataSize), Qt::Uninitialized);
    char* p = bytes.data();
    const auto put16 = [&p](quint16 value) {
        qToLittleEndian(value, p);
        p += 2;
    };
    const auto put32 = [&p](quint32 value) {
        qToLittleEndian(value, p);
        p += 4;
    };
    const auto putText = [&p](const char* text) {
        std::memcpy(p, text, 4);
        p += 4;
    };
    const quint32 rate = static_cast<quint32>(std::lround(first.sampleRate));
    putText("RIFF");
    put32(36 + dataSize);
    putText("WAVE");
    putText("fmt ");
    put32(16);
    put16(1);
    put16(2);
    put32(rate);
    put32(rate * 4);
    put16(4);
    put16(16);
    putText("data");
    put32(dataSize);
    for (std::size_t i = 0; i < total; ++i) {
        const float fade = std::min(1.0f,
                static_cast<float>(std::min(i, total - 1 - i)) / std::max<std::size_t>(1, edge));
        for (int channel = 0; channel < 2; ++channel) {
            const float sample = std::clamp(mix[2 * i + channel] * scale * fade, -1.0f, 1.0f);
            put16(static_cast<quint16>(static_cast<qint16>(std::lround(sample * 32767.0f))));
        }
    }
    QFile file(wavPath);
    if (!file.open(QIODevice::WriteOnly) || file.write(bytes) != bytes.size()) {
        return QStringLiteral("Could not write the preview");
    }
    return QString();
}

std::vector<bool> vocalMap(const QString& vocalsFile) {
    std::vector<bool> active;
    const AudioSourcePointer pSource = openStereo(Track::newTemporary(vocalsFile));
    if (!pSource) {
        return active;
    }
    const SINT step = static_cast<SINT>(
            pSource->getSignalInfo().getSampleRate().toDouble() / 10.0);
    std::vector<double> level;
    SampleBuffer buffer(step * 2);
    IndexRange remaining = pSource->frameIndexRange();
    while (remaining.length() >= step && step > 0) {
        const IndexRange chunk = remaining.splitAndShrinkFront(step);
        const auto frames = pSource->readSampleFrames(
                WritableSampleFrames(chunk, SampleBuffer::WritableSlice(buffer)));
        const SINT count = frames.frameIndexRange().length();
        if (count <= 0) {
            break;
        }
        double sum = 0.0;
        for (SINT i = 0; i < 2 * count; ++i) {
            sum += static_cast<double>(frames.readableData()[i]) * frames.readableData()[i];
        }
        level.push_back(std::sqrt(sum / (2 * count)));
    }
    if (level.empty()) {
        return active;
    }
    // A voice: within 20 dB of the loud singing, and not just what leaks
    // into the stem from the instruments
    std::vector<double> sorted = level;
    std::sort(sorted.begin(), sorted.end());
    const double loud = sorted[sorted.size() * 95 / 100];
    const double threshold = std::max(0.012, loud * 0.1);
    active.resize(level.size(), false);
    for (std::size_t i = 0; i < level.size(); ++i) {
        active[i] = level[i] > threshold;
    }
    // Breaths between words belong to the phrase; a single tick is no voice
    const auto fillRuns = [&active](bool value, std::size_t shorterThan) {
        std::size_t from = 0;
        while (from < active.size()) {
            std::size_t to = from;
            while (to < active.size() && active[to] == active[from]) {
                ++to;
            }
            if (active[from] == value && to - from < shorterThan && from > 0 &&
                    to < active.size()) {
                std::fill(active.begin() + from, active.begin() + to, !value);
            }
            from = to;
        }
    };
    fillRuns(false, 7);
    fillRuns(true, 4);
    return active;
}

} // namespace mixpreview
} // namespace mixxx

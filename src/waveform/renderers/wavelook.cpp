#include "waveform/renderers/wavelook.h"

#include "waveform/waveform.h"

namespace {

// This part of the values fits in the height, the few louder ones are cut
constexpr double kQuantile = 0.993;

/// The data of the whole track are averages, which are all alike: this shows
/// the breaks and the drops, and which sound dominates
float contrast(float level) {
    return std::pow(std::min(level, 1.f), 1.5f);
}

/// Loudest value of both channels
std::array<int, 3> bandsOf(const WaveformData* pData, int frame) {
    const WaveformFilteredData& left = pData[2 * frame].filtered;
    const WaveformFilteredData& right = pData[2 * frame + 1].filtered;
    return {std::max<int>(left.low, right.low),
            std::max<int>(left.mid, right.mid),
            std::max<int>(left.high, right.high)};
}

} // namespace

namespace mixxx {
namespace wavelook {

Look fromName(const QString& name) {
    if (name == QLatin1String("prism")) {
        return Look::Prism;
    }
    if (name == QLatin1String("horizon")) {
        return Look::Horizon;
    }
    if (name == QLatin1String("comet")) {
        return Look::Comet;
    }
    return Look::None;
}

Peaks measure(const Waveform& waveform, int completion, double framesPerSecond) {
    Peaks peaks;
    const int frameCount = std::min(completion, waveform.getDataSize()) / 2;
    if (frameCount <= 0) {
        return peaks;
    }
    const WaveformData* pData = waveform.data();
    std::array<float, 3> fall{};
    if (framesPerSecond > 0.0) {
        for (int band = 0; band < 3; ++band) {
            fall[band] = static_cast<float>(std::exp(-1000.0 / (framesPerSecond * kFallMs[band])));
        }
    }
    std::array<std::array<int, 256>, 3> histogram{};
    std::array<float, 3> level{};
    std::vector<quint8> lows(frameCount);
    for (int frame = 0; frame < frameCount; ++frame) {
        const auto bands = bandsOf(pData, frame);
        for (int band = 0; band < 3; ++band) {
            level[band] = std::max(static_cast<float>(bands[band]), level[band] * fall[band]);
            ++histogram[band][static_cast<int>(level[band])];
        }
        lows[frame] = static_cast<quint8>(level[0]);
    }
    for (int band = 0; band < 3; ++band) {
        // Silence is not music
        const int count = frameCount - histogram[band][0];
        int above = static_cast<int>(count * (1.0 - kQuantile));
        int value = 255;
        while (value > 1 && above >= histogram[band][value]) {
            above -= histogram[band][value];
            --value;
        }
        peaks.band[band] = static_cast<float>(value);
    }
    if (framesPerSecond > 0.0) {
        std::array<float, 256> heights;
        for (int value = 0; value < 256; ++value) {
            heights[value] = curve(0, static_cast<float>(value) / peaks.band[0]);
        }
        const int lead = std::max(1, static_cast<int>(std::lround(framesPerSecond * kAttackMs / 1000.0)));
        float strongest = 0.f;
        for (int frame = 0; frame < frameCount; ++frame) {
            const float before = frame >= lead ? heights[lows[frame - lead]] : 0.f;
            strongest = std::max(strongest, heights[lows[frame]] - before);
        }
        peaks.attack = std::max(strongest, 0.1f);
    }
    return peaks;
}

QImage renderTrack(const Waveform& waveform, int completion, QSize size, Look look) {
    const int frameCount = waveform.getDataSize() / 2;
    const int completed = std::min(completion, waveform.getDataSize()) / 2;
    if (size.isEmpty() || frameCount <= 0 || completed <= 0 || look == Look::None) {
        return QImage();
    }
    const Peaks peaks = measure(waveform, completion, 0.0);
    const WaveformData* pData = waveform.data();

    QImage image(size, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::transparent);
    // Smooth upper and lower edges
    constexpr int kSamples = 4;
    const int rows = size.height() * kSamples;
    std::vector<Color> column(rows);
    uchar* pBits = image.bits();
    const qsizetype bytesPerLine = image.bytesPerLine();
    for (int x = 0; x < size.width(); ++x) {
        const int first = static_cast<int>(static_cast<qint64>(x) * frameCount / size.width());
        if (first >= completed) {
            break;
        }
        const int last = std::clamp(
                static_cast<int>(static_cast<qint64>(x + 1) * frameCount / size.width()),
                first + 1,
                std::max(first + 1, completed));
        std::array<int, 3> loudest{};
        for (int frame = first; frame < last; ++frame) {
            const auto bands = bandsOf(pData, frame);
            for (int band = 0; band < 3; ++band) {
                loudest[band] = std::max(loudest[band], bands[band]);
            }
        }
        Levels levels;
        levels.low = curve(0, contrast(loudest[0] / peaks.band[0]));
        levels.mid = curve(1, contrast(loudest[1] / peaks.band[1]));
        levels.high = curve(2, contrast(loudest[2] / peaks.band[2]));
        // A column holds more than one beat here: the parts with a strong
        // kick glow, the breaks stay cold
        levels.attack = levels.low * levels.low * levels.low * 0.72f;

        std::fill(column.begin(), column.end(), Color{0.f, 0.f, 0.f, 0.f});
        strips(look, levels, [&](float y0, float y1, Color c0, Color c1) {
            if (y0 > y1) {
                std::swap(y0, y1);
                std::swap(c0, c1);
            }
            const float top = y0 * static_cast<float>(rows);
            const float bottom = y1 * static_cast<float>(rows);
            const int from = std::clamp(static_cast<int>(std::lround(top)), 0, rows);
            const int to = std::clamp(static_cast<int>(std::lround(bottom)), 0, rows);
            for (int row = from; row < to; ++row) {
                const float t = std::clamp(
                        (static_cast<float>(row) + 0.5f - top) / (bottom - top), 0.f, 1.f);
                const Color over = detail::mix(c0, c1, t);
                Color& pixel = column[row];
                const float rest = 1.f - over.a;
                pixel = {over.r * over.a + pixel.r * rest,
                        over.g * over.a + pixel.g * rest,
                        over.b * over.a + pixel.b * rest,
                        over.a + pixel.a * rest};
            }
        });
        for (int y = 0; y < size.height(); ++y) {
            Color sum{0.f, 0.f, 0.f, 0.f};
            for (int i = 0; i < kSamples; ++i) {
                const Color& pixel = column[y * kSamples + i];
                sum.r += pixel.r;
                sum.g += pixel.g;
                sum.b += pixel.b;
                sum.a += pixel.a;
            }
            if (sum.a <= 0.f) {
                continue;
            }
            const auto byte = [](float value) {
                return std::min(255, static_cast<int>(value * 255.f / kSamples + 0.5f));
            };
            const int alpha = byte(sum.a);
            reinterpret_cast<QRgb*>(pBits + y * bytesPerLine)[x] =
                    qRgba(std::min(alpha, byte(sum.r)),
                            std::min(alpha, byte(sum.g)),
                            std::min(alpha, byte(sum.b)),
                            alpha);
        }
    }
    return image;
}

} // namespace wavelook
} // namespace mixxx

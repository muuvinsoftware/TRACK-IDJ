#pragma once

#include <QImage>
#include <QSize>
#include <QString>
#include <QtGlobal>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

class Waveform;

/// The looks PRISM, HORIZON and COMET. The scrolling waveforms, the overview
/// of the track and the library column all draw the strips defined here, so a
/// look is the same everywhere.
namespace mixxx {
namespace wavelook {

enum class Look {
    None,
    Prism,
    Horizon,
    Comet,
};

Look fromName(const QString& name);

struct Color {
    float r;
    float g;
    float b;
    /// Opacity over the background
    float a;
};

/// What is drawn in one column, everything from 0 to 1
struct Levels {
    float low{0.f};
    float mid{0.f};
    float high{0.f};
    /// How much the bass has just risen: 1 on the hit of the kick
    float attack{0.f};
};

/// Milliseconds in which the lows, mids and highs fall after a peak
constexpr std::array<double, 3> kFallMs = {26.0, 16.0, 9.0};
/// The rise of the bass is measured over this time and glows this long
constexpr double kAttackMs = 50.0;
constexpr double kAttackFallMs = 45.0;

/// Height of the bands (0: low, 1: mid, 2: high) from their normalized level.
/// The bands of the waveform data are wide (lows up to 600 Hz, mids up to
/// 4 kHz): the exponents bring the contrast between a kick or a voice and the
/// rest back that narrow bands have.
inline float curve(int band, float level) {
    const float v = std::clamp(level, 0.f, 1.f);
    switch (band) {
    case 0:
        return std::pow(v, 1.3f);
    case 1:
        return std::pow(v, 1.35f) * 0.9f;
    default:
        return std::pow(v, 1.25f) * 0.8f;
    }
}

/// The loudest level of each band in the whole track (values of the waveform)
/// and the strongest rise of the bass
struct Peaks {
    std::array<float, 3> band{255.f, 255.f, 255.f};
    float attack{1.f};
};

/// `framesPerSecond` 0: every value for itself, without fall (overviews)
Peaks measure(const Waveform& waveform, int completion, double framesPerSecond);

/// The whole track in the look, on a transparent background
QImage renderTrack(const Waveform& waveform, int completion, QSize size, Look look);

namespace detail {

constexpr Color rgb(quint32 value) {
    return {static_cast<float>((value >> 16) & 0xff) / 255.f,
            static_cast<float>((value >> 8) & 0xff) / 255.f,
            static_cast<float>(value & 0xff) / 255.f,
            1.f};
}

inline Color mix(const Color& from, const Color& to, float t) {
    return {from.r + (to.r - from.r) * t,
            from.g + (to.g - from.g) * t,
            from.b + (to.b - from.b) * t,
            from.a + (to.a - from.a) * t};
}

template<std::size_t N>
Color gradient(const std::array<Color, N>& stops, float t) {
    const float x = std::clamp(t, 0.f, 1.f) * (N - 1);
    const auto i = std::min(static_cast<std::size_t>(x), N - 2);
    return mix(stops[i], stops[i + 1], x - static_cast<float>(i));
}

inline Color withOpacity(Color color, float opacity) {
    color.a = opacity;
    return color;
}

/// A bar from the base line up to `level`; its colors belong to the height
template<std::size_t N, typename Draw>
void gradientBar(const std::array<Color, N>& stops,
        float level,
        float base,
        float fullHeight,
        Draw&& draw) {
    for (std::size_t i = 0; i + 1 < N; ++i) {
        const float from = static_cast<float>(i) / (N - 1);
        if (level <= from) {
            break;
        }
        const float to = std::min(level, static_cast<float>(i + 1) / (N - 1));
        draw(base + fullHeight * from,
                base + fullHeight * to,
                stops[i],
                gradient(stops, to));
    }
}

} // namespace detail

/// Calls draw(y0, y1, color0, color1) for the strips of one column, from back
/// to front. y is 0 at the top and 1 at the bottom; y0 may be below y1.
template<typename Draw>
void strips(Look look, const Levels& levels, Draw&& draw) {
    using namespace detail;
    // Half of the height, with a small margin to the edge
    constexpr float kHalf = 0.5f * 0.95f;
    const float body = std::max({levels.low, levels.mid * 0.85f, levels.high * 0.7f});
    switch (look) {
    case Look::Prism: {
        // The color is the frequency that dominates, with a bright core
        if (body <= 0.f) {
            return;
        }
        const float r = std::pow(levels.low, 1.3f);
        const float g = std::pow(levels.mid, 1.3f);
        const float b = std::pow(levels.high, 1.3f);
        const float peak = std::max({r, g, b}) + 1e-6f;
        const Color color{0.16f + 0.84f * r / peak,
                0.16f + 0.84f * g / peak,
                0.16f + 0.84f * b / peak,
                1.f};
        const Color edge = withOpacity(color, 0.55f);
        draw(0.5f, 0.5f - kHalf * body, color, edge);
        draw(0.5f, 0.5f + kHalf * body, color, edge);
        const Color core{1.f - (1.f - color.r) * 0.35f,
                1.f - (1.f - color.g) * 0.35f,
                1.f - (1.f - color.b) * 0.35f,
                1.f};
        draw(0.5f - kHalf * body * 0.34f, 0.5f + kHalf * body * 0.34f, core, core);
        return;
    }
    case Look::Horizon: {
        // The bass rises like buildings at sunset; the voice and the highs
        // are the reflection in the water
        static constexpr std::array<Color, 4> kSunset = {
                rgb(0x7a0f3c), rgb(0xff2d55), rgb(0xff9b3d), rgb(0xffe08a)};
        static constexpr std::array<Color, 3> kWater = {
                rgb(0x0a6b58), rgb(0x16d6a0), rgb(0x7dffd6)};
        static constexpr Color kHighs = rgb(0x3f7bff);
        constexpr float kBase = 0.6f;
        gradientBar(kSunset, levels.low, kBase, -kBase * 0.95f, draw);
        gradientBar(kWater, levels.mid, kBase, (1.f - kBase) * 0.95f, draw);
        if (levels.high > 0.f) {
            draw(kBase,
                    kBase + (1.f - kBase) * 0.95f * levels.high * 0.6f,
                    kHighs,
                    kHighs);
        }
        return;
    }
    case Look::Comet: {
        // The hit of the kick glows almost white and its tail cools down
        static constexpr std::array<Color, 6> kHeat = {rgb(0x1b1464),
                rgb(0x4b1fb8),
                rgb(0xb0209b),
                rgb(0xff3d4d),
                rgb(0xffa12e),
                rgb(0xfff3c4)};
        if (body <= 0.f) {
            return;
        }
        const Color color = gradient(kHeat,
                0.18f + levels.attack * 0.95f + 0.15f * levels.high);
        // The opacity falls with the square of the distance to the center
        const Color middle = withOpacity(color, 1.f - 0.35f * 0.25f);
        const Color edge = withOpacity(color, 0.65f);
        for (const float side : {-kHalf, kHalf}) {
            draw(0.5f, 0.5f + side * body * 0.5f, color, middle);
            draw(0.5f + side * body * 0.5f, 0.5f + side * body, middle, edge);
        }
        if (levels.high > 0.f) {
            const Color core = withOpacity(rgb(0x6fd8ff), 0.85f);
            const float height = kHalf * levels.high * 0.32f;
            draw(0.5f - height, 0.5f + height, core, core);
        }
        return;
    }
    case Look::None:
        return;
    }
}

} // namespace wavelook
} // namespace mixxx

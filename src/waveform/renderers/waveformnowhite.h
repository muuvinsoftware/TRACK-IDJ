#pragma once

#include <QColor>
#include <QImage>
#include <algorithm>

namespace mixxx {

/// Waveforms are never white (nor gray): every waveform color keeps at least
/// this HSV saturation, whatever colors a skin or a hot cue gives them.
constexpr float kWaveformMinSaturation = 0.45f;

/// Color of a waveform without a color of its own (a white or gray skin color
/// or hot cue): the azure of the deck waveforms
inline QColor waveformDefaultColor() {
    return QColor(0x2f, 0x8c, 0xff);
}

/// Pushes the rgb color (0..1) away from white keeping its hue and brightness:
/// a pale color gets the minimum saturation, a gray one (no hue) the hue of
/// the fallback color.
inline void waveformAvoidWhite(float* pRed,
        float* pGreen,
        float* pBlue,
        float fallbackRed,
        float fallbackGreen,
        float fallbackBlue) {
    const float max = std::max({*pRed, *pGreen, *pBlue});
    if (max <= 0.f) {
        return;
    }
    const float min = std::min({*pRed, *pGreen, *pBlue});
    if (max - min > max * kWaveformMinSaturation) {
        return;
    }
    if (max - min < max * 0.02f) {
        // No hue to keep: the hue of the fallback, at this brightness
        const float fallbackMax = std::max({fallbackRed, fallbackGreen, fallbackBlue});
        const float fallbackMin = std::min({fallbackRed, fallbackGreen, fallbackBlue});
        if (fallbackMax <= 0.f || fallbackMax - fallbackMin < fallbackMax * 0.02f) {
            const QColor color = waveformDefaultColor();
            fallbackRed = static_cast<float>(color.redF());
            fallbackGreen = static_cast<float>(color.greenF());
            fallbackBlue = static_cast<float>(color.blueF());
            waveformAvoidWhite(pRed, pGreen, pBlue, fallbackRed, fallbackGreen, fallbackBlue);
            return;
        }
        const float scale = max / fallbackMax;
        *pRed = fallbackRed * scale;
        *pGreen = fallbackGreen * scale;
        *pBlue = fallbackBlue * scale;
        waveformAvoidWhite(pRed, pGreen, pBlue, fallbackRed, fallbackGreen, fallbackBlue);
        return;
    }
    // Stretch the distance of each component from the brightest one
    const float stretch = max * kWaveformMinSaturation / (max - min);
    *pRed = max - (max - *pRed) * stretch;
    *pGreen = max - (max - *pGreen) * stretch;
    *pBlue = max - (max - *pBlue) * stretch;
}

/// The color without white, a gray one in the hue of the fallback
inline QColor waveformColorWithoutWhite(const QColor& color,
        const QColor& fallback = waveformDefaultColor()) {
    if (!color.isValid()) {
        return color;
    }
    auto red = static_cast<float>(color.redF());
    auto green = static_cast<float>(color.greenF());
    auto blue = static_cast<float>(color.blueF());
    waveformAvoidWhite(&red,
            &green,
            &blue,
            static_cast<float>(fallback.redF()),
            static_cast<float>(fallback.greenF()),
            static_cast<float>(fallback.blueF()));
    return QColor::fromRgbF(red, green, blue, static_cast<float>(color.alphaF())).toRgb();
}

/// Removes the white from every pixel of a waveform image (premultiplied
/// alpha keeps working: the alpha is a common factor of the components)
inline void waveformImageWithoutWhite(QImage* pImage, const QColor& fallback) {
    if (pImage->isNull()) {
        return;
    }
    if (pImage->format() != QImage::Format_ARGB32_Premultiplied) {
        *pImage = pImage->convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }
    const auto fallbackRed = static_cast<float>(fallback.redF());
    const auto fallbackGreen = static_cast<float>(fallback.greenF());
    const auto fallbackBlue = static_cast<float>(fallback.blueF());
    for (int y = 0; y < pImage->height(); ++y) {
        QRgb* pPixel = reinterpret_cast<QRgb*>(pImage->scanLine(y));
        for (int x = 0; x < pImage->width(); ++x, ++pPixel) {
            const int alpha = qAlpha(*pPixel);
            if (alpha == 0) {
                continue;
            }
            float red = qRed(*pPixel) / 255.f;
            float green = qGreen(*pPixel) / 255.f;
            float blue = qBlue(*pPixel) / 255.f;
            waveformAvoidWhite(&red, &green, &blue, fallbackRed, fallbackGreen, fallbackBlue);
            *pPixel = qRgba(qRound(red * 255.f), qRound(green * 255.f), qRound(blue * 255.f), alpha);
        }
    }
}

} // namespace mixxx

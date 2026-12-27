#include "waveform/renderers/allshader/waveformrendererfiltered.h"

#include <algorithm>
#include <cmath>

#include "rendergraph/material/rgbmaterial.h"
#include "rendergraph/vertexupdaters/rgbvertexupdater.h"
#include "track/track.h"
#include "util/math.h"
#include "waveform/renderers/waveformwidgetrenderer.h"
#include "waveform/waveform.h"

using namespace rendergraph;

namespace allshader {

WaveformRendererFiltered::WaveformRendererFiltered(
        WaveformWidgetRenderer* waveformWidget,
        bool bRgbStacked,
        ::WaveformRendererSignalBase::Options options)
        : WaveformRendererSignalBase(waveformWidget, options),
          m_bRgbStacked(bRgbStacked) {
    initForRectangles<RGBMaterial>(0);
    setUsePreprocess(true);
}

void WaveformRendererFiltered::onSetup(const QDomNode&) {
}

void WaveformRendererFiltered::preprocess() {
    const bool drawn = m_look != mixxx::wavelook::Look::None ? preprocessLook()
            : m_layered                                       ? preprocessLayered()
                                                              : preprocessInner();
    if (!drawn) {
        if (geometry().vertexCount() != 0) {
            geometry().allocate(0);
            markDirtyGeometry();
        }
    }
}

bool WaveformRendererFiltered::preprocessInner() {
    TrackPointer pTrack = m_waveformRenderer->getTrackInfo();

    if (!pTrack) {
        return false;
    }

    ConstWaveformPointer waveform = pTrack->getWaveform();
    if (waveform.isNull()) {
        return false;
    }

    const int dataSize = waveform->getDataSize();
    if (dataSize <= 1) {
        return false;
    }

    const WaveformData* data = waveform->data();
    if (data == nullptr) {
        return false;
    }

    const float devicePixelRatio = m_waveformRenderer->getDevicePixelRatio();
    const int length = static_cast<int>(m_waveformRenderer->getLength());
    const int pixelLength = static_cast<int>(m_waveformRenderer->getLength() * devicePixelRatio);
    const float invDevicePixelRatio = 1.f / devicePixelRatio;
    const float halfPixelSize = 0.5f / devicePixelRatio;

    // See waveformrenderersimple.cpp for a detailed explanation of the frame and index calculation
    const int visualFramesSize = dataSize / 2;
    const double firstVisualFrame =
            m_waveformRenderer->getFirstDisplayedPosition() * visualFramesSize;
    const double lastVisualFrame =
            m_waveformRenderer->getLastDisplayedPosition() * visualFramesSize;

    // Represents the # of visual frames per horizontal pixel.
    const double visualIncrementPerPixel =
            (lastVisualFrame - firstVisualFrame) / static_cast<double>(pixelLength);
    if (visualIncrementPerPixel == 0.0) {
        return false;
    }

    // Per-band gain from the EQ knobs.
    float allGain(1.0);
    float bandGain[3] = {1.0, 1.0, 1.0};
    getGains(&allGain, &bandGain[0], &bandGain[1], &bandGain[2]);

    const float breadth = static_cast<float>(m_waveformRenderer->getBreadth());
    const float halfBreadth = breadth / 2.0f;

    const float heightFactor = allGain * halfBreadth / m_maxValue;

    // Effective visual frame for x
    double xVisualFrame = qRound(firstVisualFrame / visualIncrementPerPixel) *
            visualIncrementPerPixel;

    const int numVerticesPerLine = 6; // 2 triangles

    // low, mid, high + horizontal axis
    int reserved = numVerticesPerLine * (pixelLength * 3 + 1);

    geometry().setDrawingMode(Geometry::DrawingMode::Triangles);
    geometry().allocate(reserved);
    markDirtyGeometry();

    QVector3D rgb[3];
    if (m_bRgbStacked) {
        rgb[0] = QVector3D(static_cast<float>(m_rgbLowColor_r),
                static_cast<float>(m_rgbLowColor_g),
                static_cast<float>(m_rgbLowColor_b));
        rgb[1] = QVector3D(static_cast<float>(m_rgbMidColor_r),
                static_cast<float>(m_rgbMidColor_g),
                static_cast<float>(m_rgbMidColor_b));
        rgb[2] = QVector3D(static_cast<float>(m_rgbHighColor_r),
                static_cast<float>(m_rgbHighColor_g),
                static_cast<float>(m_rgbHighColor_b));
    } else {
        rgb[0] = QVector3D(static_cast<float>(m_lowColor_r),
                static_cast<float>(m_lowColor_g),
                static_cast<float>(m_lowColor_b));
        rgb[1] = QVector3D(static_cast<float>(m_midColor_r),
                static_cast<float>(m_midColor_g),
                static_cast<float>(m_midColor_b));
        rgb[2] = QVector3D(static_cast<float>(m_highColor_r),
                static_cast<float>(m_highColor_g),
                static_cast<float>(m_highColor_b));
    }

    RGBVertexUpdater axisVertexUpdater{geometry().vertexDataAs<Geometry::RGBColoredPoint2D>()};
    axisVertexUpdater.addRectangle({0.f,
                                           halfBreadth - 0.5f},
            {static_cast<float>(length),
                    halfBreadth + 0.5f},
            {static_cast<float>(m_axesColor_r),
                    static_cast<float>(m_axesColor_g),
                    static_cast<float>(m_axesColor_b)});

    RGBVertexUpdater vertexUpdater[3]{
            {geometry().vertexDataAs<Geometry::RGBColoredPoint2D>() +
                    numVerticesPerLine},
            {geometry().vertexDataAs<Geometry::RGBColoredPoint2D>() +
                    numVerticesPerLine * (1 + pixelLength)},
            {geometry().vertexDataAs<Geometry::RGBColoredPoint2D>() +
                    numVerticesPerLine * (1 + pixelLength * 2)}};
    const double maxSamplingRange = visualIncrementPerPixel / 2.0;

    for (int pos = 0; pos < pixelLength; ++pos) {
        const int visualFrameStart = std::lround(xVisualFrame - maxSamplingRange);
        const int visualFrameStop = std::lround(xVisualFrame + maxSamplingRange);

        const int visualIndexStart = std::max(visualFrameStart * 2, 0);
        const int visualIndexStop =
                std::min(std::max(visualFrameStop, visualFrameStart + 1) * 2, dataSize - 1);

        const float fpos = static_cast<float>(pos) * invDevicePixelRatio;

        // 3 bands, 2 channels
        float max[3][2]{};
        uchar u8max[3][2]{};
        for (int chn = 0; chn < 2; chn++) {
            for (int i = visualIndexStart + chn; i < visualIndexStop + chn; i += 2) {
                const WaveformData& waveformData = data[i];

                u8max[0][chn] = math_max(u8max[0][chn], waveformData.filtered.low);
                u8max[1][chn] = math_max(u8max[1][chn], waveformData.filtered.mid);
                u8max[2][chn] = math_max(u8max[2][chn], waveformData.filtered.high);
            }
            // Cast to float
            max[0][chn] = static_cast<float>(u8max[0][chn]);
            max[1][chn] = static_cast<float>(u8max[1][chn]);
            max[2][chn] = static_cast<float>(u8max[2][chn]);
        }

        // TODO: this can be optimized by using one geometrynode per band
        // + one for the horizontal axis, and uniform color materials,
        // instead of passing constant color as vertex.

        for (int bandIndex = 0; bandIndex < 3; bandIndex++) {
            max[bandIndex][0] *= bandGain[bandIndex];
            max[bandIndex][1] *= bandGain[bandIndex];

            vertexUpdater[bandIndex].addRectangle(
                    {fpos - halfPixelSize,
                            halfBreadth - heightFactor * max[bandIndex][0]},
                    {fpos + halfPixelSize,
                            halfBreadth + heightFactor * max[bandIndex][1]},
                    {rgb[bandIndex]});
        }

        xVisualFrame += visualIncrementPerPixel;
    }

    DEBUG_ASSERT(reserved ==
            vertexUpdater[0].index() + vertexUpdater[1].index() +
                    vertexUpdater[2].index() +
                    numVerticesPerLine); // all lines on the three channels and
                                         // the axis

    markDirtyMaterial();

    return true;
}

bool WaveformRendererFiltered::preprocessLayered() {
    const TrackPointer pTrack = m_waveformRenderer->getTrackInfo();
    if (!pTrack) {
        return false;
    }
    const ConstWaveformPointer pWaveform = pTrack->getWaveform();
    if (pWaveform.isNull()) {
        return false;
    }
    const int frameCount = pWaveform->getDataSize() / 2;
    const WaveformData* pData = pWaveform->data();
    const double audioVisualRatio = pWaveform->getAudioVisualRatio();
    const double visualRate = audioVisualRatio > 0.0
            ? pTrack->getSampleRate().toDouble() / audioVisualRatio
            : 0.0;
    const double trackSamples = m_waveformRenderer->getTrackSamples();
    if (frameCount < 1 || !pData || audioVisualRatio <= 0.0 || visualRate <= 0.0 ||
            trackSamples <= 0.0) {
        return false;
    }

    const float devicePixelRatio = m_waveformRenderer->getDevicePixelRatio();
    const int pixelLength = static_cast<int>(m_waveformRenderer->getLength() * devicePixelRatio);
    if (pixelLength <= 0) {
        return false;
    }
    const float pixel = 1.f / devicePixelRatio;

    // The same ruler as the beat grid: positions in the audio of the track.
    // (The data is up to two values longer than the audio, which would shift
    // the signal against the grid towards the end of the track.)
    const double visualFrames = trackSamples / 2.0 / audioVisualRatio;
    const double firstFrame = m_waveformRenderer->getFirstDisplayedPosition() * visualFrames;
    const double lastFrame = m_waveformRenderer->getLastDisplayedPosition() * visualFrames;
    const double framesPerPixel = (lastFrame - firstFrame) / pixelLength;
    if (framesPerPixel <= 0.0) {
        return false;
    }
    // Snapped to whole pixels, like the beat lines
    const double start = qRound64(firstFrame / framesPerPixel) * framesPerPixel;

    // Milliseconds a peak is held, so the waves of a bass note make one solid
    // shape, and the time constant of its fall
    constexpr double kHoldMs[3] = {12.0, 5.0, 3.0};
    constexpr double kFallMs[3] = {45.0, 22.0, 12.0};
    // Heights of the bands against each other
    constexpr float kBandScale[3] = {1.09f, 0.94f, 0.78f};
    // What was heard before the left edge still falls into the picture
    const int leadFrames = static_cast<int>(visualRate * 0.25);

    const int begin = std::clamp(
            static_cast<int>(std::floor(start)) - leadFrames, 0, frameCount);
    const int end = std::clamp(
            static_cast<int>(std::ceil(start + pixelLength * framesPerPixel)) + 1,
            begin,
            frameCount);

    float allGain(1.0);
    float bandGain[3] = {1.0, 1.0, 1.0};
    getGains(&allGain, &bandGain[0], &bandGain[1], &bandGain[2]);
    const float halfBreadth = static_cast<float>(m_waveformRenderer->getBreadth()) / 2.0f;

    for (int band = 0; band < 3; ++band) {
        auto& envelope = m_envelopes[band];
        envelope.resize(end - begin);
        const float scale =
                allGain * bandGain[band] * kBandScale[band] * halfBreadth / m_maxValue;
        const int holdFrames = static_cast<int>(std::lround(kHoldMs[band] * visualRate / 1000.0));
        const auto fall = static_cast<float>(std::exp(-1000.0 / (visualRate * kFallMs[band])));
        float level = 0.f;
        int hold = 0;
        for (int i = begin; i < end; ++i) {
            const WaveformFilteredData& left = pData[2 * i].filtered;
            const WaveformFilteredData& right = pData[2 * i + 1].filtered;
            const uchar value = band == 0 ? math_max(left.low, right.low)
                    : band == 1           ? math_max(left.mid, right.mid)
                                          : math_max(left.high, right.high);
            const auto peak = static_cast<float>(value);
            if (peak >= level) {
                level = peak;
                hold = holdFrames;
            } else if (hold > 0) {
                --hold;
            } else {
                level = math_max(peak, level * fall);
            }
            envelope[i - begin] = math_min(level * scale, halfBreadth);
        }
    }

    const QVector3D colors[3] = {
            {static_cast<float>(m_lowColor_r),
                    static_cast<float>(m_lowColor_g),
                    static_cast<float>(m_lowColor_b)},
            {static_cast<float>(m_midColor_r),
                    static_cast<float>(m_midColor_g),
                    static_cast<float>(m_midColor_b)},
            {static_cast<float>(m_highColor_r),
                    static_cast<float>(m_highColor_g),
                    static_cast<float>(m_highColor_b)}};

    constexpr int kVerticesPerLine = 6; // 2 triangles
    const int reserved = kVerticesPerLine * pixelLength * 3;
    geometry().setDrawingMode(Geometry::DrawingMode::Triangles);
    geometry().allocate(reserved);
    markDirtyGeometry();
    RGBVertexUpdater vertexUpdater{geometry().vertexDataAs<Geometry::RGBColoredPoint2D>()};

    // From back to front, so each band covers the one behind it
    for (int band = 0; band < 3; ++band) {
        const auto& envelope = m_envelopes[band];
        // The highs never disappear: they are the center line of the track
        const float minHeight = band == 2 ? pixel : 0.f;
        for (int pos = 0; pos < pixelLength; ++pos) {
            const double x = start + pos * framesPerPixel;
            const int from = static_cast<int>(std::floor(x));
            const int to = std::max(from + 1, static_cast<int>(std::floor(x + framesPerPixel)));
            float height = 0.f;
            for (int i = std::max(from, begin); i < std::min(to, end); ++i) {
                height = math_max(height, envelope[i - begin]);
            }
            if (from >= 0 && from < frameCount) {
                height = math_max(height, minHeight);
            }
            const float left = static_cast<float>(pos) * pixel;
            vertexUpdater.addRectangle({left, halfBreadth - height},
                    {left + pixel, halfBreadth + height},
                    colors[band]);
        }
    }
    DEBUG_ASSERT(reserved == vertexUpdater.index());
    markDirtyMaterial();
    return true;
}

bool WaveformRendererFiltered::preprocessLook() {
    using namespace mixxx;
    const TrackPointer pTrack = m_waveformRenderer->getTrackInfo();
    if (!pTrack) {
        return false;
    }
    const ConstWaveformPointer pWaveform = pTrack->getWaveform();
    if (pWaveform.isNull()) {
        return false;
    }
    const int frameCount = pWaveform->getDataSize() / 2;
    const WaveformData* pData = pWaveform->data();
    const double audioVisualRatio = pWaveform->getAudioVisualRatio();
    const double visualRate = audioVisualRatio > 0.0
            ? pTrack->getSampleRate().toDouble() / audioVisualRatio
            : 0.0;
    const double trackSamples = m_waveformRenderer->getTrackSamples();
    if (frameCount < 1 || !pData || visualRate <= 0.0 || trackSamples <= 0.0) {
        return false;
    }
    const float devicePixelRatio = m_waveformRenderer->getDevicePixelRatio();
    const int pixelLength = static_cast<int>(m_waveformRenderer->getLength() * devicePixelRatio);
    if (pixelLength <= 0) {
        return false;
    }
    const float pixel = 1.f / devicePixelRatio;

    // Measured once per track, and again now and then while it is analyzed
    const int completion = pWaveform->getCompletion();
    const int dataSize = pWaveform->getDataSize();
    if (m_pMeasuredWaveform != pWaveform ||
            (completion != m_measuredCompletion &&
                    (completion >= dataSize ||
                            completion - m_measuredCompletion > dataSize / 20))) {
        m_peaks = wavelook::measure(*pWaveform, completion, visualRate);
        m_pMeasuredWaveform = pWaveform;
        m_measuredCompletion = completion;
    }

    // The same ruler as the beat grid, snapped to whole pixels like its lines
    const double visualFrames = trackSamples / 2.0 / audioVisualRatio;
    const double firstFrame = m_waveformRenderer->getFirstDisplayedPosition() * visualFrames;
    const double lastFrame = m_waveformRenderer->getLastDisplayedPosition() * visualFrames;
    const double framesPerPixel = (lastFrame - firstFrame) / pixelLength;
    if (framesPerPixel <= 0.0) {
        return false;
    }
    const double start = qRound64(firstFrame / framesPerPixel) * framesPerPixel;

    // What was heard before the left edge still falls into the picture
    const int leadFrames = static_cast<int>(visualRate * 0.35);
    const int begin = std::clamp(
            static_cast<int>(std::floor(start)) - leadFrames, 0, frameCount);
    const int end = std::clamp(
            static_cast<int>(std::ceil(start + pixelLength * framesPerPixel)) + 1,
            begin,
            frameCount);

    // The visual gains of the preferences; the track is already measured
    constexpr float kDefaultAllChannelVisualGain = 2.0f;
    const float allGain = static_cast<float>(m_allChannelVisualGain) / kDefaultAllChannelVisualGain;
    const float gains[3] = {allGain * static_cast<float>(m_lowVisualGain),
            allGain * static_cast<float>(m_midVisualGain),
            allGain * static_cast<float>(m_highVisualGain)};

    for (int band = 0; band < 3; ++band) {
        auto& envelope = m_envelopes[band];
        envelope.resize(end - begin);
        const auto fall = static_cast<float>(
                std::exp(-1000.0 / (visualRate * wavelook::kFallMs[band])));
        const float scale = 1.f / m_peaks.band[band];
        float level = 0.f;
        for (int i = begin; i < end; ++i) {
            const WaveformFilteredData& left = pData[2 * i].filtered;
            const WaveformFilteredData& right = pData[2 * i + 1].filtered;
            const uchar value = band == 0 ? math_max(left.low, right.low)
                    : band == 1           ? math_max(left.mid, right.mid)
                                          : math_max(left.high, right.high);
            level = math_max(static_cast<float>(value), level * fall);
            envelope[i - begin] = level * scale;
        }
    }
    const bool comet = m_look == wavelook::Look::Comet;
    if (comet) {
        const auto& lows = m_envelopes[0];
        const int count = end - begin;
        const int lead = std::max(1,
                static_cast<int>(std::lround(visualRate * wavelook::kAttackMs / 1000.0)));
        const auto fall = static_cast<float>(
                std::exp(-1000.0 / (visualRate * wavelook::kAttackFallMs)));
        m_attack.resize(count);
        float level = 0.f;
        for (int i = 0; i < count; ++i) {
            // Nothing is known before the lead-in, except at the track start
            const float before = i >= lead ? wavelook::curve(0, lows[i - lead])
                    : begin > 0            ? 1.f
                                           : 0.f;
            const float rise = (wavelook::curve(0, lows[i]) - before) / m_peaks.attack;
            level = math_max(rise, level * fall);
            m_attack[i] = math_max(level, 0.f);
        }
    }

    const float breadth = static_cast<float>(m_waveformRenderer->getBreadth());
    m_vertices.clear();
    for (int pos = 0; pos < pixelLength; ++pos) {
        const double x = start + pos * framesPerPixel;
        const int from = static_cast<int>(std::floor(x));
        const int to = std::max(from + 1, static_cast<int>(std::floor(x + framesPerPixel)));
        float loudest[3]{};
        float attack = 0.f;
        for (int i = std::max(from, begin); i < std::min(to, end); ++i) {
            for (int band = 0; band < 3; ++band) {
                loudest[band] = math_max(loudest[band], m_envelopes[band][i - begin]);
            }
            if (comet) {
                attack = math_max(attack, m_attack[i - begin]);
            }
        }
        const wavelook::Levels levels{
                math_min(wavelook::curve(0, loudest[0]) * gains[0], 1.f),
                math_min(wavelook::curve(1, loudest[1]) * gains[1], 1.f),
                math_min(wavelook::curve(2, loudest[2]) * gains[2], 1.f),
                math_min(attack, 1.f)};
        const float left = static_cast<float>(pos) * pixel;
        const float right = left + pixel;
        wavelook::strips(m_look,
                levels,
                [&](float y0, float y1, const wavelook::Color& c0, const wavelook::Color& c1) {
                    const float top = y0 * breadth;
                    const float bottom = y1 * breadth;
                    // These looks are on black: opacity is brightness
                    const QVector3D rgb0(c0.r * c0.a, c0.g * c0.a, c0.b * c0.a);
                    const QVector3D rgb1(c1.r * c1.a, c1.g * c1.a, c1.b * c1.a);
                    m_vertices.push_back({{left, top}, rgb0});
                    m_vertices.push_back({{right, top}, rgb0});
                    m_vertices.push_back({{left, bottom}, rgb1});
                    m_vertices.push_back({{left, bottom}, rgb1});
                    m_vertices.push_back({{right, bottom}, rgb1});
                    m_vertices.push_back({{right, top}, rgb0});
                });
    }

    geometry().setDrawingMode(Geometry::DrawingMode::Triangles);
    geometry().allocate(static_cast<int>(m_vertices.size()));
    std::copy(m_vertices.cbegin(),
            m_vertices.cend(),
            geometry().vertexDataAs<Geometry::RGBColoredPoint2D>());
    markDirtyGeometry();
    markDirtyMaterial();
    return true;
}

} // namespace allshader

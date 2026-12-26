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
    if (!(m_layered ? preprocessLayered() : preprocessInner())) {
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

} // namespace allshader

#include "waveform/renderers/allshader/waveformrenderbeat.h"

#include <QDomNode>
#include <cmath>

#include "engine/engine.h"
#include "moc_waveformrenderbeat.cpp"
#include "rendergraph/geometry.h"
#include "rendergraph/material/unicolormaterial.h"
#include "rendergraph/vertexupdaters/vertexupdater.h"
#include "skin/legacy/skincontext.h"
#include "track/track.h"
#include "waveform/renderers/waveformwidgetrenderer.h"
#include "waveform/waveform.h"
#include "waveform/waveformwidgetfactory.h"
#include "widget/wskincolor.h"

using namespace rendergraph;

namespace allshader {

WaveformRenderBeat::WaveformRenderBeat(WaveformWidgetRenderer* waveformWidget,
        ::WaveformRendererAbstract::PositionSource type)
        : ::WaveformRendererAbstract(waveformWidget),
          m_isSlipRenderer(type == ::WaveformRendererAbstract::Slip) {
    initForRectangles<UniColorMaterial>(0);
    setUsePreprocess(true);
}

void WaveformRenderBeat::setup(const QDomNode& node, const SkinContext& skinContext) {
    m_color = QColor(skinContext.selectString(node, QStringLiteral("BeatColor")));
    m_color = WSkinColor::getCorrectColor(m_color).toRgb();
}

void WaveformRenderBeat::draw(QPainter* painter, QPaintEvent* event) {
    Q_UNUSED(painter);
    Q_UNUSED(event);
    DEBUG_ASSERT(false);
}

void WaveformRenderBeat::preprocess() {
    if (!preprocessInner()) {
        geometry().allocate(0);
        markDirtyGeometry();
    }
}

bool WaveformRenderBeat::preprocessInner() {
    const TrackPointer trackInfo = m_waveformRenderer->getTrackInfo();

    if (!trackInfo || (m_isSlipRenderer && !m_waveformRenderer->isSlipActive())) {
        return false;
    }

    // No stems in this app: always a single waveform lane
    constexpr bool splitStemTracks = false;

    auto positionType = m_isSlipRenderer ? ::WaveformRendererAbstract::Slip
                                         : ::WaveformRendererAbstract::Play;

    mixxx::BeatsPointer trackBeats = trackInfo->getBeats();
    if (!trackBeats) {
        return false;
    }

#ifndef __SCENEGRAPH__
    int alpha = m_waveformRenderer->getBeatGridAlpha();
    if (alpha == 0) {
        return false;
    }
    m_color.setAlphaF(alpha / 100.0f);
#endif

    if (!m_color.alpha()) {
        // Don't render the beatgrid lines is there are fully transparent
        return false;
    }

    const float devicePixelRatio = m_waveformRenderer->getDevicePixelRatio();

    const double trackSamples = m_waveformRenderer->getTrackSamples();
    if (trackSamples <= 0.0) {
        return false;
    }

    const double firstDisplayedPosition =
            m_waveformRenderer->getFirstDisplayedPosition(positionType);
    const double lastDisplayedPosition =
            m_waveformRenderer->getLastDisplayedPosition(positionType);

    const auto startPosition = mixxx::audio::FramePos::fromEngineSamplePos(
            firstDisplayedPosition * trackSamples);
    const auto endPosition = mixxx::audio::FramePos::fromEngineSamplePos(
            lastDisplayedPosition * trackSamples);

    if (!startPosition.isValid() || !endPosition.isValid()) {
        return false;
    }

    // The waveform renderers snap the first displayed visual frame to a whole
    // device pixel (see waveformrendererrgb.cpp). Snap the beat lines with the
    // same phase, otherwise they wobble by one pixel against the waveform while
    // scrolling.
    const int pixelLength = static_cast<int>(m_waveformRenderer->getLength() * devicePixelRatio);
    double waveformSnapOffset = 0.0;
    if (pixelLength > 0 && lastDisplayedPosition > firstDisplayedPosition) {
        const double firstPixel = firstDisplayedPosition * pixelLength /
                (lastDisplayedPosition - firstDisplayedPosition);
        waveformSnapOffset = qRound(firstPixel) - firstPixel;
    }

    const float rendererBreadth = m_waveformRenderer->getBreadth();

    const int numVerticesPerLine = 6; // 2 triangles

    // Count the number of beats in the range to reserve space in the m_vertices vector.
    // Note that we could also use
    //   int numBearsInRange = trackBeats->numBeatsInRange(startPosition, endPosition);
    // for this, but there have been reports of that method failing with a DEBUG_ASSERT.
    int numBeatsInRange = 0;
    for (auto it = trackBeats->iteratorFrom(startPosition);
            it != trackBeats->cend() && *it <= endPosition;
            ++it) {
        numBeatsInRange++;
    }
    const auto firstMarker = trackBeats->cfirstmarker();
    const auto isBar = [&firstMarker](const auto& it) {
        return (it - firstMarker) % 4 == 0;
    };
    if (m_lines != Lines::All) {
        numBeatsInRange = 0;
        for (auto it = trackBeats->iteratorFrom(startPosition);
                it != trackBeats->cend() && *it <= endPosition;
                ++it) {
            numBeatsInRange += isBar(it) == (m_lines == Lines::Bars) ? 1 : 0;
        }
    }

    const int numBoxesPerBeat = (m_isSlipRenderer && splitStemTracks)
            ? mixxx::kMaxSupportedStems
            : 1;
    const int reserved = numBeatsInRange * numVerticesPerLine * numBoxesPerBeat;
    geometry().allocate(reserved);

    VertexUpdater vertexUpdater{geometry().vertexDataAs<Geometry::Point2D>()};

    const float boxBreadth = splitStemTracks
            ? rendererBreadth / static_cast<float>(mixxx::kMaxSupportedStems)
            : rendererBreadth;

    for (auto it = trackBeats->iteratorFrom(startPosition);
            it != trackBeats->cend() && *it <= endPosition;
            ++it) {
        const bool isDownbeat = isBar(it);
        if (m_lines != Lines::All && isDownbeat != (m_lines == Lines::Bars)) {
            continue;
        }
        double beatPosition = it->toEngineSamplePos();
        double xBeatPoint =
                m_waveformRenderer->transformSamplePositionInRendererWorld(
                        beatPosition, positionType);

        if (m_thin) {
            const float x = static_cast<float>(
                    std::floor(xBeatPoint * devicePixelRatio - waveformSnapOffset + 1e-3) /
                    devicePixelRatio);
            const float pixel = 1.f / devicePixelRatio;
            vertexUpdater.addRectangle(
                    {isDownbeat ? x - pixel : x, 0.f}, {x + pixel, rendererBreadth});
            continue;
        }

        xBeatPoint = qRound(xBeatPoint * devicePixelRatio - waveformSnapOffset) /
                devicePixelRatio;

        // Every 4th beat from the first marker starts a bar: drawn twice as
        // wide so the bars can be read at a glance, like in Serato. Beats are
        // 1.5 px and bars 3 px wide, centered on the beat, so the grid stays
        // visible over a bright waveform
        const float width = isDownbeat ? 3.f : 1.5f;
        const float x1 = static_cast<float>(xBeatPoint) - width / 2.f;
        const float x2 = x1 + width;

        if (m_isSlipRenderer && splitStemTracks) {
            for (int stemIdx = 0; stemIdx < mixxx::kMaxSupportedStems; ++stemIdx) {
                const float posy1 = stemIdx * boxBreadth;
                const float posy2 = posy1 + boxBreadth / 2.f;
                vertexUpdater.addRectangle({x1, posy1}, {x2, posy2});
            }
        } else {
            vertexUpdater.addRectangle({x1, 0.f},
                    {x2, m_isSlipRenderer ? rendererBreadth / 2 : rendererBreadth});
        }
    }
    markDirtyGeometry();

    DEBUG_ASSERT(reserved == vertexUpdater.index());

    material().setUniform(1, m_color);
    markDirtyMaterial();

    return true;
}

} // namespace allshader

#include "waveform/renderers/allshader/waveformrendermarkrange.h"

#include "rendergraph/geometry.h"
#include "rendergraph/geometrynode.h"
#include "rendergraph/material/unicolormaterial.h"
#include "rendergraph/vertexupdaters/vertexupdater.h"
#include "skin/legacy/skincontext.h"
#include "waveform/renderers/waveformwidgetrenderer.h"

#include <algorithm>
#include <cmath>

using namespace rendergraph;

namespace allshader {

WaveformRenderMarkRange::WaveformRenderMarkRange(WaveformWidgetRenderer* waveformWidget)
        : ::WaveformRendererAbstract(waveformWidget) {
}

void WaveformRenderMarkRange::setup(const QDomNode& node, const SkinContext& skinContext) {
    m_markRanges.clear();

    QDomNode child = node.firstChild();
    while (!child.isNull()) {
        if (child.nodeName() == "MarkRange") {
            addRange(WaveformMarkRange(
                    m_waveformRenderer->getGroup(),
                    child,
                    skinContext,
                    *m_waveformRenderer->getWaveformSignalColors()));
        }
        child = child.nextSibling();
    }
}

void WaveformRenderMarkRange::draw(QPainter* painter, QPaintEvent* event) {
    Q_UNUSED(painter);
    Q_UNUSED(event);
    DEBUG_ASSERT(false);
}

void WaveformRenderMarkRange::update() {
    GeometryNode* pChild = static_cast<GeometryNode*>(firstChild());

    // The waveform signal is snapped to whole device pixels with the phase of
    // its first displayed frame (see waveformrendererrgb.cpp). Snap the ranges
    // (loops, intro/outro) with the same phase so their edges don't flicker
    // by a pixel against it.
    const float devicePixelRatio = m_waveformRenderer->getDevicePixelRatio();
    double waveformSnapOffset = 0.0;
    {
        const double first = m_waveformRenderer->getFirstDisplayedPosition();
        const double last = m_waveformRenderer->getLastDisplayedPosition();
        const int pixelLength = static_cast<int>(
                m_waveformRenderer->getLength() * devicePixelRatio);
        if (pixelLength > 0 && last > first) {
            const double firstPixel = first * pixelLength / (last - first);
            waveformSnapOffset = qRound(firstPixel) - firstPixel;
        }
    }

    // Add or reuse child node for the active and visible mark ranges.
    for (const auto& markRange : m_markRanges) {
        // If the mark range is not active we should not draw it.
        if (!markRange.active()) {
            continue;
        }

        // If the mark range is not visible we should not draw it.
        if (!markRange.visible()) {
            continue;
        }

        // Active mark ranges by definition have starts/ends that are not
        // disabled so no need to check.
        double startSample = markRange.start();
        double endSample = markRange.end();

        double startPosition =
                m_waveformRenderer->transformSamplePositionInRendererWorld(
                        startSample);
        double endPosition = m_waveformRenderer->transformSamplePositionInRendererWorld(endSample);

        startPosition = qRound(startPosition * devicePixelRatio - waveformSnapOffset) /
                static_cast<double>(devicePixelRatio);
        endPosition = qRound(endPosition * devicePixelRatio - waveformSnapOffset) /
                static_cast<double>(devicePixelRatio);

        // range not in the current display
        if (startPosition > m_waveformRenderer->getLength() || endPosition < 0) {
            continue;
        }

        QColor color = markRange.enabled() ? markRange.m_activeColor : markRange.m_disabledColor;
        color.setAlphaF(0.3f);
        // A range the skin sets fully transparent is not drawn
        const double opacity = markRange.enabled()
                ? markRange.m_enabledOpacity
                : markRange.m_disabledOpacity;
        if (opacity <= 0.0) {
            continue;
        }

        // Append a new node if none left, or reuse an existing one.
        if (!pChild) {
            auto pNode = std::make_unique<GeometryNode>();
            pChild = pNode.get();
            pChild->initForRectangles<UniColorMaterial>(1);
            appendChildNode(std::move(pNode));
        }

        updateNode(pChild,
                color,
                {static_cast<float>(startPosition), 0.f},
                {static_cast<float>(endPosition) + 1.f,
                        static_cast<float>(m_waveformRenderer->getBreadth())});

        pChild = static_cast<GeometryNode*>(pChild->nextSibling());
    }
    if (m_showSections) {
        pChild = updateSections(pChild, waveformSnapOffset);
    }

    // Remove all remaining nodes
    while (pChild) {
        auto* pNextChild = static_cast<GeometryNode*>(pChild->nextSibling());
        auto pNode = detachChildNode(pChild);
        pChild = pNextChild;
    }
}

rendergraph::GeometryNode* WaveformRenderMarkRange::updateSections(
        GeometryNode* pChild, double snapOffset) {
    const TrackPointer pTrack = m_waveformRenderer->getTrackInfo();
    const TrackId trackId = pTrack ? pTrack->getId() : TrackId();
    // The parts change only after an analysis or a cue edit: read them
    // again on a new track and twice a second, never on every frame
    if (trackId != m_sectionsTrackId || ++m_sectionsAge >= 30) {
        m_sectionsTrackId = trackId;
        m_sectionsAge = 0;
        m_sections = pTrack ? mixxx::trackSections(pTrack) : std::vector<mixxx::TrackSection>();
    }
    if (m_sections.empty()) {
        return pChild;
    }
    const float devicePixelRatio = m_waveformRenderer->getDevicePixelRatio();
    const float length = static_cast<float>(m_waveformRenderer->getLength());
    const float breadth = static_cast<float>(m_waveformRenderer->getBreadth());
    const float band = std::max(3.0f, std::round(breadth * 0.05f));
    const float divider = std::max(2.0f, 2.0f / devicePixelRatio);
    const auto toPixel = [&](double frame) {
        const double position = m_waveformRenderer->transformSamplePositionInRendererWorld(
                frame * 2.0);
        return static_cast<float>(
                qRound(position * devicePixelRatio - snapOffset) /
                static_cast<double>(devicePixelRatio));
    };
    const auto addRect = [&](QColor color, QVector2D lt, QVector2D rb) {
        if (!pChild) {
            auto pNode = std::make_unique<GeometryNode>();
            pChild = pNode.get();
            pChild->initForRectangles<UniColorMaterial>(1);
            appendChildNode(std::move(pNode));
        }
        updateNode(pChild, color, lt, rb);
        pChild = static_cast<GeometryNode*>(pChild->nextSibling());
    };
    for (const mixxx::TrackSection& section : m_sections) {
        const float start = toPixel(section.startFrame);
        const float end = toPixel(section.endFrame);
        if (start > length || end < 0 || end <= start) {
            continue;
        }
        QColor tint = section.color;
        tint.setAlphaF(0.08f);
        addRect(tint, {start, 0.f}, {end, breadth - band});
        QColor bottom = section.color;
        bottom.setAlphaF(0.85f);
        addRect(bottom, {start, breadth - band}, {end, breadth});
        // The divider where the part starts (none at the start of the track)
        if (section.startFrame > 0) {
            addRect(section.color, {start, 0.f}, {start + divider, breadth});
        }
    }
    return pChild;
}
void WaveformRenderMarkRange::updateNode(GeometryNode* pChild,
        QColor color,
        QVector2D lt,
        QVector2D rb) {
    VertexUpdater vertexUpdater{pChild->geometry().vertexDataAs<Geometry::Point2D>()};
    vertexUpdater.addRectangle(lt, rb);
    pChild->material().setUniform(1, color);
    pChild->markDirtyGeometry();
    pChild->markDirtyMaterial();
}

} // namespace allshader

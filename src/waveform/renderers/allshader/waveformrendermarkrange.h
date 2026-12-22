#pragma once

#include <QColor>
#include <QVector2D>

#include "rendergraph/node.h"
#include "util/class.h"
#include "waveform/renderers/waveformmarkrange.h"
#include "waveform/renderers/waveformrendererabstract.h"
#include "waveform/renderers/tracksections.h"

class QDomNode;
class SkinContext;

namespace rendergraph {
class GeometryNode;
} // namespace rendergraph

namespace allshader {
class WaveformRenderMarkRange;
} // namespace allshader

class allshader::WaveformRenderMarkRange final : public ::WaveformRendererAbstract,
                                                 public rendergraph::Node {
  public:
    explicit WaveformRenderMarkRange(WaveformWidgetRenderer* waveformWidget);

    void addRange(WaveformMarkRange&& range) {
        m_markRanges.push_back(std::move(range));
    }

    // Pure virtual from WaveformRendererAbstract, not used
    void draw(QPainter* painter, QPaintEvent* event) override final;

    void setup(const QDomNode& node, const SkinContext& skinContext) override;

    void update() override;

    /// Shows or hides the TrackSense parts (tint and bottom band)
    void setShowSections(bool show) {
        m_showSections = show;
    }

  private:
    bool m_showSections = true;
    void updateNode(rendergraph::GeometryNode* pChild,
            QColor color,
            QVector2D lt,
            QVector2D rb);

    /// Adds the TrackSense parts: a light tint, a divider at the start and
    /// a band along the bottom, each in the color of its part
    rendergraph::GeometryNode* updateSections(rendergraph::GeometryNode* pChild,
            double snapOffset);

    std::vector<WaveformMarkRange> m_markRanges;
    std::vector<mixxx::TrackSection> m_sections;
    TrackId m_sectionsTrackId;
    int m_sectionsAge = 0;

    DISALLOW_COPY_AND_ASSIGN(WaveformRenderMarkRange);
};

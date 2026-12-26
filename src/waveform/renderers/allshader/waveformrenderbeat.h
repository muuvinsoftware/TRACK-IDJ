#pragma once

#include <QColor>

#include "rendergraph/geometrynode.h"
#include "util/class.h"
#include "waveform/renderers/waveformrendererabstract.h"

class QDomNode;
class SkinContext;

namespace allshader {
class WaveformRenderBeat;
} // namespace allshader

class allshader::WaveformRenderBeat final
        : public QObject,
          public ::WaveformRendererAbstract,
          public rendergraph::GeometryNode {
    Q_OBJECT
  public:
    explicit WaveformRenderBeat(WaveformWidgetRenderer* waveformWidget,
            ::WaveformRendererAbstract::PositionSource type =
                    ::WaveformRendererAbstract::Play);

    // Pure virtual from WaveformRendererAbstract, not used
    void draw(QPainter* painter, QPaintEvent* event) override final;

    void setup(const QDomNode& node, const SkinContext& skinContext) override;

    // Virtuals for rendergraph::Node
    void preprocess() override;

  public slots:
    void setColor(const QColor& color) {
        m_color = color;
    }

  public:
    /// Which lines are drawn, for a skin with another color for the bars
    enum class Lines {
        All,
        Bars,
        Beats, // without the first of the bar
    };
    void setLines(Lines lines) {
        m_lines = lines;
    }
    /// Beats one pixel wide, on the pixel where the beat starts; bars one
    /// pixel more before it, so no line covers the attack
    void setThin(bool thin) {
        m_thin = thin;
    }

  private:
    Lines m_lines{Lines::All};
    bool m_thin{false};
    QColor m_color;
    bool m_isSlipRenderer;

    bool preprocessInner();

    DISALLOW_COPY_AND_ASSIGN(WaveformRenderBeat);
};

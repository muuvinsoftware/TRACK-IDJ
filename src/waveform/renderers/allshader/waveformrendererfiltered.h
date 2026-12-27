#pragma once

#include <vector>

#include "rendergraph/geometrynode.h"
#include "util/class.h"
#include "waveform/renderers/allshader/waveformrenderersignalbase.h"
#include "waveform/renderers/wavelook.h"
#include "waveform/waveform.h"

namespace allshader {
class WaveformRendererFiltered;
} // namespace allshader

class allshader::WaveformRendererFiltered final
        : public allshader::WaveformRendererSignalBase,
          public rendergraph::GeometryNode {
  public:
    explicit WaveformRendererFiltered(WaveformWidgetRenderer* waveformWidget,
            bool rgbStacked,
            ::WaveformRendererSignalBase::Options options);

    /// Three solid layers, one in front of the other: lows at the back, mids,
    /// highs in front along the whole center line. Every hit starts at full
    /// height exactly where it is in the audio and falls smoothly.
    void setLayered(bool layered) {
        m_layered = layered;
    }

    /// PRISM, HORIZON or COMET instead of the layers, see wavelook.h
    void setLook(mixxx::wavelook::Look look) {
        m_look = look;
    }

    // Pure virtual from WaveformRendererSignalBase, not used
    void onSetup(const QDomNode& node) override;

    // Virtuals for rendergraph::Node
    void preprocess() override;

  private:
    const bool m_bRgbStacked;
    bool m_layered{false};
    // Heights of the three bands in the part shown, reused in every frame
    std::vector<float> m_envelopes[3];
    mixxx::wavelook::Look m_look{mixxx::wavelook::Look::None};
    // Loudest levels of the track shown, measured once per track
    ConstWaveformPointer m_pMeasuredWaveform;
    int m_measuredCompletion{0};
    mixxx::wavelook::Peaks m_peaks;
    std::vector<float> m_attack;
    std::vector<rendergraph::Geometry::RGBColoredPoint2D> m_vertices;
    bool preprocessInner();
    bool preprocessLayered();
    bool preprocessLook();

    DISALLOW_COPY_AND_ASSIGN(WaveformRendererFiltered);
};

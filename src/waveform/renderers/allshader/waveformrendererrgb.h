#pragma once

#include "rendergraph/geometrynode.h"
#include "util/class.h"
#include "waveform/renderers/allshader/waveformrenderersignalbase.h"

namespace allshader {
class WaveformRendererRGB;
} // namespace allshader

class allshader::WaveformRendererRGB final
        : public allshader::WaveformRendererSignalBase,
          public rendergraph::GeometryNode {
  public:
    explicit WaveformRendererRGB(WaveformWidgetRenderer* waveformWidget,
            ::WaveformRendererAbstract::PositionSource type =
                    ::WaveformRendererAbstract::Play,
            ::WaveformRendererSignalBase::Options options =
                    ::WaveformRendererSignalBase::Option::None);

    // Pure virtual from WaveformRendererSignalBase, not used
    void onSetup(const QDomNode& node) override;

    bool supportsSlip() const override {
        return true;
    }

    // Virtuals for rendergraph::Node
    void preprocess() override;

    /// Colors the waveform by the hot cues: from each hot cue to the next one
    /// the waveform takes the color of that cue
    void setCueColoredSections(bool enabled) {
        m_cueColoredSections = enabled;
    }
    /// The band colors add up like light: when every band is loud the
    /// waveform goes white, and quiet passages get darker
    void setAdditiveColors(bool enabled) {
        m_additiveColors = enabled;
    }

  private:
    bool m_isSlipRenderer;
    bool m_cueColoredSections{false};
    bool m_additiveColors{false};
    ::WaveformRendererSignalBase::Options m_options;

    bool preprocessInner();

    DISALLOW_COPY_AND_ASSIGN(WaveformRendererRGB);
};

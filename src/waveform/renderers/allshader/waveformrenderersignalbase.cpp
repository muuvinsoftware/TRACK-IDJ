#include "waveform/renderers/allshader/waveformrenderersignalbase.h"

#include "util/colorcomponents.h"
#include "waveform/renderers/waveformnowhite.h"

namespace allshader {

WaveformRendererSignalBase::WaveformRendererSignalBase(
        WaveformWidgetRenderer* waveformWidget, ::WaveformRendererSignalBase::Options options)
        : ::WaveformRendererSignalBase(waveformWidget, options),
          m_ignoreStem(false) {
}

void WaveformRendererSignalBase::draw(QPainter*, QPaintEvent*) {
    DEBUG_ASSERT(false);
}

void WaveformRendererSignalBase::setAxesColor(const QColor& axesColor) {
    getRgbF(axesColor, &m_axesColor_r, &m_axesColor_g, &m_axesColor_b, &m_axesColor_a);
}

void WaveformRendererSignalBase::setColor(const QColor& color) {
    // Waveforms are never white
    const QColor signalColor = mixxx::waveformColorWithoutWhite(color);
    getRgbF(signalColor, &m_signalColor_r, &m_signalColor_g, &m_signalColor_b);
    getHsvF(signalColor, &m_signalColor_h, &m_signalColor_s, &m_signalColor_v);
}

void WaveformRendererSignalBase::setLowColor(const QColor& lowColor) {
    m_skinLowColor = lowColor;
    updateBandColors();
}

void WaveformRendererSignalBase::setMidColor(const QColor& midColor) {
    m_skinMidColor = midColor;
    updateBandColors();
}

void WaveformRendererSignalBase::setHighColor(const QColor& highColor) {
    m_skinHighColor = highColor;
    updateBandColors();
}

void WaveformRendererSignalBase::updateBandColors() {
    // Waveforms are never white: a white or gray band takes the hue of the
    // band below it (white highs the hue of the mids)
    QColor lowColor = m_skinLowColor;
    QColor midColor = m_skinMidColor;
    QColor highColor = m_skinHighColor;
    if (!m_exactColors) {
        lowColor = mixxx::waveformColorWithoutWhite(lowColor);
        midColor = mixxx::waveformColorWithoutWhite(midColor,
                lowColor.isValid() ? lowColor : mixxx::waveformDefaultColor());
        highColor = mixxx::waveformColorWithoutWhite(highColor,
                midColor.isValid() ? midColor : mixxx::waveformDefaultColor());
    }
    if (lowColor.isValid()) {
        getRgbF(lowColor, &m_rgbLowColor_r, &m_rgbLowColor_g, &m_rgbLowColor_b);
        getRgbF(lowColor, &m_lowColor_r, &m_lowColor_g, &m_lowColor_b);
    }
    if (midColor.isValid()) {
        getRgbF(midColor, &m_rgbMidColor_r, &m_rgbMidColor_g, &m_rgbMidColor_b);
        getRgbF(midColor, &m_midColor_r, &m_midColor_g, &m_midColor_b);
    }
    if (highColor.isValid()) {
        getRgbF(highColor, &m_rgbHighColor_r, &m_rgbHighColor_g, &m_rgbHighColor_b);
        getRgbF(highColor, &m_highColor_r, &m_highColor_g, &m_highColor_b);
    }
}

} // namespace allshader

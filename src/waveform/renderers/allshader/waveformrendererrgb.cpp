#include "waveform/renderers/allshader/waveformrendererrgb.h"

#include "rendergraph/material/rgbmaterial.h"
#include "rendergraph/vertexupdaters/rgbvertexupdater.h"
#include "track/track.h"
#include "util/colorcomponents.h"
#include "util/math.h"
#include "waveform/renderers/cuecoloredsections.h"
#include "waveform/renderers/waveformnowhite.h"
#include "waveform/renderers/waveformwidgetrenderer.h"
#include "waveform/waveform.h"

using namespace rendergraph;

namespace allshader {

WaveformRendererRGB::WaveformRendererRGB(WaveformWidgetRenderer* waveformWidget,
        ::WaveformRendererAbstract::PositionSource type,
        ::WaveformRendererSignalBase::Options options)
        : WaveformRendererSignalBase(waveformWidget, options),
          m_isSlipRenderer(type == ::WaveformRendererAbstract::Slip),
          m_options(options) {
    initForRectangles<RGBMaterial>(0);
    setUsePreprocess(true);
}

void WaveformRendererRGB::onSetup(const QDomNode&) {
}

void WaveformRendererRGB::preprocess() {
    if (!preprocessInner()) {
        if (geometry().vertexCount() != 0) {
            geometry().allocate(0);
            markDirtyGeometry();
        }
    }
}

bool WaveformRendererRGB::preprocessInner() {
    TrackPointer pTrack = m_waveformRenderer->getTrackInfo();

    if (!pTrack || (m_isSlipRenderer && !m_waveformRenderer->isSlipActive())) {
        return false;
    }

    auto positionType = m_isSlipRenderer ? ::WaveformRendererAbstract::Slip
                                         : ::WaveformRendererAbstract::Play;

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
            m_waveformRenderer->getFirstDisplayedPosition(positionType) * visualFramesSize;
    const double lastVisualFrame =
            m_waveformRenderer->getLastDisplayedPosition(positionType) * visualFramesSize;

    // Represents the # of visual frames per horizontal pixel.
    const double visualIncrementPerPixel =
            (lastVisualFrame - firstVisualFrame) / static_cast<double>(pixelLength);

    // Fixes a sporadic crash caused by a division by zero on waveform initialization
    if (visualIncrementPerPixel == 0.0) {
        return false;
    }

    // Per-band gain from the EQ knobs.
    float allGain = 1.0f;
    float lowGain = 1.0f;
    float midGain = 1.0f;
    float highGain = 1.0f;
    getGains(&allGain, &lowGain, &midGain, &highGain);

    const float breadth = static_cast<float>(m_waveformRenderer->getBreadth());
    const float halfBreadth = breadth / 2.0f;

    const float heightFactorAbs = allGain * halfBreadth / m_maxValue;
    const float heightFactor[2] = {-heightFactorAbs, heightFactorAbs};
    const bool splitLeftRight = m_options & ::WaveformRendererSignalBase::Option::SplitStereoSignal;

    float low_r = static_cast<float>(m_rgbLowColor_r);
    float mid_r = static_cast<float>(m_rgbMidColor_r);
    float high_r = static_cast<float>(m_rgbHighColor_r);
    float low_g = static_cast<float>(m_rgbLowColor_g);
    float mid_g = static_cast<float>(m_rgbMidColor_g);
    float high_g = static_cast<float>(m_rgbHighColor_g);
    float low_b = static_cast<float>(m_rgbLowColor_b);
    float mid_b = static_cast<float>(m_rgbMidColor_b);
    float high_b = static_cast<float>(m_rgbHighColor_b);

    // Hot cue sections: from each hot cue to the next one the waveform takes
    // the color of that cue (in visual frames, like xVisualFrame below)
    const std::vector<mixxx::CueColoredSection> cueSections = m_cueColoredSections
            ? mixxx::cueColoredSections(pTrack)
            : std::vector<mixxx::CueColoredSection>{};
    const double audioVisualRatio = waveform->getAudioVisualRatio();
    std::size_t nextCueSection = 0;
    const auto applyCueSection = [&](double visualFrame) {
        if (cueSections.empty() || audioVisualRatio <= 0.0) {
            return;
        }
        const double frame = visualFrame * audioVisualRatio;
        if (nextCueSection > 0 && frame < cueSections[nextCueSection - 1].startFrame) {
            // Restart from the beginning (only happens for the first pixel)
            nextCueSection = 0;
            low_r = static_cast<float>(m_rgbLowColor_r);
            low_g = static_cast<float>(m_rgbLowColor_g);
            low_b = static_cast<float>(m_rgbLowColor_b);
            mid_r = static_cast<float>(m_rgbMidColor_r);
            mid_g = static_cast<float>(m_rgbMidColor_g);
            mid_b = static_cast<float>(m_rgbMidColor_b);
            high_r = static_cast<float>(m_rgbHighColor_r);
            high_g = static_cast<float>(m_rgbHighColor_g);
            high_b = static_cast<float>(m_rgbHighColor_b);
        }
        bool changed = false;
        while (nextCueSection < cueSections.size() &&
                cueSections[nextCueSection].startFrame <= frame) {
            ++nextCueSection;
            changed = true;
        }
        if (changed) {
            const mixxx::CueColoredSection& section = cueSections[nextCueSection - 1];
            if (section.normalColors) {
                low_r = static_cast<float>(m_rgbLowColor_r);
                low_g = static_cast<float>(m_rgbLowColor_g);
                low_b = static_cast<float>(m_rgbLowColor_b);
                mid_r = static_cast<float>(m_rgbMidColor_r);
                mid_g = static_cast<float>(m_rgbMidColor_g);
                mid_b = static_cast<float>(m_rgbMidColor_b);
                high_r = static_cast<float>(m_rgbHighColor_r);
                high_g = static_cast<float>(m_rgbHighColor_g);
                high_b = static_cast<float>(m_rgbHighColor_b);
                return;
            }
            low_r = static_cast<float>(section.low.redF());
            low_g = static_cast<float>(section.low.greenF());
            low_b = static_cast<float>(section.low.blueF());
            mid_r = static_cast<float>(section.mid.redF());
            mid_g = static_cast<float>(section.mid.greenF());
            mid_b = static_cast<float>(section.mid.blueF());
            high_r = static_cast<float>(section.high.redF());
            high_g = static_cast<float>(section.high.greenF());
            high_b = static_cast<float>(section.high.blueF());
        }
    };

    // Effective visual frame for x
    double xVisualFrame = qRound(firstVisualFrame / visualIncrementPerPixel) *
            visualIncrementPerPixel;

    const int numVerticesPerLine = 6; // 2 triangles

    const int reserved = numVerticesPerLine *
            // Slip renderer only render a single channel, so the vertices count doesn't change
            ((splitLeftRight && !m_isSlipRenderer ? pixelLength * 2 : pixelLength) + 1);

    geometry().setDrawingMode(Geometry::DrawingMode::Triangles);
    geometry().allocate(reserved);
    markDirtyGeometry();

    RGBVertexUpdater vertexUpdater{geometry().vertexDataAs<Geometry::RGBColoredPoint2D>()};
    vertexUpdater.addRectangle({0.f,
                                       halfBreadth - 0.5f},
            {static_cast<float>(length),
                    m_isSlipRenderer ? halfBreadth : halfBreadth + 0.5f},
            {static_cast<float>(m_axesColor_r),
                    static_cast<float>(m_axesColor_g),
                    static_cast<float>(m_axesColor_b)});

    const double maxSamplingRange = visualIncrementPerPixel / 2.0;

    for (int pos = 0; pos < pixelLength; ++pos) {
        const int visualFrameStart = std::lround(xVisualFrame - maxSamplingRange);
        const int visualFrameStop = std::lround(xVisualFrame + maxSamplingRange);

        const int visualIndexStart = std::max(visualFrameStart * 2, 0);
        const int visualIndexStop =
                std::min(std::max(visualFrameStop, visualFrameStart + 1) * 2, dataSize - 1);

        const float fpos = static_cast<float>(pos) * invDevicePixelRatio;
        applyCueSection(xVisualFrame);

        // Find the max values for low, mid, high and all in the waveform data.
        // - Max of left and right
        uchar u8maxLow[2]{};
        uchar u8maxMid[2]{};
        uchar u8maxHigh[2]{};
        // - Per channel
        uchar u8maxAllChn[2]{};
        for (int chn = 0; chn < 2; chn++) {
            // In case we don't render individual color per channel, we use only
            // the first field of the arrays to perform signal max
            int signalChn = splitLeftRight ? chn : 0;
            // data is interleaved left / right
            for (int i = visualIndexStart + chn; i < visualIndexStop + chn; i += 2) {
                const WaveformData& waveformData = data[i];

                u8maxLow[signalChn] = math_max(u8maxLow[signalChn], waveformData.filtered.low);
                u8maxMid[signalChn] = math_max(u8maxMid[signalChn], waveformData.filtered.mid);
                u8maxHigh[signalChn] = math_max(u8maxHigh[signalChn], waveformData.filtered.high);
                u8maxAllChn[signalChn] = math_max(
                        u8maxAllChn[signalChn], waveformData.filtered.all);
            }
        }
        float maxAllChn[2]{static_cast<float>(u8maxAllChn[0]), static_cast<float>(u8maxAllChn[1])};

        // In case we don't render individual color per channel, all the
        // signal information is in the first field of each array. If
        // this is the split render, we only render the left channel
        // anyway.
        for (int chn = 0;
                chn < (splitLeftRight && !m_isSlipRenderer ? 2 : 1);
                chn++) {
            // Cast to float
            float maxLowU = static_cast<float>(u8maxLow[chn]);
            float maxMidU = static_cast<float>(u8maxMid[chn]);
            float maxHighU = static_cast<float>(u8maxHigh[chn]);

            // Apply the gains
            float maxLow = maxLowU * lowGain;
            float maxMid = maxMidU * midGain;
            float maxHigh = maxHighU * highGain;

            float allUnscaled = maxLowU + maxMidU + maxHighU;
            float eqGain = 1.0f;
            if (allUnscaled > 0.0f) {
                eqGain = (maxLow + maxMid + maxHigh) / allUnscaled;
            }

            // Use the gained maxLow, maxMid and maxHigh values to calculate the color components
            float red = maxLow * low_r + maxMid * mid_r + maxHigh * high_r;
            float green = maxLow * low_g + maxMid * mid_g + maxHigh * high_g;
            float blue = maxLow * low_b + maxMid * mid_b + maxHigh * high_b;

            // Normalize the color components using the maximum of the three
            const float maxComponent = math_max3(red, green, blue);
            if (m_additiveColors) {
                // Additive light, like the Serato RGB view: each band adds
                // its own light, so lows + mids read orange/yellow, mids +
                // highs cyan and a full hit white. Mids and highs are lifted
                // because they carry less energy than the lows
                float r = maxLow * low_r + maxMid * 2.6f * mid_r + maxHigh * 3.0f * high_r;
                float g = maxLow * low_g + maxMid * 2.6f * mid_g + maxHigh * 3.0f * high_g;
                float b = maxLow * low_b + maxMid * 2.6f * mid_b + maxHigh * 3.0f * high_b;
                const float top = math_max3(r, g, b);
                // The level of the column sets its brightness; quiet
                // passages stay readable but dimmer
                const float level = math_min(1.f,
                        0.5f + 0.5f * maxAllChn[chn] / 200.f);
                const float scale = top > 0.f ? level * 1.35f / top : 0.f;
                red = math_min(1.f, r * scale);
                green = math_min(1.f, g * scale);
                blue = math_min(1.f, b * scale);
                // Loud hits burn toward white
                const float peak = maxAllChn[chn] / 255.f;
                float spill = 0.f;
                if (peak > 0.72f) {
                    spill = math_min(0.85f, (peak - 0.72f) * 3.0f);
                }
                red += (1.f - red) * spill;
                green += (1.f - green) * spill;
                blue += (1.f - blue) * spill;
            } else if (maxComponent == 0.f) {
                // Avoid division by 0
                red = 0.f;
                green = 0.f;
                blue = 0.f;
            } else {
                const float normFactor = 1.f / maxComponent;
                red *= normFactor;
                green *= normFactor;
                blue *= normFactor;
                // The band mix is never white: pale pixels keep the hue of
                // the mix, gray ones take the hue of the lows
                mixxx::waveformAvoidWhite(&red, &green, &blue, low_r, low_g, low_b);
            }

            // Lines are thin rectangles
            if (!splitLeftRight) {
                vertexUpdater.addRectangle(
                        {fpos - halfPixelSize,
                                halfBreadth -
                                        heightFactorAbs * eqGain *
                                                maxAllChn[chn]},
                        {fpos + halfPixelSize,
                                m_isSlipRenderer ? halfBreadth
                                                 : halfBreadth +
                                                heightFactorAbs * eqGain *
                                                        maxAllChn[chn]},
                        {red, green, blue});
            } else {
                // note: heightFactor is the same for left and right,
                // but negative for left (chn 0) and positive for right (chn 1)
                vertexUpdater.addRectangle({fpos - halfPixelSize,
                                                   halfBreadth},
                        {fpos + halfPixelSize,
                                halfBreadth + heightFactor[chn] * eqGain * maxAllChn[chn]},
                        {red,
                                green,
                                blue});
            }
        }

        xVisualFrame += visualIncrementPerPixel;
    }

    DEBUG_ASSERT(reserved == vertexUpdater.index());

    markDirtyMaterial();

    return true;
}

} // namespace allshader

#pragma once

#include <QColor>
#include <algorithm>
#include <cmath>
#include <vector>

#include "track/cue.h"
#include "track/track.h"
#include "track/trackstructure.h"
#include "util/color/rgbcolor.h"
#include "waveform/renderers/waveformnowhite.h"

namespace mixxx {

/// One section of a waveform colored by the hot cues: from the hot cue to the
/// next one the waveform takes the color of that cue.
struct CueColoredSection {
    /// Audio frame where the section starts (the hot cue position)
    double startFrame;
    /// Band colors of the section: the lows in the cue color, the mids a
    /// lighter tint of it and the highs almost white, so the waveform keeps
    /// its three band look in the color of the cue
    QColor low;
    QColor mid;
    QColor high;
    /// A white or gray hot cue: waveforms are never white, so its section
    /// keeps the normal colors of the waveform
    bool normalColors;
};

/// The section of one color: the lows in the color, the mids and highs
/// lighter tints of it (never white)
inline CueColoredSection coloredSection(double startFrame, const QColor& color) {
    if (waveformColorWithoutWhite(color) != color.toRgb()) {
        // Too pale for a waveform
        return {startFrame, QColor(), QColor(), QColor(), true};
    }
    const auto tint = [&color](double white) {
        const QColor lighter = QColor::fromRgbF(
                static_cast<float>(color.redF() * (1.0 - white) + white),
                static_cast<float>(color.greenF() * (1.0 - white) + white),
                static_cast<float>(color.blueF() * (1.0 - white) + white));
        return waveformColorWithoutWhite(lighter, color);
    };
    return {startFrame, color, tint(0.45), tint(0.85), false};
}

/// Sections of the hot cues among the cues, sorted by position. Before the
/// first hot cue the waveform keeps its normal colors.
inline std::vector<CueColoredSection> cueColoredSections(const QList<CuePointer>& cues) {
    std::vector<CueColoredSection> sections;
    for (const CuePointer& pCue : cues) {
        if (!pCue || pCue->getType() != CueType::HotCue) {
            continue;
        }
        const audio::FramePos position = pCue->getPosition();
        if (!position.isValid()) {
            continue;
        }
        sections.push_back(coloredSection(position.value(), RgbColor::toQColor(pCue->getColor())));
    }
    std::sort(sections.begin(),
            sections.end(),
            [](const CueColoredSection& a, const CueColoredSection& b) {
                return a.startFrame < b.startFrame;
            });
    return sections;
}

/// Sections of the track: the TrackSense sections in their colors, and each
/// hot cue in the color of its button from the cue on (a hot cue on or near
/// the start of a section, within a second, gives that section its color).
/// The colors change as soon as a cue is set or gets another color.
inline std::vector<CueColoredSection> cueColoredSections(const TrackPointer& pTrack) {
    if (!pTrack) {
        return {};
    }
    std::vector<CueColoredSection> cueSections = cueColoredSections(pTrack->getCuePoints());
    const std::vector<StructurePart> parts = TrackStructure::instance()->get(pTrack->getId());
    if (parts.empty()) {
        return cueSections;
    }
    const double sampleRate = pTrack->getSampleRate().isValid()
            ? static_cast<double>(pTrack->getSampleRate().value())
            : 44100.0;
    const double tolerance = sampleRate;
    std::vector<CueColoredSection> sections;
    sections.reserve(parts.size() + cueSections.size());
    for (const StructurePart& part : parts) {
        const bool hasCue = std::any_of(cueSections.begin(),
                cueSections.end(),
                [&](const CueColoredSection& cue) {
                    return std::abs(cue.startFrame - part.startFrame) <= tolerance;
                });
        if (!hasCue) {
            sections.push_back(coloredSection(
                    part.startFrame, RgbColor::toQColor(RgbColor(part.color))));
        }
    }
    sections.insert(sections.end(), cueSections.begin(), cueSections.end());
    std::sort(sections.begin(),
            sections.end(),
            [](const CueColoredSection& a, const CueColoredSection& b) {
                return a.startFrame < b.startFrame;
            });
    return sections;
}
} // namespace mixxx

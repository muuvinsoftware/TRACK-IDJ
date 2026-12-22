#pragma once

#include <QColor>
#include <QPainter>
#include <QRectF>
#include <QString>
#include <vector>

#include "track/beats.h"
#include "track/track.h"

namespace mixxx {

/// One part of the track (like the song sections of TrackSense in djay):
/// from a hot cue to the next one, named after the cue (the smart cues are
/// named after their part: Intro, Drop, Break...) in the color of the cue.
struct TrackSection {
    double startFrame;
    double endFrame;
    QString label;
    QColor color;
    /// Length in bars (on the grid), -1 without a grid
    int bars = -1;
};

/// Where the play position is among the sections: the section playing, the
/// bars left to the next one and the bar of the phrase (1 to 8)
struct TrackSectionPosition {
    int index = -1;
    int barsToNext = -1;
    int phraseBar = 0;

    bool operator==(const TrackSectionPosition& other) const {
        return index == other.index && barsToNext == other.barsToNext &&
                phraseBar == other.phraseBar;
    }
    bool operator!=(const TrackSectionPosition& other) const {
        return !(*this == other);
    }
};

/// The sections of the hot cues of the track, sorted by position
std::vector<TrackSection> trackSections(const TrackPointer& pTrack);

/// The section at a frame and the bars to the next section
TrackSectionPosition trackSectionPosition(const std::vector<TrackSection>& sections,
        const BeatsPointer& pBeats,
        double frame,
        int phraseBar);

/// The strip of the sections along the bottom of an overview
QRectF trackSectionStrip(const QRectF& area);

/// Draws the sections over an overview of the whole track (horizontal), like
/// TrackSense of djay: along the bottom a rounded box per section with its
/// name (or its length in bars when the name does not fit), the one playing
/// filled in its color, the others dark with the text in their color, and on
/// the left the phrase meter with the bars to the next section
void drawTrackSections(QPainter* pPainter,
        const QRectF& area,
        const std::vector<TrackSection>& sections,
        double trackFrames,
        const TrackSectionPosition& position);

/// Start frame of the section under a point of the strip, or -1
double trackSectionStartAt(const QRectF& area,
        const std::vector<TrackSection>& sections,
        double trackFrames,
        const QPointF& point);

} // namespace mixxx

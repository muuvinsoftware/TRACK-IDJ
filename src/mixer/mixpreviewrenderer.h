#pragma once

#include <QString>
#include <vector>

#include "track/track_decl.h"

namespace mixxx {

/// Reads files and renders the preview of a transition. Everything here
/// runs in a worker thread, never in the audio callback.
namespace mixpreview {

struct Side {
    TrackPointer pTrack;
    /// Where the piece starts and how long it is, in frames of the file
    double startFrame = 0.0;
    double lengthFrames = 0.0;
};

/// Renders "out" into "in" as a 16 bit WAV file:
/// 16 beats of the track playing, 32 beats with both (the bass changes
/// hands in the middle) and 16 beats of the next track. in.lengthFrames is
/// stretched onto the last 48 beats, the key stays the original.
/// Returns an error text, empty when the file was written.
QString render(const Side& out, const Side& in, const QString& wavPath);

/// Where someone sings, in steps of 100 ms, from the vocals stem of the
/// track (empty when there is none)
std::vector<bool> vocalMap(const QString& vocalsFile);

} // namespace mixpreview
} // namespace mixxx

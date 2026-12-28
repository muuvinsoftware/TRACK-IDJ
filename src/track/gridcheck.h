#pragma once

#include <QString>
#include <vector>

#include "track/beats.h"
#include "track/track_decl.h"

namespace mixxx {

/// GRID CHECK of the PREPARATION screen: how far the kicks are from the beat
/// lines at four places of the track, measured on its audio
struct GridCheck {
    struct Spot {
        double seconds = 0.0;
        /// From the line to the kick: later is positive
        double ms = 0.0;
        /// Beats with a kick that were measured, 0: no kicks there
        int kicks = 0;
    };
    std::vector<Spot> spots;
    /// Kicks on the line, of all the measured ones, -1: nothing measured
    int percent = -1;
};

/// Reads four short pieces of the file: only in a worker thread
GridCheck checkGrid(const TrackPointer& pTrack, const BeatsPointer& pBeats);

} // namespace mixxx

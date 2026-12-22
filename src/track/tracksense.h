#pragma once

#include <array>
#include <optional>
#include <vector>

namespace mixxx::tracksense {

/// TrackSense on or off in the whole app: the structure analysis of the
/// smart cues and the section strips of the skins. Off for now: the pads
/// come from the older cue analysis and the overviews show no sections
inline constexpr bool kEnabled = false;

/// The kinds of section (like the phrases of rekordbox for dance music)
enum class Section {
    Intro = 0,
    Up = 1,     // builds, verses, the groove before the peak
    Chorus = 2, // the peak: the drop
    Down = 3,   // breakdown: the energy goes down
    Outro = 4,
};

/// Levels of each bar, as beatutils.cpp measures them: bass, mids, highs,
/// whole sound and the hit of the kick (relative to the loud parts, 0..1.2)
enum Band { kLow = 0, kMid, kHigh, kAll, kKick, kBands };
using BarLevels = std::array<std::vector<double>, kBands>;

struct Result {
    /// First bar with sound: the phrases count from it (4 bar grid)
    int anchor = 0;
    /// Bar after the last bar with sound
    int last = 0;
    /// The sections: first bar and kind (the first starts at bar 0)
    std::vector<std::pair<int, Section>> parts;
    /// How sure the start of each section is (0..1, 1 for the first)
    std::vector<double> strength;
    /// Bars for the pads: the start of the music and the surest section
    /// starts, 4 bars apart or more, sorted
    std::vector<int> pads;
    /// Per grid point (block i >= 1): probability that a section starts
    std::vector<double> boundary;
};

/// Finds the sections of a track from its bar levels. The model (a boundary
/// detector on the 4 bar grid and a section classifier, small neural
/// networks) was trained on the phrase analysis of rekordbox. Empty when the
/// track is too short.
std::optional<Result> analyse(const BarLevels& bar, int maxPads = 8);

} // namespace mixxx::tracksense

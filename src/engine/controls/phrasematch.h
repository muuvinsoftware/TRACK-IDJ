#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <optional>

/// Phrase Sync: where a deck has to play so its sections (Intro, Verse, Build,
/// Drop, Break, Outro) line up with those of the deck it follows and both
/// reach their next section together. Pure math in beats of the beat grids,
/// without locks or allocations: it runs in the audio callback.
namespace phrasematch {

/// 8 bars of 4 beats
constexpr double kPhraseBeats = 32.0;
constexpr double kBarBeats = 4.0;

/// Section starts of a track in frames, in order, as found by the structure
/// analysis. The anchor is the 1 of any phrase, for a track without sections.
struct Marks {
    static constexpr int kMaxSections = 64;
    int count = 0;
    double anchor = -1.0;
    std::array<double, kMaxSections> frames{};
};

/// The section playing, in beats of the grid of its track
struct Section {
    double start = 0.0;
    /// Start of the next section; nothing in the last one
    std::optional<double> next;
};

inline double modulo(double value, double length) {
    const double rest = std::fmod(value, length);
    return rest < 0 ? rest + length : rest;
}

/// The section at the beat pPosition. toBeat turns a frame of the track into
/// its beat number.
template<typename ToBeat>
Section sectionAt(const Marks& marks, double position, ToBeat toBeat) {
    if (marks.count < 2) {
        // No sections: phrases of 8 bars, counted from the anchor (or from
        // the first beat of the grid)
        const double anchor = marks.anchor >= 0 ? std::round(toBeat(marks.anchor)) : 0.0;
        const double start = position - modulo(position - anchor, kPhraseBeats);
        return {std::round(start), std::round(start) + kPhraseBeats};
    }
    // The first part starts with the file, not on a beat: on the first 1 of
    // the bars counted back from the second part
    const double second = std::round(toBeat(marks.frames[1]));
    double start = second - kBarBeats * std::floor(std::max(0.0, second) / kBarBeats);
    // A hair before a boundary counts as on it (rounding of the positions)
    constexpr double kOnBoundary = 1e-3;
    for (int i = 1; i < marks.count; ++i) {
        const double beat = std::round(toBeat(marks.frames[i]));
        if (beat > position + kOnBoundary) {
            return {start, beat};
        }
        start = beat;
    }
    return {start, std::nullopt};
}

/// The beat this deck has to be on now.
/// ratio: beats of this deck per beat of the leader (1; 2 and 0.5 for half
/// and double time, 1.5, 0.75... for the other ratios of sync)
inline double matchBeat(const Section& own,
        double ownPosition,
        const Section& leader,
        double leaderPosition,
        double ratio) {
    // Beats of this deck since the section of the leader started and until
    // its next one
    const double elapsed = (leaderPosition - leader.start) * ratio;

    // A deck waiting on the start of a section, with the leader just before
    // or just after a new section: both sections start together. The whole
    // section of this deck is heard, also when play is pressed a bit early
    // or late.
    constexpr double kAtStart = kBarBeats;
    constexpr double kNearBoundary = 2 * kBarBeats;
    const bool atStart = std::abs(ownPosition - own.start) < kAtStart;
    if (atStart && elapsed >= 0 && elapsed <= kNearBoundary) {
        return own.start + elapsed;
    }
    if (leader.next) {
        const double remaining = (*leader.next - leaderPosition) * ratio;
        if (atStart && remaining <= kNearBoundary) {
            return own.start - remaining;
        }
        if (own.next) {
            // Both reach their next section together: bar 9 of a 16 bar
            // outro puts this deck on bar 9 of its 16 bar intro
            double beat = *own.next - remaining;
            if (beat < own.start - 1e-6) {
                // More left on the leader than this section is long: the
                // next section of this deck starts on a phrase (8 bars) of
                // the leader before its next section
                beat += kPhraseBeats * std::ceil((own.start - beat) / kPhraseBeats - 1e-9);
                if (beat >= *own.next) {
                    // A section shorter than a phrase: phrases of 4 bars, 2
                    // bars or the bar, whichever still falls inside it
                    double phrase = kPhraseBeats;
                    do {
                        beat = *own.next - modulo(remaining, phrase);
                        phrase /= 2.0;
                    } while (beat < own.start - 1e-6 && phrase >= kBarBeats);
                }
            }
            return beat;
        }
        // The last section of this deck: its phrases on those of the leader,
        // with the shortest move
        const double wanted = own.start - remaining;
        return ownPosition +
                std::remainder(wanted - ownPosition, kPhraseBeats);
    }
    // The leader is in its last section: phrases counted from its start
    const double wanted = own.start + elapsed;
    double beat = ownPosition + std::remainder(wanted - ownPosition, kPhraseBeats);
    if (beat < own.start - kBarBeats) {
        beat += kPhraseBeats;
    }
    return beat;
}

/// The beat closest to where the DJ put this deck with its bars on those of
/// the leader: the kick chosen by hand stays the one that is heard first.
/// The bars are those of the beat grids, as the DJ sees them.
inline double matchBar(double ownPosition, double leaderPosition, double ratio) {
    return ownPosition + std::remainder(leaderPosition * ratio - ownPosition, kBarBeats);
}

} // namespace phrasematch

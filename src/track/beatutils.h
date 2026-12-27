#pragma once

#include <functional>
#include <vector>
#include <QHash>
#include <QSharedPointer>
#include <QVector>
#include <memory>
#include <optional>

#include "audio/frame.h"
#include "track/bpm.h"
#include "track/track_decl.h"

namespace mixxx {
class Beats;
typedef std::shared_ptr<const Beats> BeatsPointer;
} // namespace mixxx

class QString;
class Waveform;

class BeatUtils {
  public:
    /// A constant grid on the kicks of the track (from the low band of its
    /// waveform) at the given BPM, or at the exact tempo next to it (within
    /// 1.5 %) when the given BPM was rounded and drifts off the kicks: its
    /// first beat, and its BPM in pFittedBpm. An invalid position when the
    /// waveform is not ready.
    static mixxx::audio::FramePos kickGridNearBpm(
            const TrackPointer& pTrack, mixxx::Bpm bpm, mixxx::Bpm* pFittedBpm);

    /// What the smart cue analysis found of the structure of a track, in
    /// frames (-1 when not found): a beat that starts a phrase (the 1 of 8
    /// bars) to count the phrases from, and the kicks where the mix in
    /// (Intro) and the mix out (Outro) start. Placed as the intro and outro
    /// markers too (Auto DJ), unless the DJ set those.
    struct SmartStructure {
        double phraseAnchor = -1.0;
        double beatFrames = 0.0;
        double mixIn = -1.0;
        double mixOut = -1.0;
        /// Hot cues were placed (not only the structure analysed)
        bool cuesPlaced = false;
        /// Set by the caller: the smart cues of the track were placed just
        /// now, so they are redone next to the cues of the DJ as well
        bool justPlaced = false;
    };

    /// Smart cues: when a track is loaded and analysed, places up to 8 hot
    /// cues at the points of the track. The hot cues of the DJ are never
    /// touched: the smart ones take the free pads. The analysis
    /// finds the 1 of the bars from the music (like the downbeat of Serato
    /// and Traktor), the kick by its hit on each beat (told apart from the
    /// bass line), the parts without drums and the voice, then marks on the
    /// phrases: Intro (first kick), Melodia (music without drums), Vocal,
    /// Break, Build, Drop, Groove, Outro and Fim (last 8 bars with kick).
    /// Each cue starts on the attack of the kick of its bar and has its own
    /// color, never repeated in the track. redoSmartCues redoes the smart
    /// cues of an older analysis. Returns false while the beats or the
    /// waveform are not ready.
    /// Version of the smart cue analysis: the cues of an older one are redone
    static constexpr int kSmartCueVersion = 10;
    /// The 1 of the bars chosen by the DJ (red button of the grid): kept by
    /// the smart cues, which otherwise find it in the music
    static bool isBarStartByHand(const mixxx::BeatsPointer& pBeats);
    static mixxx::BeatsPointer withBarStartByHand(const mixxx::BeatsPointer& pBeats);

    /// The ALIGN key: reads the audio of the whole track and puts every beat
    /// line on its drums, starting from the kick next to `pointed`, which
    /// becomes the 1 of the bars. A tempo that moves is followed beat by beat;
    /// a steady one gets one exact tempo. Slow (it reads the file): only in a
    /// worker thread. Null when there are no drums to follow.
    static mixxx::BeatsPointer alignWholeTrack(const TrackPointer& pTrack,
            const mixxx::BeatsPointer& pBeats,
            mixxx::audio::FramePos pointed);
    /// Reads the audio of the track ahead of the ALIGN key, on one thread, so
    /// that the key itself has nothing to read. Ends early when not `wanted`.
    static void prepareAlign(const TrackPointer& pTrack, const std::function<bool()>& wanted);
    /// The grid was made by alignWholeTrack
    static bool isWholeTrackAligned(const mixxx::BeatsPointer& pBeats);
    /// The beat next to each smart cue: hot cue number -> beats from the
    /// first marker of the grid
    static QHash<int, double> nearestSmartCueBeats(const TrackPointer& pTrack);

    static bool placeSmartCues(const TrackPointer& pTrack,
            const QString& label,
            bool redoSmartCues,
            SmartStructure* pStructure = nullptr);

    /// The smart cues placed on the start of their kicks, to the sample,
    /// measured on the audio of the track (the waveform has only a point
    /// every few milliseconds). measureSmartCues reads the file, so it runs
    /// in a worker thread; applyExactCues moves the cues, only those still
    /// where they were measured.
    struct ExactCue {
        int hotcue = -1;
        double from = 0.0;
        double to = 0.0;
    };
    static std::vector<ExactCue> measureSmartCues(const TrackPointer& pTrack);
    static void applyExactCues(const TrackPointer& pTrack,
            const std::vector<ExactCue>& cues,
            const QString& label);

    /// Energy level of a track from 1 to 10 (like the energy of Mixed In
    /// Key or Rekordbox), from its waveform: how loud the body of the track
    /// is, how hard the bass hits (kick), how bright it is (hi-hats,
    /// leads) and the tempo. 0 when the waveform is not complete.
    static int trackEnergy(const QSharedPointer<const Waveform>& pWaveform, double bpm);

    /// Beats (with the fraction) from the first marker of the grid to a
    /// position: the difference of two of them counts the beats between
    /// two positions on any grid
    static double beatNumberAt(const mixxx::BeatsPointer& pBeats, double frame);

    /// The beat of each smart cue: hot cue number -> beats from the first
    /// marker of the grid (with the fraction of a beat, if any)
    static QHash<int, double> smartCueBeats(const TrackPointer& pTrack);

    /// Puts the smart cues back on their beats after the grid changed (the
    /// DJ corrected it), so they stay on the kicks with the grid
    static void moveSmartCuesToBeats(const TrackPointer& pTrack,
            const QHash<int, double>& beats);

    struct ConstRegion {
        mixxx::audio::FramePos firstBeat;
        mixxx::audio::FrameDiff_t beatLength;
    };

    static mixxx::Bpm calculateBpm(const QVector<mixxx::audio::FramePos>& beats,
            mixxx::audio::SampleRate sampleRate);

    static QVector<ConstRegion> retrieveConstRegions(
            const QVector<mixxx::audio::FramePos>& coarseBeats,
            mixxx::audio::SampleRate sampleRate);

    static mixxx::Bpm calculateAverageBpm(int numberOfBeats,
            mixxx::audio::SampleRate sampleRate,
            mixxx::audio::FramePos lowerFrame,
            mixxx::audio::FramePos upperFrame);

    static mixxx::Bpm makeConstBpm(
            const QVector<ConstRegion>& constantRegions,
            mixxx::audio::SampleRate sampleRate,
            mixxx::audio::FramePos* pFirstBeat);

    static mixxx::audio::FramePos adjustPhase(
            mixxx::audio::FramePos firstBeat,
            mixxx::Bpm bpm,
            mixxx::audio::SampleRate sampleRate,
            const QVector<mixxx::audio::FramePos>& beats);

    static QVector<mixxx::audio::FramePos> getBeats(const QVector<ConstRegion>& constantRegions);

    static std::optional<mixxx::Bpm> trySnap(mixxx::Bpm minBpm,
            mixxx::Bpm centerBpm,
            mixxx::Bpm maxBpm,
            double fraction);

    static mixxx::Bpm roundBpmWithinRange(
            mixxx::Bpm minBpm, mixxx::Bpm centerBpm, mixxx::Bpm maxBpm);
};

Q_DECLARE_TYPEINFO(BeatUtils::ConstRegion, Q_PRIMITIVE_TYPE);

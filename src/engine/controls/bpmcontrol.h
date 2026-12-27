#pragma once

#include <atomic>
#include <cstdint>

#include <gtest/gtest_prod.h>
#include <QThreadPool>

#include "control/controlobject.h"
#include "control/controlproxy.h"
#include "control/pollingcontrolproxy.h"
#include "engine/controls/phrasematch.h"
#include "engine/controls/enginecontrol.h"
#include "engine/sync/syncable.h"
#include "track/beats.h"
#include "util/tapfilter.h"

class ControlEncoder;
class ControlLinPotmeter;
class ControlPushButton;

/// BpmControl is an EngineControl that manages the bpm and beat distance of
/// tracks.  It understands the tempo of the underlying track and the musical
/// position of the playhead.
class BpmControl : public EngineControl {
    Q_OBJECT

  public:
    /// Sync engine of the app (Preferences > Decks > Sync engine), as in
    /// Traktor: Tempo Sync locks only the tempo (the beats are lined up once,
    /// when sync is engaged, play starts or the deck jumps; after that the DJ
    /// rides the phase by hand, only the drift of a moving tempo is taken out), Beat Sync locks tempo and phase all the time
    /// (a nudge, bend or scratch is only temporary: on release the beats snap
    /// back onto the leader's)
    /// Smart Sync is the original engine of the app: the beats are locked,
    /// the tiny wobble of flexible grids (up to 1/500 beat) is left alone,
    /// the nudges of the DJ are kept, and a big tempo change while playing
    /// glides in over a few seconds
    enum class SyncEngine : int {
        TempoSync = 0,
        BeatSync = 1,
        SmartSync = 2,
        /// Phrase Sync: Beat Sync; PHRASE lines up the section (Intro, Drop,
        /// Outro...) with the one of the leader, so both reach their next
        /// section together. Play and SYNC start from the point the DJ chose
        PhraseSync = 3,
    };
    static constexpr SyncEngine kDefaultSyncEngine = SyncEngine::SmartSync;
    static void setSyncEngine(SyncEngine engine);
    static SyncEngine syncEngine();

    BpmControl(const QString& group, UserSettingsPointer pConfig);
    ~BpmControl() override;

    mixxx::Bpm getBpm() const;
    mixxx::Bpm getLocalBpm() const {
        return m_pLocalBpm ? mixxx::Bpm(m_pLocalBpm->get()) : mixxx::Bpm();
    }

    // When in sync lock mode, ratecontrol calls calcSyncedRate to figure out
    // how fast the track should play back.  The returned rate is usually just
    // the correct pitch to match bpms.  The usertweak argument represents
    // how much the user is nudging the pitch to get two tracks into sync, and
    // that value is added to the rate by bpmcontrol.  The rate may be
    // further adjusted if bpmcontrol discovers that the tracks have fallen
    // out of sync.
    double calcSyncedRate(double userTweak);
    /// After a scratch or a hand on the jog wheel of a synced deck: the phase
    /// where the DJ left the track becomes its user offset, so sync keeps the
    /// position the DJ set instead of pulling the beats back (every sync
    /// engine)
    void keepPhaseAsUserOffset();
    /// Play was pressed: until the beats are locked once, letting go of the
    /// platter puts the deck on the beat instead of keeping it off the beat
    void notifyPlayStarted() {
        m_entryPending.store(true, std::memory_order_relaxed);
    }
    // Get the phase offset from the specified position.
    mixxx::audio::FramePos getNearestPositionInPhase(
            mixxx::audio::FramePos thisPosition,
            bool respectLoops,
            bool playing);
    mixxx::audio::FramePos getBeatMatchPosition(
            mixxx::audio::FramePos thisPosition,
            bool respectLoops,
            bool playing);
    double getPhaseOffset(mixxx::audio::FramePos thisPosition);

    /// The sections of the loaded track, from the main thread
    void setPhraseMarks(const phrasematch::Marks& marks) {
        m_phraseMarks.setValue(marks);
    }
    phrasematch::Marks getPhraseMarks() const {
        return m_phraseMarks.getValue();
    }
    /// Phrase Sync: the position of this deck with its sections lined up with
    /// those of the other deck, exact in the beat too. Invalid when there is
    /// nothing to line up with (no other deck, no grid, a loop running).
    /// Only asked for with PHRASE: the deck may jump far to reach the same
    /// point of its section. Play and SYNC never do, they start from the point
    /// the DJ chose.
    /// Engine thread only.
    mixxx::audio::FramePos getPhraseMatchPosition(
            mixxx::audio::FramePos thisPosition, bool playing);
    /// getBeatDistance is adjusted to include the user offset so it's
    /// transparent to other decks.
    double getBeatDistance(mixxx::audio::FramePos thisPosition) const;
    double getUserOffset() const {
        return m_dUserOffset.getValue();
    }

    void setTargetBeatDistance(double beatDistance);
    void updateInstantaneousBpm(double instantaneousBpm);
    void resetSyncAdjustment();
    /// Synced, but no tempo ratio fits the leader: play at the normal speed
    /// of the track, without phase correction
    void setSyncFreeTempo(bool free) {
        m_syncFreeTempo.store(free, std::memory_order_relaxed);
    }
    /// Synced at 3:2 / 2:3: tempo locked at the ratio, no phase correction
    void setSyncPhaseLockOff(bool off) {
        m_syncPhaseLockOff.store(off, std::memory_order_relaxed);
    }

    // Sync monitoring, read from the main thread: largest phase error (in
    // beats) and number of phase corrections since the last call
    double takeMaxSyncPhaseError() {
        return m_maxSyncPhaseError.exchange(0.0, std::memory_order_relaxed);
    }
    int takeSyncCorrections() {
        return m_syncCorrections.exchange(0, std::memory_order_relaxed);
    }
    mixxx::Bpm updateLocalBpm();
    /// Updates the beat distance based on the current play position.
    /// This override is called on every engine callback to update the
    /// beatposition based on the new current playposition.
    double updateBeatDistance();
    /// Updates the beat distance based on the provided play position. This
    /// override is used for seeks.
    double updateBeatDistance(mixxx::audio::FramePos playpos);
    /// Updates the bar counter of the deck (bar_current, bar_beat,
    /// bars_total) for the play position.
    void updateBarCount(mixxx::audio::FramePos playpos);

    void collectFeatures(GroupFeatureState* pGroupFeatures, double speed) const;

    // Calculates contextual information about beats: the previous beat, the
    // next beat, the current beat length, and the beat ratio (how far dPosition
    // lies within the current beat). Returns false if a previous or next beat
    // does not exist. NULL arguments are safe and ignored.
    static bool getBeatContext(const mixxx::BeatsPointer& pBeats,
            mixxx::audio::FramePos position,
            mixxx::audio::FramePos* pPrevBeatPosition,
            mixxx::audio::FramePos* pNextBeatPosition,
            mixxx::audio::FrameDiff_t* pBeatLengthFrames,
            double* pBeatPercentage);

    // Alternative version that works if the next and previous beat positions
    // are already known.
    static bool getBeatContextNoLookup(mixxx::audio::FramePos position,
            mixxx::audio::FramePos prevBeatPosition,
            mixxx::audio::FramePos nextBeatPosition,
            mixxx::audio::FrameDiff_t* pBeatLengthFrames,
            double* pBeatPercentage);

    // Returns the shortest change in percentage needed to achieve
    // target_percentage.
    // Example: shortestPercentageChange(0.99, 0.01) == 0.02
    static double shortestPercentageChange(const double& current_percentage,
                                           const double& target_percentage);
    double getRateRatio() const;
    void trackLoaded(TrackPointer pNewTrack) override;
    void trackBeatsUpdated(mixxx::BeatsPointer pBeats) override;

    /// The beat of the grid closest to the position (the start of the kick),
    /// or the position itself without a beat grid. Engine thread only.
    mixxx::audio::FramePos getClosestBeatPosition(mixxx::audio::FramePos position) const;
    void trackBpmLockChanged(bool locked);
    void notifySeek(mixxx::audio::FramePos position) override;

  private slots:
    void slotAdjustBeatsFaster(double);
    void slotAdjustBeatsSlower(double);
    void slotTranslateBeatsEarlier(double);
    void slotTranslateBeatsLater(double);
    // Fine beat grid editing (Traktor style): 1 ms and 0.001 BPM steps
    void slotTranslateBeatsEarlierFine(double);
    void slotTranslateBeatsLaterFine(double);
    void slotAdjustBeatsFasterFine(double);
    void slotAdjustBeatsSlowerFine(double);
    void slotTranslateBeatsHalf(double);
    void slotTranslateBeatsMove(double);

    void slotBpmTap(double value);
    void slotBpmTapFilter(double averageLength, int numSamples);
    void slotTempoTap(double value);
    void slotTempoTapFilter(double averageLength, int numSamples);

    void slotUpdateRateSlider(double v = 0.0);
    void slotUpdateEngineBpm(double v = 0.0);
    void slotBeatsTranslate(double);
    void slotBeatsTranslateMatchAlignment(double);
    void slotToggleBpmLock(double);
    void slotBeatsUndoAdjustment(double value);

  private:
    SyncMode getSyncMode() const {
        return syncModeFromDouble(m_pSyncMode.get());
    }
    inline bool isSynchronized() const {
        return toSynchronized(getSyncMode());
    }
    double calcSyncAdjustment(bool userTweakingSync);
    void adjustBeatsBpm(double deltaBpm, double step);
    void translateBeatsBySeconds(double seconds);
    void slotScaleBpm(mixxx::Beats::BpmScale bpmScale);

    friend class SyncControl;

    // ControlObjects that come from EngineBuffer
    PollingControlProxy m_reverseButton;
    std::unique_ptr<ControlProxy> m_pRateRatio;
    PollingControlProxy m_quantize;

    // ControlObjects that come from QuantizeControl
    PollingControlProxy m_nextBeat;
    PollingControlProxy m_prevBeat;

    // ControlObjects that come from LoopingControl
    PollingControlProxy m_loopEnabled;
    PollingControlProxy m_loopStartPosition;
    PollingControlProxy m_loopEndPosition;

    // The average bpm around the current playposition;
    std::unique_ptr<ControlObject> m_pLocalBpm;
    // Bar counter of the track in 4/4 from the first beat of the grid:
    // the bar being played (1 is the bar of the first beat, 0 before it),
    // the beat in it (1 to 4, 0 before the first beat) and the bars of the
    // track
    std::unique_ptr<ControlObject> m_pBarCurrent;
    std::unique_ptr<ControlObject> m_pBarBeat;
    std::unique_ptr<ControlObject> m_pBarsTotal;
    // Grid and track end the total of bars was counted for
    mixxx::BeatsPointer m_pBarsTotalBeats;
    mixxx::audio::FramePos m_barsTotalTrackEnd;
    std::unique_ptr<ControlPushButton> m_pAdjustBeatsFaster;
    std::unique_ptr<ControlPushButton> m_pAdjustBeatsSlower;
    std::unique_ptr<ControlPushButton> m_pTranslateBeatsEarlier;
    std::unique_ptr<ControlPushButton> m_pTranslateBeatsLater;
    std::unique_ptr<ControlPushButton> m_pTranslateBeatsEarlierFine;
    std::unique_ptr<ControlPushButton> m_pTranslateBeatsLaterFine;
    std::unique_ptr<ControlPushButton> m_pAdjustBeatsFasterFine;
    std::unique_ptr<ControlPushButton> m_pAdjustBeatsSlowerFine;
    std::unique_ptr<ControlPushButton> m_pTranslateBeatsHalf;
    std::unique_ptr<ControlEncoder> m_pTranslateBeatsMove;
    std::unique_ptr<ControlPushButton> m_pBeatsUndo;
    std::unique_ptr<ControlObject> m_pBeatsUndoPossible;

    std::unique_ptr<ControlPushButton> m_pBeatsHalve;
    std::unique_ptr<ControlPushButton> m_pBeatsTwoThirds;
    std::unique_ptr<ControlPushButton> m_pBeatsThreeFourths;
    std::unique_ptr<ControlPushButton> m_pBeatsFourFifths;
    std::unique_ptr<ControlPushButton> m_pBeatsFiveFourths;
    std::unique_ptr<ControlPushButton> m_pBeatsFourThirds;
    std::unique_ptr<ControlPushButton> m_pBeatsThreeHalves;
    std::unique_ptr<ControlPushButton> m_pBeatsDouble;

    std::unique_ptr<ControlPushButton> m_pBpmLock;

    // The current effective BPM of the engine
    std::unique_ptr<ControlLinPotmeter> m_pEngineBpm;

    // Used for bpm tapping from GUI and MIDI
    std::unique_ptr<ControlPushButton> m_pBpmTap;   // File BPM
    std::unique_ptr<ControlPushButton> m_pTempoTap; // Enigne BPM (playback rate)

    // Button that translates the beats so the nearest beat is on the current
    // playposition.
    std::unique_ptr<ControlPushButton> m_pTranslateBeats;
    // Button that translates beats to match another playing deck
    std::unique_ptr<ControlPushButton> m_pBeatsTranslateMatchAlignment;

    PollingControlProxy m_pThisBeatDistance;
    ControlValueAtomic<phrasematch::Marks> m_phraseMarks;
    ControlValueAtomic<double> m_dSyncTargetBeatDistance;
    // The user offset is a beat distance percentage value that the user has tweaked a deck
    // to bring it in sync with the other decks. This value is added to the reported beat
    // distance to get the virtual beat distance used for sync.
    ControlValueAtomic<double> m_dUserOffset;
    std::atomic<bool> m_entryPending{false};
    QAtomicInt m_resetSyncAdjustment;
    PollingControlProxy m_pSyncMode;

    TapFilter m_bpmTapFilter;   // threadsafe
    TapFilter m_tempoTapFilter; // threadsafe

    // used in the engine thread only
    double m_dSyncInstantaneousBpm;
    double m_dLastSyncAdjustment;
    // Phase correction is running (hysteresis of the sync phase lock)
    bool m_bSyncPhaseCorrecting = false;
    // Tempo Sync: the phase was lined up once and is now left to the DJ
    // Sync engine shared by all decks (set from the preferences)
    static std::atomic<int> s_syncEngine;
    // The DJ was moving the phase in the last callback (Beat Sync: the phase
    // is locked again once the nudge ends)
    bool m_bUserWasTweaking = false;
    bool m_bSyncPhaseHeld = false;
    // Subida gradual do sync: com o deck tocando, uma mudanca grande de
    // andamento (90 seguindo 127) vira uma curva suave de alguns segundos,
    // com o tom preservado pelo keylock; a batida trava no fim da curva
    double syncGlideRate(double targetRate);
    double m_syncGlideRate = 0.0;
    double m_syncGlideStartRate = 0.0;
    double m_syncGlideTargetRate = 0.0;
    double m_syncGlideDurationS = 0.0;
    double m_syncGlideElapsedS = 0.0;
    bool m_syncGliding = false;
    std::int64_t m_syncGlideLastCallNs = 0;
    std::atomic<double> m_maxSyncPhaseError{0.0};
    std::atomic<int> m_syncCorrections{0};
    std::atomic<bool> m_syncFreeTempo{false};
    std::atomic<bool> m_syncPhaseLockOff{false};

    // m_pBeats is written from an engine worker thread
    mixxx::BeatsPointer m_pBeats;
    // ALIGN: the whole track is measured in this thread, below the sound
    void alignWholeTrack(mixxx::audio::FramePos pointed);
    QThreadPool m_alignPool;
    /// Reads the track of the deck ahead of the ALIGN key
    void prepareAlign();
    std::atomic<int> m_prepareTurn{0};
    QThreadPool m_preparePool;
    std::unique_ptr<ControlObject> m_pAlignRunning;

    FRIEND_TEST(EngineSyncTest, UserTweakPreservedInSeek);
    FRIEND_TEST(EngineSyncTest, FollowerUserTweakPreservedInLeaderChange);
    FRIEND_TEST(EngineSyncTest, FollowerUserTweakPreservedInSyncDisable);
};

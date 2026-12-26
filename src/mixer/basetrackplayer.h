#pragma once

#include <qtmetamacros.h>

#include <gsl/pointers>
#include <QTimer>
#include <memory>

#include "engine/channels/enginechannel.h"
#include "mixer/baseplayer.h"
#include "preferences/colorpalettesettings.h"
#include "preferences/usersettings.h"
#include "track/beats.h"
#include "track/replaygain.h"
#include "track/track_decl.h"
#include "track/trackid.h"
#include "util/color/rgbcolor.h"
#include "util/parented_ptr.h"
#include "util/performancetimer.h"

class EngineMixer;
class ControlObject;
class ControlProxy;
class ControlEncoder;
class EffectsManager;
class QString;
class EngineDeck;

constexpr int kUnreplaceDelay = 500;

/// Interface for not leaking implementation details of BaseTrackPlayer into the
/// rest of Mixxx. Also makes testing a lot easier.
class BaseTrackPlayer : public BasePlayer {
    Q_OBJECT
  public:
    enum class TrackLoadReset : int {
        RESET_NONE,
        RESET_PITCH,
        RESET_PITCH_AND_SPEED,
        RESET_SPEED
    };
    Q_ENUM(TrackLoadReset);

    BaseTrackPlayer(PlayerManager* pParent, const QString& group);
    ~BaseTrackPlayer() override = default;

    virtual TrackPointer getLoadedTrack() const = 0;
    virtual void setupEqControls() = 0;
    virtual bool isTrackMenuControlAvailable() {
        return false;
    };

  public slots:
    virtual void slotLoadTrack(TrackPointer pTrack,
            bool bPlay = false) = 0;
    virtual void slotCloneFromGroup(const QString& group) = 0;
    virtual void slotCloneDeck() = 0;
    virtual void slotEjectTrack(double) = 0;
    virtual void slotSetAndConfirmTrackMenuControl(bool){};
    virtual void slotTrackRatingChangeRequest(int){};

  signals:
    void newTrackLoaded(TrackPointer pLoadedTrack);
    void trackUnloaded(TrackPointer pUnloadedTrack);
    void loadingTrack(TrackPointer pNewTrack, TrackPointer pOldTrack);
    void playerEmpty();
    void noVinylControlInputConfigured();
    void trackRatingChanged(int rating);
    void trackMenuChangeRequest(bool show);
};

class BaseTrackPlayerImpl : public BaseTrackPlayer {
    Q_OBJECT
  public:
    BaseTrackPlayerImpl(PlayerManager* pParent,
            UserSettingsPointer pConfig,
            EngineMixer* pMixingEngine,
            EffectsManager* pEffectsManager,
            EngineChannel::ChannelOrientation defaultOrientation,
            const ChannelHandleAndGroup& handleGroup,
            bool defaultMainMix,
            bool defaultHeadphones,
            bool primaryDeck);
    ~BaseTrackPlayerImpl() override;

    TrackPointer getLoadedTrack() const final;

    /// TODO(XXX): Only exposed to let the passthrough AudioInput get
    /// connected. Delete me when EngineMixer supports AudioInput assigning.
    EngineDeck* getEngineDeck() const;

    void setupEqControls() final;

    /// Returns true if PushButton has been created and no slot is currently
    /// connected to trackMenuChangeRequest().
    /// PushButtons persist skin reload, connected widgets don't, i.e. the
    /// connection is removed on skin reload and available again afterwards.
    bool isTrackMenuControlAvailable() final;
    /// For testing, loads a fake track.
    TrackPointer loadFakeTrack(bool bPlay, double filebpm);

  public slots:
    void slotLoadTrack(TrackPointer track,
            bool bPlay) final;
    void slotEjectTrack(double) final;
    void slotCloneFromGroup(const QString& group) final;
    void slotCloneDeck() final;
    void slotTrackLoaded(TrackPointer pNewTrack, TrackPointer pOldTrack);
    void slotLoadFailed(TrackPointer pTrack, const QString& reason);
    void slotSetReplayGain(mixxx::ReplayGain replayGain);
    /// When the replaygain is adjusted, we modify the track pregain
    /// to compensate so there is no audible change in volume.
    void slotAdjustReplayGain(mixxx::ReplayGain replayGain, const QString& requestingPlayerGroup);
    void slotSetTrackColor(const mixxx::RgbColor::optional_t& color);
    void slotTrackColorSelector(int steps);

    /// Called via signal from WTrackProperty. Just set and confirm as requested.
    void slotSetAndConfirmTrackMenuControl(bool visible) final;
    /// Slot for change signals from WStarRating (absolute values)
    void slotTrackRatingChangeRequest(int rating) final;
    void slotPlayToggled(double);
    // TRACK IDJ: the stems of the loaded track got ready: load it again with the
    // stems while the deck is stopped, keeping the position
    void maybeReloadWithStems();

  private slots:
    void slotCloneChannel(EngineChannel* pChannel);
    void slotCloneFromDeck(double deck);
    void slotCloneFromSampler(double sampler);
    void loadTrackFromGroup(const QString& group);
    void slotLoadTrackFromDeck(double deck);
    void slotLoadTrackFromSampler(double sampler);
    void slotLoadTrackFromPreviewDeck(double deck);
    void slotTrackColorChangeRequest(double value);
    /// Slot for change signals from up/down controls (relative values)
    void slotTrackRatingChangeRequestRelative(int change);
    void slotWaveformZoomValueChangeRequest(double pressed);
    void slotWaveformZoomUp(double pressed);
    void slotWaveformZoomDown(double pressed);
    void slotWaveformZoomSetDefault(double pressed);
    void slotShiftCuesMillis(double milliseconds);
    void slotShiftCuesMillisButton(double value, double milliseconds);
    void slotUpdateReplayGainFromPregain(double pressed);

  private:
    void setReplayGain(double value);

    void loadTrack(TrackPointer pTrack);
    TrackPointer unloadTrack();

    void connectLoadedTrack();
    void disconnectLoadedTrack();

    UserSettingsPointer m_pConfig;
    EngineMixer* m_pEngineMixer;
    TrackPointer m_pLoadedTrack;
    // Places the smart cues once the track is analyzed
    void scheduleSmartCues(TrackPointer pTrack, int attempt, bool redoCues = false);
    // Puts the deck in sync with the deck playing once the track has a tempo
    void scheduleSyncOnLoad(TrackPointer pTrack, int attempt);
    // Keeps the smart cues on their beats when the grid is corrected
    void slotSmartCuesFollowGrid();
    QHash<int, double> m_smartCueBeats;
    mixxx::BeatsPointer m_smartCueGrid;
    /// The grid the smart cues were placed on since the track was loaded
    mixxx::BeatsPointer m_smartCuesPlacedOn;

    // Mix Point Link: armed (mix_link), this deck starts on its mix in
    // point (intro_start_position) when the playing deck reaches its mix
    // out point (outro_start_position), synced. Phrase Sync (phrase_sync)
    // puts the beat of this deck in the phrase (8 bars from phrase_anchor)
    // on the one of the playing deck: at once while playing, else it starts
    // on the next bar of that deck.
    void slotMixTick();
    void slotMixLink(double value);
    void slotPhraseSync(double value);
    // Gives the sections of the loaded track to the audio engine
    void updatePhraseMarks();
    void slotPhraseLoop(double value);
    // Phrase map (Intro, Verse, Build, Drop, Break, Outro of the analysis):
    // jumps to the next or previous part or to the next drop, keeping the
    // beat in the bar (in sync while playing); shows the part playing
    // (pulse_section) and the bars left to the next part
    // (pulse_section_bars_left)
    void jumpToSection(int direction);
    void updateSection();
    std::unique_ptr<ControlPushButton> m_pSectionNext;
    std::unique_ptr<ControlPushButton> m_pSectionPrev;
    std::unique_ptr<ControlPushButton> m_pDropNext;
    std::unique_ptr<ControlObject> m_pSection;
    std::unique_ptr<ControlObject> m_pSectionBarsLeft;
    QTimer m_sectionTimer;
    void updateMixTimer();
    QString findLeaderDeck() const;
    std::unique_ptr<ControlObject> m_pPhraseAnchor;
    std::unique_ptr<ControlObject> m_pPhraseBar;
    std::unique_ptr<ControlPushButton> m_pMixLink;
    std::unique_ptr<ControlPushButton> m_pPhraseSync;
    std::unique_ptr<ControlPushButton> m_pPhraseNudgeBack;
    std::unique_ptr<ControlPushButton> m_pPhraseNudgeForward;
    std::unique_ptr<ControlPushButton> m_pPhraseLock;
    std::unique_ptr<ControlPushButton> m_pPhraseLoop;
    QTimer m_mixTimer;
    QHash<QString, double> m_lastOutroDistance;
    // LINK already started this track: it arms again with the next track
    bool m_mixLinkFired = false;
    QString m_phraseWaitLeader;
    double m_phraseWaitLastBeat;
    TrackId m_pPrevFailedTrackId;
    // non-owning reference. Owned by pMixingEngine.
    EngineDeck* m_pChannel;
    bool m_replaygainPending;
    EngineChannel* m_pChannelToCloneFrom;

    PerformanceTimer m_ejectTimer;

    std::unique_ptr<ControlPushButton> m_pEject;

    // Deck clone control
    std::unique_ptr<ControlObject> m_pCloneFromDeck;
    std::unique_ptr<ControlObject> m_pCloneFromSampler;

    // Load track from other deck/sampler
    std::unique_ptr<ControlObject> m_pLoadTrackFromDeck;
    std::unique_ptr<ControlObject> m_pLoadTrackFromSampler;
    std::unique_ptr<ControlObject> m_pLoadTrackFromPreviewDeck;

    // Track color control
    std::unique_ptr<ControlObject> m_pTrackColor;
    std::unique_ptr<ControlPushButton> m_pTrackColorPrev;
    std::unique_ptr<ControlPushButton> m_pTrackColorNext;
    std::unique_ptr<ControlEncoder> m_pTrackColorSelect;


    // Waveform display related controls
    std::unique_ptr<ControlObject> m_pWaveformZoom;
    std::unique_ptr<ControlPushButton> m_pWaveformZoomUp;
    std::unique_ptr<ControlPushButton> m_pWaveformZoomDown;
    std::unique_ptr<ControlPushButton> m_pWaveformZoomSetDefault;

    parented_ptr<ControlProxy> m_pLoopInPoint;
    parented_ptr<ControlProxy> m_pLoopOutPoint;
    std::unique_ptr<ControlObject> m_pDuration;

    // TODO() these COs are reconnected during runtime
    // This may lock the engine
    std::unique_ptr<ControlObject> m_pFileBPM;
    std::unique_ptr<ControlObject> m_pVisualBpm;
    parented_ptr<ControlProxy> m_pKey;
    std::unique_ptr<ControlObject> m_pVisualKey;

    std::unique_ptr<ControlObject> m_pTimeElapsed;
    std::unique_ptr<ControlObject> m_pTimeRemaining;
    std::unique_ptr<ControlObject> m_pEndOfTrack;

    std::unique_ptr<ControlPushButton> m_pShiftCuesEarlier;
    std::unique_ptr<ControlPushButton> m_pShiftCuesEarlierSmall;
    std::unique_ptr<ControlPushButton> m_pShiftCuesLater;
    std::unique_ptr<ControlPushButton> m_pShiftCuesLaterSmall;
    std::unique_ptr<ControlObject> m_pShiftCues;

    std::unique_ptr<ControlPushButton> m_pShowTrackMenuControl;

    std::unique_ptr<ControlPushButton> m_pStarsUp;
    std::unique_ptr<ControlPushButton> m_pStarsDown;

    std::unique_ptr<ControlPushButton> m_pStarsOne;
    std::unique_ptr<ControlPushButton> m_pStarsTwo;
    std::unique_ptr<ControlPushButton> m_pStarsThree;
    std::unique_ptr<ControlPushButton> m_pStarsFour;
    std::unique_ptr<ControlPushButton> m_pStarsFive;

    std::unique_ptr<ControlObject> m_pUpdateReplayGainFromPregain;

    parented_ptr<ControlProxy> m_pReplayGain;
    parented_ptr<ControlProxy> m_pPlay;
    parented_ptr<ControlProxy> m_pStemSeparation;
    bool m_stemReload = false;
    double m_stemReloadPosition = -1.0;
    TrackId m_stemReloadedTrack;
    parented_ptr<ControlProxy> m_pLowFilter;
    parented_ptr<ControlProxy> m_pMidFilter;
    parented_ptr<ControlProxy> m_pHighFilter;
    parented_ptr<ControlProxy> m_pLowFilterKill;
    parented_ptr<ControlProxy> m_pMidFilterKill;
    parented_ptr<ControlProxy> m_pHighFilterKill;
    parented_ptr<ControlProxy> m_pPreGain;
    parented_ptr<ControlProxy> m_pRateRatio;
    parented_ptr<ControlProxy> m_pPitch;
    parented_ptr<ControlProxy> m_pPitchAdjust;
    parented_ptr<ControlProxy> m_pKeylock;
    parented_ptr<ControlProxy> m_pKeylockMode;
};

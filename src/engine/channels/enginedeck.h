#pragma once

#include <QScopedPointer>
#include <QMutex>
#include <QStringView>
#include <atomic>
#include <memory>
#include <vector>

#include "engine/channels/enginechannel.h"
#include "engine/channels/trackidjstemfx.h"
#include "preferences/usersettings.h"
#include "soundio/soundmanagerutil.h"
#include "track/track_decl.h"
#include "util/samplebuffer.h"

class EnginePregain;
class EngineBuffer;
class EngineMixer;
class ControlPushButton;
class ControlPotmeter;

class EngineDeck : public EngineChannel, public AudioDestination {
    Q_OBJECT
  public:
    EngineDeck(
            const ChannelHandleAndGroup& handleGroup,
            UserSettingsPointer pConfig,
            EngineMixer* pMixingEngine,
            EffectsManager* pEffectsManager,
            EngineChannel::ChannelOrientation defaultOrientation,
            bool primaryDeck);
    ~EngineDeck() override;

    void process(CSAMPLE* pOutput, const std::size_t bufferSize) override;
    void collectFeatures(GroupFeatureState* pGroupFeatures) const override;

    // postProcessLocalBpm() is called on all decks to update the localBpm after
    // process() is done. Updated localBpms for all decks are required for the
    // postProcess() step, to avoid issues with the order they are processed.
    // It cannot be done during process() because it relies that the localBpm
    // of all decks are on their old values.
    void postProcessLocalBpm() override;

    // Update beat distances, sync modes, and other values that are only known
    // after all other processing is done.
    void postProcess(const std::size_t bufferSize) override;

    // TODO(XXX) This hack needs to be removed.
    EngineBuffer* getEngineBuffer() override;

    EngineChannel::ActiveState updateActiveState() override;

    // This is called by SoundManager whenever there are new samples from the
    // configured input to be processed. This is run in the callback thread of
    // the soundcard this AudioDestination was registered for! Beware, in the
    // case of multiple soundcards, this method is not re-entrant but it may be
    // concurrent with EngineMixer processing.
    void receiveBuffer(const AudioInput& input,
            const CSAMPLE* pBuffer,
            unsigned int nFrames) override;

    // Called by SoundManager whenever the passthrough input is connected to a
    // soundcard input.
    void onInputConfigured(const AudioInput& input) override;

    // Called by SoundManager whenever the passthrough input is disconnected
    // from a soundcard input.
    void onInputUnconfigured(const AudioInput& input) override;

    // Return whether or not passthrough is active
    bool isPassthroughActive() const;

    // [ChannelN] -> [ChannelN_StemM] (stemIdx 0..3)
    static QString getGroupForStem(QStringView deckGroup, int stemIdx);


  signals:
    void noPassthroughInputConfigured();

  public slots:
    void slotPassthroughToggle(double v);
    void slotPassthroughChangeRequest(double v);
    void slotTrackLoaded(TrackPointer pNewTrack, TrackPointer pOldTrack);

  private:
    // Mixes the 4 stereo stems of a stem track (TRACK IDJ stems cache) into
    // pOutput with the volume/mute of each stem
    void processStem(CSAMPLE* pOutput, const std::size_t bufferSize);
    // Updates stem_separation / stem_separation_pct (main thread, every 2 s)
    void updateStemSeparation();

    std::unique_ptr<ControlObject> m_pStemCount;
    std::vector<std::unique_ptr<ControlPotmeter>> m_stemGain;
    std::vector<std::unique_ptr<ControlPushButton>> m_stemMute;
    // [ChannelN_StemM] solo: like the solo of a mixer, one or more stems at
    // once; while any stem is in solo only the stems in solo play
    std::vector<std::unique_ptr<ControlObject>> m_stemSolo;
    std::vector<CSAMPLE_GAIN> m_stemGainOld;
    // [ChannelN_StemM] fx: 0 none, 1 ECHO, 2 ROLL, 3 FILTER, 4 REVERB
    std::vector<std::unique_ptr<ControlObject>> m_stemFx;
    std::vector<std::unique_ptr<TrackIdjStemFx>> m_stemFxState;
    // [ChannelN] stem_fx_select: the effect the STEM FX pads apply (1..4)
    std::unique_ptr<ControlObject> m_pStemFxSelect;
    // Set when a track was loaded, the audio thread then clears the tails
    std::atomic<bool> m_stemFxReset{false};
    // [ChannelN] stem_separation: the loaded track has no stems yet and is
    // 0 not asked, 1 in the queue, 2 being separated (stem_separation_pct),
    // 3 separated (load it again to play the stems)
    std::unique_ptr<ControlObject> m_pStemSeparation;
    std::unique_ptr<ControlObject> m_pStemSeparationPct;
    QMutex m_loadedFileMutex;
    QString m_loadedFile;
    mixxx::SampleBuffer m_stemBuffer;
    mixxx::SampleBuffer m_stemStereo;
    UserSettingsPointer m_pConfig;
    EngineBuffer* m_pBuffer;
    EnginePregain* m_pPregain;
    // Pan of the deck (-1 left .. 1 right), like the PAN knob of a mixer
    std::unique_ptr<ControlPotmeter> m_pBalance;
    CSAMPLE_GAIN m_balanceLeftOld = 1.0f;
    CSAMPLE_GAIN m_balanceRightOld = 1.0f;


    // Begin vinyl passthrough fields
    QScopedPointer<ControlObject> m_pInputConfigured;
    ControlPushButton* m_pPassing;
    bool m_bPassthroughIsActive;
    bool m_bPassthroughWasActive;
};

#include "mixer/basetrackplayer.h"

#include <QtConcurrentRun>
#include <QMessageBox>
#include <QMetaMethod>
#include <QTimer>
#include <algorithm>
#include <utility>
#include <cmath>
#include <memory>
#include <optional>
#include <vector>

#include "control/controlencoder.h"
#include "control/controlobject.h"
#include "engine/channels/enginedeck.h"
#include "engine/controls/enginecontrol.h"
#include "engine/defs_keylock.h"
#include "engine/engine.h"
#include "engine/enginebuffer.h"
#include "engine/enginemixer.h"
#include "engine/sync/autosync.h"
#include "engine/sync/enginesync.h"
#include "mixer/playerinfo.h"
#include "mixer/playermanager.h"
#include "moc_basetrackplayer.cpp"
#include "track/beats.h"
#include "track/beatutils.h"
#include "track/track.h"
#include "track/trackstructure.h"
#include "util/filewarmup.h"
#include "util/sandbox.h"
#include "vinylcontrol/defs_vinylcontrol.h"
#include "waveform/renderers/waveformwidgetrenderer.h"

namespace {

constexpr double kNoTrackColor = -1;
constexpr double kShiftCuesOffsetMillis = 10;
constexpr double kShiftCuesOffsetSmallMillis = 1;
const QString kEffectGroupFormat = QStringLiteral("[EqualizerRack1_%1_Effect1]");

inline double trackColorToDouble(mixxx::RgbColor::optional_t color) {
    return (color ? static_cast<double>(*color) : kNoTrackColor);
}
} // namespace

BaseTrackPlayer::BaseTrackPlayer(PlayerManager* pParent, const QString& group)
        : BasePlayer(pParent, group) {
}

BaseTrackPlayerImpl::BaseTrackPlayerImpl(
        PlayerManager* pParent,
        UserSettingsPointer pConfig,
        EngineMixer* pMixingEngine,
        EffectsManager* pEffectsManager,
        EngineChannel::ChannelOrientation defaultOrientation,
        const ChannelHandleAndGroup& handleGroup,
        bool defaultMainMix,
        bool defaultHeadphones,
        bool primaryDeck)
        : BaseTrackPlayer(pParent, handleGroup.name()),
          m_pConfig(pConfig),
          m_pEngineMixer(pMixingEngine),
          m_pLoadedTrack(),
          m_pPrevFailedTrackId(),
          m_replaygainPending(false),
          m_pChannelToCloneFrom(nullptr) {
    auto channel = std::make_unique<EngineDeck>(handleGroup,
            pConfig,
            pMixingEngine,
            pEffectsManager,
            defaultOrientation,
            primaryDeck);
    m_pChannel = channel.get();

    EngineBuffer* pEngineBuffer = m_pChannel->getEngineBuffer();
    pMixingEngine->addChannel(std::move(channel));

    // Set the routing option defaults for the main and headphone mixes.
    m_pChannel->setMainMix(defaultMainMix);
    m_pChannel->setPfl(defaultHeadphones);

    // Connect our signals and slots with the EngineBuffer's signals and
    // slots. This will let us know when the reader is done loading a track, and
    // let us request that the reader load a track.
    connect(pEngineBuffer, &EngineBuffer::trackLoaded, this, &BaseTrackPlayerImpl::slotTrackLoaded);
    connect(pEngineBuffer,
            &EngineBuffer::trackLoadFailed,
            this,
            &BaseTrackPlayerImpl::slotLoadFailed);
    connect(pEngineBuffer,
            &EngineBuffer::noVinylControlInputConfigured,
            this,
            // signal-to-signal
            &BaseTrackPlayerImpl::noVinylControlInputConfigured);

    m_pEject = std::make_unique<ControlPushButton>(ConfigKey(getGroup(), "eject"));
    connect(m_pEject.get(),
            &ControlObject::valueChanged,
            this,
            &BaseTrackPlayerImpl::slotEjectTrack);

    // Get loop point control objects
    m_pLoopInPoint = make_parented<ControlProxy>(
            getGroup(), "loop_start_position", this);
    m_pLoopOutPoint = make_parented<ControlProxy>(
            getGroup(), "loop_end_position", this);

    // Duration of the current song, we create this one because nothing else does.
    m_pDuration = std::make_unique<ControlObject>(
        ConfigKey(getGroup(), "duration"));

    // Track color of the current track
    m_pTrackColor = std::make_unique<ControlObject>(
            ConfigKey(getGroup(), "track_color"));
    m_pTrackColor->set(kNoTrackColor);
    m_pTrackColor->connectValueChangeRequest(
            this, &BaseTrackPlayerImpl::slotTrackColorChangeRequest);

    m_pTrackColorPrev = std::make_unique<ControlPushButton>(
            ConfigKey(getGroup(), "track_color_prev"));
    connect(m_pTrackColorPrev.get(),
            &ControlPushButton::valueChanged,
            this,
            [this](double value) {
                if (value > 0) {
                    BaseTrackPlayerImpl::slotTrackColorSelector(-1);
                }
            });

    m_pTrackColorNext = std::make_unique<ControlPushButton>(
            ConfigKey(getGroup(), "track_color_next"));
    connect(m_pTrackColorNext.get(),
            &ControlPushButton::valueChanged,
            this,
            [this](double value) {
                if (value > 0) {
                    BaseTrackPlayerImpl::slotTrackColorSelector(1);
                }
            });

    m_pTrackColorSelect = std::make_unique<ControlEncoder>(
            ConfigKey(getGroup(), "track_color_selector"), false);
    connect(m_pTrackColorSelect.get(),
            &ControlEncoder::valueChanged,
            this,
            [this](double steps) {
                int iSteps = static_cast<int>(steps);
                BaseTrackPlayerImpl::slotTrackColorSelector(iSteps);
            });

    m_pStarsUp = std::make_unique<ControlPushButton>(ConfigKey(getGroup(), "stars_up"));
    connect(m_pStarsUp.get(),
            &ControlObject::valueChanged,
            this,
            [this](double value) {
                if (value > 0) {
                    slotTrackRatingChangeRequestRelative(1);
                }
            });
    m_pStarsDown = std::make_unique<ControlPushButton>(ConfigKey(getGroup(), "stars_down"));
    connect(m_pStarsDown.get(),
            &ControlObject::valueChanged,
            this,
            [this](double value) {
                if (value > 0) {
                    slotTrackRatingChangeRequestRelative(-1);
                }
            });

    m_pStarsOne = std::make_unique<ControlPushButton>(ConfigKey(getGroup(), "stars_one"));
    connect(m_pStarsOne.get(),
            &ControlObject::valueChanged,
            this,
            [this](double value) {
                if (value > 0) {
                    slotTrackRatingChangeRequest(1);
                }
            });

    m_pStarsTwo = std::make_unique<ControlPushButton>(ConfigKey(getGroup(), "stars_two"));
    connect(m_pStarsTwo.get(),
            &ControlObject::valueChanged,
            this,
            [this](double value) {
                if (value > 0) {
                    slotTrackRatingChangeRequest(2);
                }
            });

    m_pStarsThree = std::make_unique<ControlPushButton>(ConfigKey(getGroup(), "stars_three"));
    connect(m_pStarsThree.get(),
            &ControlObject::valueChanged,
            this,
            [this](double value) {
                if (value > 0) {
                    slotTrackRatingChangeRequest(3);
                }
            });

    m_pStarsFour = std::make_unique<ControlPushButton>(ConfigKey(getGroup(), "stars_four"));
    connect(m_pStarsFour.get(),
            &ControlObject::valueChanged,
            this,
            [this](double value) {
                if (value > 0) {
                    slotTrackRatingChangeRequest(4);
                }
            });

    m_pStarsFive = std::make_unique<ControlPushButton>(ConfigKey(getGroup(), "stars_five"));
    connect(m_pStarsFive.get(),
            &ControlObject::valueChanged,
            this,
            [this](double value) {
                if (value > 0) {
                    slotTrackRatingChangeRequest(5);
                }
            });

    // Deck cloning
    m_pCloneFromDeck = std::make_unique<ControlObject>(
            ConfigKey(getGroup(), "CloneFromDeck"),
            false);
    connect(m_pCloneFromDeck.get(),
            &ControlObject::valueChanged,
            this,
            &BaseTrackPlayerImpl::slotCloneFromDeck);

    // Sampler cloning
    m_pCloneFromSampler = std::make_unique<ControlObject>(
            ConfigKey(getGroup(), "CloneFromSampler"),
            false);
    connect(m_pCloneFromSampler.get(),
            &ControlObject::valueChanged,
            this,
            &BaseTrackPlayerImpl::slotCloneFromSampler);

    // Load track from other deck/sampler
    m_pLoadTrackFromDeck = std::make_unique<ControlObject>(
            ConfigKey(getGroup(), "LoadTrackFromDeck"),
            false);
    connect(m_pLoadTrackFromDeck.get(),
            &ControlObject::valueChanged,
            this,
            &BaseTrackPlayerImpl::slotLoadTrackFromDeck);
    m_pLoadTrackFromSampler = std::make_unique<ControlObject>(
            ConfigKey(getGroup(), "LoadTrackFromSampler"),
            false);
    connect(m_pLoadTrackFromSampler.get(),
            &ControlObject::valueChanged,
            this,
            &BaseTrackPlayerImpl::slotLoadTrackFromSampler);
    m_pLoadTrackFromPreviewDeck = std::make_unique<ControlObject>(
            ConfigKey(getGroup(), "LoadTrackFromPreviewDeck"),
            false);
    connect(m_pLoadTrackFromPreviewDeck.get(),
            &ControlObject::valueChanged,
            this,
            &BaseTrackPlayerImpl::slotLoadTrackFromPreviewDeck);

    // Waveform controls
    // This acts somewhat like a ControlPotmeter, but the normal _up/_down methods
    // do not work properly with this CO.
    m_pWaveformZoom =
            std::make_unique<ControlObject>(ConfigKey(getGroup(), "waveform_zoom"));
    m_pWaveformZoom->connectValueChangeRequest(this,
            &BaseTrackPlayerImpl::slotWaveformZoomValueChangeRequest,
            Qt::DirectConnection);
    m_pWaveformZoom->set(1.0);
    m_pWaveformZoomUp = std::make_unique<ControlPushButton>(
            ConfigKey(getGroup(), "waveform_zoom_up"));
    connect(m_pWaveformZoomUp.get(),
            &ControlPushButton::valueChanged,
            this,
            &BaseTrackPlayerImpl::slotWaveformZoomUp);
    m_pWaveformZoomDown = std::make_unique<ControlPushButton>(
            ConfigKey(getGroup(), "waveform_zoom_down"));
    connect(m_pWaveformZoomDown.get(),
            &ControlPushButton::valueChanged,
            this,
            &BaseTrackPlayerImpl::slotWaveformZoomDown);
    m_pWaveformZoomSetDefault = std::make_unique<ControlPushButton>(
            ConfigKey(getGroup(), "waveform_zoom_set_default"));
    connect(m_pWaveformZoomSetDefault.get(),
            &ControlPushButton::valueChanged,
            this,
            &BaseTrackPlayerImpl::slotWaveformZoomSetDefault);

    m_pPreGain = make_parented<ControlProxy>(getGroup(), "pregain", this);
    // The TRIM of each deck stays where the DJ left it, also after the app
    // is closed: the controller TRIM (soft takeover) picks it up from there
    // instead of starting at the center
    {
        const ConfigKey savedPregainKey(getGroup(), QStringLiteral("SavedPregain"));
        const double savedPregain = m_pConfig->getValue(savedPregainKey, 1.0);
        if (savedPregain > 0.0 && savedPregain != 1.0) {
            m_pPreGain->set(savedPregain);
            qInfo().noquote() << QStringLiteral("TRIM de %1 restaurado: %2 dB")
                                         .arg(getGroup(),
                                                 QString::number(20.0 * std::log10(savedPregain), 'f', 1));
        }
        m_pPreGain->connectValueChanged(this, [this, savedPregainKey](double value) {
            m_pConfig->setValue(savedPregainKey, value);
        });
    }

    m_pShiftCuesEarlier = std::make_unique<ControlPushButton>(
            ConfigKey(getGroup(), "shift_cues_earlier"));
    connect(m_pShiftCuesEarlier.get(),
            &ControlObject::valueChanged,
            this,
            [this](double value) { slotShiftCuesMillisButton(value, -kShiftCuesOffsetMillis); });
    m_pShiftCuesLater = std::make_unique<ControlPushButton>(
            ConfigKey(getGroup(), "shift_cues_later"));
    connect(m_pShiftCuesLater.get(),
            &ControlObject::valueChanged,
            this,
            [this](double value) { slotShiftCuesMillisButton(value, kShiftCuesOffsetMillis); });
    m_pShiftCuesEarlierSmall = std::make_unique<ControlPushButton>(
            ConfigKey(getGroup(), "shift_cues_earlier_small"));
    connect(m_pShiftCuesEarlierSmall.get(),
            &ControlObject::valueChanged,
            this,
            [this](double value) {
                slotShiftCuesMillisButton(value, -kShiftCuesOffsetSmallMillis);
            });
    m_pShiftCuesLaterSmall = std::make_unique<ControlPushButton>(
            ConfigKey(getGroup(), "shift_cues_later_small"));
    connect(m_pShiftCuesLaterSmall.get(),
            &ControlObject::valueChanged,
            this,
            [this](double value) {
                slotShiftCuesMillisButton(value, kShiftCuesOffsetSmallMillis);
            });
    m_pShiftCues = std::make_unique<ControlObject>(
            ConfigKey(getGroup(), "shift_cues"));
    connect(m_pShiftCues.get(),
            &ControlObject::valueChanged,
            this,
            &BaseTrackPlayerImpl::slotShiftCuesMillis);

    // BPM and key of the current song
    m_pFileBPM = std::make_unique<ControlObject>(ConfigKey(getGroup(), "file_bpm"));
    m_pVisualBpm = std::make_unique<ControlObject>(ConfigKey(getGroup(), "visual_bpm"));
    m_pKey = make_parented<ControlProxy>(getGroup(), "file_key", this);
    m_pVisualKey = std::make_unique<ControlObject>(ConfigKey(getGroup(), "visual_key"));

    m_pTimeElapsed = std::make_unique<ControlObject>(ConfigKey(getGroup(), "time_elapsed"));
    m_pTimeRemaining = std::make_unique<ControlObject>(ConfigKey(getGroup(), "time_remaining"));
    m_pEndOfTrack = std::make_unique<ControlObject>(ConfigKey(getGroup(), "end_of_track"));

    m_pReplayGain = make_parented<ControlProxy>(getGroup(), "replaygain", this);
    m_pPlay = make_parented<ControlProxy>(getGroup(), "play", this);
    m_pPlay->connectValueChanged(this, &BaseTrackPlayerImpl::slotPlayToggled);
    if (getGroup().startsWith(QStringLiteral("[Channel"))) {
        m_pStemSeparation = make_parented<ControlProxy>(
                getGroup(), QStringLiteral("stem_separation"), this);
        m_pStemSeparation->connectValueChanged(this, [this](double) {
            maybeReloadWithStems();
        });
    }

    m_phraseWaitLastBeat = 0.0;
    m_pPhraseAnchor = std::make_unique<ControlObject>(ConfigKey(getGroup(), "phrase_anchor"));
    m_pPhraseAnchor->set(-1.0);
    connect(mixxx::TrackStructure::instance(),
            &mixxx::TrackStructure::changed,
            this,
            [this](TrackId trackId) {
                if (m_pLoadedTrack && m_pLoadedTrack->getId() == trackId) {
                    updatePhraseMarks();
                }
            });
    // Moves the alignment of the phrases one bar back or forward
    m_pPhraseNudgeBack = std::make_unique<ControlPushButton>(
            ConfigKey(getGroup(), "phrase_nudge_backward"));
    connect(m_pPhraseNudgeBack.get(), &ControlObject::valueChanged, this, [this](double v) {
        if (v > 0) {
            ControlObject::set(ConfigKey(getGroup(), QStringLiteral("beatjump")), -4.0);
        }
    });
    m_pPhraseNudgeForward = std::make_unique<ControlPushButton>(
            ConfigKey(getGroup(), "phrase_nudge_forward"));
    connect(m_pPhraseNudgeForward.get(), &ControlObject::valueChanged, this, [this](double v) {
        if (v > 0) {
            ControlObject::set(ConfigKey(getGroup(), QStringLiteral("beatjump")), 4.0);
        }
    });
    m_pPhraseBar = std::make_unique<ControlObject>(ConfigKey(getGroup(), "phrase_bar"));
    m_pMixLink = std::make_unique<ControlPushButton>(ConfigKey(getGroup(), "mix_link"));
    m_pMixLink->setButtonMode(mixxx::control::ButtonMode::Toggle);
    connect(m_pMixLink.get(),
            &ControlObject::valueChanged,
            this,
            &BaseTrackPlayerImpl::slotMixLink);
    m_pPhraseSync = std::make_unique<ControlPushButton>(ConfigKey(getGroup(), "phrase_sync"));
    connect(m_pPhraseSync.get(),
            &ControlObject::valueChanged,
            this,
            &BaseTrackPlayerImpl::slotPhraseSync);
    // FRASE of the skins: on with a click, puts the deck on the phrase of
    // the deck playing; off only with the next click
    m_pPhraseLock = std::make_unique<ControlPushButton>(ConfigKey(getGroup(), "phrase_lock"));
    m_pPhraseLock->setButtonMode(mixxx::control::ButtonMode::Toggle);
    connect(m_pPhraseLock.get(),
            &ControlObject::valueChanged,
            this,
            [this](double value) {
                if (value > 0) {
                    slotPhraseSync(1.0);
                }
            });
    // Phrase Loop: loops the 8 bars of the phrase playing, on the grid
    m_pPhraseLoop = std::make_unique<ControlPushButton>(ConfigKey(getGroup(), "phrase_loop"));
    connect(m_pPhraseLoop.get(),
            &ControlObject::valueChanged,
            this,
            &BaseTrackPlayerImpl::slotPhraseLoop);
    m_pSectionNext = std::make_unique<ControlPushButton>(ConfigKey(getGroup(), "pulse_section_next"));
    connect(m_pSectionNext.get(), &ControlObject::valueChanged, this, [this](double v) {
        if (v > 0) {
            jumpToSection(1);
        }
    });
    m_pSectionPrev = std::make_unique<ControlPushButton>(ConfigKey(getGroup(), "pulse_section_prev"));
    connect(m_pSectionPrev.get(), &ControlObject::valueChanged, this, [this](double v) {
        if (v > 0) {
            jumpToSection(-1);
        }
    });
    m_pDropNext = std::make_unique<ControlPushButton>(ConfigKey(getGroup(), "pulse_drop_next"));
    connect(m_pDropNext.get(), &ControlObject::valueChanged, this, [this](double v) {
        if (v > 0) {
            jumpToSection(2);
        }
    });
    m_pSection = std::make_unique<ControlObject>(ConfigKey(getGroup(), "pulse_section"));
    m_pSection->setReadOnly();
    m_pSectionBarsLeft = std::make_unique<ControlObject>(
            ConfigKey(getGroup(), "pulse_section_bars_left"));
    m_pSectionBarsLeft->setReadOnly();
    m_sectionTimer.setInterval(100);
    connect(&m_sectionTimer, &QTimer::timeout, this, &BaseTrackPlayerImpl::updateSection);
    m_sectionTimer.start();
    m_mixTimer.setInterval(20);
    m_mixTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_mixTimer, &QTimer::timeout, this, &BaseTrackPlayerImpl::slotMixTick);

    m_pRateRatio = make_parented<ControlProxy>(getGroup(), "rate_ratio", this);
    m_pPitch = make_parented<ControlProxy>(getGroup(), "pitch", this);
    m_pPitchAdjust = make_parented<ControlProxy>(getGroup(), "pitch_adjust", this);
    m_pKeylock = make_parented<ControlProxy>(getGroup(), "keylock", this);
    m_pKeylockMode = make_parented<ControlProxy>(getGroup(), "keylockMode", this);

    m_pUpdateReplayGainFromPregain = std::make_unique<ControlPushButton>(
            ConfigKey(getGroup(), "update_replaygain_from_pregain"));
    m_pUpdateReplayGainFromPregain->connectValueChangeRequest(this,
            &BaseTrackPlayerImpl::slotUpdateReplayGainFromPregain);

    m_ejectTimer.start();

    if (!primaryDeck) {
        return;
    }

}

BaseTrackPlayerImpl::~BaseTrackPlayerImpl() {
    unloadTrack();
}

TrackPointer BaseTrackPlayerImpl::loadFakeTrack(bool bPlay, double filebpm) {
    TrackPointer pTrack = Track::newTemporary();
    pTrack->setAudioProperties(
            mixxx::kEngineChannelOutputCount,
            mixxx::audio::SampleRate(44100),
            mixxx::audio::Bitrate(),
            mixxx::Duration::fromSeconds(10));
    if (filebpm > 0) {
        pTrack->trySetBpm(filebpm);
    }

    TrackPointer pOldTrack = m_pLoadedTrack;
    m_pLoadedTrack = pTrack;
    if (m_pLoadedTrack) {
        // Listen for updates to the file's BPM
        connectLoadedTrack();
    }

    // Request a new track from EngineBuffer
    EngineBuffer* pEngineBuffer = m_pChannel->getEngineBuffer();
    pEngineBuffer->loadFakeTrack(pTrack, bPlay);

    // await slotTrackLoaded()/slotLoadFailed()
    emit loadingTrack(pTrack, pOldTrack);

    return pTrack;
}

void BaseTrackPlayerImpl::loadTrack(TrackPointer pTrack) {
    DEBUG_ASSERT(!m_pLoadedTrack);

    m_pLoadedTrack = std::move(pTrack);
    if (!m_pLoadedTrack) {
        // nothing to
        return;
    }

    // Note: the track's saved loop is restored by
    // LoopingControl::trackLoaded() only after the track has been handed
    // over to the engine, so it can never be applied to the loop cue of the
    // previously loaded track.

    if (m_pChannelToCloneFrom) {
    }

    connectLoadedTrack();
}

void BaseTrackPlayerImpl::slotEjectTrack(double v) {
    if (v <= 0) {
        return;
    }

    // Don't allow eject while playing a track. We don't need to lock to
    // call ControlObject::get() so this is fine.
    if (m_pPlay->toBool()) {
        return;
    }

    if (m_pPlayerManager) {
        mixxx::Duration elapsed = m_ejectTimer.restart();

        // Double-click always restores the last replaced track, i.e. un-eject the second
        // last track: the first click ejects or unejects, and the second click reloads.
        if (elapsed < mixxx::Duration::fromMillis(kUnreplaceDelay)) {
            TrackPointer lastEjected = m_pPlayerManager->getSecondLastEjectedTrack();
            if (lastEjected) {
                slotLoadTrack(lastEjected,
                        false);
            }
            return;
        }

        // With no loaded track a single click reloads the last ejected track.
        if (!m_pLoadedTrack) {
            TrackPointer lastEjected = m_pPlayerManager->getLastEjectedTrack();
            if (lastEjected) {
                slotLoadTrack(lastEjected,
                        false);
            }
            return;
        }
    }

    m_pChannel->getEngineBuffer()->ejectTrack();
}

TrackPointer BaseTrackPlayerImpl::unloadTrack() {
    if (!m_pLoadedTrack) {
        // nothing to do
        return TrackPointer();
    }
    PlayerInfo::instance().setTrackInfo(getGroup(), TrackPointer());

    disconnectLoadedTrack();

    // Do not reset m_pReplayGain here, because the track might be still
    // playing and the last buffer will be processed.

    if (m_pPlay->toBool()) {
        m_pPlay->set(0.0);
    }


    TrackPointer pUnloadedTrack(std::move(m_pLoadedTrack));
    DEBUG_ASSERT(!m_pLoadedTrack);
    emit trackUnloaded(pUnloadedTrack);
    return pUnloadedTrack;
}

void BaseTrackPlayerImpl::connectLoadedTrack() {
    m_smartCueGrid = m_pLoadedTrack->getBeats();
    m_smartCueBeats = BeatUtils::smartCueBeats(m_pLoadedTrack);
    connect(m_pLoadedTrack.get(),
            &Track::beatsUpdated,
            this,
            &BaseTrackPlayerImpl::slotSmartCuesFollowGrid);
    connect(m_pLoadedTrack.get(),
            &Track::cuesUpdated,
            this,
            &BaseTrackPlayerImpl::slotSmartCuesFollowGrid);
    // A track with an outdated grid gets its cues at once, on that grid,
    // while it is analysed again. The new grid may be half a beat away from
    // the old one, so the cues just placed are placed again on it.
    connect(m_pLoadedTrack.get(),
            &Track::analyzed,
            this,
            [this] {
                if (m_pLoadedTrack && m_smartCuesPlacedOn &&
                        m_pLoadedTrack->getBeats() != m_smartCuesPlacedOn) {
                    scheduleSmartCues(m_pLoadedTrack, 0, true);
                }
            });

    connect(m_pLoadedTrack.get(),
            &Track::bpmChanged,
            this,
            [this] {
                TrackPointer pTrack = m_pLoadedTrack;
                if (pTrack) {
                    m_pFileBPM->set(pTrack->getBpm());
                }
            });

    connect(m_pLoadedTrack.get(),
            &Track::keyChanged,
            this,
            [this] {
                TrackPointer pTrack = m_pLoadedTrack;
                if (pTrack) {
                    const auto key = pTrack->getKeys().getGlobalKey();
                    m_pKey->set(static_cast<double>(key));
                }
            });

    // Listen for updates to the file's Replay Gain
    connect(m_pLoadedTrack.get(),
            &Track::replayGainUpdated,
            this,
            &BaseTrackPlayerImpl::slotSetReplayGain);
    connect(m_pLoadedTrack.get(),
            &Track::replayGainAdjusted,
            this,
            &BaseTrackPlayerImpl::slotAdjustReplayGain);

    connect(m_pLoadedTrack.get(),
            &Track::colorUpdated,
            this,
            &BaseTrackPlayerImpl::slotSetTrackColor);

    // Forward the update signal, i.e. use BaseTrackPlayer as relay.
    // Currently only used by WStarRating which is connected in
    // LegacySkinParser::parseStarRating
    connect(m_pLoadedTrack.get(),
            &Track::ratingUpdated,
            this,
            &BaseTrackPlayerImpl::trackRatingChanged);
}

void BaseTrackPlayerImpl::disconnectLoadedTrack() {
    // WARNING: Never. Ever. call bare disconnect() on an object. Mixxx
    // relies on signals and slots to get tons of things done. Don't
    // randomly disconnect things.
    disconnect(m_pLoadedTrack.get(), nullptr, m_pFileBPM.get(), nullptr);
    disconnect(m_pLoadedTrack.get(), nullptr, this, nullptr);
    disconnect(m_pLoadedTrack.get(), nullptr, m_pKey.get(), nullptr);
    m_smartCueBeats.clear();
    m_smartCueGrid.reset();
    m_smartCuesPlacedOn.reset();
    m_pPhraseAnchor->set(-1.0);
    updatePhraseMarks();
    m_pPhraseBar->set(0.0);
    // LINK and FRASE stay on with the next track: only a click turns them off
    m_mixLinkFired = false;
    m_phraseWaitLeader.clear();
}

void BaseTrackPlayerImpl::slotSmartCuesFollowGrid() {
    const TrackPointer pTrack = m_pLoadedTrack;
    if (!pTrack) {
        return;
    }
    const mixxx::BeatsPointer pBeats = pTrack->getBeats();
    if (pBeats != m_smartCueGrid) {
        // The grid changed: the smart cues go back to their beats on it
        QHash<int, double> beats = m_smartCueBeats;
        const bool hadGrid = m_smartCueGrid != nullptr;
        if (pBeats && hadGrid) {
            // The beats are counted from the first marker: when the grid
            // got a new first marker (the 1 of the bar put on the
            // downbeat) the count of the cues moves with it
            const double shift = std::round(BeatUtils::beatNumberAt(
                    pBeats, m_smartCueGrid->cfirstmarker()->value()));
            if (shift != 0.0) {
                for (auto it = beats.begin(); it != beats.end(); ++it) {
                    it.value() += shift;
                }
            }
        }
        if (BeatUtils::isWholeTrackAligned(pBeats)) {
            // The old grid may have lost beats on the way: the cues stay on
            // the hit they are at, not on the number of their beat
            beats = BeatUtils::nearestSmartCueBeats(pTrack);
        }
        m_smartCueGrid = pBeats;
        if (pBeats && hadGrid) {
            BeatUtils::moveSmartCuesToBeats(pTrack, beats);
        }
    }
    m_smartCueBeats = BeatUtils::smartCueBeats(pTrack);
}

void BaseTrackPlayerImpl::slotLoadTrack(TrackPointer pNewTrack,
        bool bPlay) {
    //qDebug() << "BaseTrackPlayerImpl::slotLoadTrack" << getGroup() << pNewTrack.get();
    // Before loading the track, ensure we have access. This uses lazy
    // evaluation to make sure track isn't NULL before we dereference it.
    if (pNewTrack) {
        auto fileInfo = pNewTrack->getFileInfo();
        if (!Sandbox::askForAccess(&fileInfo)) {
            // We don't have access.
            return;
        }
    }

    auto pOldTrack = unloadTrack();

    loadTrack(pNewTrack);

    // await slotTrackLoaded()/slotLoadFailed()
    // emit this before pEngineBuffer->loadTrack() to avoid receiving
    // unexpected slotTrackLoaded() before, in case the track is still cached #10504.
    emit loadingTrack(pNewTrack, pOldTrack);

    // Request a new track from EngineBuffer
    EngineBuffer* pEngineBuffer = m_pChannel->getEngineBuffer();
    pEngineBuffer->loadTrack(pNewTrack, bPlay, m_pChannelToCloneFrom);
}

void BaseTrackPlayerImpl::slotLoadFailed(TrackPointer pTrack, const QString& reason) {
    // Note: This slot can be a load failure from the current track or a
    // a delayed signal from a previous load.
    // We have probably received a slotTrackLoaded signal, of an old track that
    // was loaded before. Here we must unload the
    // We must unload the track m_pLoadedTrack as well
    if (pTrack == m_pLoadedTrack) {
        qDebug() << "Failed to load track" << pTrack->getFileInfo() << reason;
        slotTrackLoaded(TrackPointer(), pTrack);
    } else if (pTrack) {
        qDebug() << "Stray failed to load track" << pTrack->getFileInfo() << reason;
    } else {
        qDebug() << "Failed to load track (NULL track object)" << reason;
    }
    m_pChannelToCloneFrom = nullptr;

    // Alert user.
    // The QMessageBox blocks the event loop (and the GUI since it's modal dialog),
    // though if a controller's Load button was pressed repeatedly we may get
    // multiple identical messages for the same track.
    // Avoid this and show only one message per track track at a time.
    if (pTrack && m_pPrevFailedTrackId == pTrack->getId()) {
        return;
    } else if (pTrack) {
        m_pPrevFailedTrackId = pTrack->getId();
    }
    QMessageBox::warning(nullptr, tr("Couldn't load track."), reason);
    m_pPrevFailedTrackId = TrackId();
}

void BaseTrackPlayerImpl::slotTrackLoaded(TrackPointer pNewTrack,
                                          TrackPointer pOldTrack) {
    //qDebug() << "BaseTrackPlayerImpl::slotTrackLoaded" << pNewTrack.get() << pOldTrack.get();
    if (!pNewTrack &&
            pOldTrack &&
            pOldTrack == m_pLoadedTrack) {
        // eject Track
        m_stemReload = false;
        unloadTrack();

        // Causes the track's data to be saved back to the library database and
        // for all the widgets to change the track and update themselves.
        emit loadingTrack(pNewTrack, pOldTrack);
        m_pDuration->set(0);
        m_pFileBPM->set(0);
        m_pKey->set(0);
        slotSetTrackColor(std::nullopt);
        m_pLoopInPoint->set(kNoTrigger);
        m_pLoopOutPoint->set(kNoTrigger);
        m_pLoadedTrack.reset();
        emit playerEmpty();
        emit trackRatingChanged(0);
    } else if (pNewTrack && pNewTrack == m_pLoadedTrack && m_stemReload) {
        // Same track, now with the stems: EQ, gain, tempo, cues and sync
        // stay as they were; only the position comes back
        m_stemReload = false;
        const double position = m_stemReloadPosition;
        QTimer::singleShot(300, this, [this, position, pTrack = pNewTrack]() {
            if (pTrack == m_pLoadedTrack && position >= 0 && !m_pPlay->toBool()) {
                ControlObject::set(ConfigKey(getGroup(), QStringLiteral("playposition")),
                        position);
            }
        });
        emit newTrackLoaded(m_pLoadedTrack);
        PlayerInfo::instance().setTrackInfo(getGroup(), m_pLoadedTrack);
        return;
    } else if (pNewTrack && pNewTrack == m_pLoadedTrack) {
        // NOTE(uklotzde): In a previous version track metadata was reloaded
        // from the source file at this point again. This is no longer necessary
        // since track objects will always be created in a controlled manner
        // and populated from the database and their source file as required
        // before handing them out to application code.
        // TODO(XXX): Don't hesitate to delete the preceding NOTE if you think
        // that it is not needed anymore.

        // Update the BPM and duration values that are stored in ControlObjects
        m_pDuration->set(m_pLoadedTrack->getDuration());
        m_pFileBPM->set(m_pLoadedTrack->getBpm());
        m_pKey->set(m_pLoadedTrack->getKey());
        // The measured loudness of the new track evens out the volume of
        // the decks (ReplayGain); without it the deck kept the gain of the
        // previous track
        setReplayGain(m_pLoadedTrack->getReplayGain().getRatio());
        slotSetTrackColor(m_pLoadedTrack->getColor());

        if(m_pConfig->getValue(
                ConfigKey("[Mixer Profile]", "EqAutoReset"), false)) {
            if (m_pLowFilter) {
                m_pLowFilter->set(1.0);
            }
            if (m_pMidFilter) {
                m_pMidFilter->set(1.0);
            }
            if (m_pHighFilter) {
                m_pHighFilter->set(1.0);
            }
            if (m_pLowFilterKill) {
                m_pLowFilterKill->set(0.0);
            }
            if (m_pMidFilterKill) {
                m_pMidFilterKill->set(0.0);
            }
            if (m_pHighFilterKill) {
                m_pHighFilterKill->set(0.0);
            }
        }
        if (m_pConfig->getValue(
                ConfigKey("[Mixer Profile]", "GainAutoReset"), false)) {
            m_pPreGain->set(1.0);
        }

        if (!m_pChannelToCloneFrom) {
            TrackLoadReset reset = m_pConfig->getValue(
                    ConfigKey("[Controls]", "SpeedAutoReset"), TrackLoadReset::RESET_PITCH);
            if (reset == TrackLoadReset::RESET_SPEED ||
                    reset == TrackLoadReset::RESET_PITCH_AND_SPEED) {
                // Avoid resetting speed if sync lock is enabled and other decks with sync enabled
                // are playing, as this would change the speed of already playing decks.
                if (!m_pEngineMixer->getEngineSync()->otherSyncedPlaying(getGroup())) {
                    m_pRateRatio->set(1.0);
                }
            }
            if (reset == TrackLoadReset::RESET_PITCH ||
                    reset == TrackLoadReset::RESET_PITCH_AND_SPEED) {
                // With KeylockMode::LockCurrentKey we need to reset `pitch`
                // instead of `pitch_adjust` to avoid a roundtrip in KeyControl
                // which would lead `pitch` != 0
                if (m_pKeylock->toBool() &&
                        m_pKeylockMode->get() ==
                                static_cast<double>(KeylockMode::LockCurrentKey)) {
                    m_pPitch->set(0.0);
                } else {
                    m_pPitchAdjust->set(0.0);
                }
            }
        } else {
            // perform a clone of the given channel

            // Don't touch the rate_ratio if it is follower under sync control
            // During sync this is applied to all synced decks
            if (ControlObject::get(ConfigKey(getGroup(), "sync_mode")) !=
                    static_cast<double>(SyncMode::Follower)) {
                m_pRateRatio->set(ControlObject::get(ConfigKey(
                        m_pChannelToCloneFrom->getGroup(), "rate_ratio")));
            }

            // copy pitch
            m_pPitchAdjust->set(ControlObject::get(ConfigKey(
                    m_pChannelToCloneFrom->getGroup(), "pitch_adjust")));

            // copy the loop state
            if (ControlObject::get(
                        ConfigKey(m_pChannelToCloneFrom->getGroup(), "loop_enabled")) == 1.0 &&
                    ControlObject::get(ConfigKey(getGroup(), "loop_enabled")) != 1.0) {
                // trigger (set 1, then 0) in order to avoid a stuck "reloop_toggle" button
                ControlObject::set(ConfigKey(getGroup(), "reloop_toggle"), 1.0);
                ControlObject::set(ConfigKey(getGroup(), "reloop_toggle"), 0.0);
            }
        }


        // A faixa vai para a memoria em segundo plano (sem travar nada)
        mixxx::warmUpFileInBackground(m_pLoadedTrack->getLocation());
        emit newTrackLoaded(m_pLoadedTrack);
        emit trackRatingChanged(m_pLoadedTrack->getRating());
    } else {
        // this is the result from an outdated load or unload signal
        // A new load is already pending
        // Ignore this signal and wait for the new one
        qDebug() << "stray BaseTrackPlayerImpl::slotTrackLoaded()";
    }

    m_pChannelToCloneFrom = nullptr;

    // Update the PlayerInfo class that is used in EngineBroadcast to replace
    // the metadata of a stream
    PlayerInfo::instance().setTrackInfo(getGroup(), m_pLoadedTrack);

    // Decks: smart cues as soon as the beats and the waveform are ready
    // (new tracks are still being analyzed)
    if (pNewTrack && pNewTrack == m_pLoadedTrack &&
            getGroup().startsWith(QStringLiteral("[Channel"))) {
        scheduleSmartCues(pNewTrack, 0);
        scheduleSyncOnLoad(pNewTrack, 0);
    }
}

void BaseTrackPlayerImpl::scheduleSyncOnLoad(TrackPointer pTrack, int attempt) {
    // Sync on load, always on: a track loaded while another deck plays
    // comes in at the tempo and in the phase of that deck. A new track gets
    // its tempo from the analysis, so this waits for it.
    constexpr int kRetryMs = 250;
    constexpr int kMaxAttempts = 480;
    const TrackWeakPointer pWeakTrack = pTrack;
    QTimer::singleShot(attempt == 0 ? 0 : kRetryMs, this, [this, pWeakTrack, attempt]() {
        const TrackPointer pTrack = pWeakTrack.lock();
        if (!pTrack || pTrack != m_pLoadedTrack) {
            return;
        }
        if (!pTrack->getBeats() || m_pFileBPM->get() <= 0) {
            if (attempt < kMaxAttempts) {
                scheduleSyncOnLoad(pTrack, attempt + 1);
            }
            return;
        }
        if (m_pPlay->toBool() ||
                ControlObject::get(ConfigKey(getGroup(), QStringLiteral("sync_enabled"))) > 0.0) {
            // Already playing (its tempo is the DJ's) or already in sync
            return;
        }
        const QString leader = findLeaderDeck();
        if (leader.isEmpty()) {
            // Nothing playing: the track keeps its own tempo
            return;
        }
        mixxx::autosync::syncDeckTo(getGroup(), leader, "Sync ao carregar:");
    });
}

void BaseTrackPlayerImpl::scheduleSmartCues(TrackPointer pTrack, int attempt, bool redoCues) {
    constexpr int kRetryMs = 500;
    constexpr int kMaxAttempts = 240;
    const TrackWeakPointer pWeakTrack = pTrack;
    QTimer::singleShot(attempt == 0 ? 0 : kRetryMs, this, [this, pWeakTrack, attempt, redoCues]() {
        const TrackPointer pTrack = pWeakTrack.lock();
        if (!pTrack || pTrack != m_pLoadedTrack) {
            return;
        }
        // Smart cues on the grid of the analysis (a track without hot cues).
        // The version of the analysis that placed them is kept per track,
        // the ones of an older version are redone.
        constexpr int kSmartCueVersion = BeatUtils::kSmartCueVersion;
        if (m_pConfig->getValue(ConfigKey(QStringLiteral("[Controls]"),
                                        QStringLiteral("smart_cues")),
                    true)) {
            const ConfigKey versionKey(QStringLiteral("[SmartCues]"), pTrack->getId().toString());
            const bool redo = redoCues ||
                    m_pConfig->getValue(versionKey, 0) < kSmartCueVersion;
            BeatUtils::SmartStructure structure;
            structure.justPlaced = redoCues;
            if (!BeatUtils::placeSmartCues(pTrack, getGroup(), redo, &structure)) {
                // The waveform is not ready yet (still being analyzed)
                if (attempt < kMaxAttempts) {
                    scheduleSmartCues(pTrack, attempt + 1, redoCues);
                }
                return;
            }
            if (redo) {
                m_pConfig->setValue(versionKey, kSmartCueVersion);
            }
            if (structure.cuesPlaced) {
                // Onto the start of the kicks, measured on the audio in
                // another thread: the screen and the sound never wait. The
                // track comes back with the result, so its last reference
                // is not dropped there.
                struct Measured {
                    TrackPointer pTrack;
                    std::vector<BeatUtils::ExactCue> cues;
                };
                QtConcurrent::run([pTrack]() mutable {
                    auto cues = BeatUtils::measureSmartCues(pTrack);
                    return std::make_shared<Measured>(
                            Measured{std::move(pTrack), std::move(cues)});
                }).then(this, [this](std::shared_ptr<Measured> pMeasured) {
                    BeatUtils::applyExactCues(pMeasured->pTrack, pMeasured->cues, getGroup());
                    if (pMeasured->pTrack == m_pLoadedTrack) {
                        m_smartCueBeats = BeatUtils::smartCueBeats(pMeasured->pTrack);
                    }
                });
            }
            // The cues just placed (and the grid pinned on the 1) follow
            // the next corrections of the grid
            m_smartCueGrid = pTrack->getBeats();
            m_smartCueBeats = BeatUtils::smartCueBeats(pTrack);
            m_smartCuesPlacedOn = structure.cuesPlaced ? m_smartCueGrid : nullptr;
            m_pPhraseAnchor->set(structure.phraseAnchor);
            updatePhraseMarks();
        }
    });
}

TrackPointer BaseTrackPlayerImpl::getLoadedTrack() const {
    return m_pLoadedTrack;
}

void BaseTrackPlayerImpl::slotCloneDeck() {
    Syncable* syncable = m_pEngineMixer->getEngineSync()->pickNonSyncSyncTarget(m_pChannel);
    if (syncable) {
        slotCloneChannel(syncable->getChannel());
    }
}

void BaseTrackPlayerImpl::slotCloneFromGroup(const QString& group) {
    EngineChannel* pChannel = m_pEngineMixer->getChannel(group);
    if (!pChannel) {
        return;
    }

    slotCloneChannel(pChannel);
}

void BaseTrackPlayerImpl::slotCloneFromDeck(double d) {
    int deck = static_cast<int>(d);
    if (deck < 1) {
        slotCloneDeck();
    } else {
        slotCloneFromGroup(PlayerManager::groupForDeck(deck - 1));
    }
}

void BaseTrackPlayerImpl::slotCloneFromSampler(double d) {
    int sampler = static_cast<int>(d);
    if (sampler >= 1) {
        slotCloneFromGroup(PlayerManager::groupForSampler(sampler - 1));
    }
}

void BaseTrackPlayerImpl::slotCloneChannel(EngineChannel* pChannel) {
    // don't clone from ourselves
    if (!pChannel || pChannel == m_pChannel) {
        return;
    }

    TrackPointer pTrack = pChannel->getEngineBuffer()->getLoadedTrack();
    if (!pTrack) {
        return;
    }

    m_pChannelToCloneFrom = pChannel;
    bool play = ControlObject::toBool(ConfigKey(m_pChannelToCloneFrom->getGroup(), "play"));
    slotLoadTrack(pTrack,
            play);
}

void BaseTrackPlayerImpl::slotLoadTrackFromDeck(double d) {
    int deck = static_cast<int>(d);
    loadTrackFromGroup(PlayerManager::groupForDeck(deck - 1));
}

void BaseTrackPlayerImpl::slotLoadTrackFromPreviewDeck(double d) {
    int deck = static_cast<int>(d);
    loadTrackFromGroup(PlayerManager::groupForPreviewDeck(deck - 1));
}

void BaseTrackPlayerImpl::slotLoadTrackFromSampler(double d) {
    int sampler = static_cast<int>(d);
    loadTrackFromGroup(PlayerManager::groupForSampler(sampler - 1));
}

void BaseTrackPlayerImpl::loadTrackFromGroup(const QString& group) {
    EngineChannel* pChannel = m_pEngineMixer->getChannel(group);
    if (!pChannel) {
        return;
    }

    TrackPointer pTrack = pChannel->getEngineBuffer()->getLoadedTrack();
    if (!pTrack) {
        return;
    }

    slotLoadTrack(pTrack,
            false);
}

bool BaseTrackPlayerImpl::isTrackMenuControlAvailable() {
    if (m_pShowTrackMenuControl == nullptr) {
        // Create the control and return true so LegacySkinParser knows it should
        // connect our signal to WTrackProperty.
        m_pShowTrackMenuControl = std::make_unique<ControlPushButton>(
                ConfigKey(getGroup(), "show_track_menu"));
        m_pShowTrackMenuControl->connectValueChangeRequest(
                this,
                [this](double value) {
                    emit trackMenuChangeRequest(value > 0);
                });
        return true;
    } else if (isSignalConnected(
                       QMetaMethod::fromSignal(&BaseTrackPlayer::trackMenuChangeRequest))) {
        // Control exists and we're already connected.
        // This means the request was made while creating the 2nd or later WTrackProperty.
        return false;
    } else {
        // Control already exists but signal is not connected, which is the case
        // after loading a skin. Return true so LegacySkinParser makes a new connection.
        return true;
    }
}

void BaseTrackPlayerImpl::slotSetAndConfirmTrackMenuControl(bool visible) {
    VERIFY_OR_DEBUG_ASSERT(m_pShowTrackMenuControl) {
        return;
    }
    m_pShowTrackMenuControl->setAndConfirm(visible ? 1.0 : 0.0);
}

void BaseTrackPlayerImpl::slotSetReplayGain(mixxx::ReplayGain replayGain) {
    // Do not change replay gain when track is playing because
    // this may lead to an unexpected volume change.
    if (m_pPlay->get() == 0.0) {
        setReplayGain(replayGain.getRatio());
    } else {
        m_replaygainPending = true;
    }
}

void BaseTrackPlayerImpl::slotAdjustReplayGain(
        mixxx::ReplayGain replayGain, const QString& requestingPlayerGroup) {
    const double factor = m_pReplayGain->get() / replayGain.getRatio();
    const double newPregain = m_pPreGain->get() * factor;

    // There is a very slight chance that there will be a buffer call in between these sets.
    // Therefore, we first adjust the control that is being lowered before the control
    // that is being raised.  Worst case, the volume goes down briefly before rectifying.
    // Only reset Gain if this player requested the change, ie. avoid Gain change
    // in other players this track is loaded to.
    if (factor < 1.0) {
        if (requestingPlayerGroup == m_group) {
            m_pPreGain->set(newPregain);
        }
        setReplayGain(replayGain.getRatio());
    } else {
        setReplayGain(replayGain.getRatio());
        if (requestingPlayerGroup == m_group) {
            m_pPreGain->set(newPregain);
        }
    }
}

void BaseTrackPlayerImpl::slotSetTrackColor(const mixxx::RgbColor::optional_t& color) {
    m_pTrackColor->forceSet(trackColorToDouble(color));
}

void BaseTrackPlayerImpl::slotTrackColorSelector(int steps) {
    if (!m_pLoadedTrack || steps == 0) {
        return;
    }

    ColorPaletteSettings colorPaletteSettings(m_pConfig);
    ColorPalette colorPalette = colorPaletteSettings.getTrackColorPalette();
    mixxx::RgbColor::optional_t color = m_pLoadedTrack->getColor();

    while (steps != 0) {
        if (steps > 0) {
            color = colorPalette.nextColor(color);
            steps--;
        } else {
            color = colorPalette.previousColor(color);
            steps++;
        }
    }
    m_pLoadedTrack->setColor(color);
}

void BaseTrackPlayerImpl::slotTrackColorChangeRequest(double v) {
    if (!m_pLoadedTrack) {
        return;
    }

    mixxx::RgbColor::optional_t color = std::nullopt;
    if (v != kNoTrackColor) {
        auto colorCode = static_cast<mixxx::RgbColor::code_t>(v);
        if (!mixxx::RgbColor::isValidCode(colorCode)) {
            return;
        }
        color = mixxx::RgbColor::optional(colorCode);
    }
    m_pLoadedTrack->setColor(color);
}

void BaseTrackPlayerImpl::slotTrackRatingChangeRequest(int rating) {
    if (!m_pLoadedTrack) {
        return;
    }
    if (mixxx::TrackRecord::isValidRating(rating) &&
            rating != m_pLoadedTrack->getRating()) {
        m_pLoadedTrack->setRating(rating);
        emit trackRatingChanged(rating);
    }
}

void BaseTrackPlayerImpl::slotTrackRatingChangeRequestRelative(int change) {
    if (!m_pLoadedTrack) {
        return;
    }
    slotTrackRatingChangeRequest(m_pLoadedTrack->getRating() + change);
}

void BaseTrackPlayerImpl::slotPlayToggled(double value) {
    if (value == 0 && m_replaygainPending) {
        setReplayGain(m_pLoadedTrack->getReplayGain().getRatio());
    }
    updateMixTimer();
    if (value == 0) {
        maybeReloadWithStems();
    }
}

void BaseTrackPlayerImpl::maybeReloadWithStems() {
    // stem_separation 3: the stems service finished the loaded track. Never
    // while it plays, and once per track (no loop if the stems don't open)
    if (!m_pStemSeparation || m_stemReload || !m_pLoadedTrack ||
            m_pPlay->toBool() || m_pStemSeparation->get() != 3.0 ||
            m_stemReloadedTrack == m_pLoadedTrack->getId()) {
        return;
    }
    m_stemReloadedTrack = m_pLoadedTrack->getId();
    m_stemReload = true;
    m_stemReloadPosition = ControlObject::get(ConfigKey(getGroup(), QStringLiteral("playposition")));
    qInfo() << getGroup() << "stems prontos: recarregando a faixa com os stems";
    slotLoadTrack(m_pLoadedTrack, false);
}

namespace {

constexpr double kPhraseBeats = 32.0; // 8 bars of 4 beats

double deckFrame(const QString& group) {
    const double samples = ControlObject::get(ConfigKey(group, QStringLiteral("track_samples")));
    return ControlObject::get(ConfigKey(group, QStringLiteral("playposition"))) * samples / 2.0;
}

void seekDeckToFrame(const QString& group, double frame) {
    const double samples = ControlObject::get(ConfigKey(group, QStringLiteral("track_samples")));
    if (samples > 0) {
        ControlObject::set(ConfigKey(group, QStringLiteral("playposition")),
                frame * 2.0 / samples);
    }
}

// Engine sample position of a cue control in frames, or -1
double cueFrame(const QString& group, const QString& item) {
    const double position = ControlObject::get(ConfigKey(group, item));
    return position >= 0 ? position / 2.0 : -1.0;
}

double beatLengthAt(const mixxx::BeatsPointer& pBeats, double frame) {
    auto next = pBeats->iteratorFrom(mixxx::audio::FramePos(frame));
    auto previous = next - 1;
    return next->value() - previous->value();
}

double frameAtBeatNumber(const mixxx::BeatsPointer& pBeats, double beatNumber) {
    const double whole = std::floor(beatNumber);
    auto it = pBeats->cfirstmarker();
    it += static_cast<int>(whole);
    auto next = it + 1;
    return it->value() + (beatNumber - whole) * (next->value() - it->value());
}

mixxx::BeatsPointer deckBeats(const QString& group) {
    if (group.isEmpty()) {
        return nullptr;
    }
    const TrackPointer pTrack = PlayerInfo::instance().getTrackInfo(group);
    return pTrack ? pTrack->getBeats() : nullptr;
}

// Beats from the first marker to the 1 of the phrases of a deck
std::optional<double> phraseStartBeat(const QString& group, const mixxx::BeatsPointer& pBeats) {
    if (!pBeats) {
        return std::nullopt;
    }
    const double anchor = ControlObject::get(ConfigKey(group, QStringLiteral("phrase_anchor")));
    return anchor >= 0 ? BeatUtils::beatNumberAt(pBeats, anchor) : 0.0;
}

// Beat of a position in its phrase, 0 to 32
double phrasePosition(double beatNumber, double startBeat) {
    const double position = std::fmod(beatNumber - startBeat, kPhraseBeats);
    return position < 0 ? position + kPhraseBeats : position;
}

} // namespace

QString BaseTrackPlayerImpl::findLeaderDeck() const {
    // The playing deck the others follow: the sync leader, else the
    // first deck playing
    const int decks = static_cast<int>(
            ControlObject::get(ConfigKey(QStringLiteral("[App]"), QStringLiteral("num_decks"))));
    QString first;
    for (int i = 1; i <= decks; ++i) {
        const QString group = QStringLiteral("[Channel%1]").arg(i);
        if (group == getGroup() ||
                ControlObject::get(ConfigKey(group, QStringLiteral("play"))) == 0.0 ||
                !deckBeats(group)) {
            continue;
        }
        if (ControlObject::get(ConfigKey(group, QStringLiteral("sync_leader"))) > 0.0) {
            return group;
        }
        if (first.isEmpty()) {
            first = group;
        }
    }
    return first;
}

void BaseTrackPlayerImpl::updateMixTimer() {
    // Runs while the deck plays (the phrase bar) or waits to start
    const bool wanted = m_pLoadedTrack &&
            (m_pPlay->toBool() || m_pMixLink->toBool() || !m_phraseWaitLeader.isEmpty());
    if (wanted && !m_mixTimer.isActive()) {
        m_lastOutroDistance.clear();
        m_mixTimer.start();
    } else if (!wanted && m_mixTimer.isActive()) {
        m_mixTimer.stop();
    }
}

void BaseTrackPlayerImpl::slotMixLink(double value) {
    m_lastOutroDistance.clear();
    m_mixLinkFired = false;
    if (value > 0 && m_pLoadedTrack && !m_pPlay->toBool()) {
        // Cue the deck on its mix in point
        const double mixIn = cueFrame(getGroup(), QStringLiteral("intro_start_position"));
        if (mixIn >= 0) {
            seekDeckToFrame(getGroup(), mixIn);
        }
        qInfo() << "Mix Point Link:" << getGroup() << "armado, entra no ponto de mixagem";
    }
    updateMixTimer();
}

void BaseTrackPlayerImpl::slotPhraseSync(double value) {
    if (value <= 0 || !m_pLoadedTrack) {
        return;
    }
    const QString leader = findLeaderDeck();
    const mixxx::BeatsPointer pBeats = m_pLoadedTrack->getBeats();
    const mixxx::BeatsPointer pLeaderBeats = deckBeats(leader);
    const auto start = phraseStartBeat(getGroup(), pBeats);
    const auto leaderStart = phraseStartBeat(leader, pLeaderBeats);
    if (!start || !leaderStart) {
        qInfo() << "Phrase Sync:" << getGroup() << "sem outro deck tocando com grid";
        return;
    }
    if (!m_pPlay->toBool()) {
        // Starts on the next bar of the leader
        m_phraseWaitLeader = leader;
        m_phraseWaitLastBeat = BeatUtils::beatNumberAt(pLeaderBeats, deckFrame(leader));
        qInfo() << "Phrase Sync:" << getGroup() << "entra no proximo compasso de" << leader;
        updateMixTimer();
        return;
    }
    // The audio engine moves the deck: tempo, beat, bar and section in one
    // step, exact to the sample
    ControlObject::set(ConfigKey(getGroup(), QStringLiteral("sync_enabled")), 1.0);
    m_pChannel->getEngineBuffer()->requestPhraseMatch();
    qInfo() << "Phrase Sync:" << getGroup() << "secoes alinhadas com" << leader;
}

void BaseTrackPlayerImpl::updatePhraseMarks() {
    phrasematch::Marks marks;
    marks.anchor = m_pPhraseAnchor->get();
    if (m_pLoadedTrack) {
        const std::vector<mixxx::StructurePart> parts =
                mixxx::TrackStructure::instance()->get(m_pLoadedTrack->getId());
        for (const mixxx::StructurePart& part : parts) {
            if (marks.count >= phrasematch::Marks::kMaxSections) {
                break;
            }
            marks.frames[marks.count++] = part.startFrame;
        }
    }
    m_pChannel->getEngineBuffer()->setPhraseMarks(marks);
}

void BaseTrackPlayerImpl::slotPhraseLoop(double value) {
    if (value <= 0 || !m_pLoadedTrack) {
        return;
    }
    const QString group = getGroup();
    if (ControlObject::get(ConfigKey(group, QStringLiteral("loop_enabled"))) > 0.0) {
        // A second press leaves the loop
        ControlObject::set(ConfigKey(group, QStringLiteral("reloop_toggle")), 1.0);
        ControlObject::set(ConfigKey(group, QStringLiteral("reloop_toggle")), 0.0);
        return;
    }
    const mixxx::BeatsPointer pBeats = m_pLoadedTrack->getBeats();
    const auto start = phraseStartBeat(group, pBeats);
    if (!start) {
        qInfo() << "Phrase Loop:" << group << "sem grid";
        return;
    }
    // From the 1 of the phrase playing to the 1 of the next one, exactly on
    // the beats of the grid
    const double beat = BeatUtils::beatNumberAt(pBeats, deckFrame(group));
    const double phraseOne = std::round(beat - phrasePosition(beat, *start));
    const double loopStart = frameAtBeatNumber(pBeats, phraseOne);
    const double loopEnd = frameAtBeatNumber(pBeats, phraseOne + kPhraseBeats);
    const double trackFrames =
            ControlObject::get(ConfigKey(group, QStringLiteral("track_samples"))) / 2.0;
    if (loopEnd <= loopStart || loopStart < 0 || loopEnd > trackFrames) {
        qInfo() << "Phrase Loop:" << group << "frase fora da musica";
        return;
    }
    ControlObject::set(ConfigKey(group, QStringLiteral("loop_start_position")), loopStart * 2.0);
    ControlObject::set(ConfigKey(group, QStringLiteral("loop_end_position")), loopEnd * 2.0);
    ControlObject::set(ConfigKey(group, QStringLiteral("reloop_toggle")), 1.0);
    ControlObject::set(ConfigKey(group, QStringLiteral("reloop_toggle")), 0.0);
    qInfo() << "Phrase Loop:" << group << "loop de 8 compassos na batida" << phraseOne;
}

void BaseTrackPlayerImpl::slotMixTick() {
    const TrackPointer pTrack = m_pLoadedTrack;
    if (!pTrack) {
        updateMixTimer();
        return;
    }
    const mixxx::BeatsPointer pBeats = pTrack->getBeats();
    const auto start = phraseStartBeat(getGroup(), pBeats);
    const double frame = deckFrame(getGroup());
    if (start) {
        const double position = phrasePosition(BeatUtils::beatNumberAt(pBeats, frame), *start);
        m_pPhraseBar->set(std::floor(position / 4.0) + 1.0);
    }

    // Phrase Sync waiting for the next bar of the leader
    if (!m_phraseWaitLeader.isEmpty()) {
        const QString leader = m_phraseWaitLeader;
        const mixxx::BeatsPointer pLeaderBeats = deckBeats(leader);
        const auto leaderStart = phraseStartBeat(leader, pLeaderBeats);
        if (m_pPlay->toBool() || !start || !leaderStart ||
                ControlObject::get(ConfigKey(leader, QStringLiteral("play"))) == 0.0) {
            m_phraseWaitLeader.clear();
        } else {
            const double leaderBeat = BeatUtils::beatNumberAt(pLeaderBeats, deckFrame(leader));
            if (std::floor(leaderBeat / 4.0) != std::floor(m_phraseWaitLastBeat / 4.0)) {
                ControlObject::set(ConfigKey(getGroup(), QStringLiteral("sync_enabled")), 1.0);
                m_pChannel->getEngineBuffer()->requestPhraseMatch();
                m_pPlay->set(1.0);
                m_phraseWaitLeader.clear();
                qInfo() << "Phrase Sync:" << getGroup() << "entrou na frase de" << leader;
            }
            m_phraseWaitLastBeat = leaderBeat;
        }
    }

    // Mix Point Link: the other deck crosses its mix out point
    if (m_pMixLink->toBool() && !m_mixLinkFired && !m_pPlay->toBool()) {
        const int decks = static_cast<int>(ControlObject::get(
                ConfigKey(QStringLiteral("[App]"), QStringLiteral("num_decks"))));
        for (int i = 1; i <= decks; ++i) {
            const QString group = QStringLiteral("[Channel%1]").arg(i);
            const double mixOut = cueFrame(group, QStringLiteral("outro_start_position"));
            if (group == getGroup() || mixOut < 0 ||
                    ControlObject::get(ConfigKey(group, QStringLiteral("play"))) == 0.0) {
                m_lastOutroDistance.remove(group);
                continue;
            }
            const double distance = deckFrame(group) - mixOut;
            const auto last = m_lastOutroDistance.constFind(group);
            const bool crossed = last != m_lastOutroDistance.constEnd() &&
                    *last < 0 && distance >= 0;
            m_lastOutroDistance.insert(group, distance);
            if (!crossed) {
                continue;
            }
            // Late by the tick: start as far into the mix in as the other
            // deck is past its mix out, in beats
            double mixIn = cueFrame(getGroup(), QStringLiteral("intro_start_position"));
            if (mixIn < 0) {
                mixIn = std::max(0.0, cueFrame(getGroup(), QStringLiteral("cue_point")));
            }
            const mixxx::BeatsPointer pOtherBeats = deckBeats(group);
            double late = 0;
            if (pBeats && pOtherBeats) {
                late = distance / beatLengthAt(pOtherBeats, mixOut) *
                        beatLengthAt(pBeats, mixIn);
            }
            seekDeckToFrame(getGroup(), mixIn + late);
            ControlObject::set(ConfigKey(getGroup(), QStringLiteral("sync_enabled")), 1.0);
            m_pPlay->set(1.0);
            // LINK stays on (a click turns it off) and arms again with the
            // next track: paused or at its end, this track does not start
            // again by itself
            m_mixLinkFired = true;
            m_lastOutroDistance.clear();
            qInfo() << "Mix Point Link:" << getGroup() << "entrou no ponto de mixagem de" << group;
            break;
        }
    }
    updateMixTimer();
}

EngineDeck* BaseTrackPlayerImpl::getEngineDeck() const {
    return m_pChannel;
}

void BaseTrackPlayerImpl::setupEqControls() {
    const QString group = kEffectGroupFormat.arg(getGroup());
    m_pLowFilter = make_parented<ControlProxy>(group, QStringLiteral("parameter1"), this);
    m_pMidFilter = make_parented<ControlProxy>(group, QStringLiteral("parameter2"), this);
    m_pHighFilter = make_parented<ControlProxy>(group, QStringLiteral("parameter3"), this);
    m_pLowFilterKill = make_parented<ControlProxy>(
            group, QStringLiteral("button_parameter1"), this);
    m_pMidFilterKill = make_parented<ControlProxy>(
            group, QStringLiteral("button_parameter2"), this);
    m_pHighFilterKill = make_parented<ControlProxy>(
            group, QStringLiteral("button_parameter3"), this);
}

void BaseTrackPlayerImpl::slotWaveformZoomValueChangeRequest(double v) {
    if (v <= WaveformWidgetRenderer::s_waveformMaxZoom
            && v >= WaveformWidgetRenderer::s_waveformMinZoom) {
        m_pWaveformZoom->setAndConfirm(v);
    }
}

void BaseTrackPlayerImpl::slotWaveformZoomUp(double pressed) {
    if (pressed <= 0.0) {
        return;
    }

    m_pWaveformZoom->set(m_pWaveformZoom->get() + 1.0);
}

void BaseTrackPlayerImpl::slotWaveformZoomDown(double pressed) {
    if (pressed <= 0.0) {
        return;
    }

    m_pWaveformZoom->set(m_pWaveformZoom->get() - 1.0);
}

void BaseTrackPlayerImpl::slotWaveformZoomSetDefault(double pressed) {
    if (pressed <= 0.0) {
        return;
    }

    double defaultZoom = m_pConfig->getValue(ConfigKey("[Waveform]", "DefaultZoom"),
            WaveformWidgetRenderer::s_waveformDefaultZoom);
    m_pWaveformZoom->set(defaultZoom);
}

void BaseTrackPlayerImpl::slotShiftCuesMillis(double milliseconds) {
    if (!m_pLoadedTrack) {
        return;
    }
    m_pLoadedTrack->shiftCuePositionsMillis(milliseconds);
}

void BaseTrackPlayerImpl::slotShiftCuesMillisButton(double value, double milliseconds) {
    if (value <= 0) {
        return;
    }
    slotShiftCuesMillis(milliseconds);
}

void BaseTrackPlayerImpl::slotUpdateReplayGainFromPregain(double pressed) {
    if (pressed <= 0) {
        return;
    }
    if (!m_pLoadedTrack) {
        return;
    }
    const double gain = m_pPreGain->get();
    // Gain is at unity already, ignore and return.
    if (gain == 1.0) {
        return;
    }
    m_pLoadedTrack->adjustReplayGainFromPregain(gain, m_group);
}

void BaseTrackPlayerImpl::setReplayGain(double value) {
    m_pReplayGain->set(value);
    m_replaygainPending = false;
}

void BaseTrackPlayerImpl::jumpToSection(int direction) {
    if (!m_pLoadedTrack) {
        return;
    }
    const QString group = getGroup();
    const std::vector<mixxx::StructurePart> parts =
            mixxx::TrackStructure::instance()->get(m_pLoadedTrack->getId());
    const mixxx::BeatsPointer pBeats = m_pLoadedTrack->getBeats();
    if (parts.empty() || !pBeats) {
        // No phrase map yet: a phrase (32 beats) like the quick jump
        if (direction != 0) {
            ControlObject::set(ConfigKey(group, QStringLiteral("beatjump")),
                    direction < 0 ? -kPhraseBeats : kPhraseBeats);
        }
        return;
    }
    const double frame = deckFrame(group);
    const double beat = BeatUtils::beatNumberAt(pBeats, frame);
    int current = 0;
    for (int i = 0; i < static_cast<int>(parts.size()); ++i) {
        if (parts[i].startFrame <= frame + 24) {
            current = i;
        }
    }
    int target = -1;
    if (direction == 2) {
        for (int i = current + 1; i < static_cast<int>(parts.size()); ++i) {
            if (parts[i].kind == mixxx::kPhraseDrop) {
                target = i;
                break;
            }
        }
    } else if (direction > 0) {
        target = current + 1 < static_cast<int>(parts.size()) ? current + 1 : -1;
    } else {
        // More than a bar into the part: back to its start, else the one before
        const double into = beat - BeatUtils::beatNumberAt(pBeats, parts[current].startFrame);
        target = into > 4.5 ? current : std::max(0, current - 1);
    }
    if (target < 0) {
        qInfo() << "Mapa de frases:" << group << "nao ha" << (direction == 2 ? "drop" : "parte")
                << "a frente";
        return;
    }
    const double targetFrame = parts[target].startFrame;
    const double targetBeat = BeatUtils::beatNumberAt(pBeats, targetFrame);
    if (m_pPlay->toBool()) {
        // Playing: the same beat of the bar in the target part, so the
        // music keeps its count (and stays in sync with the other deck)
        const double inBar = beat - 4.0 * std::floor((beat - std::round(targetBeat)) / 4.0) -
                std::round(targetBeat);
        seekDeckToFrame(group, frameAtBeatNumber(pBeats, targetBeat + inBar));
    } else {
        seekDeckToFrame(group, targetFrame);
    }
    qInfo() << "Mapa de frases:" << group << "salto para" << parts[target].label;
}

void BaseTrackPlayerImpl::updateSection() {
    double kind = 0.0;
    double barsLeft = -1.0;
    if (m_pLoadedTrack) {
        const std::vector<mixxx::StructurePart> parts =
                mixxx::TrackStructure::instance()->get(m_pLoadedTrack->getId());
        const mixxx::BeatsPointer pBeats = m_pLoadedTrack->getBeats();
        if (!parts.empty()) {
            const double frame = deckFrame(getGroup());
            int current = 0;
            for (int i = 0; i < static_cast<int>(parts.size()); ++i) {
                if (parts[i].startFrame <= frame + 24) {
                    current = i;
                }
            }
            kind = parts[current].kind;
            if (pBeats && current + 1 < static_cast<int>(parts.size())) {
                const double beats = BeatUtils::beatNumberAt(pBeats, parts[current + 1].startFrame) -
                        BeatUtils::beatNumberAt(pBeats, frame);
                barsLeft = std::max(0.0, std::ceil(beats / 4.0 - 1e-3));
            }
        }
    }
    if (m_pSection->get() != kind) {
        m_pSection->forceSet(kind);
    }
    if (m_pSectionBarsLeft->get() != barsLeft) {
        m_pSectionBarsLeft->forceSet(barsLeft);
    }
}

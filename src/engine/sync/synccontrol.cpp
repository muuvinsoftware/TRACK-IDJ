#include "engine/sync/synccontrol.h"

#include <QTimer>
#include <algorithm>
#include <cmath>

#include "control/controlobject.h"
#include "control/controlproxy.h"
#include "control/controlpushbutton.h"
#include "engine/channels/enginechannel.h"
#include "engine/controls/bpmcontrol.h"
#include "engine/controls/ratecontrol.h"
#include "engine/enginebuffer.h"
#include "engine/enginemixer.h"
#include "engine/sync/autosync.h"
#include "engine/sync/enginesync.h"
#include "mixer/playermanager.h"
#include "moc_synccontrol.cpp"
#include "track/track.h"
#include "util/assert.h"
#include "util/logger.h"

const double SyncControl::kBpmUnity = 1.0;
const double SyncControl::kBpmHalve = 0.5;
const double SyncControl::kBpmDouble = 2.0;

namespace {
const mixxx::Logger kLogger("SyncControl");

// Beats of this track (p) per beats of the leader (q) for a follow factor
void ratioOf(double factor, int* pP, int* pQ) {
    *pP = 1;
    *pQ = 1;
    if (factor == 2.0) {
        *pP = 2;
    } else if (factor == 0.5) {
        *pQ = 2;
    } else if (std::abs(factor - 1.5) < 1e-9) {
        *pP = 3;
        *pQ = 2;
    } else if (std::abs(factor - 2.0 / 3.0) < 1e-9) {
        *pP = 2;
        *pQ = 3;
    } else if (std::abs(factor - 4.0 / 3.0) < 1e-9) {
        *pP = 4;
        *pQ = 3;
    } else if (std::abs(factor - 3.0 / 4.0) < 1e-9) {
        *pP = 3;
        *pQ = 4;
    }
}

double fraction(double value) {
    return value - std::floor(value);
}

// Distance between two beat fractions, around the beat (0.95 and 0.05: 0.1)
double circularDistance(double a, double b) {
    const double d = std::abs(fraction(a) - fraction(b));
    return std::min(d, 1.0 - d);
}
} // namespace

SyncControl::SyncControl(const QString& group,
        UserSettingsPointer pConfig,
        EngineChannel* pChannel,
        EngineSync* pEngineSync)
        : EngineControl(group, pConfig),
          m_sGroup(group),
          m_pChannel(pChannel),
          m_pEngineSync(pEngineSync),
          m_pBpmControl(nullptr),
          m_pRateControl(nullptr),
          m_bOldScratching(false),
          m_leaderBpmAdjustFactor(kBpmUnity),
          m_unmultipliedTargetBeatDistance(0.0),
          m_pBpm(nullptr),
          m_pLocalBpm(nullptr),
          m_pRateRatio(nullptr),
          m_pVCEnabled(nullptr),
          m_pSyncPhaseButton(nullptr) {
    // Play button.  We only listen to this to disable leader if the deck is
    // stopped.
    m_pPlayButton = new ControlProxy(group, "play", this);
    m_pPlayButton->connectValueChanged(this, &SyncControl::slotControlPlay, Qt::DirectConnection);

    m_pSyncMode.reset(new ControlPushButton(ConfigKey(group, "sync_mode")));
    m_pSyncMode->setBehavior(mixxx::control::ButtonMode::Toggle,
            static_cast<int>(SyncMode::NumModes));
    m_pSyncMode->connectValueChangeRequest(
            this, &SyncControl::slotSyncModeChangeRequest, Qt::DirectConnection);

    m_pSyncLeaderEnabled.reset(
            new ControlPushButton(ConfigKey(group, "sync_leader")));
    m_pSyncLeaderEnabled->setBehavior(mixxx::control::ButtonMode::Toggle, 3);
    m_pSyncLeaderEnabled->connectValueChangeRequest(
            this, &SyncControl::slotSyncLeaderEnabledChangeRequest, Qt::DirectConnection);
    m_pSyncLeaderEnabled->addAlias(ConfigKey(group, QStringLiteral("sync_master")));

    m_pSyncEnabled.reset(
            new ControlPushButton(ConfigKey(group, "sync_enabled")));
    m_pSyncEnabled->setButtonMode(mixxx::control::ButtonMode::LongPressLatching);
    m_pSyncEnabled->connectValueChangeRequest(
            this, &SyncControl::slotSyncEnabledChangeRequest, Qt::DirectConnection);

    // Sync monitoring in the log (pt-BR) while the deck plays synced
    m_pSyncMonitorTimer = new QTimer(this);
    m_pSyncMonitorTimer->setInterval(10000);
    connect(m_pSyncMonitorTimer, &QTimer::timeout, this, &SyncControl::slotLogSyncStatus);
    m_pSyncMonitorTimer->start();

    // Beat sync (scale buffer tempo relative to tempo of other buffer)
    m_pButtonSync = new ControlPushButton(ConfigKey(group, "beatsync"));
    connect(m_pButtonSync,
            &ControlObject::valueChanged,
            this,
            &SyncControl::slotControlBeatSync,
            Qt::DirectConnection);

    m_pButtonSyncPhase = new ControlPushButton(ConfigKey(group, "beatsync_phase"));
    connect(m_pButtonSyncPhase,
            &ControlObject::valueChanged,
            this,
            &SyncControl::slotControlBeatSyncPhase,
            Qt::DirectConnection);

    m_pButtonSyncTempo = new ControlPushButton(ConfigKey(group, "beatsync_tempo"));
    connect(m_pButtonSyncTempo,
            &ControlObject::valueChanged,
            this,
            &SyncControl::slotControlBeatSyncTempo,
            Qt::DirectConnection);

    // The relative position between two beats in the range 0.0 ... 1.0
    m_pBeatDistance.reset(
            new ControlObject(ConfigKey(group, "beat_distance")));

    m_pPassthroughEnabled = new ControlProxy(group, "passthrough", this);
    m_pPassthroughEnabled->connectValueChanged(this,
            &SyncControl::slotPassthroughChanged,
            Qt::DirectConnection);

    m_pQuantize = new ControlProxy(group, "quantize", this);
    m_pKeylock = new ControlProxy(group, "keylock", this);
    m_autoKeylockArmed = true;
    m_pSyncByApp.reset(new ControlObject(
            ConfigKey(group, mixxx::autosync::kSyncByAppKey)));

    // BPMControl and RateControl will be initialized later.
}

SyncControl::~SyncControl() {
    delete m_pButtonSync;
    delete m_pButtonSyncPhase;
    delete m_pButtonSyncTempo;
}

void SyncControl::setEngineControls(RateControl* pRateControl,
        BpmControl* pBpmControl) {
    m_pRateControl = pRateControl;
    m_pBpmControl = pBpmControl;

    // We set this to change the effective BPM in BpmControl. We do not listen
    // to changes from this control because changes in rate, rate_dir, rateRange
    // and file_bpm result in changes to this control.
    m_pBpm = new ControlProxy(getGroup(), "bpm", this);

    m_pLocalBpm = new ControlProxy(getGroup(), "local_bpm", this);

    m_pRateRatio = new ControlProxy(getGroup(), "rate_ratio", this);
    m_pRateRatio->connectValueChanged(this, &SyncControl::slotRateChanged, Qt::DirectConnection);

    m_pSyncPhaseButton = new ControlProxy(getGroup(), "beatsync_phase", this);

#ifdef __VINYLCONTROL__
    // Vinyl control COs are only created for main decks
    if (PlayerManager::isDeckGroup(getGroup())) {
        m_pVCEnabled = new ControlProxy(
                getGroup(), "vinylcontrol_enabled", this);
        // TODO Remove, ControlProxy asserts that the control exists
        // Throw a hissy fit if somebody moved us such that the vinylcontrol_enabled
        // control doesn't exist yet. This will blow up immediately, won't go unnoticed.
        DEBUG_ASSERT(m_pVCEnabled->valid());

        m_pVCEnabled->connectValueChanged(
                this, &SyncControl::slotVinylControlChanged, Qt::DirectConnection);
    }
#endif
}

SyncMode SyncControl::getSyncMode() const {
    return syncModeFromDouble(m_pSyncMode->get());
}

void SyncControl::setSyncMode(SyncMode mode) {
    if (kLogger.traceEnabled()) {
        kLogger.trace() << "setSyncMode" << getGroup() << mode;
    }
    // SyncControl has absolutely no say in the matter. This is what EngineSync
    // requires. Bypass confirmation by using setAndConfirm.
    m_pSyncMode->setAndConfirm(static_cast<double>(mode));
    m_pSyncEnabled->setAndConfirm(mode != SyncMode::None);
    m_pSyncLeaderEnabled->setAndConfirm(static_cast<double>(SyncModeToLeaderLight(mode)));
    if (mode == SyncMode::Follower) {
        if (m_pVCEnabled && m_pVCEnabled->toBool()) {
            // If follower mode is enabled, disable vinyl control.
            m_pVCEnabled->set(0.0);
        }
    }
    if (mode != SyncMode::None && m_pPassthroughEnabled->toBool()) {
        // If any sync mode is enabled and passthrough was on somehow, disable passthrough.
        // This is very unlikely to happen so this deserves a warning.
        qWarning() << "Notified of sync mode change when passthrough was "
                      "active -- "
                      "must disable passthrough";
        m_pPassthroughEnabled->set(0.0);
    }
    if (mode == SyncMode::None || isLeader(mode)) {
        setFreeTempo(false);
    }
    if (mode == SyncMode::None) {
        m_leaderBpmAdjustFactor = kBpmUnity;
        // Sync off: the next sync is the user's again, until the app turns
        // it on by itself
        m_pSyncByApp->set(0.0);
    }
    m_autoKeylockArmed = true;
}

void SyncControl::notifyUniquePlaying() {
    // If we are the only remaining playing sync deck, we can reset the user
    // tweak info.
    m_pBpmControl->resetSyncAdjustment();
}

void SyncControl::slotLogSyncStatus() {
    if (!m_pBpmControl) {
        return;
    }
    const double maxError = m_pBpmControl->takeMaxSyncPhaseError();
    const int corrections = m_pBpmControl->takeSyncCorrections();
    if (!isSynchronized() || !isPlaying()) {
        return;
    }
    const double bpm = m_pBpm ? m_pBpm->get() : 0.0;
    const double maxErrorMs = bpm > 0 ? maxError * 60000.0 / bpm : 0.0;
    const double factor = isLeader(getSyncMode()) ? 1.0 : m_followFactorForLog.load();
    qInfo().noquote() << QStringLiteral(
            "Sync %1: %2 BPM, proporcao %3, maior erro de fase %4 ms, %5 correções em 10 s")
                                 .arg(getGroup(),
                                         QString::number(bpm, 'f', 2),
                                         mixxx::autosync::followFactorName(factor),
                                         QString::number(m_freeTempo ? 0.0 : maxErrorMs, 'f', 2),
                                         QString::number(corrections));
}

void SyncControl::requestSync() {
    if (kLogger.traceEnabled()) {
        kLogger.trace() << "requestSync" << this->getGroup()
                        << isPlaying() << m_pQuantize->toBool();
    }
    if (isPlaying()) {
        // Like beat sync in Traktor, align the phase right away whenever the
        // deck is playing, so the decks are locked instantly instead of being
        // pulled into phase over several beats
        m_pChannel->getEngineBuffer()->requestSyncPhase();
    }
}

bool SyncControl::isPlaying() const {
    return m_pPlayButton->toBool();
}

bool SyncControl::isAudible() const {
    return m_audible;
}

bool SyncControl::isQuantized() const {
    return m_pQuantize->toBool();
}

double SyncControl::adjustSyncBeatDistance(double beatDistance) const {
    // Our beat distance as the leader's: in a cycle of p of our beats and q
    // of the leader's (1:2, 2:1, 3:2, 2:3), the place in the cycle that is
    // closest to the last distance of the leader
    //
    // This is the inverse of the updateTargetBeatDistance function below.
    int p = 1;
    int q = 1;
    ratioOf(m_leaderBpmAdjustFactor, &p, &q);
    if (p == 1 && q == 1) {
        return beatDistance;
    }
    double best = beatDistance;
    double bestError = 2.0;
    for (int j = 0; j < p; ++j) {
        const double candidate = fraction((j + beatDistance) * q / p);
        const double error = circularDistance(candidate, m_unmultipliedTargetBeatDistance);
        if (error < bestError) {
            bestError = error;
            best = candidate;
        }
    }
    return best;
}
double SyncControl::getBeatDistance() const {
    double beatDistance = m_pBeatDistance->get();
    return adjustSyncBeatDistance(beatDistance);
}

mixxx::Bpm SyncControl::getBaseBpm() const {
    const mixxx::Bpm bpm = getLocalBpm();
    if (!bpm.isValid()) {
        return {};
    }
    return mixxx::Bpm(bpm.value() / m_leaderBpmAdjustFactor);
}

void SyncControl::updateLeaderBeatDistance(double beatDistance) {
    if (kLogger.traceEnabled()) {
        kLogger.trace() << "updateLeaderBeatDistance"
                        << getGroup() << beatDistance;
    }
    // Set the BpmControl target beat distance to beatDistance, adjusted by
    // the multiplier if in effect.  This way all of the multiplier logic
    // is contained in this single class.
    // A new beat of the leader (its distance went round): the next beat of
    // the ratio cycle (back when the leader plays backwards)
    if (m_targetCycleValid) {
        int p = 1;
        int q = 1;
        ratioOf(m_leaderBpmAdjustFactor, &p, &q);
        if (beatDistance < m_lastUnmultipliedTargetBeatDistance - 0.5) {
            m_targetCycleBeat = (m_targetCycleBeat + 1) % q;
        } else if (beatDistance > m_lastUnmultipliedTargetBeatDistance + 0.5) {
            m_targetCycleBeat = (m_targetCycleBeat + q - 1) % q;
        }
    }
    m_lastUnmultipliedTargetBeatDistance = beatDistance;
    m_unmultipliedTargetBeatDistance = beatDistance;
    // Update the target beat distance based on the multiplier.
    updateTargetBeatDistance();
}

void SyncControl::updateLeaderBpm(mixxx::Bpm bpm) {
    if (kLogger.traceEnabled()) {
        kLogger.trace() << "updateLeaderBpm" << getGroup() << bpm;
    }

    VERIFY_OR_DEBUG_ASSERT(isSynchronized()) {
        qWarning() << "WARNING: Logic Error: setBpm called on SyncMode::None syncable.";
        return;
    }

    // Vinyl Control overrides.
    if (m_pVCEnabled && m_pVCEnabled->get() > 0.0) {
        return;
    }

    if (m_freeTempo) {
        // No ratio fits: the track plays at its own tempo, no stretching
        m_pRateRatio->set(1.0);
        return;
    }
    const auto localBpm = getLocalBpm();
    if (localBpm.isValid()) {
        const double rateRatio = bpm * m_leaderBpmAdjustFactor / localBpm;
        // Tempo changed by sync (90 following 127): keylock on before the
        // new rate, so the track keeps its key and never sounds pitched up,
        // with the sync of the user and the one of the app (on load, Auto DJ)
        if (m_autoKeylockArmed &&
                std::abs(rateRatio - 1.0) > mixxx::autosync::kAutoKeylockChange) {
            m_autoKeylockArmed = false;
            if (!m_pKeylock->toBool()) {
                m_pKeylock->set(1.0);
            }
        }
        m_pRateRatio->set(rateRatio);
    }
}

void SyncControl::notifyLeaderParamSource() {
    m_leaderBpmAdjustFactor = kBpmUnity;
    setFreeTempo(false);
}

void SyncControl::setFreeTempo(bool free) {
    m_freeTempo = free;
    if (m_pBpmControl) {
        m_pBpmControl->setSyncFreeTempo(free);
        // Phase lock on
        m_pBpmControl->setSyncPhaseLockOff(false);
    }
}

void SyncControl::reinitLeaderParams(
        double beatDistance, mixxx::Bpm baseBpm, mixxx::Bpm bpm) {
    if (kLogger.traceEnabled()) {
        kLogger.trace() << "reinitLeaderParams" << getGroup()
                        << beatDistance << baseBpm << bpm;
    }
    // The own tempo of the track (without the rate of a sync before) decides
    // the ratio, so it does not change while the decks stay synced
    const auto ownBpm = getLocalBpm().isValid() ? getLocalBpm() : mixxx::Bpm(m_pBpm->get());
    const double factor = determineBpmMultiplier(ownBpm, bpm);
    setFreeTempo(factor == 0.0);
    m_leaderBpmAdjustFactor = factor == 0.0 ? kBpmUnity : factor;
    m_followFactorForLog = factor;
    // The beats stay locked in every ratio: the target of the phase follows
    // the beats of the ratio cycle one by one (it no longer jumps half a
    // beat, which made hundreds of corrections heard as a distorted track)
    m_targetCycleValid = false;
    if (m_pBpmControl) {
        m_pBpmControl->setSyncPhaseLockOff(false);
    }
    m_autoKeylockArmed = true;
    updateLeaderBpm(bpm);
    updateLeaderBeatDistance(beatDistance);
}

double SyncControl::determineBpmMultiplier(mixxx::Bpm myBpm, mixxx::Bpm targetBpm) const {
    if (!myBpm.isValid() || !targetBpm.isValid()) {
        return kBpmUnity;
    }
    // 1:1 within 8 %, else 1:2, 2:1, 3:2 or 2:3 when that fits within 8 %
    // (90 against 128 plays at 85.3, 3 beats against 2), else 0: the track
    // keeps its own tempo
    return mixxx::autosync::followFactor(myBpm.value(), targetBpm.value());
}

void SyncControl::updateTargetBeatDistance() {
    updateTargetBeatDistance(frameInfo().currentPosition);
}

void SyncControl::updateTargetBeatDistance(mixxx::audio::FramePos refPosition) {
    double targetDistance = m_unmultipliedTargetBeatDistance;
    if (kLogger.traceEnabled()) {
        kLogger.trace()
                << "updateTargetBeatDistance, unmult distance"
                << getGroup()
                << targetDistance
                << m_leaderBpmAdjustFactor
                << refPosition;
    }

    // Determining the target distance is not as simple as x2 or /2: in a
    // cycle of p of our beats and q of the leader's (2:1, 1:2, 3:2, 2:3) the
    // leader's beat fraction is in one of its q beats. The one that is
    // closest to where we are keeps the phase without a jump.
    int p = 1;
    int q = 1;
    ratioOf(m_leaderBpmAdjustFactor, &p, &q);
    if (p != 1 || q != 1) {
        // Our beat distance CO is still a buffer behind, so take the current value.
        const double own = m_pBpmControl->getBeatDistance(refPosition);
        // The beat of the cycle is kept from beat to beat of the leader; it
        // is chosen again (the closest to where we are) at the start of the
        // sync or after a jump of this deck (far from the kept target)
        const int keptBeat = std::clamp(m_targetCycleBeat, 0, q - 1);
        const double kept = fraction((keptBeat + targetDistance) * p / q);
        if (!m_targetCycleValid || circularDistance(kept, own) > 0.3) {
            double bestError = 2.0;
            for (int k = 0; k < q; ++k) {
                const double candidate = fraction((k + targetDistance) * p / q);
                const double error = circularDistance(candidate, own);
                if (error < bestError) {
                    bestError = error;
                    m_targetCycleBeat = k;
                }
            }
            m_targetCycleValid = true;
            m_lastUnmultipliedTargetBeatDistance = targetDistance;
        }
        targetDistance = fraction((m_targetCycleBeat + targetDistance) * p / q);
    } else {
        m_targetCycleValid = false;
    }    if (kLogger.traceEnabled()) {
        kLogger.trace()
                << "updateTargetBeatDistance, adjusted target is"
                << getGroup()
                << targetDistance;
    }
    m_pBpmControl->setTargetBeatDistance(targetDistance);
}

mixxx::Bpm SyncControl::getBpm() const {
    const auto bpm = mixxx::Bpm(m_pBpm->get());
    if (kLogger.traceEnabled()) {
        kLogger.trace() << "getBpm()" << getGroup()
                        << bpm << "/" << m_leaderBpmAdjustFactor;
    }
    if (!bpm.isValid()) {
        return {};
    }

    return bpm / m_leaderBpmAdjustFactor;
}

void SyncControl::updateInstantaneousBpm(mixxx::Bpm bpm) {
    if (m_freeTempo) {
        // Own tempo: BpmControl plays the track at its normal speed
        return;
    }
    // Adjust the incoming bpm by the multiplier.
    const double bpmValue = bpm.valueOr(0.0) * m_leaderBpmAdjustFactor;
    m_pBpmControl->updateInstantaneousBpm(bpmValue);
}

// called from an engine worker thread
void SyncControl::trackLoaded(TrackPointer pNewTrack) {
    // Note: The track is loaded but not yet cued.
    // in case of dynamic tempo tracks we do not know the bpm for syncing yet.

    // This slot is also fired if the user has adjusted the beatgrid.
    if (kLogger.traceEnabled()) {
        kLogger.trace() << "trackLoaded" << getGroup();
    }

    mixxx::BeatsPointer pBeats;
    if (pNewTrack) {
        pBeats = pNewTrack->getBeats();
    }
    m_pBeats = pBeats;
    m_leaderBpmAdjustFactor = kBpmUnity;
    setFreeTempo(false);
}

void SyncControl::trackBeatsUpdated(mixxx::BeatsPointer pBeats) {
    // This slot is fired by if the user has adjusted the beatgrid.
    if (kLogger.traceEnabled()) {
        kLogger.trace() << "trackBeatsUpdated" << getGroup();
    }

    m_pBeats = pBeats;
    m_leaderBpmAdjustFactor = kBpmUnity;

    SyncMode syncMode = getSyncMode();
    if (isLeader(syncMode)) {
        if (!m_pBeats) {
            // If the track was ejected or suddenly has no beats, we can no longer
            // be leader.
            m_pChannel->getEngineBuffer()->requestSyncMode(SyncMode::Follower);
        } else {
            // We should not change playback speed.
            m_pBpmControl->updateLocalBpm();
            m_pEngineSync->notifyBaseBpmChanged(this, getBaseBpm());
        }
    } else if (isFollower(syncMode)) {
        // If we were a follower, requesting sync mode refreshes
        // the soft leader -- if we went from having no bpm to having
        // a bpm, we might need to become leader.
        m_pChannel->getEngineBuffer()->requestSyncMode(syncMode);
        m_pBpmControl->updateLocalBpm();
    }
}

void SyncControl::notifySeek(mixxx::audio::FramePos position) {
    m_pEngineSync->notifySeek(this, position);
}

void SyncControl::slotControlBeatSyncPhase(double value) {
    if (value == 0) {
        return;
    }

    m_pChannel->getEngineBuffer()->requestSyncPhase();
}

void SyncControl::slotControlBeatSyncTempo(double value) {
    if (value == 0) {
        return;
    }
    // This request is a noop if we are already synced.
    const auto localBpm = getLocalBpm();
    if (isSynchronized() || !localBpm.isValid()) {
        return;
    }

    Syncable* target = m_pEngineSync->pickNonSyncSyncTarget(getChannel());
    if (target == nullptr) {
        return;
    }

    double multiplier = determineBpmMultiplier(fileBpm(), target->getBaseBpm());
    if (multiplier == 0.0) {
        // No ratio fits within 8 %: the track keeps its own tempo
        m_pRateRatio->set(1.0);
        return;
    }
    const double rateRatio = target->getBpm() * multiplier / localBpm;
    // Same as sync: keylock on for a big tempo change, the key stays
    if (std::abs(rateRatio - 1.0) > mixxx::autosync::kAutoKeylockChange &&
            !m_pKeylock->toBool()) {
        m_pKeylock->set(1.0);
    }
    m_pRateRatio->set(rateRatio);
}

void SyncControl::slotControlBeatSync(double value) {
    if (value > 0) {
        m_pChannel->getEngineBuffer()->requestEnableSync(true);
        m_pChannel->getEngineBuffer()->requestEnableSync(false);
    }
}

void SyncControl::slotControlPlay(double play) {
    if (kLogger.traceEnabled()) {
        kLogger.trace() << "slotControlPlay" << getGroup() << getSyncMode() << play;
    }
    m_pEngineSync->notifyPlayingAudible(this, play > 0.0 && m_audible);
}

void SyncControl::slotVinylControlChanged(double enabled) {
    if (enabled != 0 && getSyncMode() == SyncMode::Follower) {
        // If vinyl control was enabled and we're a follower, disable sync mode.
        m_pChannel->getEngineBuffer()->requestSyncMode(SyncMode::None);
    }
}

void SyncControl::slotPassthroughChanged(double enabled) {
    if (enabled != 0 && isSynchronized()) {
        // If passthrough was enabled and sync was on, disable it.
        m_pChannel->getEngineBuffer()->requestSyncMode(SyncMode::None);
    }
}

void SyncControl::slotSyncModeChangeRequest(double state) {
    if (kLogger.traceEnabled()) {
        kLogger.trace() << "slotSyncModeChangeRequest" << getGroup();
    }
    SyncMode mode = syncModeFromDouble(state);
    if (m_pPassthroughEnabled->toBool() && mode != SyncMode::None) {
        qDebug() << "Disallowing enabling of sync mode when passthrough active";
    } else {
        m_pChannel->getEngineBuffer()->requestSyncMode(mode);
    }
}

void SyncControl::slotSyncLeaderEnabledChangeRequest(double state) {
    if (kLogger.traceEnabled()) {
        kLogger.trace() << "slotSyncLeaderEnabledChangeRequest" << getGroup();
    }
    SyncMode mode = getSyncMode();
    if (state > 0.0) {
        if (m_pPassthroughEnabled->toBool()) {
            qDebug() << "Disallowing enabling of sync mode when passthrough active";
            return;
        }
        // NOTE: This branch would normally activate Explicit Leader mode. Due to the large number
        // of side effects and bugs, this mode is disabled. For now, requesting explicit leader mode
        // only activates the chosen deck as the soft leader. See:
        // https://github.com/mixxxdj/mixxx/issues/11788
        m_pChannel->getEngineBuffer()->requestSyncMode(SyncMode::LeaderSoft);
    } else {
        // Turning off leader goes back to follower mode.
        switch (mode) {
        case SyncMode::LeaderExplicit:
            m_pChannel->getEngineBuffer()->requestSyncMode(SyncMode::LeaderSoft);
            break;
        case SyncMode::LeaderSoft:
            m_pChannel->getEngineBuffer()->requestSyncMode(SyncMode::Follower);
            break;
        default:
            return;
        }
    }
}

void SyncControl::slotSyncEnabledChangeRequest(double enabled) {
    if (kLogger.traceEnabled()) {
        kLogger.trace() << "slotSyncEnabledChangeRequest" << getGroup();
    }
    bool bEnabled = enabled > 0.0;

    // Allow a request for state change even if it's the same as the current
    // state.  We might have toggled on and off in the space of one buffer.
    if (bEnabled && m_pPassthroughEnabled->toBool()) {
        qDebug() << "Disallowing enabling of sync mode when passthrough active";
        return;
    }
    m_pChannel->getEngineBuffer()->requestEnableSync(bEnabled);
    if (bEnabled && isPlaying() &&
            BpmControl::syncEngine() == BpmControl::SyncEngine::PhraseSync) {
        // Lines up the sections as well, once sync is on
        m_pChannel->getEngineBuffer()->requestPhraseMatch(false);
    }
}

void SyncControl::setLocalBpm(mixxx::Bpm localBpm) {
    if (localBpm == m_prevLocalBpm.getValue()) {
        return;
    }
    m_prevLocalBpm.setValue(localBpm);

    SyncMode syncMode = getSyncMode();
    if (syncMode <= SyncMode::None) {
        return;
    }

    const mixxx::Bpm bpm = localBpm * m_pRateRatio->get();

    if (isFollower(syncMode)) {
        // In this case we need an update from the current leader to adjust
        // the rate that we continue with the leader BPM. If there is no
        // leader bpm, our bpm value is adopted and the m_leaderBpmAdjustFactor
        // is reset to 1;
        m_pEngineSync->requestBpmUpdate(this, bpm);
    } else {
        DEBUG_ASSERT(isLeader(syncMode));
        // We might have adopted an adjust factor when becoming leader.
        // Keep it when reporting our bpm.
        m_pEngineSync->notifyBaseBpmChanged(this, bpm / m_leaderBpmAdjustFactor);
    }
}

void SyncControl::updateAudible() {
    int channelIndex = m_pChannel->getChannelIndex();
    if (channelIndex >= 0) {
        CSAMPLE_GAIN gain = getEngineMixer()->getMainGain(channelIndex);
        bool newAudible = gain > CSAMPLE_GAIN_ZERO;
        if (static_cast<bool>(m_audible) != newAudible) {
            m_audible = newAudible;
            m_pEngineSync->notifyPlayingAudible(this, m_pPlayButton->toBool() && m_audible);
        }
    }
}

void SyncControl::slotRateChanged() {
    mixxx::Bpm bpm = getLocalBpm();
    if (!bpm.isValid()) {
        return;
    }

    const double rateRatio = m_pRateRatio->get();
    bpm *= rateRatio;
    if (kLogger.traceEnabled()) {
        kLogger.trace() << "slotRateChanged" << getGroup() << rateRatio << bpm;
    }

    // BPM may be invalid if rateRatio is NaN or infinity.
    if (!bpm.isValid() || !isSynchronized()) {
        return;
    }
    // A track at its own tempo never changes the tempo of the others
    if (m_freeTempo) {
        return;
    }
    // The deck on air keeps its tempo (as in Traktor): moving the pitch of a
    // synced deck that is not the leader, while the leader plays and is heard,
    // does not speed up or slow down the leader. This deck stays locked to it.
    Syncable* pLeader = static_cast<SyncableListener*>(m_pEngineSync)->getLeaderSyncable();
    if (pLeader && pLeader != this && pLeader->isPlaying() && pLeader->isAudible()) {
        // The move of the pitch fader becomes a short pitch bend: the beats
        // of this deck move forward or back and stay there (Beat, BPM and
        // Smart Sync); the tempo goes back to the leader's
        const mixxx::Bpm leaderBpm = pLeader->getBpm();
        if (leaderBpm.isValid() && m_pRateControl && isPlaying()) {
            const double faderBpm = (bpm / m_leaderBpmAdjustFactor).value();
            // Against the leader: the step of +/- buttons; against the last
            // fader position: the step of a fader that stays where it is.
            // The smaller one is the move the DJ made
            const double fromLeader = faderBpm - leaderBpm.value();
            if (std::fabs(fromLeader) > 1e-6) { // not the reset of sync itself
                double step = fromLeader;
                if (m_lastPitchFaderBpm > 0.0) {
                    const double fromLast = faderBpm - m_lastPitchFaderBpm;
                    if (std::fabs(fromLast) < std::fabs(step)) {
                        step = fromLast;
                    }
                }
                m_lastPitchFaderBpm = faderBpm;
                const double ratioDelta = step / leaderBpm.value();
                if (std::fabs(ratioDelta) < 0.2) {
                    m_pRateControl->addSyncPitchNudge(ratioDelta);
                }
            }
        }
        m_pEngineSync->requestBpmUpdate(this, bpm / m_leaderBpmAdjustFactor);
        return;
    }

    // When reporting our bpm, remove the multiplier so the leaders all
    // think the followers have the same bpm.
    m_pEngineSync->notifyRateChanged(this, bpm / m_leaderBpmAdjustFactor);
}

void SyncControl::reportPlayerSpeed(double speed, bool scratching) {
    if (m_bOldScratching ^ scratching) {
        m_pEngineSync->notifyScratching(this, scratching);
        m_bOldScratching = scratching;
        // No need to disable sync mode while scratching, the engine won't
        // get confused.
    }
    // When reporting our speed, remove the multiplier so the leaders all
    // think the followers have the same bpm.
    mixxx::Bpm localBpm = getLocalBpm();
    if (localBpm.isValid() && !m_freeTempo) {
        const mixxx::Bpm instantaneousBpm = localBpm * (speed / m_leaderBpmAdjustFactor);
        m_pEngineSync->notifyInstantaneousBpmChanged(this, instantaneousBpm);
    }
}

mixxx::Bpm SyncControl::fileBpm() const {
    mixxx::BeatsPointer pBeats = m_pBeats;
    if (pBeats) {
        return pBeats->getBpmInRange(mixxx::audio::kStartFramePos, frameInfo().trackEndPosition);
    }
    return {};
}

mixxx::Bpm SyncControl::getLocalBpm() const {
    if (m_pLocalBpm) {
        return mixxx::Bpm(m_pLocalBpm->get());
    }
    return {};
}

#include "engine/channels/enginedeck.h"

#include <QFileInfo>
#include <QStringView>
#include <QTimer>
#include <algorithm>
#include <cmath>

#include "control/controlpotmeter.h"
#include "control/controlpushbutton.h"
#include "effects/effectsmanager.h"
#include "engine/controls/bpmcontrol.h"
#include "engine/effects/engineeffectsmanager.h"
#include "engine/effects/groupfeaturestate.h"
#include "engine/enginebuffer.h"
#include "engine/engine.h"
#include "engine/enginepregain.h"
#include "sources/soundsourcetrackidjstems.h"
#include "moc_enginedeck.cpp"
#include "track/track.h"
#include "util/assert.h"
#include "util/defs.h"
#include "util/sample.h"

EngineDeck::EngineDeck(
        const ChannelHandleAndGroup& handleGroup,
        UserSettingsPointer pConfig,
        EngineMixer* pMixingEngine,
        EffectsManager* pEffectsManager,
        EngineChannel::ChannelOrientation defaultOrientation,
        bool primaryDeck)
        : EngineChannel(handleGroup, defaultOrientation, pEffectsManager,
                  /*isTalkoverChannel*/ false,
                  primaryDeck),
          m_pConfig(pConfig),
          m_pInputConfigured(new ControlObject(ConfigKey(getGroup(), "input_configured"))),
          m_pPassing(new ControlPushButton(ConfigKey(getGroup(), "passthrough"))) {
    m_pInputConfigured->setReadOnly();
    // Set up passthrough utilities and fields
    m_pPassing->setButtonMode(mixxx::control::ButtonMode::PowerWindow);
    m_bPassthroughIsActive = false;
    m_bPassthroughWasActive = false;

    // Ensure that input is configured before enabling passthrough
    m_pPassing->connectValueChangeRequest(
            this,
            &EngineDeck::slotPassthroughChangeRequest,
            Qt::DirectConnection);

    m_pPregain = new EnginePregain(getGroup());
    m_pBalance = std::make_unique<ControlPotmeter>(
            ConfigKey(getGroup(), QStringLiteral("balance")), -1.0, 1.0);
    m_pBuffer = new EngineBuffer(getGroup(),
            pConfig,
            this,
            pMixingEngine,
            // Primary decks can play the 4 stereo stems of a track
            primaryDeck ? mixxx::audio::ChannelCount::stem()
                        : mixxx::audio::ChannelCount::stereo());

    if (!primaryDeck) {
        return;
    }
    connect(m_pBuffer, &EngineBuffer::trackLoaded, this, &EngineDeck::slotTrackLoaded);

    m_pStemCount = std::make_unique<ControlObject>(
            ConfigKey(getGroup(), QStringLiteral("stem_count")));
    m_pStemCount->setReadOnly();
    for (int stemIdx = 0; stemIdx < mixxx::kMaxSupportedStems; ++stemIdx) {
        const QString stemGroup = getGroupForStem(getGroup(), stemIdx);
        auto pGain = std::make_unique<ControlPotmeter>(
                ConfigKey(stemGroup, QStringLiteral("volume")), 0.0, 1.0);
        // ControlPotmeter starts at the middle, the stems start at full volume
        pGain->setDefaultValue(1.0);
        pGain->set(1.0);
        m_stemGain.push_back(std::move(pGain));
        auto pMute = std::make_unique<ControlPushButton>(
                ConfigKey(stemGroup, QStringLiteral("mute")));
        pMute->setButtonMode(mixxx::control::ButtonMode::PowerWindow);
        m_stemMute.push_back(std::move(pMute));
        m_stemSolo.push_back(std::make_unique<ControlObject>(
                ConfigKey(stemGroup, QStringLiteral("solo"))));
        m_stemGainOld.push_back(1.0f);
        m_stemFx.push_back(std::make_unique<ControlObject>(
                ConfigKey(stemGroup, QStringLiteral("fx"))));
        m_stemFxState.push_back(std::make_unique<TrackIdjStemFx>());
    }
    m_pStemFxSelect = std::make_unique<ControlObject>(
            ConfigKey(getGroup(), QStringLiteral("stem_fx_select")),
            true,
            false,
            false,
            1.0);
    m_pStemFxSelect->set(1.0);
    m_pStemSeparation = std::make_unique<ControlObject>(
            ConfigKey(getGroup(), QStringLiteral("stem_separation")));
    m_pStemSeparationPct = std::make_unique<ControlObject>(
            ConfigKey(getGroup(), QStringLiteral("stem_separation_pct")));
    auto* pStemStatusTimer = new QTimer(this);
    connect(pStemStatusTimer, &QTimer::timeout, this, [this]() {
        updateStemSeparation();
    });
    pStemStatusTimer->start(2000);
    // Allocated here, never in the audio callback
    m_stemBuffer = mixxx::SampleBuffer(kMaxEngineFrames * mixxx::kMaxEngineChannelInputCount);
    m_stemStereo = mixxx::SampleBuffer(kMaxEngineFrames * mixxx::kEngineChannelOutputCount);
}

void EngineDeck::updateStemSeparation() {
    QString file;
    {
        const QMutexLocker locker(&m_loadedFileMutex);
        file = m_loadedFile;
    }
    int status = 0;
    int pct = 0;
    if (!file.isEmpty() && m_pStemCount->get() <= 0) {
        int progress = 0;
        const QString inProgress =
                mixxx::SoundSourceTrackIdjStems::separationInProgress(&progress);
        if (!mixxx::SoundSourceTrackIdjStems::findStemsDir(file).isEmpty()) {
            status = 3;
        } else if (!inProgress.isEmpty() &&
                QFileInfo(inProgress).absoluteFilePath().compare(
                        QFileInfo(file).absoluteFilePath(), Qt::CaseInsensitive) == 0) {
            status = 2;
            pct = progress;
        } else if (mixxx::SoundSourceTrackIdjStems::isSeparationRequested(file)) {
            status = 1;
        }
    }
    m_pStemSeparation->set(status);
    m_pStemSeparationPct->set(pct);
}

// static
QString EngineDeck::getGroupForStem(QStringView deckGroup, int stemIdx) {
    DEBUG_ASSERT(deckGroup.endsWith(QChar(']')) && stemIdx < mixxx::kMaxSupportedStems);
    return deckGroup.chopped(1) + QStringLiteral("_Stem") + QChar('1' + stemIdx) + QChar(']');
}

// Called from the EngineWorker thread when a track was loaded
void EngineDeck::slotTrackLoaded(TrackPointer pNewTrack, TrackPointer /*pOldTrack*/) {
    // A new track starts with all its stems at full volume
    for (int stemIdx = 0; stemIdx < static_cast<int>(m_stemGain.size()); ++stemIdx) {
        m_stemGain[stemIdx]->set(1.0);
        m_stemMute[stemIdx]->set(0.0);
        m_stemFx[stemIdx]->set(0.0);
        m_stemSolo[stemIdx]->set(0.0);
    }
    m_stemFxReset.store(true);
    {
        const QMutexLocker locker(&m_loadedFileMutex);
        m_loadedFile = pNewTrack ? pNewTrack->getLocation() : QString();
    }
    const int channels = m_pBuffer->getChannelCount();
    const int stemCount = pNewTrack && channels > mixxx::kEngineChannelOutputCount
            ? channels / mixxx::kEngineChannelOutputCount
            : 0;
    m_pStemCount->forceSet(stemCount);
}

void EngineDeck::processStem(CSAMPLE* pOut, const std::size_t bufferSize) {
    const mixxx::audio::ChannelCount chCount = m_pBuffer->getChannelCount();
    const int stemCount = std::min<int>(chCount / mixxx::kEngineChannelOutputCount,
            static_cast<int>(m_stemGain.size()));
    const SINT numFrames = static_cast<SINT>(bufferSize / mixxx::kEngineChannelOutputCount);
    const SINT allChannelsSize = numFrames * chCount;
    VERIFY_OR_DEBUG_ASSERT(allChannelsSize <= m_stemBuffer.size() &&
            static_cast<SINT>(bufferSize) <= m_stemStereo.size()) {
        SampleUtil::clear(pOut, bufferSize);
        return;
    }
    m_pBuffer->process(m_stemBuffer.data(), allChannelsSize);

    SampleUtil::clear(pOut, bufferSize);
    if (m_stemFxReset.exchange(false)) {
        for (const auto& pFx : m_stemFxState) {
            pFx->reset();
        }
    }
    const auto sampleRate = mixxx::audio::SampleRate::fromDouble(m_sampleRate.get());
    const mixxx::Bpm bpm = m_pBuffer->getBpm();
    // Length of one beat in frames, for the ECHO and ROLL times
    const double beatFrames = bpm.isValid() && bpm.value() > 0.0 && sampleRate.isValid()
            ? sampleRate.toDouble() * 60.0 / bpm.value()
            : 0.0;
    bool anySolo = false;
    for (int stemIdx = 0; stemIdx < stemCount; ++stemIdx) {
        anySolo = anySolo || m_stemSolo[stemIdx]->get() > 0.0;
    }
    for (int stemIdx = 0; stemIdx < stemCount; ++stemIdx) {
        const bool silent = m_stemMute[stemIdx]->toBool() ||
                (anySolo && m_stemSolo[stemIdx]->get() <= 0.0);
        const CSAMPLE_GAIN gain = silent
                ? 0.0f
                : static_cast<CSAMPLE_GAIN>(m_stemGain[stemIdx]->get());
        const CSAMPLE_GAIN oldGain = m_stemGainOld[stemIdx];
        // Ramp from the previous gain so moving a stem never clicks
        if (gain != 0.0f || oldGain != 0.0f) {
            SampleUtil::copyOneStereoFromMulti(m_stemStereo.data(),
                    m_stemBuffer.data(),
                    numFrames,
                    chCount,
                    stemIdx * mixxx::kEngineChannelOutputCount);
            const auto fxType = static_cast<TrackIdjStemFx::Type>(std::clamp(
                    static_cast<int>(std::lround(m_stemFx[stemIdx]->get())),
                    0,
                    TrackIdjStemFx::kTypeCount));
            m_stemFxState[stemIdx]->process(
                    m_stemStereo.data(), numFrames, fxType, sampleRate, beatFrames);
            SampleUtil::addWithRampingGain(pOut,
                    m_stemStereo.data(),
                    oldGain,
                    gain,
                    static_cast<SINT>(bufferSize));
        }
        m_stemGainOld[stemIdx] = gain;
    }
}


EngineDeck::~EngineDeck() {
    delete m_pPassing;
    delete m_pBuffer;
    delete m_pPregain;
}


void EngineDeck::process(CSAMPLE* pOut, const std::size_t bufferSize) {
    // Feed the incoming audio through if passthrough is active
    const CSAMPLE* sampleBuffer = m_sampleBuffer; // save pointer on stack
    if (isPassthroughActive() && sampleBuffer) {
        SampleUtil::copy(pOut, sampleBuffer, bufferSize);
        m_bPassthroughWasActive = true;
        m_sampleBuffer = nullptr;
        m_pPregain->setSpeedAndScratching(1, false);
    } else {
        // If passthrough is no longer enabled, zero out the buffer
        if (m_bPassthroughWasActive) {
            SampleUtil::clear(pOut, bufferSize);
            m_bPassthroughWasActive = false;
            return;
        }

        if (m_pBuffer->getChannelCount() > mixxx::kEngineChannelOutputCount) {
            // Stem track: 4 stereo stems mixed with their own volume
            processStem(pOut, bufferSize);
        } else {
            m_pBuffer->process(pOut, bufferSize);
        }
        m_pPregain->setSpeedAndScratching(m_pBuffer->getSpeed(), m_pBuffer->getScratching());
        m_bPassthroughWasActive = false;
    }

    // Apply pregain
    m_pPregain->process(pOut, bufferSize);

    EngineEffectsManager* pEngineEffectsManager = m_pEffectsManager->getEngineEffectsManager();
    if (pEngineEffectsManager != nullptr) {
        pEngineEffectsManager->processPreFaderInPlace(m_group.handle(),
                m_pEffectsManager->getMainHandle(),
                pOut,
                bufferSize,
                mixxx::audio::SampleRate::fromDouble(m_sampleRate.get()));
    }

    // Pan: attenuate the opposite side, ramped over the buffer so moving the
    // knob never clicks
    {
        const double balance = m_pBalance->get();
        const auto left = static_cast<CSAMPLE_GAIN>(std::min(1.0, 1.0 - balance));
        const auto right = static_cast<CSAMPLE_GAIN>(std::min(1.0, 1.0 + balance));
        if (left != 1.0f || right != 1.0f || m_balanceLeftOld != 1.0f ||
                m_balanceRightOld != 1.0f) {
            const std::size_t frames = bufferSize / 2;
            for (std::size_t frame = 0; frame < frames; ++frame) {
                const CSAMPLE_GAIN position =
                        static_cast<CSAMPLE_GAIN>(frame + 1) / static_cast<CSAMPLE_GAIN>(frames);
                pOut[2 * frame] *= m_balanceLeftOld + (left - m_balanceLeftOld) * position;
                pOut[2 * frame + 1] *= m_balanceRightOld + (right - m_balanceRightOld) * position;
            }
        }
        m_balanceLeftOld = left;
        m_balanceRightOld = right;
    }

    // Update VU meter
    m_vuMeter.process(pOut, bufferSize);
}

void EngineDeck::collectFeatures(GroupFeatureState* pGroupFeatures) const {
    m_pBuffer->collectFeatures(pGroupFeatures);
    m_vuMeter.collectFeatures(pGroupFeatures);
    m_pPregain->collectFeatures(pGroupFeatures);
}

void EngineDeck::postProcessLocalBpm() {
    m_pBuffer->postProcessLocalBpm();
}

void EngineDeck::postProcess(const std::size_t bufferSize) {
    m_pBuffer->postProcess(bufferSize);
}

EngineBuffer* EngineDeck::getEngineBuffer() {
    return m_pBuffer;
}

EngineChannel::ActiveState EngineDeck::updateActiveState() {
    bool active = false;
    if (m_bPassthroughWasActive && !m_bPassthroughIsActive) {
        active = true;
    } else {
        active = m_pBuffer->isTrackLoaded() || isPassthroughActive();
    }

    if (active) {
        m_active = true;
        return ActiveState::Active;
    }
    if (m_active) {
        m_vuMeter.reset();
        m_active = false;
        return ActiveState::WasActive;
    }
    return ActiveState::Inactive;
}

void EngineDeck::receiveBuffer(
        const AudioInput& input, const CSAMPLE* pBuffer, unsigned int nFrames) {
    Q_UNUSED(input);
    Q_UNUSED(nFrames);
    // Skip receiving audio input if passthrough is not active
    if (!m_bPassthroughIsActive) {
        m_sampleBuffer = nullptr;
        return;
    } else {
        m_sampleBuffer = pBuffer;
    }
}

void EngineDeck::onInputConfigured(const AudioInput& input) {
    if (input.getType() != AudioPathType::VinylControl) {
        // This is an error!
        qDebug() << "WARNING: EngineDeck connected to AudioInput for a non-vinylcontrol type!";
        return;
    }
    m_pInputConfigured->forceSet(1.0);
    m_sampleBuffer = nullptr;
}

void EngineDeck::onInputUnconfigured(const AudioInput& input) {
    if (input.getType() != AudioPathType::VinylControl) {
        // This is an error!
        qDebug() << "WARNING: EngineDeck connected to AudioInput for a non-vinylcontrol type!";
        return;
    }
    m_pInputConfigured->forceSet(0.0);
    m_sampleBuffer = nullptr;
}

bool EngineDeck::isPassthroughActive() const {
    return (m_bPassthroughIsActive && m_sampleBuffer);
}

void EngineDeck::slotPassthroughToggle(double v) {
    m_bPassthroughIsActive = v > 0;
}

void EngineDeck::slotPassthroughChangeRequest(double v) {
    if (v <= 0 || m_pInputConfigured->get() > 0) {
        m_pPassing->setAndConfirm(v);

        // Pass confirmed value to slotPassthroughToggle. We cannot use the
        // valueChanged signal for this, because the change originates from the
        // same ControlObject instance.
        slotPassthroughToggle(v);
    } else {
        emit noPassthroughInputConfigured();
    }
}


#include "engine/controls/padmodecontrol.h"

#include <algorithm>
#include <cmath>

#include "control/controlobject.h"
#include "control/controlpushbutton.h"
#include "moc_padmodecontrol.cpp"
#include "track/track.h"

namespace {

// Beat loop roll sizes of the 8 pads in Roll mode
constexpr double kRollSizes[PadModeControl::kNumPads] = {
        1.0 / 16, 1.0 / 8, 1.0 / 4, 1.0 / 2, 1.0, 2.0, 4.0, 8.0};

constexpr double kDefaultSlicerSize = 8.0;
constexpr double kDefaultPitchPlayOffset = -3.0;

ConfigKey padKey(const QString& group, const QString& pattern, int pad) {
    return ConfigKey(group, pattern.arg(pad + 1));
}

void setControl(const QString& group, const QString& item, double value) {
    ControlObject* pControl = ControlObject::getControl(
            ConfigKey(group, item), ControlFlag::AllowMissingOrInvalid);
    if (pControl) {
        pControl->set(value);
    }
}

} // anonymous namespace

PadModeControl::PadModeControl(const QString& group, UserSettingsPointer pConfig)
        : EngineControl(group, pConfig),
          m_pPitch(ControlObject::getControl(
                  ConfigKey(group, QStringLiteral("pitch")),
                  ControlFlag::AllowMissingOrInvalid)),
          m_activeSlice(-1) {
    m_slicerDomain.setValue(SlicerDomain{mixxx::audio::kInvalidFramePos,
            mixxx::audio::kInvalidFramePos});

    // Persistent, so every deck keeps its pad mode across restarts
    m_pPadMode = std::make_unique<ControlObject>(
            ConfigKey(group, QStringLiteral("pad_mode")), true, false, true);
    m_pControllerPadMode = std::make_unique<ControlObject>(
            ConfigKey(group, QStringLiteral("controller_pad_mode")), true, false, true);
    // 0 HOT CUE .. 7 KEY SHIFT: a mode saved by another version that does not
    // exist here starts in SAMPLER
    if (m_pControllerPadMode->get() < 0.0 || m_pControllerPadMode->get() > 7.0) {
        m_pControllerPadMode->set(3.0);
    }
    m_pControllerVinylMode = std::make_unique<ControlPushButton>(
            ConfigKey(group, QStringLiteral("controller_vinyl_mode")), false, 1.0);
    m_pControllerVinylMode->setButtonMode(mixxx::control::ButtonMode::Toggle);
    connect(m_pPadMode.get(),
            &ControlObject::valueChanged,
            this,
            [this](double value) {
                const int mode = static_cast<int>(std::lround(value));
                if (mode < 0 || mode >= kNumModes) {
                    m_pPadMode->set(static_cast<double>(Mode::HotCue));
                    return;
                }
                // Leaving the slicer mode stops the slicer, like on Serato.
                if (static_cast<Mode>(mode) != Mode::Slicer && m_pSlicerEnabled->toBool()) {
                    m_pSlicerEnabled->set(0.0);
                    stopSlicer();
                }
            },
            Qt::DirectConnection);

    m_pSlicerEnabled = std::make_unique<ControlPushButton>(
            ConfigKey(group, QStringLiteral("slicer_enabled")));
    m_pSlicerEnabled->setButtonMode(mixxx::control::ButtonMode::Toggle);
    connect(m_pSlicerEnabled.get(),
            &ControlObject::valueChanged,
            this,
            &PadModeControl::slotSlicerEnabled,
            Qt::DirectConnection);

    // Length of the slicer domain in beats. Each of the 8 slices is
    // slicer_size / 8 beats long.
    m_pSlicerSize = std::make_unique<ControlObject>(
            ConfigKey(group, QStringLiteral("slicer_size")), true, false, true, kDefaultSlicerSize);
    connect(m_pSlicerSize.get(),
            &ControlObject::valueChanged,
            this,
            [this](double value) {
                if (value < 1.0 || value > 64.0) {
                    m_pSlicerSize->set(kDefaultSlicerSize);
                    return;
                }
                if (m_pSlicerEnabled->toBool()) {
                    // Restart with the new size at the current domain
                    const SlicerDomain domain = m_slicerDomain.getValue();
                    startSlicer(domain.start.isValid() ? domain.start
                                                       : frameInfo().currentPosition);
                }
            },
            Qt::DirectConnection);

    m_pSlicerLoop = std::make_unique<ControlPushButton>(
            ConfigKey(group, QStringLiteral("slicer_loop")), true, 1.0);
    m_pSlicerLoop->setButtonMode(mixxx::control::ButtonMode::Toggle);

    m_pPitchPlayCue = std::make_unique<ControlObject>(
            ConfigKey(group, QStringLiteral("pitchplay_cue")), true, false, true, 1.0);
    m_pPitchPlayOffset = std::make_unique<ControlObject>(
            ConfigKey(group, QStringLiteral("pitchplay_offset")),
            true,
            false,
            true,
            kDefaultPitchPlayOffset);
    connect(m_pPitchPlayOffset.get(),
            &ControlObject::valueChanged,
            this,
            [this](double) {
                updatePitchIndicators();
            },
            Qt::DirectConnection);
    m_pPitchPlayReset = std::make_unique<ControlPushButton>(
            ConfigKey(group, QStringLiteral("pitchplay_reset")));
    connect(m_pPitchPlayReset.get(),
            &ControlObject::valueChanged,
            this,
            [this](double value) {
                if (value > 0.0 && m_pPitch) {
                    m_pPitch->set(0.0);
                    updatePitchIndicators();
                }
            },
            Qt::DirectConnection);

    for (int pad = 0; pad < kNumPads; ++pad) {
        m_padActivate[pad] = std::make_unique<ControlPushButton>(
                padKey(group, QStringLiteral("pad_%1_activate"), pad));
        connect(m_padActivate[pad].get(),
                &ControlObject::valueChanged,
                this,
                [this, pad](double value) {
                    slotPadActivate(pad, value);
                },
                Qt::DirectConnection);

        m_slicerActivate[pad] = std::make_unique<ControlPushButton>(
                padKey(group, QStringLiteral("slicer_%1_activate"), pad));
        connect(m_slicerActivate[pad].get(),
                &ControlObject::valueChanged,
                this,
                [this, pad](double value) {
                    slotSlicerActivate(pad, value);
                },
                Qt::DirectConnection);
        m_slicerIndicator[pad] = std::make_unique<ControlObject>(
                padKey(group, QStringLiteral("slicer_%1_enabled"), pad));
        m_slicerIndicator[pad]->setReadOnly();

        m_pitchPlayActivate[pad] = std::make_unique<ControlPushButton>(
                padKey(group, QStringLiteral("pitchplay_%1_activate"), pad));
        connect(m_pitchPlayActivate[pad].get(),
                &ControlObject::valueChanged,
                this,
                [this, pad](double value) {
                    slotPitchPlayActivate(pad, value);
                },
                Qt::DirectConnection);
        m_pitchPlayIndicator[pad] = std::make_unique<ControlObject>(
                padKey(group, QStringLiteral("pitchplay_%1_enabled"), pad));
        m_pitchPlayIndicator[pad]->setReadOnly();
    }
    updatePitchIndicators();
}

PadModeControl::~PadModeControl() = default;

void PadModeControl::trackLoaded(TrackPointer pNewTrack) {
    m_pBeats = pNewTrack ? pNewTrack->getBeats() : mixxx::BeatsPointer();
    if (m_pSlicerEnabled->toBool()) {
        m_pSlicerEnabled->set(0.0);
        stopSlicer();
    }
    if (m_pPitch) {
        updatePitchIndicators();
    }
}

void PadModeControl::trackBeatsUpdated(mixxx::BeatsPointer pBeats) {
    m_pBeats = pBeats;
}

void PadModeControl::slotPadActivate(int pad, double value) {
    const auto mode = static_cast<Mode>(std::lround(m_pPadMode->get()));
    switch (mode) {
    case Mode::HotCue:
        setControl(m_group, QStringLiteral("hotcue_%1_activate").arg(pad + 1), value);
        break;
    case Mode::Roll:
        setControl(m_group,
                QStringLiteral("beatlooproll_%1_activate").arg(kRollSizes[pad]),
                value);
        break;
    case Mode::Slicer:
        if (value > 0.0 && !m_pSlicerEnabled->toBool()) {
            m_pSlicerEnabled->set(1.0);
            slotSlicerEnabled(1.0);
        }
        m_slicerActivate[pad]->set(value);
        slotSlicerActivate(pad, value);
        break;
    case Mode::Sampler:
        if (value > 0.0) {
            setControl(QStringLiteral("[Sampler%1]").arg(pad + 1),
                    QStringLiteral("cue_gotoandplay"),
                    1.0);
        }
        break;
    case Mode::PitchPlay:
        m_pitchPlayActivate[pad]->set(value);
        slotPitchPlayActivate(pad, value);
        break;
    }
}

void PadModeControl::slotSlicerEnabled(double value) {
    if (value > 0.0) {
        if (!startSlicer(frameInfo().currentPosition)) {
            // No beat grid: the slicer cannot work
            m_pSlicerEnabled->set(0.0);
        }
    } else {
        stopSlicer();
    }
}

double PadModeControl::sliceBeats() const {
    return m_pSlicerSize->get() / kNumPads;
}

bool PadModeControl::startSlicer(mixxx::audio::FramePos position) {
    const mixxx::BeatsPointer pBeats = m_pBeats;
    if (!pBeats || !position.isValid()) {
        return false;
    }
    mixxx::audio::FramePos start = pBeats->findPrevBeat(position);
    if (!start.isValid()) {
        start = pBeats->findClosestBeat(position);
    }
    if (!start.isValid()) {
        return false;
    }
    const mixxx::audio::FramePos end =
            pBeats->findNBeatsFromPosition(start, m_pSlicerSize->get());
    if (!end.isValid() || end <= start) {
        return false;
    }
    m_slicerDomain.setValue(SlicerDomain{start, end});
    if (m_pSlicerLoop->toBool()) {
        setLoop(start, end, true);
    }
    return true;
}

void PadModeControl::stopSlicer() {
    const SlicerDomain domain = m_slicerDomain.getValue();
    if (domain.start.isValid() && domain.end.isValid() && m_pSlicerLoop->toBool()) {
        // Keep the loop markers but release the loop
        setLoop(domain.start, domain.end, false);
    }
    m_slicerDomain.setValue(SlicerDomain{mixxx::audio::kInvalidFramePos,
            mixxx::audio::kInvalidFramePos});
    updateSliceIndicators(-1);
}

mixxx::audio::FramePos PadModeControl::sliceStart(const SlicerDomain& domain, int slice) const {
    const mixxx::BeatsPointer pBeats = m_pBeats;
    if (!pBeats) {
        return mixxx::audio::kInvalidFramePos;
    }
    return pBeats->findNBeatsFromPosition(domain.start, slice * sliceBeats());
}

int PadModeControl::sliceAtPosition(
        const SlicerDomain& domain, mixxx::audio::FramePos position) const {
    if (!domain.start.isValid() || !domain.end.isValid() || position < domain.start ||
            position >= domain.end) {
        return -1;
    }
    const double fraction = (position - domain.start) / (domain.end - domain.start);
    return std::clamp(static_cast<int>(fraction * kNumPads), 0, kNumPads - 1);
}

void PadModeControl::slotSlicerActivate(int pad, double value) {
    if (value <= 0.0 || !m_pSlicerEnabled->toBool()) {
        return;
    }
    const SlicerDomain domain = m_slicerDomain.getValue();
    const mixxx::audio::FramePos position = frameInfo().currentPosition;
    const mixxx::audio::FramePos target = sliceStart(domain, pad);
    if (!target.isValid()) {
        return;
    }
    // Keep the phase within the slice so the jump stays on beat
    mixxx::audio::FrameDiff_t offset = 0;
    const int currentSlice = sliceAtPosition(domain, position);
    if (currentSlice >= 0) {
        const mixxx::audio::FramePos currentStart = sliceStart(domain, currentSlice);
        const mixxx::audio::FramePos nextStart = sliceStart(domain, currentSlice + 1);
        if (currentStart.isValid() && nextStart.isValid()) {
            offset = std::max(0.0, position - currentStart);
            const mixxx::audio::FramePos targetEnd = sliceStart(domain, pad + 1);
            if (targetEnd.isValid() && offset >= targetEnd - target) {
                offset = 0;
            }
        }
    }
    seekExact(target + offset);
    updateSliceIndicators(pad);
}

void PadModeControl::process(const double rate,
        mixxx::audio::FramePos currentPosition,
        const std::size_t bufferSize) {
    Q_UNUSED(rate);
    Q_UNUSED(bufferSize);
    if (!m_pSlicerEnabled->toBool()) {
        return;
    }
    SlicerDomain domain = m_slicerDomain.getValue();
    if (!domain.start.isValid()) {
        return;
    }
    if (!m_pSlicerLoop->toBool() && currentPosition >= domain.end) {
        // Move the domain along with the playback
        const mixxx::BeatsPointer pBeats = m_pBeats;
        if (pBeats) {
            const mixxx::audio::FramePos newEnd =
                    pBeats->findNBeatsFromPosition(domain.end, m_pSlicerSize->get());
            if (newEnd.isValid() && newEnd > domain.end) {
                domain = SlicerDomain{domain.end, newEnd};
                m_slicerDomain.setValue(domain);
            }
        }
    }
    updateSliceIndicators(sliceAtPosition(domain, currentPosition));
}

void PadModeControl::updateSliceIndicators(int activeSlice) {
    if (activeSlice == m_activeSlice) {
        return;
    }
    m_activeSlice = activeSlice;
    for (int pad = 0; pad < kNumPads; ++pad) {
        m_slicerIndicator[pad]->forceSet(pad == activeSlice ? 1.0 : 0.0);
    }
}

void PadModeControl::slotPitchPlayActivate(int pad, double value) {
    if (value <= 0.0 || !m_pPitch) {
        return;
    }
    const double semitones = std::round(m_pPitchPlayOffset->get()) + pad;
    m_pPitch->set(semitones);
    updatePitchIndicators();
    const int cue = std::max(1, static_cast<int>(std::lround(m_pPitchPlayCue->get())));
    setControl(m_group, QStringLiteral("hotcue_%1_gotoandplay").arg(cue), 1.0);
}

void PadModeControl::updatePitchIndicators() {
    const double pitch = m_pPitch ? m_pPitch->get() : 0.0;
    const double offset = std::round(m_pPitchPlayOffset->get());
    for (int pad = 0; pad < kNumPads; ++pad) {
        m_pitchPlayIndicator[pad]->forceSet(
                std::abs(pitch - (offset + pad)) < 0.01 ? 1.0 : 0.0);
    }
}

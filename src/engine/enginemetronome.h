#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>

#include "control/controlobject.h"
#include "control/controlproxy.h"
#include "engine/effects/groupfeaturestate.h"
#include "util/types.h"

namespace mixxx {

/// The metronome of the PREPARATION screen: a click on every beat line of the
/// grid of deck 1, higher on the 1 of the bars. It is mixed in at the very
/// end (after the level meters and the recording) and it is silent, and costs
/// nothing, while the screen is closed.
class EngineMetronome {
  public:
    EngineMetronome()
            : m_open(ConfigKey(kGroup, QStringLiteral("open"))),
              m_enabled(ConfigKey(kGroup, QStringLiteral("metronome")), true, false, true, 1.0),
              m_volume(ConfigKey(kGroup, QStringLiteral("metronome_volume")), true, false, true, 0.65),
              m_tone(ConfigKey(kGroup, QStringLiteral("metronome_tone")), true, false, true, 0.0),
              m_clicks(ConfigKey(kGroup, QStringLiteral("metronome_clicks"))) {
    }

    bool isOpen() const {
        return m_open.get() > 0;
    }

    /// `features` of deck 1 for this buffer; null while it does not run
    void process(const GroupFeatureState* pFeatures,
            bool playing,
            int beatOfBar,
            CSAMPLE* pMain,
            CSAMPLE* pHead,
            std::size_t samples,
            double sampleRate) {
        if (m_open.get() <= 0 || m_enabled.get() <= 0 || sampleRate <= 0) {
            m_age = -1.0;
            m_sinceClick = 1e9;
            return;
        }
        const auto frames = static_cast<int>(samples / 2);
        // The volume moves without steps
        const double level = std::clamp(m_volume.get(), 0.0, 1.0);
        const double target = level * level * 0.9;
        const int start = playing && pFeatures ? clickStart(*pFeatures, frames, sampleRate) : -1;
        for (int i = 0; i < frames; ++i) {
            if (i == start) {
                m_age = 0.0;
                m_first = beatOfBar == 1;
                m_sound = std::clamp(static_cast<int>(std::lround(m_tone.get())), 0, 2);
                m_sinceClick = 0.0;
                m_clicks.forceSet(m_clicks.get() + 1.0);
            }
            m_sinceClick += 1.0;
            m_gain += (target - m_gain) * 0.002;
            if (m_age < 0.0) {
                continue;
            }
            const double seconds = m_age / sampleRate;
            m_age += 1.0;
            if (seconds > 0.09) {
                m_age = -1.0;
                continue;
            }
            const auto value = static_cast<CSAMPLE>(m_gain * sound(seconds));
            if (pMain) {
                pMain[2 * i] += value;
                pMain[2 * i + 1] += value;
            }
            if (pHead) {
                pHead[2 * i] += value;
                pHead[2 * i + 1] += value;
            }
        }
    }

  private:
    inline static const QString kGroup = QStringLiteral("[Preparation]");

    /// The frame of this buffer where the beat line is, -1: not in this one
    int clickStart(const GroupFeatureState& features, int frames, double sampleRate) const {
        if (!features.beat_length.has_value() || !features.beat_fraction_buffer_end.has_value()) {
            return -1;
        }
        const double rate = features.beat_length->scratch_rate;
        if (rate <= 0.0) {
            return -1; // stopped or backwards
        }
        const double beat = features.beat_length->seconds * sampleRate / rate;
        const double toEnd = beat * *features.beat_fraction_buffer_end;
        // The end of this buffer is the start of the next one: one click only
        if (toEnd <= 0.0 || toEnd > frames || m_sinceClick < 0.35 * beat) {
            return -1;
        }
        return std::clamp(frames - static_cast<int>(std::lround(toEnd)), 0, frames - 1);
    }

    double sound(double seconds) const {
        constexpr double kTurn = 2.0 * 3.14159265358979323846;
        const double attack = std::min(1.0, seconds / 0.0004);
        switch (m_sound) {
        case 1: { // WOOD
            const double pitch = m_first ? 1320.0 : 880.0;
            return attack *
                    (0.75 * std::sin(kTurn * pitch * seconds) +
                            0.35 * std::sin(kTurn * pitch * 2.71 * seconds)) *
                    std::exp(-seconds * 95.0);
        }
        case 2: { // BEEP
            const double release = std::clamp((0.055 - seconds) / 0.01, 0.0, 1.0);
            return 0.6 * attack * release * std::sin(kTurn * (m_first ? 1760.0 : 880.0) * seconds);
        }
        default: // CLICK
            return attack * std::sin(kTurn * (m_first ? 2600.0 : 1700.0) * seconds) *
                    std::exp(-seconds * 130.0);
        }
    }

    ControlObject m_open;
    ControlObject m_enabled;
    ControlObject m_volume;
    ControlObject m_tone;
    /// Clicks played, to check it
    ControlObject m_clicks;
    double m_gain = 0.0;
    double m_age = -1.0;
    double m_sinceClick = 1e9;
    bool m_first = false;
    int m_sound = 0;
};

} // namespace mixxx

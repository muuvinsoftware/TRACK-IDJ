#pragma once

#include <QString>
#include <QStringList>

#include "preferences/configobject.h"
#include "preferences/usersettings.h"

namespace mixxx {

/// Pad FX: eight effects the DJ chooses for the pads of a controller (Pad FX
/// mode). Each pad keeps the id of its effect in [PadFx],padN.
constexpr int kPadEffectCount = 8;

inline ConfigKey padEffectConfigKey(int pad) {
    return ConfigKey(QStringLiteral("[PadFx]"), QStringLiteral("pad%1").arg(pad));
}

/// The DJ Pro effects (the Traktor set) in the order of the effect lists
inline QStringList djProEffectIds() {
    static const char* const kIds[] = {
            "delay",
            "delay_t3",
            "tape_delay",
            "ramp_delay",
            "reverb",
            "reverb_t3",
            "iceverb",
            "flanger",
            "flanger_pulse",
            "flanger_flux",
            "phaser",
            "phaser_pulse",
            "phaser_flux",
            "gater",
            "beatmasher2",
            "reverse_grain",
            "turntable_fx",
            "beatslicer",
            "auto_bouncer",
            "bouncer",
            "stretch",
            "filter",
            "filter_lfo",
            "filter_pulse",
            "filter92_lfo",
            "filter92_pulse",
            "formant_filter",
            "peak_filter",
            "ring_modulator",
            "digital_lofi",
            "mulholland_drive",
            "transpose",
            "noise",
            "time_gater",
            "ping_pong",
            "spiral",
            "helix",
            "shimmer",
            "vinyl_brake",
    };
    QStringList ids;
    for (const char* pId : kIds) {
        ids.append(QStringLiteral("org.mixxx.djpro.") + QLatin1String(pId));
    }
    return ids;
}

/// The DJ Pro effect (the Traktor set) that takes the place of a stock
/// effect of Mixxx: the stock effects left the effect lists, so pads and
/// effect units that still name one load its DJ Pro counterpart. Other ids
/// come back unchanged.
inline QString djProEffectId(const QString& effectId) {
    static const char* const kReplacements[][2] = {
            {"org.mixxx.effects.echo", "tape_delay"},
            {"org.mixxx.effects.delay", "delay"},
            {"org.mixxx.effects.reverb", "reverb"},
            {"org.mixxx.effects.filter", "filter"},
            {"org.mixxx.effects.moogladder4filter", "filter"},
            {"org.mixxx.effects.flanger", "flanger"},
            {"org.mixxx.effects.phaser", "phaser"},
            {"org.mixxx.effects.bitcrusher", "digital_lofi"},
            {"org.mixxx.effects.gater", "gater"},
            {"org.mixxx.effects.tremolo", "time_gater"},
            {"org.mixxx.effects.stutter", "beatmasher2"},
            {"org.mixxx.effects.beatmasher", "beatmasher2"},
            {"org.mixxx.effects.glitch", "beatslicer"},
            {"org.mixxx.effects.distortion", "mulholland_drive"},
            {"org.mixxx.effects.whitenoise", "noise"},
            {"org.mixxx.effects.pitchshift", "transpose"},
    };
    for (const auto& replacement : kReplacements) {
        if (effectId == QLatin1String(replacement[0])) {
            return QStringLiteral("org.mixxx.djpro.") + QLatin1String(replacement[1]);
        }
    }
    return effectId;
}

/// The effect of a pad until the DJ chooses another one
inline QString defaultPadEffectId(int pad) {
    static const char* const kDefaults[kPadEffectCount] = {
            "delay",
            "reverb",
            "ping_pong",
            "flanger",
            "shimmer",
            "vinyl_brake",
            "gater",
            "beatmasher2",
    };
    if (pad < 1 || pad > kPadEffectCount) {
        return QString();
    }
    return QStringLiteral("org.mixxx.djpro.") + QLatin1String(kDefaults[pad - 1]);
}

/// The effects of the eight pads, never the same effect on two pads: a pad
/// whose effect is already on an earlier pad takes its default effect, or
/// else the first DJ Pro effect no pad has
inline QStringList padEffectIds(const UserSettings* pConfig) {
    QStringList ids;
    for (int pad = 1; pad <= kPadEffectCount; ++pad) {
        QString id = pConfig ? pConfig->getValueString(padEffectConfigKey(pad)) : QString();
        id = id.isEmpty() ? defaultPadEffectId(pad) : djProEffectId(id);
        if (ids.contains(id)) {
            id = defaultPadEffectId(pad);
        }
        if (ids.contains(id)) {
            for (const QString& candidate : djProEffectIds()) {
                if (!ids.contains(candidate)) {
                    id = candidate;
                    break;
                }
            }
        }
        ids.append(id);
    }
    return ids;
}

} // namespace mixxx

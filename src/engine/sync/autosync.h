#pragma once

#include <QString>
#include <QtDebug>
#include <cmath>

#include "control/controlobject.h"

namespace mixxx {
namespace autosync {

/// Up to 8 % apart, two tracks simply play at the same tempo
constexpr double kSyncMaxChange = 0.08;
/// Tempo change from which sync turns keylock on by itself, so the track
/// keeps its key however far its tempo goes (90 -> 127 BPM). Any tempo
/// change counts, even a small one: in every sync mode the track keeps its
/// original key and timbre, only its speed follows the other deck
constexpr double kAutoKeylockChange = 0.0;

/// Deck control set to 1 when the app (sync on load, Auto DJ) turns sync on
/// by itself: that sync never turns keylock on; the SYNC of the user does
inline constexpr const char* kSyncByAppKey = "sync_by_app";

/// Factor sync applies to the other deck's tempo to follow it (beats of
/// this track per beat of the other). Every track fits every other one, of
/// any style: keylock keeps its key and the factor is the one that changes
/// the speed of the track the least:
/// - 1 when both tempos are within 8 % (normal sync, like Traktor), or
///   when it is still the most natural fit (115 against 128);
/// - 0.5 or 2 (64 against 128, 87 against 174);
/// - 2/3, 3/2 (3 beats against 2: 90 against 128 plays at 85.3), 3/4 or 4/3.
/// A faster track is heard sooner than a slower one, and beats that all fall
/// together sound better than 3 against 4: both count in the choice.
inline double followFactor(double ownBpm, double leaderBpm) {
    if (ownBpm <= 0 || leaderBpm <= 0 ||
            std::abs(std::log(leaderBpm / ownBpm)) <= std::log1p(kSyncMaxChange)) {
        return 1.0;
    }
    constexpr double kFasterCost = 1.5;
    struct Ratio {
        double factor;
        double cost;
    };
    constexpr Ratio kRatios[] = {{1.0, 0.0},
            {0.5, 0.02},
            {2.0, 0.02},
            {2.0 / 3.0, 0.06},
            {1.5, 0.06},
            {3.0 / 4.0, 0.10},
            {4.0 / 3.0, 0.10}};
    double best = 1.0;
    double bestCost = 1e9;
    for (const Ratio& ratio : kRatios) {
        const double change = std::log(leaderBpm * ratio.factor / ownBpm);
        const double cost = (change > 0 ? change * kFasterCost : -change) + ratio.cost;
        if (cost < bestCost) {
            bestCost = cost;
            best = ratio.factor;
        }
    }
    return best;
}

/// Name of a follow factor for the logs
inline QString followFactorName(double factor) {
    if (factor == 0.0) {
        return QStringLiteral("andamento original (entra na batida)");
    }
    if (factor == 1.0) {
        return QStringLiteral("1:1");
    }
    if (factor == 0.5) {
        return QStringLiteral("metade (1:2)");
    }
    if (factor == 2.0) {
        return QStringLiteral("dobro (2:1)");
    }
    if (std::abs(factor - 2.0 / 3.0) < 1e-9) {
        return QStringLiteral("2:3");
    }
    if (std::abs(factor - 1.5) < 1e-9) {
        return QStringLiteral("3:2");
    }
    if (std::abs(factor - 3.0 / 4.0) < 1e-9) {
        return QStringLiteral("3:4");
    }
    if (std::abs(factor - 4.0 / 3.0) < 1e-9) {
        return QStringLiteral("4:3");
    }
    return QString::number(factor);
}

/// Tempo change of a track with its own tempo ownBpm to follow leaderBpm
/// (-0.05 = 5 % slower; 0 when it keeps its own tempo)
inline double tempoChangeToFollow(double leaderBpm, double ownBpm) {
    if (leaderBpm <= 0 || ownBpm <= 0) {
        return 0;
    }
    const double factor = followFactor(ownBpm, leaderBpm);
    if (factor == 0.0) {
        return 0;
    }
    return leaderBpm * factor / ownBpm - 1.0;
}
/// Turns keylock on when the tempo change is big, so the track keeps its key
inline void keepKeyFor(const QString& group, double change, const char* reason) {
    if (std::abs(change) <= kAutoKeylockChange) {
        return;
    }
    const ConfigKey keylock(group, QStringLiteral("keylock"));
    if (ControlObject::get(keylock) == 0.0) {
        ControlObject::set(keylock, 1.0);
        qInfo() << reason << group << "keylock ligado: tom original mantido com"
                << QString::number(change * 100, 'f', 1) << "% de tempo";
    }
}

/// Puts the deck in sync with the leader deck playing, which keeps its tempo
/// (it is put in sync first), whatever the difference of BPM, with keylock on
/// when the change is big. False when either has no tempo.
inline bool syncDeckTo(const QString& group, const QString& leader, const char* reason) {
    // Tempos of the flexible beat grids where the decks are (sync follows
    // the local tempo of the grids too): the leader as it plays, this track
    // at its own tempo
    const double leaderBpm = ControlObject::get(ConfigKey(leader, QStringLiteral("bpm")));
    double ownBpm = ControlObject::get(ConfigKey(group, QStringLiteral("local_bpm")));
    if (ownBpm <= 0) {
        ownBpm = ControlObject::get(ConfigKey(group, QStringLiteral("file_bpm")));
    }
    if (leaderBpm <= 0 || ownBpm <= 0) {
        return false;
    }
    const double change = tempoChangeToFollow(leaderBpm, ownBpm);
    const ConfigKey ownSync(group, QStringLiteral("sync_enabled"));
    // Keylock on whenever sync changes the tempo, also for the sync the app
    // turns on (on load, Auto DJ). Key first, so the track never plays a
    // moment with its key shifted
    keepKeyFor(group, change, reason);
    const ConfigKey leaderSync(leader, QStringLiteral("sync_enabled"));
    if (ControlObject::get(leaderSync) == 0.0) {
        ControlObject::set(ConfigKey(leader, QString::fromLatin1(kSyncByAppKey)), 1.0);
        ControlObject::set(leaderSync, 1.0);
    }
    if (ControlObject::get(ownSync) == 0.0) {
        ControlObject::set(ConfigKey(group, QString::fromLatin1(kSyncByAppKey)), 1.0);
        ControlObject::set(ownSync, 1.0);
    }
    qInfo() << reason << group << "sincronizado com" << leader << "("
            << QString::number(ownBpm, 'f', 2) << "->"
            << QString::number(ownBpm * (1.0 + change), 'f', 2) << "BPM,"
            << QString::number(change * 100, 'f', 1) << "%, proporcao"
            << followFactorName(followFactor(ownBpm, leaderBpm)) << ")";
    return true;
}

} // namespace autosync
} // namespace mixxx

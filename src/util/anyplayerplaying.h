#pragma once

#include <QString>
#include <algorithm>

#include "control/controlobject.h"

namespace mixxx {

/// A deck (or sampler) is playing. The heavy background work of the library
/// (analysis, MP3 conversion, the search for duplicates) waits for a pause,
/// so nothing competes with the set. Safe to call from any thread.
inline bool anyPlayerPlaying() {
    const int decks = static_cast<int>(ControlObject::get(ConfigKey(
            QStringLiteral("[App]"), QStringLiteral("num_decks"))));
    for (int i = 1; i <= std::max(decks, 2); ++i) {
        if (ControlObject::get(ConfigKey(QStringLiteral("[Channel%1]").arg(i),
                    QStringLiteral("play"))) > 0) {
            return true;
        }
    }
    const int samplers = static_cast<int>(ControlObject::get(ConfigKey(
            QStringLiteral("[App]"), QStringLiteral("num_samplers"))));
    for (int i = 1; i <= samplers; ++i) {
        if (ControlObject::get(ConfigKey(QStringLiteral("[Sampler%1]").arg(i),
                    QStringLiteral("play"))) > 0) {
            return true;
        }
    }
    return false;
}

} // namespace mixxx

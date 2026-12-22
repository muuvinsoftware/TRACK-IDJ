#pragma once

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QString>
#include <QTextStream>

#include "preferences/usersettings.h"

namespace mixxx {
namespace gridconfidence {

/// Maps of a track measured by the beat analysis on the audio, bar by bar,
/// without changing the grid, shown on the waveforms of the deck:
/// - kGrid: how sure the grid is, one line per bar "<start as a fraction of
///   the track> <beats with a kick on the line, 0 to 4>"
inline const QString kGrid = QStringLiteral("grid_confidence");

inline QString filePath(const UserSettingsPointer& pConfig,
        const QString& kind,
        const QString& trackId) {
    if (!pConfig || trackId.isEmpty()) {
        return {};
    }
    return QDir(pConfig->getSettingsPath())
            .filePath(QStringLiteral("analysis/%1/%2.txt").arg(kind, trackId));
}

inline bool exists(const UserSettingsPointer& pConfig,
        const QString& kind,
        const QString& trackId) {
    const QString path = filePath(pConfig, kind, trackId);
    return !path.isEmpty() && QFile::exists(path);
}

inline QString read(const UserSettingsPointer& pConfig,
        const QString& kind,
        const QString& trackId) {
    QFile file(filePath(pConfig, kind, trackId));
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        return {};
    }
    return QString::fromUtf8(file.readAll());
}

inline bool write(const UserSettingsPointer& pConfig,
        const QString& kind,
        const QString& trackId,
        const QString& contents) {
    const QString path = filePath(pConfig, kind, trackId);
    if (path.isEmpty()) {
        return false;
    }
    QDir().mkpath(QFileInfo(path).absolutePath());
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
        return false;
    }
    file.write(contents.toUtf8());
    return true;
}

} // namespace gridconfidence
} // namespace mixxx

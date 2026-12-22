#pragma once

#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QtDebug>

// Backup of the library and the settings, like Serato, rekordbox and
// Traktor do: the database (beat grids, cues, loops, playlists, crates,
// history, ratings), the preferences, the sound setup, the effects and the
// controller mappings. The waveforms are left out: the app draws them again.
namespace mixxx::settingsbackup {

inline QStringList backupFiles() {
    return {QStringLiteral("mixxxdb.sqlite"),
            QStringLiteral("mixxx.cfg"),
            QStringLiteral("soundconfig.xml"),
            QStringLiteral("effects.xml"),
            QStringLiteral("samplers.xml")};
}

inline QStringList backupFolders() {
    return {QStringLiteral("controllers"), QStringLiteral("effects")};
}

// The file that asks the next start of the app to restore a backup (the
// database cannot be replaced while the app uses it)
inline QString pendingRestoreFile(const QString& settingsPath) {
    return QDir(settingsPath).filePath(QStringLiteral("restaurar-backup.txt"));
}

// In the music folder, like the _Serato_ folder of Serato
inline QString backupRoot() {
    return QDir(QStandardPaths::writableLocation(QStandardPaths::MusicLocation))
            .filePath(QStringLiteral("TRACK IDJ/Backup"));
}

inline bool isBackupFolder(const QString& folder) {
    return QFileInfo::exists(QDir(folder).filePath(QStringLiteral("mixxxdb.sqlite")));
}

inline bool copyFolder(const QString& from, const QString& to) {
    const QDir source(from);
    if (!source.exists()) {
        return true;
    }
    if (!QDir().mkpath(to)) {
        return false;
    }
    bool ok = true;
    const QFileInfoList entries = source.entryInfoList(
            QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot | QDir::Hidden);
    for (const QFileInfo& entry : entries) {
        const QString target = QDir(to).filePath(entry.fileName());
        if (entry.isDir()) {
            ok = copyFolder(entry.absoluteFilePath(), target) && ok;
        } else {
            QFile::remove(target);
            ok = QFile::copy(entry.absoluteFilePath(), target) && ok;
        }
    }
    return ok;
}

// Copies the settings files and folders of `from` into `to`; the database
// is copied only when `withDatabase` (a running app makes its own copy)
inline bool copySettings(const QString& from, const QString& to, bool withDatabase) {
    if (!QDir().mkpath(to)) {
        return false;
    }
    bool ok = true;
    for (const QString& name : backupFiles()) {
        if (!withDatabase && name == QStringLiteral("mixxxdb.sqlite")) {
            continue;
        }
        const QString source = QDir(from).filePath(name);
        if (!QFileInfo::exists(source)) {
            continue;
        }
        const QString target = QDir(to).filePath(name);
        QFile::remove(target);
        ok = QFile::copy(source, target) && ok;
    }
    for (const QString& name : backupFolders()) {
        ok = copyFolder(QDir(from).filePath(name), QDir(to).filePath(name)) && ok;
    }
    return ok;
}

// At the start of the app, before the settings and the database are read:
// applies a restore asked for in the previous session. The current files
// are saved first in "Antes do restauro ..." next to the backups.
inline void applyPendingRestore(const QString& settingsPath) {
    QFile marker(pendingRestoreFile(settingsPath));
    if (!marker.exists()) {
        return;
    }
    QString backupFolder;
    if (marker.open(QIODevice::ReadOnly)) {
        backupFolder = QString::fromUtf8(marker.readAll()).trimmed();
        marker.close();
    }
    marker.remove();
    if (!isBackupFolder(backupFolder)) {
        qWarning() << "Restaurar backup: pasta de backup invalida" << backupFolder;
        return;
    }
    const QString safety = QDir(backupRoot()).filePath(
            QStringLiteral("Antes do restauro %1")
                    .arg(QDateTime::currentDateTime().toString(
                            QStringLiteral("yyyy-MM-dd HH-mm-ss"))));
    copySettings(settingsPath, safety, true);
    // The journal files of the old database must not be applied to the
    // restored one
    QFile::remove(QDir(settingsPath).filePath(QStringLiteral("mixxxdb.sqlite-wal")));
    QFile::remove(QDir(settingsPath).filePath(QStringLiteral("mixxxdb.sqlite-shm")));
    QFile::remove(QDir(settingsPath).filePath(QStringLiteral("mixxxdb.sqlite-journal")));
    const bool ok = copySettings(backupFolder, settingsPath, true);
    qInfo().noquote() << QStringLiteral(
            "Restaurar backup: %1 de %2 (copia anterior em %3)")
                                 .arg(ok ? QStringLiteral("restaurado")
                                         : QStringLiteral("restaurado com falhas"),
                                         QDir::toNativeSeparators(backupFolder),
                                         QDir::toNativeSeparators(safety));
}

} // namespace mixxx::settingsbackup

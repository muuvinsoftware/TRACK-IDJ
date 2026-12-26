#include "qml/qmllibraryproxy.h"

#include <QAbstractItemModel>
#include <QCryptographicHash>
#include <QDateTime>
#include <QDesktopServices>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDirIterator>
#include <QEventLoop>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QFutureWatcher>
#include <QHash>
#include <QHeaderView>
#include <QLabel>
#include <QMessageBox>
#include <QPointer>
#include <QProgressDialog>
#include <QPushButton>
#include <QLocale>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QScopeGuard>
#include <QSet>
#include <QSqlDatabase>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QStringList>
#include <QTimeZone>
#include <QThread>
#include <QTimer>
#include <QTreeWidget>
#include <QUrl>
#include <QVBoxLayout>
#include <QtConcurrentRun>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <numeric>
#include <optional>
#include <vector>

#include "control/controlobject.h"
#include "library/dao/analysisdao.h"
#include "library/dao/playlistdao.h"
#include "library/library.h"
#include "library/library_prefs.h"
#include "library/librarytablemodel.h"
#include "library/mp3conversion.h"
#include "library/trackcollection.h"
#include "library/trackcollectionmanager.h"
#include "library/trackmodel.h"
#include "mixer/playerinfo.h"
#ifdef __ENGINEPRIME__
#include "library/export/libraryexporter.h"
#endif
#include "moc_qmllibraryproxy.cpp"
#include "preferences/colorpalettesettings.h"
#include "qml/qmlconfigproxy.h"
#include "qml/qmllibrarytracklistmodel.h"
#include "qmltrackproxy.h"
#include "sources/soundsourceproxy.h"
#include "track/cue.h"
#include "track/track.h"
#include "util/anyplayerplaying.h"
#include "util/assert.h"
#include "util/cmdlineargs.h"
#include "util/color/predefinedcolorpalettes.h"
#include "util/db/dbconnectionpooled.h"
#include "util/settingsbackup.h"

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace mixxx {
namespace qml {

namespace {
const ConfigKey kHotcueDefaultColorIndexConfigKey("[Controls]", "HotcueDefaultColorIndex");
const ConfigKey kLoopDefaultColorIndexConfigKey("[Controls]", "LoopDefaultColorIndex");
const ConfigKey kJumpDefaultColorIndexConfigKey("[Controls]", "jump_default_color_index");

constexpr mixxx::audio::FrameDiff_t kMinimumAudibleLoopSizeFrames = 150;

CuePointer findDeckHotcue(QmlTrackProxy* track, int hotcueNumber) {
    if (!track || !track->internal() || hotcueNumber <= 0) {
        return {};
    }
    return track->internal()->findHotcueByIndex(hotcueNumber - 1);
}

int defaultColorIndexForType(UserSettingsPointer pConfig, mixxx::CueType cueType) {
    switch (cueType) {
    case mixxx::CueType::Loop:
        return pConfig->getValue(kLoopDefaultColorIndexConfigKey, -1);
    case mixxx::CueType::Jump:
        return pConfig->getValue(kJumpDefaultColorIndexConfigKey, -1);
    default:
        return pConfig->getValue(kHotcueDefaultColorIndexConfigKey, -1);
    }
}

mixxx::RgbColor defaultColorForType(
        UserSettingsPointer pConfig,
        const ColorPalette& palette,
        mixxx::CueType cueType) {
    const int colorIndex = defaultColorIndexForType(pConfig, cueType);
    return (colorIndex < 0 || colorIndex >= palette.size())
            ? palette.defaultColor()
            : palette.at(colorIndex);
}

void updateCueTypeAndColorIfDefault(
        UserSettingsPointer pConfig,
        const CuePointer& pCue,
        mixxx::CueType newType) {
    VERIFY_OR_DEBUG_ASSERT(pConfig && pCue) {
        return;
    }

    ColorPaletteSettings colorPaletteSettings(pConfig);
    const ColorPalette palette = colorPaletteSettings.getHotcueColorPalette();
    const mixxx::RgbColor oldDefaultColor =
            defaultColorForType(pConfig, palette, pCue->getType());
    const bool cueUsesOldDefaultColor = pCue->getColor() == oldDefaultColor;

    pCue->setType(newType);
    if (cueUsesOldDefaultColor) {
        pCue->setColor(defaultColorForType(pConfig, palette, newType));
    }
}

mixxx::audio::FramePos getCurrentPlayPositionWithQuantize(
        const TrackPointer& pTrack,
        const QString& group) {
    VERIFY_OR_DEBUG_ASSERT(pTrack) {
        return mixxx::audio::kInvalidFramePos;
    }

    const double trackSamples = ControlObject::get(
            ConfigKey(group, QStringLiteral("track_samples")));
    auto position = mixxx::audio::FramePos::fromEngineSamplePos(
            ControlObject::get(ConfigKey(group, QStringLiteral("playposition"))) *
            trackSamples);
    const mixxx::BeatsPointer pBeats = pTrack->getBeats();
    if (ControlObject::get(ConfigKey(group, QStringLiteral("quantize"))) > 0 && pBeats) {
        mixxx::audio::FramePos nextBeatPosition;
        mixxx::audio::FramePos prevBeatPosition;
        pBeats->findPrevNextBeats(position, &prevBeatPosition, &nextBeatPosition, false);
        return (nextBeatPosition - position > position - prevBeatPosition)
                ? prevBeatPosition
                : nextBeatPosition;
    }
    return position;
}
} // namespace

QmlLibraryScannerProxy::QmlLibraryScannerProxy(LibraryScanner* libraryScanner,
        TrackCollectionManager* trackCollectionManager,
        QObject* parent)
        : QObject(parent),
          m_pLibraryScanner(libraryScanner),
          m_running(trackCollectionManager->isLibraryScanActive()),
          m_cancelling(false) {
    connect(libraryScanner,
            &LibraryScanner::progressLoading,
            this,
            &QmlLibraryScannerProxy::progress);
    connect(libraryScanner,
            &LibraryScanner::scanStarted,
            this,
            &QmlLibraryScannerProxy::started);
    connect(libraryScanner,
            &LibraryScanner::scanFinished,
            this,
            &QmlLibraryScannerProxy::finished);
    connect(this,
            &QmlLibraryScannerProxy::requestCancel,
            libraryScanner,
            &LibraryScanner::slotCancel);

    // Properties
    connect(libraryScanner,
            &LibraryScanner::scanStarted,
            this,
            [this]() {
                m_cancelling = false;
                m_running = true;
                emit stateChanged();
            });
    connect(libraryScanner,
            &LibraryScanner::scanFinished,
            this,
            [this]() {
                m_cancelling = false;
                m_running = false;
                emit stateChanged();
            });
}

QmlLibraryProxy::QmlLibraryProxy(QObject* parent)
        : QObject(parent),
          m_pModelProperty(new QmlLibraryTrackListModel(
                  QList<QmlLibraryTrackListColumn*>{}, s_pLibrary->trackTableModel(), this)),
          m_pScanner(new QmlLibraryScannerProxy(
                  s_pLibrary->trackCollectionManager()->scanner(),
                  s_pLibrary->trackCollectionManager(),
                  this)),
          m_pTrackCollectionManager(s_pLibrary->trackCollectionManager()) {
    connect(m_pScanner,
            &QmlLibraryScannerProxy::stateChanged,
            this,
            &QmlLibraryProxy::libraryScanActiveChanged);
    // Summary of the list shown now: counted a moment after each change, so
    // a search typed letter by letter is counted once
    m_viewSummaryTimer.setSingleShot(true);
    m_viewSummaryTimer.setInterval(250);
    connect(&m_viewSummaryTimer, &QTimer::timeout, this, &QmlLibraryProxy::updateViewSummary);
    connect(s_pLibrary.get(),
            &Library::showTrackModel,
            this,
            [this](QAbstractItemModel* pModel) {
                setViewModel(pModel);
            });
    setViewModel(s_pLibrary->shownTrackModel());
    TrackCollectionManager* pTrackCollectionManager =
            s_pLibrary->trackCollectionManager();
    VERIFY_OR_DEBUG_ASSERT(pTrackCollectionManager) {
        return;
    }
    connect(pTrackCollectionManager,
            &TrackCollectionManager::libraryScanSummary,
            this,
            [this](const LibraryScanResultSummary&) {
                deliverPendingLibraryScanSummary();
            });
    deliverPendingLibraryScanSummary();
#ifdef __ENGINEPRIME__
    m_pLibraryExporter = s_pLibrary->makeLibraryExporter(nullptr);
    connect(s_pLibrary.get(),
            &Library::exportLibrary,
            m_pLibraryExporter.get(),
            &mixxx::LibraryExporter::slotRequestExport);
    connect(s_pLibrary.get(),
            &Library::exportCrate,
            m_pLibraryExporter.get(),
            &mixxx::LibraryExporter::slotRequestExportWithInitialCrate);
    connect(s_pLibrary.get(),
            &Library::exportPlaylist,
            m_pLibraryExporter.get(),
            &mixxx::LibraryExporter::slotRequestExportWithInitialPlaylist);
#endif
}

void QmlLibraryProxy::setViewModel(QAbstractItemModel* pModel) {
    if (m_pViewModel) {
        m_pViewModel->disconnect(this);
    }
    m_pViewModel = pModel;
    if (pModel) {
        const auto changed = [this]() {
            m_viewSummaryTimer.start();
        };
        connect(pModel, &QAbstractItemModel::modelReset, this, changed);
        connect(pModel, &QAbstractItemModel::rowsInserted, this, changed);
        connect(pModel, &QAbstractItemModel::rowsRemoved, this, changed);
        connect(pModel, &QAbstractItemModel::layoutChanged, this, changed);
    }
    m_viewSummaryTimer.start();
}

void QmlLibraryProxy::updateViewSummary() {
    int count = 0;
    double seconds = 0;
    const TrackModel* pTrackModel = dynamic_cast<TrackModel*>(m_pViewModel.data());
    if (m_pViewModel && pTrackModel && m_pTrackCollectionManager) {
        count = m_pViewModel->rowCount();
        // The length of the tracks from the library table: the list may
        // show it in a column or not
        QStringList ids;
        ids.reserve(count);
        for (int row = 0; row < count; ++row) {
            const QModelIndex index = m_pViewModel->index(row, 0);
            // The folders of the computer: asking for the id would open each
            // file here, freeze the window meanwhile and add all of them to
            // the library
            const double listed = pTrackModel->getListedDuration(index);
            if (listed >= 0) {
                seconds += listed;
                continue;
            }
            const TrackId trackId = pTrackModel->getTrackId(index);
            if (trackId.isValid()) {
                ids.append(trackId.toString());
            }
        }
        if (!ids.isEmpty()) {
            QSqlQuery query(m_pTrackCollectionManager->internalCollection()->database());
            if (query.exec(QStringLiteral("SELECT SUM(duration) FROM library WHERE id IN (%1)")
                                   .arg(ids.join(QChar(',')))) &&
                    query.next()) {
                seconds += query.value(0).toDouble();
            }
        }
    }
    if (count != m_viewTrackCount || seconds != m_viewSeconds) {
        m_viewTrackCount = count;
        m_viewSeconds = seconds;
        emit viewSummaryChanged();
    }
}

QmlLibraryProxy::~QmlLibraryProxy() = default;

void QmlLibraryProxy::refreshWaveformCacheDiskUsage() {
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary && QmlConfigProxy::get()) {
        return;
    }

    AnalysisDao analysisDao(QmlConfigProxy::get());
    const QSqlDatabase dbConnection =
            mixxx::DbConnectionPooled(s_pLibrary->dbConnectionPool());
    const size_t byteCount =
            analysisDao.getDiskUsageInBytes(
                    dbConnection, AnalysisDao::TYPE_WAVEFORM) +
            analysisDao.getDiskUsageInBytes(
                    dbConnection, AnalysisDao::TYPE_WAVESUMMARY);
    const QString diskUsage =
            QLocale().formattedDataSize(byteCount, 1, QLocale::DataSizeSIFormat);
    if (m_waveformCacheDiskUsage == diskUsage) {
        return;
    }
    m_waveformCacheDiskUsage = diskUsage;
    emit waveformCacheDiskUsageChanged();
}

bool QmlLibraryProxy::clearCachedWaveforms() {
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary && QmlConfigProxy::get()) {
        return false;
    }

    AnalysisDao analysisDao(QmlConfigProxy::get());
    const QSqlDatabase dbConnection =
            mixxx::DbConnectionPooled(s_pLibrary->dbConnectionPool());
    const bool waveformDeleted = analysisDao.deleteAnalysesByType(
            dbConnection, AnalysisDao::TYPE_WAVEFORM);
    const bool summaryDeleted = analysisDao.deleteAnalysesByType(
            dbConnection, AnalysisDao::TYPE_WAVESUMMARY);
    refreshWaveformCacheDiskUsage();
    return waveformDeleted && summaryDeleted;
}

void QmlLibraryProxy::deliverPendingLibraryScanSummary() {
    const auto pendingResult = m_pTrackCollectionManager->takePendingLibraryScanSummary();
    if (!pendingResult) {
        return;
    }
    const auto& result = *pendingResult;
    const UserSettingsPointer pConfig = QmlConfigProxy::get();
    if (!pConfig ||
            !pConfig->getValue<bool>(
                    mixxx::library::prefs::kShowScanSummaryConfigKey, true)) {
        return;
    }
    if (result.autoscan &&
            result.numNewTracks == 0 &&
            result.numNewMissingTracks == 0 &&
            result.numRediscoveredTracks == 0) {
        return;
    }

    const QString title = tr("Library scan finished");
    if (result.noDirectoriesConfigured) {
        emit libraryScanSummaryAvailable(title,
                tr("No music directories configured for scanning."),
                tr("Add directories in the library preferences."));
        return;
    }

    const QString text = tr("Scan took %1").arg(result.durationString);
    QStringList details;
    if (result.numNewTracks == 0 &&
            result.numMovedTracks == 0 &&
            result.numNewMissingTracks == 0 &&
            result.numRediscoveredTracks == 0) {
        details.append(tr("No changes detected."));
    } else {
        if (result.numNewTracks != 0) {
            details.append(tr("%n new track(s) found", nullptr, result.numNewTracks));
        }
        if (result.numMovedTracks != 0) {
            details.append(
                    tr("%n moved track(s) detected", nullptr, result.numMovedTracks));
        }
        if (result.numNewMissingTracks != 0) {
            details.append(tr("%n track(s) missing (%1 total)",
                    nullptr,
                    result.numNewMissingTracks)
                            .arg(result.numMissingTracks));
        }
        if (result.numRediscoveredTracks != 0) {
            details.append(tr("%n track(s) rediscovered",
                    nullptr,
                    result.numRediscoveredTracks));
        }
    }
    details.append(tr("%n track(s) in total", nullptr, result.tracksTotal));
    emit libraryScanSummaryAvailable(title, text, details.join(QLatin1Char('\n')));
}

QmlLibraryTrackListModel* QmlLibraryProxy::model() const {
    return make_qml_owned<QmlLibraryTrackListModel>(
            QList<QmlLibraryTrackListColumn*>{}, s_pLibrary->trackTableModel())
            .get();
}
void QmlLibraryProxy::analyze(const QmlTrackProxy* track) const {
    VERIFY_OR_DEBUG_ASSERT(track && track->internal()) {
        return;
    }
    emit s_pLibrary->analyzeTracks({track->internal()->getId()});
}

void QmlLibraryProxy::createCrate() {
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary) {
        return;
    }
    s_pLibrary->slotCreateCrate();
}

void QmlLibraryProxy::createPlaylist() {
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary) {
        return;
    }
    s_pLibrary->slotCreatePlaylist();
}

void QmlLibraryProxy::exportSetHistory() {
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary) {
        return;
    }
    const QSqlDatabase db = mixxx::DbConnectionPooled(s_pLibrary->dbConnectionPool());
    // The latest history session with tracks (the set playing now, or the
    // last one)
    QSqlQuery setQuery(db);
    setQuery.prepare(QStringLiteral(
            "SELECT p.id, p.name FROM Playlists p WHERE p.hidden = :hidden "
            "AND EXISTS (SELECT 1 FROM PlaylistTracks t WHERE t.playlist_id = p.id) "
            "ORDER BY p.date_created DESC, p.id DESC LIMIT 1"));
    setQuery.bindValue(QStringLiteral(":hidden"), PlaylistDAO::PLHT_SET_LOG);
    if (!setQuery.exec() || !setQuery.next()) {
        QMessageBox::information(nullptr,
                tr("Export set history"),
                tr("No tracks have been played in the history yet."));
        return;
    }
    const int playlistId = setQuery.value(0).toInt();
    const QString setName = setQuery.value(1).toString();

    QSqlQuery query(db);
    query.prepare(QStringLiteral(
            "SELECT t.pl_datetime_added, l.artist, l.title, l.bpm, l.key, "
            "l.duration, tl.location FROM PlaylistTracks t "
            "JOIN library l ON l.id = t.track_id "
            "LEFT JOIN track_locations tl ON tl.id = l.location "
            "WHERE t.playlist_id = :id ORDER BY t.position"));
    query.bindValue(QStringLiteral(":id"), playlistId);
    if (!query.exec()) {
        qWarning() << "Exportar historico do set:" << query.lastError();
        return;
    }

    const QString documents = QStandardPaths::writableLocation(
            QStandardPaths::DocumentsLocation);
    QString filter = QStringLiteral("CSV (*.csv)");
    const QString fileName = QFileDialog::getSaveFileName(nullptr,
            tr("Export set history"),
            QDir(documents).filePath(QStringLiteral("Set %1.csv")
                            .arg(QDateTime::currentDateTime().toString(
                                    QStringLiteral("yyyy-MM-dd HH-mm")))),
            QStringLiteral("CSV (*.csv);;%1 (*.txt);;Playlist M3U (*.m3u8)")
                    .arg(tr("Text")),
            &filter);
    if (fileName.isEmpty()) {
        return;
    }
    QFile file(fileName);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(nullptr,
                tr("Export set history"),
                tr("Could not save %1").arg(QDir::toNativeSeparators(fileName)));
        return;
    }
    const QString suffix = QFileInfo(fileName).suffix().toLower();
    const auto csvField = [](QString text) {
        text.replace(QChar('"'), QStringLiteral("\"\""));
        return QStringLiteral("\"%1\"").arg(text);
    };
    const auto clock = [](qint64 seconds) {
        return QStringLiteral("%1:%2:%3")
                .arg(seconds / 3600, 2, 10, QChar('0'))
                .arg((seconds / 60) % 60, 2, 10, QChar('0'))
                .arg(seconds % 60, 2, 10, QChar('0'));
    };

    QStringList lines;
    if (suffix == QStringLiteral("m3u8")) {
        lines << QStringLiteral("#EXTM3U");
    } else if (suffix == QStringLiteral("txt")) {
        lines << setName << QString();
    } else {
        // Semicolons: the list separator of Excel in Portuguese
        lines << tr("#;Set time;Time;Artist;Title;BPM;Key;Duration;File");
    }
    QDateTime start;
    int number = 0;
    while (query.next()) {
        ++number;
        QDateTime played = query.value(0).toDateTime();
        played.setTimeZone(QTimeZone::UTC);
        played = played.toLocalTime();
        if (!start.isValid()) {
            start = played;
        }
        const qint64 elapsed = played.isValid() ? start.secsTo(played) : 0;
        const QString artist = query.value(1).toString();
        const QString title = query.value(2).toString();
        const double bpm = query.value(3).toDouble();
        const QString key = query.value(4).toString();
        const qint64 duration = std::llround(query.value(5).toDouble());
        const QString location = query.value(6).toString();
        const QString name = artist.isEmpty() ? title : artist + QStringLiteral(" - ") + title;
        if (suffix == QStringLiteral("m3u8")) {
            lines << QStringLiteral("#EXTINF:%1,%2").arg(duration).arg(name)
                  << QDir::toNativeSeparators(location);
        } else if (suffix == QStringLiteral("txt")) {
            lines << QStringLiteral("%1. %2  %3  (%4 BPM%5)")
                             .arg(number, 2, 10, QChar('0'))
                             .arg(clock(elapsed), name)
                             .arg(QString::number(bpm, 'f', 1))
                             .arg(key.isEmpty() ? QString() : QStringLiteral(", ") + key);
        } else {
            lines << QStringList{QString::number(number),
                             clock(elapsed),
                             played.toString(QStringLiteral("HH:mm:ss")),
                             csvField(artist),
                             csvField(title),
                             QString::number(bpm, 'f', 2),
                             csvField(key),
                             clock(duration),
                             csvField(QDir::toNativeSeparators(location))}
                             .join(QChar(';'));
        }
    }
    QByteArray bytes;
    if (suffix == QStringLiteral("csv")) {
        bytes = QByteArrayLiteral("\xEF\xBB\xBF"); // Excel reads UTF-8 with the BOM
    }
    bytes += lines.join(QStringLiteral("\r\n")).toUtf8() + QByteArrayLiteral("\r\n");
    file.write(bytes);
    file.close();
    qInfo() << "Historico do set exportado:" << number << "musicas em" << fileName;
}

namespace {

// Artist or title reduced to what tells two songs apart: no accents, case,
// punctuation or "feat." credits
QString duplicateKeyText(const QString& text) {
    static const QRegularExpression kFeaturing(QStringLiteral(
            "\\s*\\(?\\b(feat|ft|featuring)\\b\\.?[^)]*\\)?"));
    static const QRegularExpression kNotAlphanumeric(QStringLiteral("[^a-z0-9]+"));
    QString result;
    const QString decomposed = text.normalized(QString::NormalizationForm_KD);
    for (const QChar c : decomposed) {
        if (c.category() != QChar::Mark_NonSpacing) {
            result.append(c);
        }
    }
    result = result.toLower();
    result.remove(kFeaturing);
    result.replace(QChar('&'), QStringLiteral(" and "));
    result.replace(kNotAlphanumeric, QStringLiteral(" "));
    return result.trimmed();
}

// The words of artist and title in any order, so "Artist - Song" and
// "Song - Artist" (or the artist in the title) are the same song. Download
// details in file names, like "(128kbit_AAC)" or "(1080p_30fps_H264)", do
// not count.
QString duplicateWordsKey(const QString& artist, const QString& title) {
    static const QRegularExpression kDownloadDetails(
            QStringLiteral(R"re([\(\[][^\)\]]*(kbit|kbps|fps|\d{3,4}p\b|h264|h265|av1|vp9|aac|opus)[^\)\]]*[\)\]])re"),
            QRegularExpression::CaseInsensitiveOption);
    QString text = artist + QChar(' ') + title;
    text.remove(kDownloadDetails);
    QStringList words = duplicateKeyText(text).split(QChar(' '), Qt::SkipEmptyParts);
    std::sort(words.begin(), words.end());
    return words.join(QChar(' '));
}

struct DuplicateCandidate {
    int id; // -1: a file in the folders that is not in the library
    QString artist;
    QString title;
    QString location;
    double duration;
    int bitrate;
    int timesPlayed;
    qint64 fileSize;
    bool fileMissing;
    int hotcues;
    bool inLibrary; // visible in the library (not hidden)
};

// Lossless audio first, then audio files, then videos (the audio of a
// video download)
int duplicateFormatRank(const QString& location) {
    const QString suffix = QFileInfo(location).suffix().toLower();
    static const QStringList kLossless{QStringLiteral("flac"),
            QStringLiteral("wav"),
            QStringLiteral("aif"),
            QStringLiteral("aiff"),
            QStringLiteral("alac")};
    static const QStringList kVideo{QStringLiteral("mp4"),
            QStringLiteral("m4v"),
            QStringLiteral("mov"),
            QStringLiteral("mkv"),
            QStringLiteral("webm"),
            QStringLiteral("avi")};
    if (kLossless.contains(suffix)) {
        return 2;
    }
    return kVideo.contains(suffix) ? 0 : 1;
}

// The copy to keep: its file exists, it is in the library, then the most
// hot cues, the most plays, the best format and bit rate, then the oldest
// in the library
bool betterDuplicate(const DuplicateCandidate& a, const DuplicateCandidate& b) {
    if (a.fileMissing != b.fileMissing) {
        return !a.fileMissing;
    }
    if (a.inLibrary != b.inLibrary) {
        return a.inLibrary;
    }
    if (a.hotcues != b.hotcues) {
        return a.hotcues > b.hotcues;
    }
    if (a.timesPlayed != b.timesPlayed) {
        return a.timesPlayed > b.timesPlayed;
    }
    const int rankA = duplicateFormatRank(a.location);
    const int rankB = duplicateFormatRank(b.location);
    if (rankA != rankB) {
        return rankA > rankB;
    }
    if (a.bitrate != b.bitrate) {
        return a.bitrate > b.bitrate;
    }
    if (a.id != b.id) {
        return a.id >= 0 && (b.id < 0 || a.id < b.id);
    }
    return a.location < b.location;
}

// The same file for Windows: other slashes or letter case
QString duplicatePathKey(const QString& location) {
    QString key = QDir::cleanPath(QDir::fromNativeSeparators(location));
#ifdef Q_OS_WIN
    key = key.toLower();
#endif
    return key;
}

// The MP3 being written next to a file during a conversion
const QString kConvertingSuffix = QStringLiteral(".convertendo.mp3");

// The worker thread of a library task in the background mode of Windows
// (processor and disk), until the end of the scope: the audio engine, the
// track reader and the interface always come first
class BackgroundWorkScope {
  public:
    BackgroundWorkScope()
            : m_priority(QThread::currentThread()->priority()) {
        QThread::currentThread()->setPriority(QThread::IdlePriority);
#ifdef Q_OS_WIN
        m_background = SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_BEGIN);
#endif
    }
    ~BackgroundWorkScope() {
#ifdef Q_OS_WIN
        if (m_background) {
            SetThreadPriority(GetCurrentThread(), THREAD_MODE_BACKGROUND_END);
        }
#endif
        // A thread of the pool reports InheritPriority: back to normal
        QThread::currentThread()->setPriority(m_priority == QThread::InheritPriority
                        ? QThread::NormalPriority
                        : m_priority);
    }
    BackgroundWorkScope(const BackgroundWorkScope&) = delete;
    BackgroundWorkScope& operator=(const BackgroundWorkScope&) = delete;

  private:
    const QThread::Priority m_priority;
#ifdef Q_OS_WIN
    bool m_background = false;
#endif
};

struct DuplicateScanState {
    std::atomic<bool> cancel{false};
    std::atomic<int> filesFound{0};
    std::atomic<int> filesToCompare{0};
    std::atomic<int> filesCompared{0};
};

struct DuplicateScanFile {
    QString location;
    qint64 size;
    QByteArray hash; // only for files with the size of another one
};

// Runs in a worker thread: every music file in the library folders, and
// the content hash of the ones with the same size as another file
QList<DuplicateScanFile> scanDuplicateFiles(const QStringList& rootDirs,
        const QStringList& namePatterns,
        DuplicateScanState* pState) {
    QList<DuplicateScanFile> files;
    QSet<QString> seen; // folders inside other folders of the library
    for (const QString& rootDir : rootDirs) {
        QDirIterator it(rootDir,
                namePatterns,
                QDir::Files | QDir::NoDotAndDotDot | QDir::Hidden,
                QDirIterator::Subdirectories);
        while (it.hasNext()) {
            if (pState->cancel.load()) {
                return {};
            }
            const QString location = it.next();
            if (seen.contains(duplicatePathKey(location))) {
                continue;
            }
            seen.insert(duplicatePathKey(location));
            files.append(DuplicateScanFile{location, it.fileInfo().size(), {}});
            pState->filesFound.fetch_add(1);
        }
    }
    QHash<qint64, QList<int>> bySize;
    for (int i = 0; i < files.size(); ++i) {
        if (files.at(i).size > 0) {
            bySize[files.at(i).size].append(i);
        }
    }
    QList<int> toCompare;
    for (const auto& members : std::as_const(bySize)) {
        if (members.size() > 1) {
            toCompare.append(members);
        }
    }
    pState->filesToCompare.store(static_cast<int>(toCompare.size()));
    QByteArray buffer(1 << 20, Qt::Uninitialized);
    for (const int i : std::as_const(toCompare)) {
        QFile file(files.at(i).location);
        if (file.open(QIODevice::ReadOnly)) {
            QCryptographicHash hash(QCryptographicHash::Sha1);
            qint64 read;
            while ((read = file.read(buffer.data(), buffer.size())) > 0) {
                if (pState->cancel.load()) {
                    return {};
                }
                hash.addData(QByteArrayView(buffer.constData(), read));
            }
            if (read == 0) {
                files[i].hash = hash.result();
            }
        }
        pState->filesCompared.fetch_add(1);
    }
    return files;
}

// Sends a file to the Recycle Bin (it can be brought back from there); a
// file that is already gone counts as deleted
bool deleteDuplicateFile(const QString& location) {
    QFile file(location);
    if (!file.exists()) {
        return true;
    }
    if (file.moveToTrash()) {
        return true;
    }
    // Read-only files can not be moved on Windows
    file.setPermissions(file.permissions() | QFileDevice::WriteOwner | QFileDevice::WriteUser);
    return file.moveToTrash();
}

// Only one search for duplicates at a time (the automatic one waits for the
// scan in a nested event loop)
bool s_duplicateRemovalRunning = false;
// An automatic search waits for the decks to stop
bool s_duplicateRetryPending = false;

} // namespace

void QmlLibraryProxy::runDuplicateRemoval(bool automatic) {
    if (!s_pLibrary || s_duplicateRemovalRunning) {
        return;
    }
    TrackCollectionManager* pTrackCollectionManager = s_pLibrary->trackCollectionManager();
    VERIFY_OR_DEBUG_ASSERT(pTrackCollectionManager) {
        return;
    }
    if (automatic && pTrackCollectionManager->isLibraryScanActive()) {
        return; // runs again at the end of the scan
    }
    if (automatic && anyPlayerPlaying()) {
        // Not while a track plays: again in a minute (one retry waiting)
        if (!s_duplicateRetryPending) {
            s_duplicateRetryPending = true;
            QTimer::singleShot(60000, s_pLibrary.get(), [] {
                s_duplicateRetryPending = false;
                runDuplicateRemoval(true);
            });
        }
        return;
    }
    s_duplicateRemovalRunning = true;
    const auto running = qScopeGuard([] {
        s_duplicateRemovalRunning = false;
    });
    const QString dialogTitle = tr("Merge duplicate tracks");

    // 1. Every music file in the library folders, in a worker thread
    const QStringList rootDirs = pTrackCollectionManager->internalCollection()->getRootDirStrings();
    DuplicateScanState scanState;
    QList<DuplicateScanFile> diskFiles;
    if (!rootDirs.isEmpty()) {
        QProgressDialog progress(tr("Searching for tracks in the library folders..."),
                tr("Cancel"),
                0,
                0);
        progress.setWindowTitle(dialogTitle);
        progress.setWindowModality(Qt::ApplicationModal);
        progress.setMinimumDuration(0);
        progress.setAutoClose(false);
        progress.setAutoReset(false);
        QFutureWatcher<QList<DuplicateScanFile>> watcher;
        QEventLoop loop;
        connect(&watcher, &QFutureWatcherBase::finished, &loop, &QEventLoop::quit);
        connect(&progress, &QProgressDialog::canceled, &progress, [&scanState] {
            scanState.cancel.store(true);
        });
        QTimer timer;
        connect(&timer, &QTimer::timeout, &progress, [&progress, &scanState] {
            const int toCompare = scanState.filesToCompare.load();
            if (toCompare > 0) {
                progress.setMaximum(toCompare);
                progress.setValue(scanState.filesCompared.load());
                progress.setLabelText(tr("Comparing the contents of %1 files with the same size...")
                                .arg(toCompare));
            } else {
                progress.setLabelText(tr("Searching for tracks in the library folders... %1 files")
                                .arg(scanState.filesFound.load()));
            }
        });
        const QStringList namePatterns = SoundSourceProxy::getSupportedFileNamePatterns();
        watcher.setFuture(QtConcurrent::run([rootDirs, namePatterns, &scanState, automatic] {
            // The automatic search stays out of the way of the set
            std::optional<BackgroundWorkScope> background;
            if (automatic) {
                background.emplace();
            }
            return scanDuplicateFiles(rootDirs, namePatterns, &scanState);
        }));
        if (!automatic) {
            timer.start(100);
            progress.show();
        }
        if (!watcher.isFinished()) {
            loop.exec();
        }
        timer.stop();
        // Closing the progress dialog emits canceled() too: only a click on
        // Cancelar during the scan cancels it
        disconnect(&progress, &QProgressDialog::canceled, &progress, nullptr);
        progress.close();
        if (scanState.cancel.load()) {
            qInfo() << "Duplicadas: varredura cancelada";
            return;
        }
        diskFiles = watcher.result();
    }

    // 2. The library, hidden tracks included (their files can be deleted)
    QSqlDatabase db = mixxx::DbConnectionPooled(s_pLibrary->dbConnectionPool());
    QSqlQuery query(db);
    if (!query.exec(QStringLiteral(
                "SELECT l.id, l.artist, l.title, tl.location, l.duration, l.bitrate, "
                "l.timesplayed, tl.filesize, tl.fs_deleted, "
                "(SELECT COUNT(*) FROM cues c WHERE c.track_id = l.id AND c.hotcue >= 0), "
                "l.mixxx_deleted "
                "FROM library l JOIN track_locations tl ON tl.id = l.location"))) {
        qWarning() << "Duplicadas: falha ao ler a biblioteca" << query.lastError();
        return;
    }
    QList<DuplicateCandidate> tracks;
    QHash<QString, int> byLocation;
    while (query.next()) {
        const DuplicateCandidate track{query.value(0).toInt(),
                query.value(1).toString(),
                query.value(2).toString(),
                query.value(3).toString(),
                query.value(4).toDouble(),
                query.value(5).toInt(),
                query.value(6).toInt(),
                query.value(7).toLongLong(),
                query.value(8).toInt() != 0,
                query.value(9).toInt(),
                query.value(10).toInt() == 0};
        const QString key = duplicatePathKey(track.location);
        const auto existing = byLocation.constFind(key);
        if (existing != byLocation.constEnd()) {
            // A file with a visible and a hidden track: keep the visible one
            if (!track.inLibrary || tracks.at(existing.value()).inLibrary) {
                continue;
            }
            tracks[existing.value()] = track;
            continue;
        }
        byLocation.insert(key, static_cast<int>(tracks.size()));
        tracks.append(track);
    }
    // Files in the folders with the same content as another one, also the
    // ones that are not in the library
    QHash<QByteArray, QList<int>> byContent;
    for (const DuplicateScanFile& file : std::as_const(diskFiles)) {
        const QString key = duplicatePathKey(file.location);
        int index = byLocation.value(key, -1);
        if (index < 0) {
            index = static_cast<int>(tracks.size());
            byLocation.insert(key, index);
            tracks.append(DuplicateCandidate{-1,
                    QString(),
                    QFileInfo(file.location).completeBaseName(),
                    file.location,
                    0.0,
                    0,
                    0,
                    file.size,
                    false,
                    0,
                    false});
        } else {
            tracks[index].fileSize = file.size;
            tracks[index].fileMissing = false;
        }
        if (!file.hash.isEmpty()) {
            byContent[QByteArray::number(file.size) + file.hash].append(index);
        }
    }
    const int trackCount = static_cast<int>(tracks.size());

    // Groups of the same song (union-find): identical files; the same words
    // of artist and title in any order and any format, with at most 3 s of
    // difference in length (other mixes have other titles or lengths; files
    // outside the library have no known length); in the library also the
    // same file size with the same length (a copy with other tags)
    std::vector<int> parent(trackCount);
    std::iota(parent.begin(), parent.end(), 0);
    const auto root = [&parent](int i) {
        while (parent[i] != i) {
            parent[i] = parent[parent[i]];
            i = parent[i];
        }
        return i;
    };
    QHash<QString, QList<int>> byName;
    QHash<qint64, QList<int>> bySize;
    for (int i = 0; i < trackCount; ++i) {
        const DuplicateCandidate& track = tracks.at(i);
        QString title = track.title;
        if (duplicateKeyText(title).isEmpty()) {
            title = QFileInfo(track.location).completeBaseName();
        }
        const QString words = duplicateWordsKey(track.artist, title);
        if (!words.isEmpty()) {
            byName[words].append(i);
        }
        // A title with both artist and song ("Artist - Song") also matches
        // a copy tagged with another artist, like the label
        if (title.contains(QStringLiteral(" - "))) {
            const QString titleWords = duplicateWordsKey(QString(), title);
            if (!titleWords.isEmpty() && titleWords != words) {
                byName[titleWords].append(i);
            }
        }
        if (track.inLibrary && track.fileSize > 0) {
            bySize[track.fileSize].append(i);
        }
    }
    const auto joinSimilar = [&](const QList<int>& members, double maxDifference) {
        for (int a = 0; a < members.size(); ++a) {
            for (int b = a + 1; b < members.size(); ++b) {
                const int i = members.at(a);
                const int j = members.at(b);
                const double durationI = tracks.at(i).duration;
                const double durationJ = tracks.at(j).duration;
                if (durationI <= 0 || durationJ <= 0 ||
                        std::abs(durationI - durationJ) <= maxDifference) {
                    parent[root(i)] = root(j);
                }
            }
        }
    };
    for (const auto& members : std::as_const(byName)) {
        joinSimilar(members, 3.0);
    }
    for (const auto& members : std::as_const(bySize)) {
        joinSimilar(members, 0.5);
    }
    QSet<int> identical; // members of a group of identical files
    for (const auto& members : std::as_const(byContent)) {
        if (members.size() < 2) {
            continue;
        }
        for (const int i : members) {
            parent[root(i)] = root(members.first());
            identical.insert(i);
        }
    }

    QHash<int, QList<int>> groupsByRoot;
    for (int i = 0; i < trackCount; ++i) {
        groupsByRoot[root(i)].append(i);
    }
    QList<QList<int>> groups;
    for (auto& members : groupsByRoot) {
        if (members.size() < 2) {
            continue;
        }
        std::sort(members.begin(), members.end(), [&tracks](int a, int b) {
            return betterDuplicate(tracks.at(a), tracks.at(b));
        });
        groups.append(members);
    }
    const auto groupName = [&tracks](const QList<int>& members) {
        for (const int i : members) {
            const DuplicateCandidate& track = tracks.at(i);
            if (track.id >= 0 && !track.title.isEmpty()) {
                return track.artist.isEmpty()
                        ? track.title
                        : QStringLiteral("%1 - %2").arg(track.artist, track.title);
            }
        }
        return QFileInfo(tracks.at(members.first()).location).completeBaseName();
    };
    std::sort(groups.begin(), groups.end(), [&groupName](const auto& a, const auto& b) {
        return groupName(a).compare(groupName(b), Qt::CaseInsensitive) < 0;
    });

    const int fileCount = static_cast<int>(diskFiles.size());
    if (groups.isEmpty()) {
        qInfo() << "Duplicadas: nenhuma duplicada em" << fileCount << "arquivos e"
                << trackCount << "musicas";
        if (automatic) {
            return;
        }
        QMessageBox::information(nullptr,
                dialogTitle,
                tr("No duplicate tracks found (%1 files in the folders and %2 library tracks checked).")
                        .arg(fileCount)
                        .arg(trackCount));
        return;
    }

    enum class Action {
        None,
        Delete,
        Hide,
    };
    Action action = Action::None;
    // Copy to remove -> copy kept (the best unchecked one of its group)
    QList<QPair<int, int>> removals;
    if (automatic) {
        // Every extra copy goes, the best copy of each song stays. Nothing
        // that is loaded in a deck, and no group whose best copy has no file
        QSet<QString> loadedKeys;
        const QMap<QString, TrackPointer> loaded = PlayerInfo::instance().getLoadedTracks();
        for (auto it = loaded.constBegin(); it != loaded.constEnd(); ++it) {
            if (it.value()) {
                loadedKeys.insert(duplicatePathKey(it.value()->getLocation()));
            }
        }
        for (const auto& members : std::as_const(groups)) {
            const int kept = members.first();
            if (tracks.at(kept).fileMissing) {
                continue;
            }
            for (int k = 1; k < members.size(); ++k) {
                if (!loadedKeys.contains(duplicatePathKey(tracks.at(members.at(k)).location))) {
                    removals.append({members.at(k), kept});
                }
            }
        }
        if (removals.isEmpty()) {
            return;
        }
        qInfo() << "Duplicadas automatico:" << removals.size() << "copia(s) para a Lixeira";
        action = Action::Delete;
    } else {
        // 3. The list: the extra copies come checked, the best copy of each
        // song stays unchecked
        QDialog dialog;
        dialog.setWindowTitle(dialogTitle);
        dialog.setModal(true);
        dialog.resize(1000, 600);
        auto* pLayout = new QVBoxLayout(&dialog);
        int extraCopies = 0;
        for (const auto& members : std::as_const(groups)) {
            extraCopies += static_cast<int>(members.size()) - 1;
        }
        auto* pSummary = new QLabel(
                tr("%1 tracks appear more than once (%2 extra copies). The checked copies are merged into the unchecked one (the best one: file present, in the library, with hot cues, most played, best quality). It takes their playlists and crates, and what it is missing: hot cues, grid, key, color and comment; the best rating and the plays added up.")
                        .arg(groups.size())
                        .arg(extraCopies),
                &dialog);
        pSummary->setWordWrap(true);
        pLayout->addWidget(pSummary);
        auto* pTree = new QTreeWidget(&dialog);
        pTree->setColumnCount(4);
        pTree->setHeaderLabels({tr("File"), tr("Size"), tr("Library"), tr("Hot cues")});
        pTree->setRootIsDecorated(true);
        pTree->setUniformRowHeights(true);
        const QLocale locale;
        QList<QList<QTreeWidgetItem*>> groupItems;
        for (const auto& members : std::as_const(groups)) {
            bool allIdentical = true;
            for (const int i : members) {
                allIdentical = allIdentical && identical.contains(i);
            }
            auto* pGroupItem = new QTreeWidgetItem(pTree);
            pGroupItem->setText(0,
                    QStringLiteral("%1  (%2)")
                            .arg(groupName(members),
                                    allIdentical ? tr("identical files")
                                                 : tr("same track")));
            QFont font = pGroupItem->font(0);
            font.setBold(true);
            pGroupItem->setFont(0, font);
            pGroupItem->setFirstColumnSpanned(true);
            pGroupItem->setFlags(Qt::ItemIsEnabled);
            QList<QTreeWidgetItem*> items;
            for (int k = 0; k < members.size(); ++k) {
                const DuplicateCandidate& track = tracks.at(members.at(k));
                auto* pItem = new QTreeWidgetItem(pGroupItem);
                pItem->setText(0, QDir::toNativeSeparators(track.location));
                pItem->setToolTip(0, pItem->text(0));
                pItem->setText(1,
                        track.fileMissing ? tr("file missing")
                                          : locale.formattedDataSize(track.fileSize));
                pItem->setText(2,
                        track.inLibrary ? tr("yes")
                                        : (track.id >= 0 ? tr("hidden") : tr("no")));
                pItem->setText(3, QString::number(track.hotcues));
                pItem->setFlags(Qt::ItemIsEnabled | Qt::ItemIsUserCheckable);
                pItem->setCheckState(0, k == 0 ? Qt::Unchecked : Qt::Checked);
                pItem->setData(0, Qt::UserRole, members.at(k));
                items.append(pItem);
            }
            groupItems.append(items);
        }
        pTree->expandAll();
        pTree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
        for (int column = 1; column < 4; ++column) {
            pTree->header()->setSectionResizeMode(column, QHeaderView::ResizeToContents);
        }
        pLayout->addWidget(pTree);
        auto* pButtons = new QDialogButtonBox(&dialog);
        QPushButton* pDeleteButton = pButtons->addButton(
                tr("Merge and delete the files"), QDialogButtonBox::DestructiveRole);
        QPushButton* pHideButton = pButtons->addButton(
                tr("Merge (keep the files)"), QDialogButtonBox::ActionRole);
        QPushButton* pCancelButton = pButtons->addButton(
                tr("Cancel"), QDialogButtonBox::RejectRole);
        pCancelButton->setDefault(true);
        pLayout->addWidget(pButtons);

        const auto collect = [&]() {
            removals.clear();
            for (const auto& items : std::as_const(groupItems)) {
                int kept = -1;
                for (const QTreeWidgetItem* pItem : items) {
                    if (pItem->checkState(0) == Qt::Unchecked) {
                        kept = pItem->data(0, Qt::UserRole).toInt();
                        break;
                    }
                }
                if (kept < 0) {
                    QMessageBox::warning(&dialog,
                            dialogTitle,
                            tr("Leave at least one unchecked copy of each track."));
                    return false;
                }
                for (const QTreeWidgetItem* pItem : items) {
                    if (pItem->checkState(0) == Qt::Checked) {
                        removals.append({pItem->data(0, Qt::UserRole).toInt(), kept});
                    }
                }
            }
            if (removals.isEmpty()) {
                QMessageBox::information(&dialog, dialogTitle, tr("No copy checked."));
                return false;
            }
            return true;
        };
        connect(pCancelButton, &QPushButton::clicked, &dialog, &QDialog::reject);
        connect(pHideButton, &QPushButton::clicked, &dialog, [&] {
            if (collect()) {
                action = Action::Hide;
                dialog.accept();
            }
        });
        connect(pDeleteButton, &QPushButton::clicked, &dialog, [&] {
            if (!collect()) {
                return;
            }
            QMessageBox confirm(QMessageBox::Warning,
                    dialogTitle,
                    tr("Move %n file(s) to the Recycle Bin?",
                            "",
                            static_cast<int>(removals.size())),
                    QMessageBox::Yes | QMessageBox::No,
                    &dialog);
            confirm.setInformativeText(tr(
                    "The files can be restored from the Recycle Bin. Decks playing these tracks stop and are emptied."));
            confirm.setDefaultButton(QMessageBox::No);
            if (confirm.exec() == QMessageBox::Yes) {
                action = Action::Delete;
                dialog.accept();
            }
        });
        if (dialog.exec() != QDialog::Accepted || action == Action::None) {
            qInfo() << "Duplicadas: remocao cancelada";
            return;
        }
    }

    // Playlists, Auto DJ and crates keep the song: their entries move to
    // the copy that stays (the set history keeps what was really played)
    const auto moveEntries = [&db](int copyId, int keptId) {
        QSqlQuery move(db);
        move.prepare(QStringLiteral(
                "UPDATE PlaylistTracks SET track_id = :kept WHERE track_id = :copy "
                "AND playlist_id IN (SELECT id FROM Playlists WHERE hidden <> :setlog)"));
        move.bindValue(QStringLiteral(":kept"), keptId);
        move.bindValue(QStringLiteral(":copy"), copyId);
        move.bindValue(QStringLiteral(":setlog"), PlaylistDAO::PLHT_SET_LOG);
        if (!move.exec()) {
            qWarning() << "Duplicadas: falha ao mover playlists" << move.lastError();
        }
        move.prepare(QStringLiteral(
                "UPDATE OR IGNORE crate_tracks SET track_id = :kept WHERE track_id = :copy"));
        move.bindValue(QStringLiteral(":kept"), keptId);
        move.bindValue(QStringLiteral(":copy"), copyId);
        if (!move.exec()) {
            qWarning() << "Duplicadas: falha ao mover crates" << move.lastError();
        }
        move.prepare(QStringLiteral("DELETE FROM crate_tracks WHERE track_id = :copy"));
        move.bindValue(QStringLiteral(":copy"), copyId);
        move.exec();

        // Merge (like rekordbox): what the copy has and the kept track
        // misses goes to the kept one. Not for a track in a deck: its data
        // in memory would be saved over it
        const QMap<QString, TrackPointer> inDecks = PlayerInfo::instance().getLoadedTracks();
        for (const TrackPointer& pLoaded : inDecks) {
            if (pLoaded && pLoaded->getId().isValid()) {
                const int loadedId = pLoaded->getId().toVariant().toInt();
                if (loadedId == copyId || loadedId == keptId) {
                    return;
                }
            }
        }
        QSqlQuery merge(db);
        // Hot cues, loops and the main cue: only when the kept track has
        // none (the cues of one copy are never mixed with the other's)
        merge.prepare(QStringLiteral(
                "UPDATE cues SET track_id = :kept WHERE track_id = :copy "
                "AND NOT EXISTS (SELECT 1 FROM cues WHERE track_id = :kept2)"));
        merge.bindValue(QStringLiteral(":kept"), keptId);
        merge.bindValue(QStringLiteral(":copy"), copyId);
        merge.bindValue(QStringLiteral(":kept2"), keptId);
        if (!merge.exec()) {
            qWarning() << "Duplicadas: falha ao juntar cues" << merge.lastError();
        }
        // Grid and BPM: the copy's when it was locked by hand and the kept
        // one is not, or the kept one has none. Key, color, comment when
        // missing. Rating: the best. Plays: added up. Last played: latest
        merge.prepare(QStringLiteral(
                "UPDATE library SET "
                "beats = CASE WHEN (c.bpm_lock = 1 AND library.bpm_lock = 0) "
                "OR library.beats IS NULL THEN c.beats ELSE library.beats END, "
                "beats_version = CASE WHEN (c.bpm_lock = 1 AND library.bpm_lock = 0) "
                "OR library.beats IS NULL THEN c.beats_version ELSE library.beats_version END, "
                "beats_sub_version = CASE WHEN (c.bpm_lock = 1 AND library.bpm_lock = 0) "
                "OR library.beats IS NULL THEN c.beats_sub_version ELSE library.beats_sub_version END, "
                "bpm = CASE WHEN (c.bpm_lock = 1 AND library.bpm_lock = 0) "
                "OR library.beats IS NULL THEN c.bpm ELSE library.bpm END, "
                "bpm_lock = MAX(library.bpm_lock, c.bpm_lock), "
                "key = CASE WHEN library.key_id > 0 THEN library.key ELSE c.key END, "
                "keys = CASE WHEN library.key_id > 0 THEN library.keys ELSE c.keys END, "
                "keys_version = CASE WHEN library.key_id > 0 THEN library.keys_version ELSE c.keys_version END, "
                "keys_sub_version = CASE WHEN library.key_id > 0 THEN library.keys_sub_version ELSE c.keys_sub_version END, "
                "key_id = CASE WHEN library.key_id > 0 THEN library.key_id ELSE c.key_id END, "
                "color = COALESCE(library.color, c.color), "
                "comment = CASE WHEN COALESCE(library.comment, '') = '' THEN c.comment ELSE library.comment END, "
                "rating = MAX(library.rating, c.rating), "
                "timesplayed = library.timesplayed + c.timesplayed, "
                "played = MAX(library.played, c.played), "
                "last_played_at = CASE WHEN library.last_played_at IS NULL "
                "OR c.last_played_at > library.last_played_at "
                "THEN c.last_played_at ELSE library.last_played_at END "
                "FROM (SELECT * FROM library WHERE id = :copy) AS c "
                "WHERE library.id = :kept"));
        merge.bindValue(QStringLiteral(":kept"), keptId);
        merge.bindValue(QStringLiteral(":copy"), copyId);
        if (!merge.exec()) {
            qWarning() << "Duplicadas: falha ao juntar dados" << merge.lastError();
        } else {
            qInfo() << "Duplicadas: dados da copia" << copyId << "juntados na faixa" << keptId;
        }
    };

    if (action == Action::Hide) {
        QList<TrackId> hidden;
        for (const auto& removal : std::as_const(removals)) {
            const DuplicateCandidate& copy = tracks.at(removal.first);
            const DuplicateCandidate& kept = tracks.at(removal.second);
            if (!copy.inLibrary) {
                continue;
            }
            if (kept.inLibrary) {
                moveEntries(copy.id, kept.id);
            }
            hidden.append(TrackId(QVariant(copy.id)));
        }
        if (!hidden.isEmpty() && !pTrackCollectionManager->hideTracks(hidden)) {
            qWarning() << "Duplicadas: falha ao ocultar as copias";
            return;
        }
        s_pLibrary->slotRefreshLibraryModels();
        qInfo().noquote() << QStringLiteral(
                "Duplicadas: %1 copia(s) retirada(s) da biblioteca")
                                     .arg(hidden.size());
        QMessageBox::information(nullptr,
                dialogTitle,
                tr("%1 copies were removed from the library; the files stay on disk. To bring one back, use \"Hidden Tracks\" in the library.")
                        .arg(hidden.size()));
        return;
    }

    // Stop and eject the decks with a file that will be deleted
    QSet<QString> deletedKeys;
    for (const auto& removal : std::as_const(removals)) {
        deletedKeys.insert(duplicatePathKey(tracks.at(removal.first).location));
    }
    const QMap<QString, TrackPointer> loadedTracks = PlayerInfo::instance().getLoadedTracks();
    for (auto it = loadedTracks.constBegin(); it != loadedTracks.constEnd(); ++it) {
        if (it.value() && deletedKeys.contains(duplicatePathKey(it.value()->getLocation()))) {
            ControlObject::set(ConfigKey(it.key(), "stop"), 1.0);
            ControlObject::set(ConfigKey(it.key(), "eject"), 1.0);
            ControlObject::set(ConfigKey(it.key(), "eject"), 0.0);
        }
    }

    QList<TrackRef> purged;
    QStringList failed;
    for (const auto& removal : std::as_const(removals)) {
        const DuplicateCandidate& copy = tracks.at(removal.first);
        const DuplicateCandidate& kept = tracks.at(removal.second);
        if (!deleteDuplicateFile(copy.location)) {
            qWarning() << "Duplicadas: nao foi possivel apagar" << copy.location;
            failed << QDir::toNativeSeparators(copy.location);
            continue;
        }
        qInfo() << "Duplicadas: arquivo enviado para a Lixeira" << copy.location;
        if (copy.id < 0) {
            continue;
        }
        if (kept.inLibrary) {
            moveEntries(copy.id, kept.id);
        }
        purged.append(TrackRef::fromFilePath(copy.location, TrackId(QVariant(copy.id))));
    }
    pTrackCollectionManager->purgeTracks(purged);
    s_pLibrary->slotRefreshLibraryModels();
    const int deletedCount = static_cast<int>(removals.size() - failed.size());
    qInfo().noquote() << QStringLiteral("Duplicadas: %1 arquivo(s) apagado(s), %2 falha(s)")
                                 .arg(deletedCount)
                                 .arg(failed.size());
    if (automatic) {
        return; // no dialogs: the log tells what went to the Recycle Bin
    }
    if (failed.isEmpty()) {
        QMessageBox::information(nullptr,
                dialogTitle,
                tr("%n duplicate file(s) moved to the Recycle Bin.", "", deletedCount));
        return;
    }
    QMessageBox box(QMessageBox::Warning,
            dialogTitle,
            tr("%1 file(s) deleted. %2 could not be deleted (in use by another program or no permission).")
                    .arg(deletedCount)
                    .arg(failed.size()),
            QMessageBox::Ok);
    box.setDetailedText(failed.join(QChar('\n')));
    box.exec();
}

namespace {

// Only one conversion at a time: the tool of the menu or the automatic one
std::atomic<bool> s_mp3ConversionRunning{false};

// The files that will be converted, with the names of their MP3s and the
// library tracks they belong to
struct Mp3Plan {
    QList<mixxx::mp3conversion::Job> jobs;
    QStringList targets;
    QList<int> trackIds;
};

// A free name for the MP3 of a source ("Song.wav" -> "Song.mp3"; if that
// name is taken "Song (2).mp3"). replaceSource: an MP3 source may give its
// own name (it is deleted before the new MP3 takes its place)
QString freeMp3Target(const QString& source, QSet<QString>* pTakenTargets, bool replaceSource) {
    const QFileInfo info(source);
    const QDir dir = info.absoluteDir();
    const QString sourceKey = duplicatePathKey(source);
    QString target = dir.filePath(info.completeBaseName() + QStringLiteral(".mp3"));
    for (int n = 2; pTakenTargets->contains(duplicatePathKey(target)) ||
            (QFileInfo::exists(target) &&
                    !(replaceSource && duplicatePathKey(target) == sourceKey));
            ++n) {
        target = dir.filePath(
                QStringLiteral("%1 (%2).mp3").arg(info.completeBaseName()).arg(n));
    }
    pTakenTargets->insert(duplicatePathKey(target));
    return target;
}

// Main thread: each file gets its own MP3 name ("Song.wav" -> "Song.mp3";
// if that name is taken "Song (2).mp3") and the library tracks give their
// tags as edited in the app (hidden tracks too, so nothing points to a
// deleted file)
Mp3Plan planMp3Conversion(const QStringList& sources,
        TrackCollectionManager* pTrackCollectionManager,
        const QSqlDatabase& db) {
    QHash<QString, int> trackIdByLocation;
    QSqlQuery query(db);
    if (query.exec(QStringLiteral(
                "SELECT l.id, tl.location FROM library l "
                "JOIN track_locations tl ON tl.id = l.location"))) {
        while (query.next()) {
            trackIdByLocation.insert(duplicatePathKey(query.value(1).toString()),
                    query.value(0).toInt());
        }
    }
    Mp3Plan plan;
    QSet<QString> takenTargets;
    for (const QString& source : sources) {
        const QString target = freeMp3Target(source, &takenTargets, true);
        mixxx::mp3conversion::Job job;
        job.source = source;
        job.temp = target + kConvertingSuffix;
        const int trackId = trackIdByLocation.value(duplicatePathKey(source), -1);
        if (trackId >= 0) {
            const TrackPointer pTrack =
                    pTrackCollectionManager->getTrackById(TrackId(QVariant(trackId)));
            if (pTrack) {
                job.libraryMetadata = pTrack->getMetadata();
            }
        }
        plan.jobs.append(job);
        plan.targets.append(target);
        plan.trackIds.append(trackId);
    }
    return plan;
}

// The worker part: converts the files one after the other
QList<mixxx::mp3conversion::Result> runMp3Conversion(
        const QList<mixxx::mp3conversion::Job>& jobs,
        const std::atomic<bool>& cancel,
        std::atomic<int>* pFileIndex,
        std::atomic<int>* pFileProgress,
        bool waitWhilePlaying = false) {
    QList<mixxx::mp3conversion::Result> done;
    for (int i = 0; i < jobs.size() && !cancel.load(); ++i) {
        // The automatic conversion pauses between files while a track plays
        while (waitWhilePlaying && !cancel.load() && anyPlayerPlaying()) {
            QThread::msleep(500);
        }
        if (cancel.load()) {
            break;
        }
        pFileIndex->store(i);
        pFileProgress->store(0);
        done.append(mixxx::mp3conversion::convert(jobs.at(i), cancel, pFileProgress));
    }
    return done;
}

bool isLoadedInDeck(const QString& location) {
    const QString key = duplicatePathKey(location);
    const QMap<QString, TrackPointer> loadedTracks = PlayerInfo::instance().getLoadedTracks();
    for (auto it = loadedTracks.constBegin(); it != loadedTracks.constEnd(); ++it) {
        if (it.value() && duplicatePathKey(it.value()->getLocation()) == key) {
            return true;
        }
    }
    return false;
}

struct Mp3ApplyOutcome {
    bool converted = false;
    bool originalKept = false; // converted, but the original is still there
    bool newFileOutsideLibrary = false;
    QString error;
};

// Main thread, after a conversion: puts the MP3 in place, moves the
// library track to it with its cues and grid shifted by the silence of the
// encoder (the stored waveform is made again from the MP3) and, when
// deleteOriginal, sends the original file to the Recycle Bin
Mp3ApplyOutcome applyMp3Conversion(const mixxx::mp3conversion::Job& job,
        const mixxx::mp3conversion::Result& result,
        const QString& target,
        int trackId,
        TrackCollectionManager* pTrackCollectionManager,
        const QSqlDatabase& db,
        bool deleteOriginal = true) {
    Mp3ApplyOutcome outcome;
    if (!result.ok) {
        outcome.error = result.error;
        return outcome;
    }
    const bool replacesSource = duplicatePathKey(target) == duplicatePathKey(job.source);
    if (replacesSource && !deleteDuplicateFile(job.source)) {
        QFile::remove(job.temp);
        outcome.error = QmlLibraryProxy::tr("the file is in use");
        return outcome;
    }
    if (!QFile::rename(job.temp, target)) {
        QFile::remove(job.temp);
        outcome.error = QmlLibraryProxy::tr("the MP3 could not be saved");
        return outcome;
    }
    outcome.converted = true;
    qInfo() << "Conversao MP3:" << job.source << "->" << target;
    if (trackId < 0) {
        outcome.newFileOutsideLibrary = true;
    } else {
        TrackCollection* pCollection = pTrackCollectionManager->internalCollection();
        const TrackId id{QVariant(trackId)};
        if (!pCollection->relocateTrack(id, target)) {
            qWarning() << "Conversao MP3: a musica nao foi apontada para" << target;
            outcome.originalKept = true;
            return outcome;
        }
        QSqlQuery update(db);
        update.prepare(QStringLiteral(
                "UPDATE library SET filetype = 'mp3', bitrate = :bitrate, "
                "samplerate = :samplerate WHERE id = :id"));
        update.bindValue(QStringLiteral(":bitrate"), mixxx::mp3conversion::kBitrate);
        update.bindValue(QStringLiteral(":samplerate"),
                static_cast<int>(result.targetSampleRate.value()));
        update.bindValue(QStringLiteral(":id"), trackId);
        if (!update.exec()) {
            qWarning() << "Conversao MP3: falha ao atualizar a musica" << update.lastError();
        }
        pCollection->getAnalysisDAO().deleteAnalysesForTrack(id);
        const double ratio = static_cast<double>(result.targetSampleRate.value()) /
                result.sourceSampleRate.value();
        const auto moved = [&result, ratio](mixxx::audio::FramePos position) {
            return position.isValid()
                    ? mixxx::audio::FramePos(position.value() * ratio + result.offsetFrames)
                    : position;
        };
        const TrackPointer pTrack = pTrackCollectionManager->getTrackById(id);
        if (pTrack) {
            for (const CuePointer& pCue : pTrack->getCuePoints()) {
                const auto positions = pCue->getStartAndEndPosition();
                if (pCue->getType() == mixxx::CueType::N60dBSound) {
                    // The automatic first sound marker is measured again
                    // on the MP3 (zero length makes the silence analysis
                    // run): re-encoding moves the -60 dB point by a few
                    // frames
                    const auto start = moved(positions.startPosition);
                    pCue->setStartAndEndPosition(start, start);
                    continue;
                }
                pCue->setStartAndEndPosition(moved(positions.startPosition),
                        moved(positions.endPosition));
            }
            const mixxx::BeatsPointer pBeats = pTrack->getBeats();
            if (pBeats) {
                std::optional<mixxx::BeatsPointer> pNewBeats;
                if (ratio == 1.0) {
                    pNewBeats = pBeats->tryTranslate(result.offsetFrames);
                } else if (pBeats->hasConstantTempo()) {
                    pNewBeats = mixxx::Beats::fromConstTempo(result.targetSampleRate,
                            moved(pBeats->firstBeat()),
                            mixxx::Bpm(pTrack->getBpm()));
                }
                if (pNewBeats && *pNewBeats) {
                    const bool locked = pTrack->isBpmLocked();
                    pTrack->setBpmLocked(false);
                    pTrack->trySetBeats(*pNewBeats);
                    pTrack->setBpmLocked(locked);
                }
            }
        }
    }
    if (deleteOriginal && !replacesSource && !deleteDuplicateFile(job.source)) {
        qWarning() << "Conversao MP3: o original nao foi apagado" << job.source;
        outcome.originalKept = true;
    }
    return outcome;
}

// Converts by itself every music file of the library folders that is not
// MP3 320 kbps: after each library scan (also at the start of the app) and
// when files arrive in a folder. Files still being copied, playing in a
// deck or that failed once wait; nothing is asked while you play.
class Mp3AutoConverter : public QObject {
  public:
    explicit Mp3AutoConverter(Library* pLibrary)
            : QObject(pLibrary),
              m_pLibrary(pLibrary) {
        m_known320 = loadKnown320();
        m_checkTimer.setSingleShot(true);
        connect(&m_checkTimer, &QTimer::timeout, this, &Mp3AutoConverter::check);
        connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] {
            schedule(5000);
        });
        connect(m_pLibrary->trackCollectionManager(),
                &TrackCollectionManager::libraryScanFinished,
                this,
                [this] {
                    schedule(3000);
                });
        schedule(20000);
    }

    ~Mp3AutoConverter() override {
        m_cancel.store(true);
        m_checkTimer.stop();
        m_scanWatcher.waitForFinished();
        m_convertWatcher.waitForFinished();
        if (m_ownsRunning) {
            s_mp3ConversionRunning.store(false);
        }
    }

  private:
    struct ScanResult {
        QStringList directories;
        QStringList candidates;
        QHash<QString, QString> known320; // location -> size and time
    };

    static QString fileStamp(const QFileInfo& info) {
        return QStringLiteral("%1/%2").arg(info.size()).arg(
                info.lastModified().toMSecsSinceEpoch());
    }

    void schedule(int delayMs) {
        if (!m_checkTimer.isActive() || m_checkTimer.remainingTime() > delayMs) {
            m_checkTimer.start(delayMs);
        }
    }

    void check() {
        TrackCollectionManager* pTrackCollectionManager = m_pLibrary->trackCollectionManager();
        if (m_scanWatcher.isRunning() || m_convertWatcher.isRunning()) {
            return; // checks again when done
        }
        if (pTrackCollectionManager->isLibraryScanActive() || s_mp3ConversionRunning.load()) {
            schedule(10000);
            return;
        }
        // Not while a track plays: the files wait for a pause in the set
        if (anyPlayerPlaying()) {
            schedule(15000);
            return;
        }
        const QStringList rootDirs = pTrackCollectionManager->internalCollection()->getRootDirStrings();
        const QStringList namePatterns = SoundSourceProxy::getSupportedFileNamePatterns();
        const QHash<QString, QString> known320 = m_known320;
        const QSet<QString> failed = m_failed;
        connect(&m_scanWatcher,
                &QFutureWatcherBase::finished,
                this,
                &Mp3AutoConverter::scanned,
                Qt::SingleShotConnection);
        m_scanWatcher.setFuture(QtConcurrent::run([rootDirs, namePatterns, known320, failed] {
            const BackgroundWorkScope background;
            ScanResult result;
            QSet<QString> seen;
            for (const QString& rootDir : rootDirs) {
                result.directories.append(rootDir);
                QDirIterator dirs(rootDir,
                        QDir::Dirs | QDir::NoDotAndDotDot,
                        QDirIterator::Subdirectories);
                while (dirs.hasNext()) {
                    result.directories.append(dirs.next());
                }
                QDirIterator it(rootDir,
                        namePatterns,
                        QDir::Files | QDir::NoDotAndDotDot | QDir::Hidden,
                        QDirIterator::Subdirectories);
                while (it.hasNext()) {
                    const QString location = it.next();
                    const QString key = duplicatePathKey(location);
                    if (seen.contains(key) || failed.contains(key) ||
                            location.endsWith(kConvertingSuffix, Qt::CaseInsensitive)) {
                        continue;
                    }
                    seen.insert(key);
                    const QString stamp = fileStamp(it.fileInfo());
                    if (known320.value(key) == stamp ||
                            mixxx::mp3conversion::isMp3At320(location)) {
                        result.known320.insert(key, stamp);
                    } else {
                        result.candidates.append(location);
                    }
                }
            }
            return result;
        }));
    }

    // The files known as MP3 320 kbps (by size and time) are kept on disk,
    // so the start of the app does not open every MP3 again
    static QString known320CachePath() {
        return QDir(CmdlineArgs::Instance().getSettingsPath())
                .filePath(QStringLiteral("mp3_320_cache.txt"));
    }
    static QHash<QString, QString> loadKnown320() {
        QHash<QString, QString> known;
        QFile file(known320CachePath());
        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            return known;
        }
        while (!file.atEnd()) {
            const QString line = QString::fromUtf8(file.readLine()).trimmed();
            const int tab = line.lastIndexOf(QLatin1Char('\t'));
            if (tab > 0) {
                known.insert(line.left(tab), line.mid(tab + 1));
            }
        }
        return known;
    }
    static void saveKnown320(const QHash<QString, QString>& known) {
        QFile file(known320CachePath());
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate | QIODevice::Text)) {
            return;
        }
        for (auto it = known.constBegin(); it != known.constEnd(); ++it) {
            file.write((it.key() + QLatin1Char('\t') + it.value() + QLatin1Char('\n')).toUtf8());
        }
    }

    void scanned() {
        const ScanResult scan = m_scanWatcher.result();
        if (scan.known320 != m_known320) {
            saveKnown320(scan.known320);
        }
        m_known320 = scan.known320;
        // New folders are watched too
        const QStringList watched = m_watcher.directories();
        QStringList toWatch;
        for (const QString& directory : scan.directories) {
            if (!watched.contains(directory)) {
                toWatch.append(directory);
            }
        }
        if (!toWatch.isEmpty()) {
            m_watcher.addPaths(toWatch);
        }

        // Only files that stopped growing (a copy or download in progress
        // keeps changing) and are not in a deck
        const qint64 now = QDateTime::currentMSecsSinceEpoch();
        QStringList ready;
        bool waiting = false;
        QHash<QString, QString> stamps;
        for (const QString& location : scan.candidates) {
            const QFileInfo info(location);
            const QString key = duplicatePathKey(location);
            const QString stamp = fileStamp(info);
            stamps.insert(key, stamp);
            const bool stable = m_lastStamps.value(key) == stamp &&
                    now - info.lastModified().toMSecsSinceEpoch() > 5000;
            if (!stable || isLoadedInDeck(location)) {
                waiting = true;
                continue;
            }
            ready.append(location);
        }
        m_lastStamps = stamps;
        if (waiting) {
            schedule(ready.isEmpty() ? 8000 : 60000);
        }
        if (ready.isEmpty() && !waiting && !s_mp3ConversionRunning.load()) {
            // Everything is MP3 320 kbps: the extra copies of the same songs
            // go to the Recycle Bin (also at the start of the app)
            scheduleDuplicateRemoval();
        }
        if (ready.isEmpty() || s_mp3ConversionRunning.exchange(true)) {
            return;
        }
        m_ownsRunning = true;
        std::sort(ready.begin(), ready.end(), [](const QString& a, const QString& b) {
            return a.compare(b, Qt::CaseInsensitive) < 0;
        });
        qInfo() << "Conversao MP3 automatica:" << ready.size() << "arquivo(s)";
        QSqlDatabase db = mixxx::DbConnectionPooled(m_pLibrary->dbConnectionPool());
        m_plan = planMp3Conversion(ready, m_pLibrary->trackCollectionManager(), db);
        const QList<mixxx::mp3conversion::Job> jobs = m_plan.jobs;
        connect(&m_convertWatcher,
                &QFutureWatcherBase::finished,
                this,
                &Mp3AutoConverter::converted,
                Qt::SingleShotConnection);
        m_convertWatcher.setFuture(QtConcurrent::run([this, jobs] {
            const BackgroundWorkScope background;
            return runMp3Conversion(jobs, m_cancel, &m_fileIndex, &m_fileProgress, true);
        }));
    }

    void converted() {
        const QList<mixxx::mp3conversion::Result> results = m_convertWatcher.result();
        TrackCollectionManager* pTrackCollectionManager = m_pLibrary->trackCollectionManager();
        QSqlDatabase db = mixxx::DbConnectionPooled(m_pLibrary->dbConnectionPool());
        int converted = 0;
        bool newFiles = false;
        bool retry = false;
        for (int i = 0; i < results.size(); ++i) {
            const auto& job = m_plan.jobs.at(i);
            // Loaded in a deck while it was converted: next time
            if (isLoadedInDeck(job.source)) {
                QFile::remove(job.temp);
                retry = true;
                continue;
            }
            const Mp3ApplyOutcome outcome = applyMp3Conversion(job,
                    results.at(i),
                    m_plan.targets.at(i),
                    m_plan.trackIds.at(i),
                    pTrackCollectionManager,
                    db);
            if (!outcome.converted || outcome.originalKept) {
                qWarning() << "Conversao MP3 automatica: falhou" << job.source << outcome.error;
                m_failed.insert(duplicatePathKey(job.source));
            }
            converted += outcome.converted ? 1 : 0;
            newFiles = newFiles || outcome.newFileOutsideLibrary;
        }
        for (int i = static_cast<int>(results.size()); i < m_plan.jobs.size(); ++i) {
            QFile::remove(m_plan.jobs.at(i).temp);
        }
        m_plan = {};
        m_ownsRunning = false;
        s_mp3ConversionRunning.store(false);
        qInfo() << "Conversao MP3 automatica:" << converted << "convertido(s)";
        m_pLibrary->slotRefreshLibraryModels();
        if (newFiles && !pTrackCollectionManager->isLibraryScanActive()) {
            // The new MP3s enter the library; the scan checks again at its end
            pTrackCollectionManager->startLibraryScan();
        } else if (retry) {
            schedule(60000);
        } else {
            scheduleDuplicateRemoval();
        }
    }

    void scheduleDuplicateRemoval() {
        QTimer::singleShot(0, this, [] {
            QmlLibraryProxy::runDuplicateRemoval(true);
        });
    }

    Library* const m_pLibrary;
    QFileSystemWatcher m_watcher;
    QTimer m_checkTimer;
    QFutureWatcher<ScanResult> m_scanWatcher;
    QFutureWatcher<QList<mixxx::mp3conversion::Result>> m_convertWatcher;
    QHash<QString, QString> m_known320;
    QHash<QString, QString> m_lastStamps;
    QSet<QString> m_failed;
    Mp3Plan m_plan;
    std::atomic<bool> m_cancel{false};
    std::atomic<int> m_fileIndex{0};
    std::atomic<int> m_fileProgress{0};
    bool m_ownsRunning = false;
};

QPointer<Mp3AutoConverter> s_pMp3AutoConverter;

} // namespace

void QmlLibraryProxy::migrateCueColorsToCitrus() {
    if (!s_pLibrary) {
        return;
    }
    const QString marker = QDir(CmdlineArgs::Instance().getSettingsPath())
                                   .filePath(QStringLiteral("citrus_cue_colors_v1"));
    if (QFileInfo::exists(marker)) {
        return;
    }
    QSqlDatabase db = mixxx::DbConnectionPooled(s_pLibrary->dbConnectionPool());
    QSqlQuery select(db);
    if (!select.exec(QStringLiteral(
                "SELECT id, track_id, color FROM cues WHERE hotcue >= 0 "
                "ORDER BY track_id, hotcue"))) {
        qWarning() << "Cores citricas: falha ao ler os cues" << select.lastError();
        return;
    }
    struct Change {
        int id;
        mixxx::RgbColor::code_t color;
    };
    QList<Change> changes;
    int lastTrack = -1;
    QList<mixxx::RgbColor> taken;
    while (select.next()) {
        const int trackId = select.value(1).toInt();
        if (trackId != lastTrack) {
            lastTrack = trackId;
            taken.clear();
        }
        const auto oldCode = static_cast<mixxx::RgbColor::code_t>(
                select.value(2).toLongLong() & 0xFFFFFF);
        const mixxx::RgbColor color = mixxx::PredefinedColorPalettes::citrusColor(
                mixxx::RgbColor(oldCode), taken);
        taken.append(color);
        if (static_cast<mixxx::RgbColor::code_t>(color) != oldCode) {
            changes.append({select.value(0).toInt(), static_cast<mixxx::RgbColor::code_t>(color)});
        }
    }
    // The reading must end first: SQLite does not commit while a statement
    // is still open
    select.finish();
    if (!db.transaction()) {
        qWarning() << "Cores citricas: sem transacao" << db.lastError();
        return;
    }
    QSqlQuery update(db);
    update.prepare(QStringLiteral("UPDATE cues SET color = :color WHERE id = :id"));
    for (const Change& change : std::as_const(changes)) {
        update.bindValue(QStringLiteral(":color"), static_cast<qint64>(change.color));
        update.bindValue(QStringLiteral(":id"), change.id);
        if (!update.exec()) {
            qWarning() << "Cores citricas: falha ao gravar" << update.lastError();
            db.rollback();
            return;
        }
    }
    update.finish();
    if (!db.commit()) {
        qWarning() << "Cores citricas: falha ao confirmar" << db.lastError();
        db.rollback();
        return;
    }
    QFile file(marker);
    if (file.open(QIODevice::WriteOnly)) {
        file.write("1");
    }
    qInfo() << "Cores citricas:" << changes.size() << "hot cue(s) recoloridos";
}

void QmlLibraryProxy::updateAutoMp3Conversion() {
    // Off: the files of the folders are only converted (and the extra
    // copies only deleted) when the user asks, from the menu
    delete s_pMp3AutoConverter.data();
}

void QmlLibraryProxy::convertFolderToMp3() {
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary) {
        return;
    }
    TrackCollectionManager* pTrackCollectionManager = s_pLibrary->trackCollectionManager();
    VERIFY_OR_DEBUG_ASSERT(pTrackCollectionManager) {
        return;
    }
    const QString dialogTitle = tr("Convert to MP3 320 kbps");
    const QStringList rootDirs = pTrackCollectionManager->internalCollection()->getRootDirStrings();
    if (rootDirs.isEmpty()) {
        QMessageBox::information(nullptr,
                dialogTitle,
                tr("The library has no music folders yet."));
        return;
    }

    // 1. The music files of the folders that are not MP3 320 kbps
    std::atomic<bool> cancel{false};
    std::atomic<int> filesFound{0};
    const QStringList namePatterns = SoundSourceProxy::getSupportedFileNamePatterns();
    QStringList sources;
    {
        QProgressDialog progress(
                tr("Searching for tracks in the library folders..."), tr("Cancel"), 0, 0);
        progress.setWindowTitle(dialogTitle);
        progress.setWindowModality(Qt::ApplicationModal);
        progress.setMinimumDuration(0);
        progress.setAutoClose(false);
        progress.setAutoReset(false);
        QFutureWatcher<QStringList> watcher;
        QEventLoop loop;
        connect(&watcher, &QFutureWatcherBase::finished, &loop, &QEventLoop::quit);
        connect(&progress, &QProgressDialog::canceled, &progress, [&cancel] {
            cancel.store(true);
        });
        QTimer timer;
        connect(&timer, &QTimer::timeout, &progress, [&progress, &filesFound] {
            progress.setLabelText(tr("Searching for tracks in the library folders... %1 files")
                            .arg(filesFound.load()));
        });
        watcher.setFuture(QtConcurrent::run([rootDirs, namePatterns, &cancel, &filesFound] {
            QStringList found;
            QSet<QString> seen;
            for (const QString& rootDir : rootDirs) {
                QDirIterator it(rootDir,
                        namePatterns,
                        QDir::Files | QDir::NoDotAndDotDot | QDir::Hidden,
                        QDirIterator::Subdirectories);
                while (it.hasNext() && !cancel.load()) {
                    const QString location = it.next();
                    const QString key = duplicatePathKey(location);
                    if (seen.contains(key) ||
                            location.endsWith(kConvertingSuffix, Qt::CaseInsensitive)) {
                        continue;
                    }
                    seen.insert(key);
                    filesFound.fetch_add(1);
                    if (!mixxx::mp3conversion::isMp3At320(location)) {
                        found.append(location);
                    }
                }
            }
            return found;
        }));
        timer.start(100);
        progress.show();
        if (!watcher.isFinished()) {
            loop.exec();
        }
        timer.stop();
        disconnect(&progress, &QProgressDialog::canceled, &progress, nullptr);
        progress.close();
        if (cancel.load()) {
            qInfo() << "Conversao MP3: busca cancelada";
            return;
        }
        sources = watcher.result();
    }
    std::sort(sources.begin(), sources.end(), [](const QString& a, const QString& b) {
        return a.compare(b, Qt::CaseInsensitive) < 0;
    });
    if (sources.isEmpty()) {
        QMessageBox::information(nullptr,
                dialogTitle,
                tr("All %1 tracks in the folders are already MP3 320 kbps.")
                        .arg(filesFound.load()));
        return;
    }

    QStringList details;
    for (const QString& source : std::as_const(sources)) {
        details << QDir::toNativeSeparators(source);
    }
    QMessageBox confirm(QMessageBox::Warning,
            dialogTitle,
            tr("Convert %n file(s) to MP3 320 kbps?", "", static_cast<int>(sources.size())),
            QMessageBox::Yes | QMessageBox::No);
    confirm.setInformativeText(tr(
            "Each file becomes an MP3 320 kbps in the same folder, with its tags and cover art. Library tracks keep their hot cues, loops, grid, key, color, rating, playlists, crates and history. When the conversions finish, you choose whether the original files go to the Recycle Bin or stay. Decks playing these tracks stop and are emptied.\n\nThe list is in the details."));
    confirm.setDetailedText(details.join(QChar('\n')));
    confirm.setDefaultButton(QMessageBox::No);
    if (confirm.exec() != QMessageBox::Yes) {
        qInfo() << "Conversao MP3: cancelada";
        return;
    }

    // 2. Stop and eject the decks with a file that will be converted
    for (const QString& source : std::as_const(sources)) {
        if (!isLoadedInDeck(source)) {
            continue;
        }
        const QString key = duplicatePathKey(source);
        const QMap<QString, TrackPointer> loadedTracks = PlayerInfo::instance().getLoadedTracks();
        for (auto it = loadedTracks.constBegin(); it != loadedTracks.constEnd(); ++it) {
            if (it.value() && duplicatePathKey(it.value()->getLocation()) == key) {
                ControlObject::set(ConfigKey(it.key(), "stop"), 1.0);
                ControlObject::set(ConfigKey(it.key(), "eject"), 1.0);
                ControlObject::set(ConfigKey(it.key(), "eject"), 0.0);
            }
        }
    }
    if (s_mp3ConversionRunning.exchange(true)) {
        QMessageBox::information(nullptr,
                dialogTitle,
                tr("The automatic conversion is running. Try again in a moment."));
        return;
    }
    QSqlDatabase db = mixxx::DbConnectionPooled(s_pLibrary->dbConnectionPool());
    const Mp3Plan plan = planMp3Conversion(sources, pTrackCollectionManager, db);

    // 3. Convert, one file after the other, in a worker thread
    cancel.store(false);
    std::atomic<int> fileIndex{0};
    std::atomic<int> fileProgress{0};
    QList<mixxx::mp3conversion::Result> results;
    {
        const QList<mixxx::mp3conversion::Job>& jobs = plan.jobs;
        const int count = static_cast<int>(jobs.size());
        QProgressDialog progress(tr("Converting..."), tr("Cancel"), 0, count * 1000);
        progress.setWindowTitle(dialogTitle);
        progress.setWindowModality(Qt::ApplicationModal);
        progress.setMinimumDuration(0);
        progress.setAutoClose(false);
        progress.setAutoReset(false);
        QFutureWatcher<QList<mixxx::mp3conversion::Result>> watcher;
        QEventLoop loop;
        connect(&watcher, &QFutureWatcherBase::finished, &loop, &QEventLoop::quit);
        connect(&progress, &QProgressDialog::canceled, &progress, [&cancel] {
            cancel.store(true);
        });
        QTimer timer;
        connect(&timer,
                &QTimer::timeout,
                &progress,
                [&progress, &fileIndex, &fileProgress, &jobs, count] {
                    const int index = std::min(fileIndex.load(), count - 1);
                    progress.setValue(index * 1000 + fileProgress.load());
                    progress.setLabelText(tr("Converting %1 of %2 to MP3 320 kbps:\n%3")
                                    .arg(index + 1)
                                    .arg(count)
                                    .arg(QFileInfo(jobs.at(index).source).fileName()));
                });
        watcher.setFuture(QtConcurrent::run([&jobs, &cancel, &fileIndex, &fileProgress] {
            return runMp3Conversion(jobs, cancel, &fileIndex, &fileProgress);
        }));
        timer.start(100);
        progress.show();
        if (!watcher.isFinished()) {
            loop.exec();
        }
        timer.stop();
        disconnect(&progress, &QProgressDialog::canceled, &progress, nullptr);
        progress.close();
        results = watcher.result();
    }

    // 4. Delete the originals? Only asked when something was converted
    int ready = 0;
    for (const auto& result : std::as_const(results)) {
        ready += result.ok ? 1 : 0;
    }
    bool deleteOriginals = false;
    if (ready > 0) {
        QMessageBox ask(QMessageBox::Question,
                dialogTitle,
                tr("%n file(s) converted to MP3 320 kbps.", "", ready),
                QMessageBox::Yes | QMessageBox::No);
        ask.setInformativeText(tr(
                "Delete the original files (lower bitrate)? They go to the Recycle Bin and can be restored from there.\n\nYes: only the MP3 320 kbps stays.\nNo: both stay in the folder; the library track uses the MP3 320 kbps and the original is added as another track on the next scan."));
        ask.button(QMessageBox::Yes)->setText(tr("Delete originals"));
        ask.button(QMessageBox::No)->setText(tr("Keep originals"));
        ask.setDefaultButton(QMessageBox::No);
        deleteOriginals = ask.exec() == QMessageBox::Yes;
    }
    // Keeping an MP3 original: its new MP3 needs a name of its own
    QStringList targets = plan.targets;
    if (!deleteOriginals) {
        QSet<QString> taken;
        for (const QString& target : std::as_const(targets)) {
            taken.insert(duplicatePathKey(target));
        }
        for (int i = 0; i < targets.size(); ++i) {
            if (duplicatePathKey(targets.at(i)) == duplicatePathKey(plan.jobs.at(i).source)) {
                targets[i] = freeMp3Target(plan.jobs.at(i).source, &taken, false);
            }
        }
    }
    qInfo() << "Conversao MP3: originais" << (deleteOriginals ? "apagados" : "mantidos");

    // 5. Each MP3 in its place
    int converted = 0;
    bool keptOriginals = false;
    QStringList failed;
    QStringList notDeleted;
    bool newFilesOutsideLibrary = false;
    for (int i = 0; i < results.size(); ++i) {
        const auto& job = plan.jobs.at(i);
        const Mp3ApplyOutcome outcome = applyMp3Conversion(job,
                results.at(i),
                targets.at(i),
                plan.trackIds.at(i),
                pTrackCollectionManager,
                db,
                deleteOriginals);
        if (!outcome.converted) {
            failed << QStringLiteral("%1 (%2)").arg(
                    QDir::toNativeSeparators(job.source), outcome.error);
            continue;
        }
        ++converted;
        if (deleteOriginals && outcome.originalKept) {
            notDeleted << QDir::toNativeSeparators(job.source);
        }
        keptOriginals = keptOriginals || !deleteOriginals;
        newFilesOutsideLibrary = newFilesOutsideLibrary || outcome.newFileOutsideLibrary;
    }
    // Conversions stopped by Cancelar leave no MP3 behind
    for (int i = static_cast<int>(results.size()); i < plan.jobs.size(); ++i) {
        QFile::remove(plan.jobs.at(i).temp);
    }
    s_mp3ConversionRunning.store(false);
    s_pLibrary->slotRefreshLibraryModels();
    // New MP3s outside the library and kept originals enter the library
    if (newFilesOutsideLibrary || keptOriginals) {
        rescanLibrary();
    }
    qInfo().noquote() << QStringLiteral(
            "Conversao MP3: %1 convertido(s), %2 falha(s), %3 original(is) mantido(s)")
                                 .arg(converted)
                                 .arg(failed.size())
                                 .arg(notDeleted.size());

    QString text = tr("%n file(s) converted to MP3 320 kbps.", "", converted);
    if (cancel.load()) {
        text += QChar(' ') + tr("The conversion was stopped before the end.");
    }
    QStringList problems;
    if (!failed.isEmpty()) {
        problems << tr("Not converted (the original stays):") << failed << QString();
    }
    if (!notDeleted.isEmpty()) {
        problems << tr("Converted, but the original could not be deleted:") << notDeleted;
    }
    QMessageBox box(problems.isEmpty() ? QMessageBox::Information : QMessageBox::Warning,
            dialogTitle,
            text,
            QMessageBox::Ok);
    if (!problems.isEmpty()) {
        box.setInformativeText(tr("Some files had problems; see the details."));
        box.setDetailedText(problems.join(QChar('\n')));
    }
    box.exec();
}

void QmlLibraryProxy::createBackup() {
    const UserSettingsPointer pConfig = QmlConfigProxy::get();
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary && pConfig) {
        return;
    }
    const QString title = tr("Back up");
    const QString folder = QDir(mixxx::settingsbackup::backupRoot())
                                   .filePath(QStringLiteral("Backup %1")
                                                     .arg(QDateTime::currentDateTime().toString(
                                                             QStringLiteral("yyyy-MM-dd HH-mm"))));
    if (!QDir().mkpath(folder)) {
        QMessageBox::warning(nullptr,
                title,
                tr("Could not create the folder %1").arg(QDir::toNativeSeparators(folder)));
        return;
    }
    pConfig->save();
    // A consistent copy of the database while the app uses it
    const QString databaseCopy = QDir(folder).filePath(QStringLiteral("mixxxdb.sqlite"));
    QFile::remove(databaseCopy);
    QSqlDatabase db = mixxx::DbConnectionPooled(s_pLibrary->dbConnectionPool());
    QSqlQuery vacuum(db);
    bool ok = vacuum.exec(QStringLiteral("VACUUM INTO '%1'")
                    .arg(QString(databaseCopy).replace(QChar('\''), QStringLiteral("''"))));
    if (!ok) {
        qWarning() << "Backup: VACUUM INTO falhou, copiando o arquivo" << vacuum.lastError();
        ok = QFile::copy(QDir(pConfig->getSettingsPath()).filePath(
                                 QStringLiteral("mixxxdb.sqlite")),
                databaseCopy);
    }
    ok = mixxx::settingsbackup::copySettings(pConfig->getSettingsPath(), folder, false) && ok;
    qInfo().noquote() << QStringLiteral("Backup %1 em %2")
                                 .arg(ok ? QStringLiteral("salvo")
                                         : QStringLiteral("salvo com falhas"),
                                         QDir::toNativeSeparators(folder));
    QMessageBox box(ok ? QMessageBox::Information : QMessageBox::Warning,
            title,
            ok ? tr("Backup saved to:\n%1").arg(QDir::toNativeSeparators(folder))
               : tr("The backup was saved to %1, but some files were not copied.")
                         .arg(QDir::toNativeSeparators(folder)),
            QMessageBox::Ok);
    box.setInformativeText(tr(
            "Library (grids, cues, loops, playlists, crates, history), preferences, audio, effects and controller mappings. To go back to it: LIBRARY > Restore backup."));
    QPushButton* pOpen = box.addButton(tr("Open folder"), QMessageBox::ActionRole);
    box.exec();
    if (box.clickedButton() == pOpen) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(folder));
    }
}

void QmlLibraryProxy::restoreBackup() {
    const UserSettingsPointer pConfig = QmlConfigProxy::get();
    VERIFY_OR_DEBUG_ASSERT(pConfig) {
        return;
    }
    const QString title = tr("Restore backup");
    QDir().mkpath(mixxx::settingsbackup::backupRoot());
    const QString folder = QFileDialog::getExistingDirectory(nullptr,
            tr("Choose the backup folder"),
            mixxx::settingsbackup::backupRoot());
    if (folder.isEmpty()) {
        return;
    }
    if (!mixxx::settingsbackup::isBackupFolder(folder)) {
        QMessageBox::warning(nullptr,
                title,
                tr("%1 is not a TRACK IDJ backup folder (the file mixxxdb.sqlite is missing).")
                        .arg(QDir::toNativeSeparators(folder)));
        return;
    }
    if (QMessageBox::question(nullptr,
                title,
                tr("Restore the backup %1?\n\nThe current library, playlists and settings will be replaced by the backup's the next time the app opens. Before that, a copy of the current state is kept in \"Before restore\" in the backups folder.")
                        .arg(QFileInfo(folder).fileName()),
                QMessageBox::Ok | QMessageBox::Cancel,
                QMessageBox::Cancel) != QMessageBox::Ok) {
        return;
    }
    QFile marker(mixxx::settingsbackup::pendingRestoreFile(pConfig->getSettingsPath()));
    if (!marker.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(nullptr, title, tr("Could not schedule the restore."));
        return;
    }
    marker.write(QDir::cleanPath(folder).toUtf8());
    marker.close();
    qInfo().noquote() << QStringLiteral("Restaurar backup: agendado %1 para a proxima abertura")
                                 .arg(QDir::toNativeSeparators(folder));
    QMessageBox::information(nullptr,
            title,
            tr("Done. Close and reopen the app to finish the restore."));
}

bool QmlLibraryProxy::enginePrimeExportAvailable() const {
#ifdef __ENGINEPRIME__
    return true;
#else
    return false;
#endif
}

void QmlLibraryProxy::exportLibrary() {
#ifdef __ENGINEPRIME__
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary) {
        return;
    }
    emit s_pLibrary->exportLibrary();
#endif
}

void QmlLibraryProxy::rescanLibrary() {
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary) {
        return;
    }
    if (libraryScanActive()) {
        return;
    }
    TrackCollectionManager* pTrackCollectionManager =
            s_pLibrary->trackCollectionManager();
    VERIFY_OR_DEBUG_ASSERT(pTrackCollectionManager) {
        return;
    }
    pTrackCollectionManager->startLibraryScan();
}

void QmlLibraryProxy::searchInCurrentView() {
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary) {
        return;
    }
    s_pLibrary->slotSearchInCurrentView();
}

void QmlLibraryProxy::searchInTracksLibrary() {
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary) {
        return;
    }
    s_pLibrary->slotSearchInAllTracks();
}

void QmlLibraryProxy::showAutoDJ() {
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary) {
        return;
    }
    s_pLibrary->showAutoDJ();
}

bool QmlLibraryProxy::showFeature(const QString& featureClassName) {
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary) {
        return false;
    }
    return s_pLibrary->showFeature(featureClassName);
}

QString QmlLibraryProxy::deckHotcueLabel(
        QmlTrackProxy* track,
        int hotcueNumber) const {
    const CuePointer pCue = findDeckHotcue(track, hotcueNumber);
    return pCue ? pCue->getDisplayLabel() : QString();
}

bool QmlLibraryProxy::setDeckHotcueLabel(
        QmlTrackProxy* track,
        int hotcueNumber,
        const QString& label) {
    const CuePointer pCue = findDeckHotcue(track, hotcueNumber);
    if (!pCue) {
        return false;
    }
    pCue->setLabel(label);
    return true;
}

bool QmlLibraryProxy::setDeckHotcueType(
        QmlTrackProxy* track,
        const QString& group,
        int hotcueNumber,
        const QString& action) {
    const CuePointer pCue = findDeckHotcue(track, hotcueNumber);
    if (!pCue) {
        return false;
    }

    UserSettingsPointer pConfig = QmlConfigProxy::get();
    VERIFY_OR_DEBUG_ASSERT(pConfig) {
        return false;
    }

    const TrackPointer pTrack = track->internal();
    if (action == QStringLiteral("standard")) {
        if (pCue->getType() != mixxx::CueType::HotCue) {
            updateCueTypeAndColorIfDefault(pConfig, pCue, mixxx::CueType::HotCue);
        }
        return true;
    }

    if (action == QStringLiteral("loop-auto")) {
        Cue::StartAndEndPositions cueStartEnd = pCue->getStartAndEndPosition();
        if (pCue->getType() == mixxx::CueType::Jump) {
            const auto endPosition = cueStartEnd.endPosition;
            if (cueStartEnd.endPosition < cueStartEnd.startPosition) {
                cueStartEnd.endPosition = cueStartEnd.startPosition;
                cueStartEnd.startPosition = endPosition;
            }
            pCue->setStartAndEndPosition(cueStartEnd.startPosition, cueStartEnd.endPosition);
        }
        if (!cueStartEnd.endPosition.isValid() ||
                cueStartEnd.endPosition <= cueStartEnd.startPosition) {
            const double beatloopSize = ControlObject::get(
                    ConfigKey(group, QStringLiteral("beatloop_size")));
            const mixxx::BeatsPointer pBeats = pTrack->getBeats();
            if (beatloopSize <= 0 || !pBeats) {
                return false;
            }
            const auto position = pBeats->findNBeatsFromPosition(
                    cueStartEnd.startPosition, beatloopSize);
            if (position <= pCue->getPosition()) {
                return false;
            }
            pCue->setEndPosition(position);
        }
        updateCueTypeAndColorIfDefault(pConfig, pCue, mixxx::CueType::Loop);
        return true;
    }

    if (action == QStringLiteral("loop-manual")) {
        if (pCue->getType() == mixxx::CueType::Jump &&
                pCue->getPosition() > pCue->getEndPosition()) {
            Cue::StartAndEndPositions cueStartEnd = pCue->getStartAndEndPosition();
            const auto endPosition = cueStartEnd.endPosition;
            cueStartEnd.endPosition = cueStartEnd.startPosition;
            cueStartEnd.startPosition = endPosition;
            pCue->setStartAndEndPosition(cueStartEnd.startPosition, cueStartEnd.endPosition);
        }
        const auto newPosition = getCurrentPlayPositionWithQuantize(pTrack, group);
        if (newPosition <= pCue->getPosition()) {
            return false;
        }
        pCue->setEndPosition(newPosition);
        updateCueTypeAndColorIfDefault(pConfig, pCue, mixxx::CueType::Loop);
        return true;
    }

    if (action == QStringLiteral("jump-auto")) {
        Cue::StartAndEndPositions cueStartEnd = pCue->getStartAndEndPosition();
        if (pCue->getType() == mixxx::CueType::Loop ||
                pCue->getType() == mixxx::CueType::Jump) {
            const auto endPosition = cueStartEnd.endPosition;
            cueStartEnd.endPosition = cueStartEnd.startPosition;
            cueStartEnd.startPosition = endPosition;
        }
        if (!cueStartEnd.endPosition.isValid()) {
            const auto newPosition = getCurrentPlayPositionWithQuantize(pTrack, group);
            if (std::abs(newPosition - cueStartEnd.startPosition) <=
                    kMinimumAudibleLoopSizeFrames) {
                return false;
            }
            cueStartEnd.endPosition = newPosition;
        }
        pCue->setStartAndEndPosition(cueStartEnd.startPosition, cueStartEnd.endPosition);
        updateCueTypeAndColorIfDefault(pConfig, pCue, mixxx::CueType::Jump);
        return true;
    }

    if (action == QStringLiteral("jump-manual")) {
        Cue::StartAndEndPositions cueStartEnd = pCue->getStartAndEndPosition();
        const auto newPosition = getCurrentPlayPositionWithQuantize(pTrack, group);
        if (newPosition == cueStartEnd.startPosition) {
            return false;
        }
        cueStartEnd.endPosition = newPosition;
        pCue->setStartAndEndPosition(cueStartEnd.startPosition, cueStartEnd.endPosition);
        updateCueTypeAndColorIfDefault(pConfig, pCue, mixxx::CueType::Jump);
        return true;
    }

    return false;
}

QmlLibraryProxy::JumpDirection QmlLibraryProxy::deckHotcueJumpDirection(
        QmlTrackProxy* track,
        const QString& group,
        int hotcueNumber) const {
    const CuePointer pCue = findDeckHotcue(track, hotcueNumber);
    if (!pCue) {
        return JumpDirection::Impossible;
    }

    if (pCue->getType() == mixxx::CueType::HotCue) {
        const Cue::StartAndEndPositions cueStartEnd = pCue->getStartAndEndPosition();
        auto newPosition = cueStartEnd.endPosition;
        if (!newPosition.isValid()) {
            newPosition = getCurrentPlayPositionWithQuantize(track->internal(), group);
        }
        if (!newPosition.isValid() ||
                std::abs(newPosition - cueStartEnd.startPosition) <=
                        kMinimumAudibleLoopSizeFrames) {
            return JumpDirection::Impossible;
        }
        return newPosition < cueStartEnd.startPosition
                ? JumpDirection::Forward
                : JumpDirection::Backward;
    }

    const bool isForward = pCue->getType() != mixxx::CueType::Jump ||
            pCue->getPosition() > pCue->getEndPosition();
    return isForward ? JumpDirection::Forward : JumpDirection::Backward;
}

void QmlLibraryProxy::cleanupDeckHotcuePopup(
        QmlTrackProxy* track,
        int hotcueNumber) {
    const CuePointer pCue = findDeckHotcue(track, hotcueNumber);
    if (pCue &&
            pCue->getType() == mixxx::CueType::HotCue &&
            pCue->getEndPosition().isValid()) {
        pCue->setEndPosition(mixxx::audio::FramePos());
    }
}

// static
QmlLibraryProxy* QmlLibraryProxy::create(QQmlEngine* pQmlEngine, QJSEngine* pJsEngine) {
    // The implementation of this method is mostly taken from the code example
    // that shows the replacement for `qmlRegisterSingletonInstance()` when
    // using `QML_SINGLETON`.
    // https://doc.qt.io/qt-6/qqmlengine.html#QML_SINGLETON

    // The instance has to exist before it is used. We cannot replace it.
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary) {
        qWarning() << "Library hasn't been registered yet";
        return nullptr;
    }
    return new QmlLibraryProxy(pQmlEngine);
}

QmlLibraryProxy::AddResult QmlLibraryProxy::addSource(
        const QUrl& newPath) {
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary) {
        qWarning() << "Library hasn't been registered yet!";
        return QmlLibraryProxy::AddResult::InvalidOrMissingDirectory;
    }
    QDir directory(newPath.toLocalFile());
    Sandbox::createSecurityTokenForDir(directory);
    return static_cast<QmlLibraryProxy::AddResult>(
            s_pLibrary->trackCollectionManager()->addDirectory(
                    mixxx::FileInfo(newPath.toLocalFile())));
}

QmlLibraryProxy::RemoveResult QmlLibraryProxy::removeSource(
        const QUrl& oldPath, SourceRemovalType removalType) {
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary) {
        qWarning() << "Library hasn't been registered yet!";
        return QmlLibraryProxy::RemoveResult::NotFound;
    }

    DirectoryDAO::RemoveResult result =
            s_pLibrary->trackCollectionManager()->removeDirectory(
                    mixxx::FileInfo(oldPath.toLocalFile()));
    if (result != DirectoryDAO::RemoveResult::Ok) {
        return static_cast<QmlLibraryProxy::RemoveResult>(result);
    }

    switch (removalType) {
    case SourceRemovalType::KeepTracks:
        break;
    case SourceRemovalType::HideTracks:
        // Mark all tracks in this directory as deleted but DON'T purge them
        // in case the user re-adds them manually.
        s_pLibrary->trackCollectionManager()->hideAllTracks(oldPath.toLocalFile());
        break;
    case SourceRemovalType::PurgeTracks:
        // The user requested that we purge all metadata.
        s_pLibrary->trackCollectionManager()->purgeAllTracks(oldPath.toLocalFile());
        break;
    default:
        DEBUG_ASSERT(!"unreachable");
    }
    return static_cast<QmlLibraryProxy::RemoveResult>(result);
}

QmlLibraryProxy::RelocateResult QmlLibraryProxy::relinkSource(
        const QUrl& oldPath, const QUrl& newPath) {
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary) {
        qWarning() << "Library hasn't been registered yet!";
        return QmlLibraryProxy::RelocateResult::SqlError;
    }
    return static_cast<QmlLibraryProxy::RelocateResult>(
            s_pLibrary->trackCollectionManager()->relocateDirectory(
                    oldPath.toLocalFile(), newPath.toLocalFile()));
}

// Static
qsizetype QmlLibraryProxy::sources_count(QQmlListProperty<QmlLibrarySource>* pList) {
    VERIFY_OR_DEBUG_ASSERT(pList && pList->object && s_pLibrary) {
        return 0;
    }
    return s_pLibrary->trackCollectionManager()
            ->internalCollection()
            ->getRootDirectories()
            .size();
}

// Static
QmlLibrarySource* QmlLibraryProxy::sources_at(
        QQmlListProperty<QmlLibrarySource>* pList, qsizetype index) {
    VERIFY_OR_DEBUG_ASSERT(pList && pList->object) {
        return nullptr;
    }
    VERIFY_OR_DEBUG_ASSERT(s_pLibrary) {
        return nullptr;
    }
    return make_qml_owned<QmlLibrarySource>(
            s_pLibrary->trackCollectionManager()
                    ->internalCollection()
                    ->getRootDirectories()
                    .at(index));
}

// Static
void QmlLibraryProxy::sources_clear(QQmlListProperty<QmlLibrarySource>*) {
    DEBUG_ASSERT(!"unsupported operation");
}

} // namespace qml
} // namespace mixxx

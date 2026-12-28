#include "qml/qmlpreparation.h"

#include <QCryptographicHash>
#include <QDate>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QPainter>
#include <QQuickWindow>
#include <QRegularExpression>
#include <QSqlError>
#include <QSqlQuery>
#include <QStandardPaths>
#include <QStorageInfo>
#include <QtConcurrentRun>
#include <algorithm>
#include <cmath>

#include "control/controlobject.h"
#include "control/controlproxy.h"
#include "library/library.h"
#include "library/overviewcache.h"
#include "library/queryutil.h"
#include "library/trackcollection.h"
#include "library/trackcollectionmanager.h"
#include "mixer/playerinfo.h"
#include "mixer/playermanager.h"
#include "moc_qmlpreparation.cpp"
#include "qml/asyncimageprovider.h"
#include "qml/qmlconfigproxy.h"
#include "qml/qmllibraryproxy.h"
#include "track/cue.h"
#include "track/globaltrackcache.h"
#include "track/gridconfidence.h"
#include "track/keyutils.h"
#include "track/track.h"
#include "track/trackstructure.h"
#include "util/anyplayerplaying.h"
#include "waveform/overviewtype.h"
#include "waveform/renderers/waveformsignalcolors.h"

// After the others: its macros would break them
#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace mixxx {
namespace qml {

namespace {

const QString kGroup = QStringLiteral("[Preparation]");
const QString kDeck = QStringLiteral("[Channel1]");
const QString kPreviewDeck = QStringLiteral("[PreviewDeck1]");
constexpr int kPads = 8;
/// From here on the grid of a track is fine
constexpr int kGoodGrid = 85;

const QStringList kDefaultTags = {QStringLiteral("Warm up"),
        QStringLiteral("Peak"),
        QStringLiteral("Deep"),
        QStringLiteral("Vocal"),
        QStringLiteral("Melodic"),
        QStringLiteral("Classic"),
        QStringLiteral("Opener")};
const QStringList kPhraseNames = {QString(),
        QStringLiteral("INTRO"),
        QStringLiteral("UP"),
        QStringLiteral("DROP"),
        QStringLiteral("DOWN"),
        QStringLiteral("OUTRO")};

double get(const QString& group, const char* key) {
    return ControlObject::get(ConfigKey(group, QString::fromLatin1(key)));
}

void set(const QString& group, const char* key, double value) {
    ControlObject::set(ConfigKey(group, QString::fromLatin1(key)), value);
}

void press(const QString& group, const char* key) {
    set(group, key, 1.0);
    set(group, key, 0.0);
}

UserSettingsPointer settings() {
    return QmlConfigProxy::get();
}

TrackCollectionManager* collections() {
    Library* pLibrary = QmlLibraryProxy::get();
    return pLibrary ? pLibrary->trackCollectionManager() : nullptr;
}

QString toJson(const QJsonArray& array) {
    return QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact));
}

bool run(QSqlQuery& query, const char* what) {
    if (query.exec()) {
        return true;
    }
    qWarning() << "Preparation:" << what << query.lastError().text();
    return false;
}

/// Where the copies go when the DJ has not chosen another folder
QString baseFolder() {
    return QDir(QStandardPaths::writableLocation(QStandardPaths::MusicLocation))
            .filePath(QStringLiteral("Prepared"));
}

/// A pen drive: the library keeps playing the original when it is unplugged
bool isRemovable(const QString& path) {
#ifdef Q_OS_WIN
    const QString root = QDir::toNativeSeparators(path.left(2)) + QLatin1Char('\\');
    return GetDriveTypeW(reinterpret_cast<LPCWSTR>(root.utf16())) == DRIVE_REMOVABLE;
#else
    Q_UNUSED(path);
    return false;
#endif
}

BeatsPointer markEdited(const BeatsPointer& pBeats) {
    const QString marker = QStringLiteral("edited=1");
    const QString version = pBeats->getSubVersion();
    if (version.split(QChar('|')).contains(marker)) {
        return pBeats;
    }
    return pBeats->withSubVersion(version.isEmpty() ? marker : version + QChar('|') + marker);
}

/// Copies and reads the copy back. The original is only read.
bool copyFile(const QString& from, const QString& to) {
    QFile source(from);
    QFile target(to);
    if (!source.open(QIODevice::ReadOnly) ||
            !target.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        return false;
    }
    constexpr qint64 kChunk = 512 * 1024;
    QCryptographicHash read(QCryptographicHash::Md5);
    while (!source.atEnd()) {
        const QByteArray data = source.read(kChunk);
        if (data.isEmpty() || target.write(data) != data.size()) {
            target.remove();
            return false;
        }
        read.addData(data);
    }
    const bool complete = target.flush() && source.error() == QFileDevice::NoError;
    target.close();
    QCryptographicHash written(QCryptographicHash::Md5);
    if (!complete || !target.open(QIODevice::ReadOnly) || !written.addData(&target) ||
            written.result() != read.result()) {
        target.remove();
        return false;
    }
    return true;
}

/// "song.mp3", or "song (2).mp3" when there is already one: nothing is
/// ever written over
QString freePath(const QString& folder, const QString& fileName) {
    const QFileInfo info(fileName);
    QString path = QDir(folder).filePath(fileName);
    for (int i = 2; QFile::exists(path) && i < 1000; ++i) {
        path = QDir(folder).filePath(QStringLiteral("%1 (%2).%3")
                        .arg(info.completeBaseName(), QString::number(i), info.suffix()));
    }
    return path;
}

} // namespace

// ------------------------------------------------------------- the list

PreparationTracks::PreparationTracks(QObject* parent)
        : QAbstractListModel(parent) {
}

int PreparationTracks::rowCount(const QModelIndex& parent) const {
    return parent.isValid() ? 0 : static_cast<int>(m_rows.size());
}

int PreparationTracks::gridOf(const PreparationRow& row) {
    if (row.grid != -2) {
        return row.grid;
    }
    row.grid = -1;
    const QString lines = gridconfidence::read(
            settings(), gridconfidence::kGrid, QString::number(row.id));
    int good = 0;
    int total = 0;
    for (const auto& line : QStringView(lines).split(QChar('\n'), Qt::SkipEmptyParts)) {
        const auto parts = line.split(QChar(' '), Qt::SkipEmptyParts);
        const int kicks = parts.size() >= 2 ? parts[1].toInt() : 0;
        if (kicks > 0) {
            ++total;
            good += kicks >= 3 ? 1 : 0;
        }
    }
    if (total >= 8) {
        row.grid = static_cast<int>(std::lround(100.0 * good / total));
    }
    return row.grid;
}

QString PreparationTracks::todo(const PreparationRow& row) {
    if (row.bpm <= 0) {
        return QStringLiteral("Analyze");
    }
    const int grid = gridOf(row);
    if (grid >= 0 && grid < kGoodGrid) {
        return QStringLiteral("Check the grid");
    }
    if (row.cueCount == 0) {
        return QStringLiteral("No cues");
    }
    if (row.genre.trimmed().isEmpty()) {
        return QStringLiteral("No genre");
    }
    if (row.rating <= 0) {
        return QStringLiteral("No rating");
    }
    if (row.tags.isEmpty()) {
        return QStringLiteral("No tags");
    }
    if (row.comment.trimmed().isEmpty()) {
        return QStringLiteral("No comment");
    }
    return {};
}

QVariant PreparationTracks::data(const QModelIndex& index, int role) const {
    if (!index.isValid() || index.row() >= static_cast<int>(m_rows.size())) {
        return {};
    }
    const PreparationRow& row = m_rows[index.row()];
    switch (role) {
    case TrackIdRole:
        return row.id;
    case Qt::DisplayRole:
    case TitleRole:
        return row.title;
    case ArtistRole:
        return row.artist;
    case BpmRole:
        return row.bpm;
    case KeyRole:
        return row.keyId > 0
                ? KeyUtils::keyToString(static_cast<track::io::key::ChromaticKey>(row.keyId))
                : QString();
    case KeyFitsRole:
        return m_compatibleKeys.contains(row.keyId);
    case GridRole:
        return gridOf(row);
    case CuesRole:
        return row.cues;
    case CueCountRole:
        return row.cueCount;
    case RatingRole:
        return row.rating;
    case TodoRole:
        return todo(row);
    case ReadyRole:
        return row.ready;
    case CoverRole:
        return AsyncImageProvider::trackLocationToCoverArtUrl(row.location);
    case CurrentRole:
        return row.id == m_current;
    case SelectedRole:
        return m_selected.contains(row.id);
    case ColorRole:
        return row.color >= 0 ? QVariant(QColor(static_cast<QRgb>(row.color))) : QVariant();
    default:
        return {};
    }
}

QHash<int, QByteArray> PreparationTracks::roleNames() const {
    return {{TrackIdRole, "trackId"},
            {TitleRole, "title"},
            {ArtistRole, "artist"},
            {BpmRole, "bpm"},
            {KeyRole, "keyName"},
            {KeyFitsRole, "keyFits"},
            {GridRole, "grid"},
            {CuesRole, "cues"},
            {CueCountRole, "cueCount"},
            {RatingRole, "rating"},
            {TodoRole, "todo"},
            {ReadyRole, "ready"},
            {CoverRole, "cover"},
            {CurrentRole, "current"},
            {SelectedRole, "selected"},
            {ColorRole, "trackColor"}};
}

void PreparationTracks::setRows(std::vector<PreparationRow> rows) {
    // The same tracks in the same order: the list keeps its place
    const bool sameTracks = rows.size() == m_rows.size() &&
            std::equal(rows.begin(), rows.end(), m_rows.begin(), [](const auto& a, const auto& b) {
                return a.id == b.id;
            });
    if (sameTracks) {
        m_rows = std::move(rows);
        if (!m_rows.empty()) {
            emit dataChanged(index(0), index(static_cast<int>(m_rows.size()) - 1));
        }
        return;
    }
    beginResetModel();
    m_rows = std::move(rows);
    m_rows.shrink_to_fit();
    endResetModel();
}

int PreparationTracks::rowOf(int trackId) const {
    for (std::size_t i = 0; i < m_rows.size(); ++i) {
        if (m_rows[i].id == trackId) {
            return static_cast<int>(i);
        }
    }
    return -1;
}

void PreparationTracks::setCurrent(int trackId, const QSet<int>& compatibleKeys) {
    if (m_current == trackId && m_compatibleKeys == compatibleKeys) {
        return;
    }
    m_current = trackId;
    m_compatibleKeys = compatibleKeys;
    if (!m_rows.empty()) {
        emit dataChanged(index(0),
                index(static_cast<int>(m_rows.size()) - 1),
                {CurrentRole, KeyFitsRole});
    }
}

void PreparationTracks::setSelection(const QSet<int>& ids) {
    if (m_selected == ids) {
        return;
    }
    m_selected = ids;
    if (!m_rows.empty()) {
        emit dataChanged(index(0), index(static_cast<int>(m_rows.size()) - 1), {SelectedRole});
    }
}

// ----------------------------------------------------------- the screen

QmlPreparation::QmlPreparation(QObject* parent)
        : QObject(parent),
          m_pTracks(new PreparationTracks(this)) {
    // One job at a time, behind everything else: the sound never waits
    m_pool.setMaxThreadCount(1);
    m_pool.setExpiryTimeout(5000);
    m_pool.setThreadPriority(QThread::LowestPriority);
    m_messageTimer.setSingleShot(true);
    connect(&m_messageTimer, &QTimer::timeout, this, [this] {
        m_message.clear();
        emit messageChanged();
    });
    m_reloadTimer.setSingleShot(true);
    m_reloadTimer.setInterval(400);
    connect(&m_reloadTimer, &QTimer::timeout, this, &QmlPreparation::reload);
    m_currentTimer.setSingleShot(true);
    m_currentTimer.setInterval(60);
    connect(&m_currentTimer, &QTimer::timeout, this, &QmlPreparation::updateCurrentRow);
    m_gridTimer.setSingleShot(true);
    m_gridTimer.setInterval(900);
    connect(&m_gridTimer, &QTimer::timeout, this, &QmlPreparation::startGridCheck);
    m_copyTimer.setInterval(2000);
    connect(&m_copyTimer, &QTimer::timeout, this, &QmlPreparation::finishCopies);
    if (const auto pConfig = settings()) {
        m_saveToFolder = pConfig->getValue(
                ConfigKey(kGroup, QStringLiteral("save_to_folder")), false);
        m_folder = pConfig->getValue(ConfigKey(kGroup, QStringLiteral("folder")), QString());
        m_folders = pConfig->getValue(ConfigKey(kGroup, QStringLiteral("folders")), QString())
                            .split(QChar('|'), Qt::SkipEmptyParts);
        m_sortKey = pConfig->getValue(
                ConfigKey(kGroup, QStringLiteral("sort")), QStringLiteral("added"));
        m_sortDescending = pConfig->getValue(
                ConfigKey(kGroup, QStringLiteral("sort_descending")), true);
        // Copies made while the track was still on a deck when the app closed
        if (pConfig->getValue(ConfigKey(kGroup, QStringLiteral("pending_copies")), false)) {
            m_copyTimer.start();
        }
    }
    if (m_folder.isEmpty()) {
        m_folder = baseFolder();
    }
}

QmlPreparation::~QmlPreparation() {
    leave();
    m_pool.waitForDone();
}

QmlPreparation* QmlPreparation::create(QQmlEngine* pQmlEngine, QJSEngine*) {
    return new QmlPreparation(pQmlEngine);
}

QSqlDatabase QmlPreparation::database() const {
    TrackCollectionManager* pCollections = collections();
    return pCollections ? pCollections->internalCollection()->database() : QSqlDatabase();
}

void QmlPreparation::createTables() {
    // Tables of this screen only: the ones of the library are not changed
    for (const char* sql : {"CREATE TABLE IF NOT EXISTS prep_track ("
                            "track_id INTEGER PRIMARY KEY, ready INTEGER DEFAULT 0, "
                            "grid INTEGER DEFAULT -1, memory TEXT, phrases TEXT, pending TEXT)",
                 "CREATE TABLE IF NOT EXISTS prep_tag ("
                 "track_id INTEGER, tag TEXT, PRIMARY KEY (track_id, tag))"}) {
        QSqlQuery query(database());
        query.prepare(QString::fromLatin1(sql));
        run(query, "create");
    }
}

void QmlPreparation::say(const QString& text) {
    m_message = text;
    m_messageTimer.start(4500);
    emit messageChanged();
}

bool QmlPreparation::enter() {
    if (m_open) {
        return true;
    }
    if (anyPlayerPlaying()) {
        say(QStringLiteral("Stop the music first: PREPARATION does not open while a deck plays"));
        return false;
    }
    if (!collections() || !s_pPlayerManager) {
        return false;
    }
    createTables();
    m_open = true;
    // Deck 1 at full level, in its own tempo, whatever the mixer has
    m_oldVolume = get(kDeck, "volume");
    m_oldOrientation = get(kDeck, "orientation");
    m_oldSync = get(kDeck, "sync_enabled");
    m_oldRate = get(kDeck, "rate");
    m_oldPreviewMain = get(kPreviewDeck, "main_mix");
    if (m_oldSync > 0) {
        set(kDeck, "sync_enabled", 0.0);
    }
    set(kDeck, "volume", 1.0);
    set(kDeck, "orientation", 1.0);
    set(kDeck, "rate", 0.0);
    set(kPreviewDeck, "main_mix", 1.0);
    set(kGroup, "open", 1.0);

    connect(&PlayerInfo::instance(),
            &PlayerInfo::trackChanged,
            this,
            [this](const QString& group, TrackPointer pNew, TrackPointer) {
                if (group == kDeck) {
                    setTrack(pNew);
                } else if (group == kPreviewDeck &&
                        (!pNew || pNew->getId() != TrackId(QVariant(m_previewId))) && m_previewId) {
                    m_previewId = 0;
                    emit previewChanged();
                }
            });
    TrackCollection* pCollection = collections()->internalCollection();
    const auto changed = [this](const QSet<TrackId>& ids) {
        // The loaded track is followed live
        if (m_pTrack && ids.size() == 1 && ids.contains(m_pTrack->getId())) {
            return;
        }
        reloadSoon();
    };
    connect(pCollection, &TrackCollection::tracksAdded, this, changed);
    connect(pCollection, &TrackCollection::tracksChanged, this, changed);
    connect(pCollection, &TrackCollection::tracksRemoved, this, changed);
    connect(pCollection, &TrackCollection::multipleTracksChanged, this, &QmlPreparation::reloadSoon);
    connect(TrackStructure::instance(),
            &TrackStructure::changed,
            this,
            [this](TrackId trackId) {
                if (m_pTrack && m_pTrack->getId() == trackId && !m_phrasesEdited) {
                    showAutomaticPhrases();
                }
            });
    auto pPlay = std::make_unique<ControlProxy>(kDeck, QStringLiteral("play"));
    pPlay->connectValueChanged(this, [this](double playing) {
        if (playing > 0 && m_previewId) {
            stopPreview();
        }
    });
    m_watched.push_back(std::move(pPlay));

    reload();
    setTrack(PlayerInfo::instance().getTrackInfo(kDeck));
    emit openChanged();
    return true;
}

void QmlPreparation::leave() {
    if (!m_open) {
        return;
    }
    m_open = false;
    stopPreview();
    set(kDeck, "play", 0.0);
    set(kGroup, "open", 0.0);
    set(kDeck, "rate", m_oldRate);
    set(kDeck, "orientation", m_oldOrientation);
    set(kDeck, "volume", m_oldVolume);
    set(kPreviewDeck, "main_mix", m_oldPreviewMain);
    if (m_oldSync > 0) {
        set(kDeck, "sync_enabled", m_oldSync);
    }
    // Nothing of the screen stays in the memory
    m_watched.clear();
    disconnect(&PlayerInfo::instance(), nullptr, this, nullptr);
    disconnect(TrackStructure::instance(), nullptr, this, nullptr);
    if (collections()) {
        disconnect(collections()->internalCollection(), nullptr, this, nullptr);
    }
    m_reloadTimer.stop();
    m_gridTimer.stop();
    m_currentTimer.stop();
    setTrack(nullptr);
    m_pTracks->setSelection({});
    m_pTracks->setRows({});
    m_all = {};
    m_index = {};
    m_sourceIds = {};
    emit openChanged();
}

void QmlPreparation::reloadSoon() {
    if (m_open && !m_reloadTimer.isActive()) {
        m_reloadTimer.start();
    }
}

void QmlPreparation::reload() {
    if (!m_open) {
        return;
    }
    const QSqlDatabase db = database();
    std::vector<PreparationRow> rows;
    QHash<int, int> index;
    QSqlQuery query(db);
    query.setForwardOnly(true);
    query.prepare(QStringLiteral(
            "SELECT library.id,title,artist,genre,comment,track_locations.location,directory,"
            "bpm,key_id,rating,color,duration,samplerate,datetime_added,filename "
            "FROM library INNER JOIN track_locations ON library.location=track_locations.id "
            "WHERE mixxx_deleted=0 AND fs_deleted=0"));
    if (!run(query, "list")) {
        return;
    }
    while (query.next()) {
        PreparationRow row;
        row.id = query.value(0).toInt();
        row.title = query.value(1).toString();
        if (row.title.trimmed().isEmpty()) {
            row.title = QFileInfo(query.value(14).toString()).completeBaseName();
        }
        row.artist = query.value(2).toString();
        row.genre = query.value(3).toString();
        row.comment = query.value(4).toString();
        row.location = query.value(5).toString();
        row.directory = query.value(6).toString();
        row.bpm = query.value(7).toDouble();
        row.keyId = query.value(8).toInt();
        row.rating = query.value(9).toInt();
        row.color = query.value(10).isNull() ? -1 : query.value(10).toInt();
        row.seconds = query.value(11).toDouble();
        row.sampleRate = query.value(12).toDouble();
        row.added = query.value(13).toString();
        index.insert(row.id, static_cast<int>(rows.size()));
        rows.push_back(std::move(row));
    }
    query.prepare(QStringLiteral("SELECT track_id,ready,grid FROM prep_track"));
    run(query, "prepared");
    while (query.next()) {
        const auto it = index.constFind(query.value(0).toInt());
        if (it != index.constEnd()) {
            rows[*it].ready = query.value(1).toInt() > 0;
            if (!query.value(2).isNull() && query.value(2).toInt() >= 0) {
                rows[*it].grid = query.value(2).toInt();
                rows[*it].gridChecked = true;
            }
        }
    }
    query.prepare(QStringLiteral("SELECT track_id,tag FROM prep_tag ORDER BY tag"));
    run(query, "tags");
    while (query.next()) {
        const auto it = index.constFind(query.value(0).toInt());
        if (it != index.constEnd()) {
            rows[*it].tags << query.value(1).toString();
        }
    }
    query.prepare(QStringLiteral(
            "SELECT track_id,position,color FROM cues WHERE hotcue>=0 AND position>=0 "
            "ORDER BY position"));
    run(query, "cues");
    while (query.next()) {
        const auto it = index.constFind(query.value(0).toInt());
        if (it == index.constEnd()) {
            continue;
        }
        PreparationRow& row = rows[*it];
        ++row.cueCount;
        const double samples = 2.0 * row.seconds * row.sampleRate;
        if (samples > 0 && row.cues.size() < 32) {
            row.cues << query.value(1).toDouble() / samples
                     << QColor(static_cast<QRgb>(query.value(2).toUInt()));
        }
    }
    m_all = std::move(rows);
    m_index = std::move(index);

    m_sourceIds.clear();
    if (m_source != QStringLiteral("all")) {
        const bool crate = m_source.startsWith(QStringLiteral("crate:"));
        query.prepare(crate
                        ? QStringLiteral("SELECT track_id FROM crate_tracks WHERE crate_id=:id")
                        : QStringLiteral(
                                  "SELECT track_id FROM PlaylistTracks WHERE playlist_id=:id"));
        query.bindValue(QStringLiteral(":id"), m_source.section(QChar(':'), 1).toInt());
        run(query, "source");
        while (query.next()) {
            m_sourceIds.insert(query.value(0).toInt());
        }
    }
    updateCurrentRow();
    applyList();
}

void QmlPreparation::applyList() {
    const bool all = m_source == QStringLiteral("all");
    const QStringList words = m_search.split(QChar(' '), Qt::SkipEmptyParts);
    const double bpmMin = m_filter.value(QStringLiteral("bpmMin")).toDouble();
    const double bpmMax = m_filter.value(QStringLiteral("bpmMax")).toDouble();
    const bool keyFits = m_filter.value(QStringLiteral("key")).toBool();
    const int rating = m_filter.value(QStringLiteral("rating")).toInt();
    const QVariant color = m_filter.value(QStringLiteral("color"));
    const QString tag = m_filter.value(QStringLiteral("tag")).toString();
    QSet<int> compatible;
    if (m_pTrack) {
        const auto key = m_pTrack->getKey();
        if (key != track::io::key::INVALID) {
            for (const auto fits : KeyUtils::getCompatibleKeys(key)) {
                compatible.insert(static_cast<int>(fits));
            }
        }
    }
    m_prepareCount = 0;
    m_readyCount = 0;
    std::vector<PreparationRow> rows;
    for (const PreparationRow& row : m_all) {
        if (!all && !m_sourceIds.contains(row.id)) {
            continue;
        }
        const bool found = std::all_of(words.begin(), words.end(), [&row](const QString& word) {
            return row.title.contains(word, Qt::CaseInsensitive) ||
                    row.artist.contains(word, Qt::CaseInsensitive) ||
                    row.genre.contains(word, Qt::CaseInsensitive) ||
                    row.comment.contains(word, Qt::CaseInsensitive);
        });
        if (!found || (bpmMin > 0 && row.bpm < bpmMin) ||
                (bpmMax > 0 && row.bpm > bpmMax + 0.999) ||
                (keyFits && !compatible.contains(row.keyId)) || row.rating < rating ||
                (color.isValid() && row.color != color.toInt()) ||
                (!tag.isEmpty() && !row.tags.contains(tag))) {
            continue;
        }
        ++(row.ready ? m_readyCount : m_prepareCount);
        if (m_stage == 2 || row.ready == (m_stage == 1)) {
            rows.push_back(row);
        }
    }
    const QString sort = m_sortKey;
    const auto compare = [&sort](const PreparationRow& a, const PreparationRow& b) -> int {
        const auto number = [](double x, double y) {
            return x < y ? -1 : (x > y ? 1 : 0);
        };
        if (sort == QStringLiteral("title")) {
            return QString::localeAwareCompare(a.title, b.title);
        }
        if (sort == QStringLiteral("artist")) {
            return QString::localeAwareCompare(a.artist, b.artist);
        }
        if (sort == QStringLiteral("bpm")) {
            return number(a.bpm, b.bpm);
        }
        if (sort == QStringLiteral("key")) {
            const auto order = [](int key) {
                return key > 0 ? KeyUtils::keyToCircleOfFifthsOrder(
                                         static_cast<track::io::key::ChromaticKey>(key),
                                         KeyUtils::KeyNotation::Lancelot)
                               : 0;
            };
            return number(order(a.keyId), order(b.keyId));
        }
        if (sort == QStringLiteral("grid")) {
            return number(PreparationTracks::gridOf(a), PreparationTracks::gridOf(b));
        }
        if (sort == QStringLiteral("cues")) {
            return number(a.cueCount, b.cueCount);
        }
        if (sort == QStringLiteral("rating")) {
            return number(a.rating, b.rating);
        }
        if (sort == QStringLiteral("todo")) {
            return QString::compare(PreparationTracks::todo(a), PreparationTracks::todo(b));
        }
        return QString::compare(a.added, b.added);
    };
    const bool down = m_sortDescending;
    std::sort(rows.begin(), rows.end(), [&compare, down](const auto& a, const auto& b) {
        const int order = compare(a, b);
        if (order == 0) {
            return a.id < b.id;
        }
        return down ? order > 0 : order < 0;
    });
    m_pTracks->setRows(std::move(rows));
    m_pTracks->setCurrent(currentId(), compatible);
    // Only what can be seen stays selected
    QSet<int> selection;
    for (const int id : m_pTracks->selection()) {
        if (m_pTracks->rowOf(id) >= 0) {
            selection.insert(id);
        }
    }
    m_pTracks->setSelection(selection);
    emit listChanged();
    emit selectionChanged();
}

void QmlPreparation::setStage(int stage) {
    stage = std::clamp(stage, 0, 2);
    if (m_stage != stage) {
        m_stage = stage;
        applyList();
    }
}

void QmlPreparation::setSearch(const QString& search) {
    if (m_search != search) {
        m_search = search;
        applyList();
    }
}

void QmlPreparation::setSource(const QString& source) {
    if (m_source != source) {
        m_source = source;
        reload();
    }
}

QVariantList QmlPreparation::sources() const {
    QVariantList list{QVariantMap{{QStringLiteral("id"), QStringLiteral("all")},
            {QStringLiteral("name"), QStringLiteral("All tracks")}}};
    QSqlQuery query(database());
    query.prepare(QStringLiteral(
            "SELECT 'playlist:'||id,name,0,position FROM Playlists WHERE hidden=0 UNION ALL "
            "SELECT 'crate:'||id,name,1,0 FROM crates ORDER BY 3,2 COLLATE NOCASE"));
    run(query, "sources");
    while (query.next()) {
        list << QVariantMap{{QStringLiteral("id"), query.value(0).toString()},
                {QStringLiteral("name"), query.value(1).toString()}};
    }
    return list;
}

QString QmlPreparation::sourceName() const {
    if (m_source == QStringLiteral("all") || !m_open) {
        return QStringLiteral("All tracks");
    }
    for (const QVariant& source : sources()) {
        const QVariantMap map = source.toMap();
        if (map.value(QStringLiteral("id")).toString() == m_source) {
            return map.value(QStringLiteral("name")).toString();
        }
    }
    return QStringLiteral("All tracks");
}

void QmlPreparation::setFilter(const QVariantMap& filter) {
    m_filter = filter;
    applyList();
}

bool QmlPreparation::isFiltered() const {
    return m_filter.value(QStringLiteral("bpmMin")).toDouble() > 0 ||
            m_filter.value(QStringLiteral("bpmMax")).toDouble() > 0 ||
            m_filter.value(QStringLiteral("key")).toBool() ||
            m_filter.value(QStringLiteral("rating")).toInt() > 0 ||
            m_filter.value(QStringLiteral("color")).isValid() ||
            !m_filter.value(QStringLiteral("tag")).toString().isEmpty();
}

void QmlPreparation::sortBy(const QString& key) {
    m_sortDescending = m_sortKey == key ? !m_sortDescending
                                        : key == QStringLiteral("rating") ||
                    key == QStringLiteral("cues") || key == QStringLiteral("added");
    m_sortKey = key;
    saveSettings();
    applyList();
}

void QmlPreparation::select(int row, bool add, bool range) {
    const auto& rows = m_pTracks->rows();
    if (row < 0 || row >= static_cast<int>(rows.size())) {
        return;
    }
    QSet<int> selection = add ? m_pTracks->selection() : QSet<int>();
    const int id = rows[row].id;
    const int anchor = m_pTracks->rowOf(m_anchorId);
    if (range && anchor >= 0) {
        for (int i = std::min(anchor, row); i <= std::max(anchor, row); ++i) {
            selection.insert(rows[i].id);
        }
    } else {
        if (add && selection.contains(id)) {
            selection.remove(id);
        } else {
            selection.insert(id);
        }
        m_anchorId = id;
    }
    m_pTracks->setSelection(selection);
    emit selectionChanged();
}

bool QmlPreparation::selectionReady() const {
    const auto& selection = m_pTracks->selection();
    return !selection.isEmpty() &&
            std::all_of(selection.begin(), selection.end(), [this](int id) {
                const PreparationRow* pRow = findRow(id);
                return pRow && pRow->ready;
            });
}

const PreparationRow* QmlPreparation::findRow(int trackId) const {
    const auto it = m_index.constFind(trackId);
    return it == m_index.constEnd() ? nullptr : &m_all[*it];
}

PreparationRow* QmlPreparation::findRow(int trackId) {
    const auto it = m_index.constFind(trackId);
    return it == m_index.constEnd() ? nullptr : &m_all[*it];
}

// ------------------------------------------------------ the loaded track

void QmlPreparation::load(int trackId) {
    if (!m_open || !collections() || !s_pPlayerManager || trackId == currentId()) {
        return;
    }
    const TrackPointer pTrack = collections()->getTrackById(TrackId(QVariant(trackId)));
    if (!pTrack || !QFile::exists(pTrack->getLocation())) {
        say(QStringLiteral("The file of this track was not found"));
        return;
    }
    stopPreview();
    set(kDeck, "play", 0.0);
    s_pPlayerManager->slotLoadTrackToPlayer(pTrack, kDeck, false);
}

void QmlPreparation::step(int direction) {
    const auto& rows = m_pTracks->rows();
    if (rows.empty()) {
        return;
    }
    const int current = m_pTracks->rowOf(currentId());
    const int next = current < 0 ? 0 : current + (direction < 0 ? -1 : 1);
    if (next < 0 || next >= static_cast<int>(rows.size())) {
        say(direction < 0 ? QStringLiteral("This is the first track of the list")
                          : QStringLiteral("This is the last track of the list"));
        return;
    }
    load(rows[next].id);
}

void QmlPreparation::setTrack(TrackPointer pTrack) {
    if (m_pTrack == pTrack) {
        return;
    }
    if (m_pTrack) {
        updateCurrentRow();
        disconnect(m_pTrack.get(), nullptr, this, nullptr);
    }
    m_pTrack = pTrack;
    ++m_gridTurn;
    m_grid = {};
    m_gridBusy = false;
    m_taps.clear();
    m_memory.clear();
    m_phrases.clear();
    m_phrasesEdited = false;
    if (m_pTrack) {
        const auto later = [this] {
            if (!m_currentTimer.isActive()) {
                m_currentTimer.start();
            }
        };
        connect(m_pTrack.get(), &Track::cuesUpdated, this, later);
        connect(m_pTrack.get(), &Track::changed, this, later);
        connect(m_pTrack.get(), &Track::beatsUpdated, this, [this, later] {
            later();
            ++m_gridTurn;
            m_gridTimer.start();
        });
        readCurrentData();
        m_gridTimer.start();
    }
    updateCurrentRow();
    applyList();
    emit currentChanged();
    emit pointsChanged();
    emit phrasesChanged();
    emit tagsChanged();
    emit gridChanged();
}

void QmlPreparation::readCurrentData() {
    QSqlQuery query(database());
    query.prepare(QStringLiteral("SELECT memory,phrases FROM prep_track WHERE track_id=:id"));
    query.bindValue(QStringLiteral(":id"), currentId());
    if (run(query, "track") && query.next()) {
        const auto points = QJsonDocument::fromJson(query.value(0).toByteArray()).array();
        for (const auto& value : points) {
            const QJsonArray point = value.toArray();
            m_memory.push_back({point.at(0).toDouble(),
                    point.at(1).toDouble(-1.0),
                    point.at(2).toString()});
        }
        const auto phrases = QJsonDocument::fromJson(query.value(1).toByteArray()).array();
        for (const auto& value : phrases) {
            const QJsonArray phrase = value.toArray();
            m_phrases.push_back({phrase.at(0).toDouble(),
                    std::clamp(phrase.at(1).toInt(), 1, 5)});
        }
        m_phrasesEdited = !m_phrases.empty();
    }
    if (!m_phrasesEdited) {
        showAutomaticPhrases();
    }
}

void QmlPreparation::updateCurrentRow() {
    if (!m_pTrack) {
        return;
    }
    if (PreparationRow* pRow = findRow(currentId())) {
        const QString title = m_pTrack->getTitle();
        if (!title.trimmed().isEmpty()) {
            pRow->title = title;
        }
        pRow->artist = m_pTrack->getArtist();
        pRow->genre = m_pTrack->getGenre();
        pRow->comment = m_pTrack->getComment();
        pRow->bpm = m_pTrack->getBpm();
        pRow->keyId = static_cast<int>(m_pTrack->getKey());
        pRow->rating = m_pTrack->getRating();
        const auto color = m_pTrack->getColor();
        pRow->color = color ? static_cast<int>(static_cast<RgbColor::code_t>(*color)) : -1;
        const double frames = m_pTrack->getDuration() * m_pTrack->getSampleRate().toDouble();
        std::vector<std::pair<double, QColor>> cues;
        for (const CuePointer& pCue : m_pTrack->getCuePoints()) {
            if (pCue->getHotCue() != Cue::kNoHotCue && pCue->getPosition().isValid()) {
                cues.emplace_back(pCue->getPosition().value(),
                        RgbColor::toQColor(pCue->getColor()));
            }
        }
        std::sort(cues.begin(), cues.end(), [](const auto& a, const auto& b) {
            return a.first < b.first;
        });
        pRow->cueCount = static_cast<int>(cues.size());
        pRow->cues.clear();
        for (const auto& [frame, cueColor] : cues) {
            if (frames > 0) {
                pRow->cues << frame / frames << cueColor;
            }
        }
        m_pTracks->updateRow(*pRow);
    }
    emit currentChanged();
    emit pointsChanged();
}

int QmlPreparation::currentId() const {
    return m_pTrack ? m_pTrack->getId().toVariant().toInt() : 0;
}

bool QmlPreparation::currentReady() const {
    const PreparationRow* pRow = findRow(currentId());
    return pRow && pRow->ready;
}

int QmlPreparation::currentGrid() const {
    const PreparationRow* pRow = findRow(currentId());
    return pRow ? PreparationTracks::gridOf(*pRow) : -1;
}

QVariantList QmlPreparation::checklist() const {
    const PreparationRow* pRow = findRow(currentId());
    const auto item = [](const char* text, bool done) {
        return QVariantMap{{QStringLiteral("text"), QString::fromLatin1(text)},
                {QStringLiteral("done"), done}};
    };
    return {item("Grid on the kicks", pRow && currentGrid() >= kGoodGrid),
            item("Hot cues", pRow && pRow->cueCount > 0),
            item("Key and genre", pRow && pRow->keyId > 0 && !pRow->genre.trimmed().isEmpty()),
            item("Rating", pRow && pRow->rating > 0),
            item("Tags", pRow && !pRow->tags.isEmpty()),
            item("Comment", pRow && !pRow->comment.trimmed().isEmpty())};
}

QVariantMap QmlPreparation::info() const {
    if (!m_pTrack) {
        return {};
    }
    const QFileInfo file(m_pTrack->getLocation());
    const double rate = m_pTrack->getSampleRate().toDouble();
    QString audio = m_pTrack->getType().toUpper();
    if (m_pTrack->getBitrate() > 0) {
        audio += QStringLiteral("  %1 kbps").arg(m_pTrack->getBitrate());
    }
    if (rate > 0) {
        audio += QStringLiteral("  %1 kHz").arg(rate / 1000.0, 0, 'g', 4);
    }
    const auto color = m_pTrack->getColor();
    const QString title = m_pTrack->getTitle();
    return {{QStringLiteral("title"),
                    title.trimmed().isEmpty() ? file.completeBaseName() : title},
            {QStringLiteral("artist"), m_pTrack->getArtist()},
            {QStringLiteral("genre"), m_pTrack->getGenre()},
            {QStringLiteral("comment"), m_pTrack->getComment()},
            {QStringLiteral("color"),
                    color ? static_cast<int>(static_cast<RgbColor::code_t>(*color)) : -1},
            {QStringLiteral("rating"), m_pTrack->getRating()},
            {QStringLiteral("bpm"), m_pTrack->getBpm()},
            {QStringLiteral("key"), m_pTrack->getKeyText()},
            {QStringLiteral("file"), file.fileName()},
            {QStringLiteral("folder"), QDir::toNativeSeparators(file.absolutePath())},
            {QStringLiteral("audio"), audio},
            {QStringLiteral("added"),
                    m_pTrack->getDateAdded().date().toString(QStringLiteral("dd/MM/yyyy"))},
            {QStringLiteral("cover"),
                    AsyncImageProvider::trackLocationToCoverArtUrl(m_pTrack->getLocation())}};
}

void QmlPreparation::setGenre(const QString& genre) {
    if (m_pTrack) {
        m_pTrack->updateGenre(genre.trimmed());
    }
}

void QmlPreparation::setComment(const QString& comment) {
    if (m_pTrack) {
        m_pTrack->setComment(comment.trimmed());
    }
}

void QmlPreparation::setRating(int rating) {
    if (m_pTrack) {
        // The same star again takes the rating away
        m_pTrack->setRating(m_pTrack->getRating() == rating ? 0 : std::clamp(rating, 0, 5));
    }
}

void QmlPreparation::setColor(int color) {
    if (m_pTrack) {
        m_pTrack->setColor(color < 0 ? RgbColor::nullopt()
                                     : RgbColor::optional(static_cast<RgbColor::code_t>(color)));
    }
}

QStringList QmlPreparation::tags() const {
    const PreparationRow* pRow = findRow(currentId());
    return pRow ? pRow->tags : QStringList();
}

QStringList QmlPreparation::allTags() const {
    QStringList all = kDefaultTags;
    QStringList own;
    for (const PreparationRow& row : m_all) {
        for (const QString& tag : row.tags) {
            if (!all.contains(tag) && !own.contains(tag)) {
                own << tag;
            }
        }
    }
    own.sort(Qt::CaseInsensitive);
    return all + own;
}

void QmlPreparation::setTag(const QString& tag, bool on) {
    PreparationRow* pRow = findRow(currentId());
    const QString name = tag.simplified().left(24);
    if (!pRow || name.isEmpty() || pRow->tags.contains(name) == on) {
        return;
    }
    QSqlQuery query(database());
    query.prepare(on ? QStringLiteral(
                               "INSERT OR IGNORE INTO prep_tag (track_id,tag) VALUES (:id,:tag)")
                     : QStringLiteral("DELETE FROM prep_tag WHERE track_id=:id AND tag=:tag"));
    query.bindValue(QStringLiteral(":id"), pRow->id);
    query.bindValue(QStringLiteral(":tag"), name);
    if (!run(query, "tag")) {
        return;
    }
    if (on) {
        pRow->tags << name;
    } else {
        pRow->tags.removeAll(name);
    }
    m_pTracks->updateRow(*pRow);
    emit tagsChanged();
    emit currentChanged();
}

void QmlPreparation::store(int trackId, const QString& column, const QVariant& value) {
    if (trackId <= 0) {
        return;
    }
    QSqlQuery query(database());
    query.prepare(QStringLiteral("INSERT INTO prep_track (track_id,%1) VALUES (:id,:value) "
                                 "ON CONFLICT(track_id) DO UPDATE SET %1=excluded.%1")
                    .arg(column));
    query.bindValue(QStringLiteral(":id"), trackId);
    query.bindValue(QStringLiteral(":value"), value);
    run(query, "store");
}

// --------------------------------------------------- memory cues, points

double QmlPreparation::playFrame() const {
    return std::max(0.0, get(kDeck, "playposition") * get(kDeck, "track_samples") / 2.0);
}

double QmlPreparation::snapped(double frame) const {
    const BeatsPointer pBeats = m_pTrack ? m_pTrack->getBeats() : nullptr;
    if (pBeats && get(kDeck, "quantize") > 0) {
        const audio::FramePos beat = pBeats->findClosestBeat(audio::FramePos(frame));
        if (beat.isValid() && beat.value() >= 0) {
            return beat.value();
        }
    }
    return frame;
}

void QmlPreparation::goTo(double frame) {
    const double frames = get(kDeck, "track_samples") / 2.0;
    if (frames > 0) {
        set(kDeck, "playposition", std::clamp(frame / frames, 0.0, 1.0));
    }
}

QVariantList QmlPreparation::memory() const {
    QVariantList list;
    const double rate = m_pTrack ? m_pTrack->getSampleRate().toDouble() : 0.0;
    for (int i = 0; i < kPads; ++i) {
        const bool used = i < static_cast<int>(m_memory.size()) && rate > 0;
        list << QVariantMap{{QStringLiteral("used"), used},
                {QStringLiteral("loop"), used && m_memory[i].end > m_memory[i].frame},
                {QStringLiteral("name"), used ? m_memory[i].name : QString()},
                {QStringLiteral("seconds"), used ? m_memory[i].frame / rate : 0.0}};
    }
    return list;
}

void QmlPreparation::storeMemory() {
    QJsonArray points;
    for (const Memory& point : m_memory) {
        points << QJsonArray{point.frame, point.end, point.name};
    }
    store(currentId(), QStringLiteral("memory"), toJson(points));
    emit pointsChanged();
}

void QmlPreparation::memoryPad(int index) {
    if (!m_pTrack || index < 0 || index >= kPads) {
        return;
    }
    if (index < static_cast<int>(m_memory.size())) {
        goToPoint(QStringLiteral("memory"), index);
        return;
    }
    Memory point;
    const double start = get(kDeck, "loop_start_position") / 2.0;
    const double end = get(kDeck, "loop_end_position") / 2.0;
    if (get(kDeck, "loop_enabled") > 0 && start >= 0 && end > start) {
        point.frame = start;
        point.end = end;
        point.name = QStringLiteral("Loop");
    } else {
        point.frame = snapped(playFrame());
        const int phrase = phraseAt(point.frame + 1.0);
        point.name = phrase > 0 ? kPhraseNames[phrase].left(1) +
                        kPhraseNames[phrase].mid(1).toLower()
                                : QStringLiteral("Memory");
    }
    for (const Memory& other : m_memory) {
        if (std::abs(other.frame - point.frame) < 50.0 &&
                (other.end > other.frame) == (point.end > point.frame)) {
            say(QStringLiteral("This point is already in the memory"));
            return;
        }
    }
    m_memory.push_back(point);
    std::sort(m_memory.begin(), m_memory.end(), [](const Memory& a, const Memory& b) {
        return a.frame < b.frame;
    });
    storeMemory();
}

void QmlPreparation::deleteMemory(int index) {
    if (index >= 0 && index < static_cast<int>(m_memory.size())) {
        m_memory.erase(m_memory.begin() + index);
        storeMemory();
    }
}

void QmlPreparation::goToPoint(const QString& kind, int index) {
    if (!m_pTrack) {
        return;
    }
    if (kind == QStringLiteral("hot")) {
        const CuePointer pCue = m_pTrack->findHotcueByIndex(index);
        if (pCue && pCue->getPosition().isValid()) {
            goTo(pCue->getPosition().value());
        }
        return;
    }
    if (index < 0 || index >= static_cast<int>(m_memory.size())) {
        return;
    }
    const Memory point = m_memory[index];
    if (get(kDeck, "loop_enabled") > 0) {
        press(kDeck, "reloop_toggle");
    }
    goTo(point.frame);
    if (point.end > point.frame) {
        set(kDeck, "loop_start_position", point.frame * 2.0);
        set(kDeck, "loop_end_position", point.end * 2.0);
        if (get(kDeck, "loop_enabled") <= 0) {
            press(kDeck, "reloop_toggle");
        }
    }
}

void QmlPreparation::deletePoint(const QString& kind, int index) {
    if (!m_pTrack) {
        return;
    }
    if (kind == QStringLiteral("hot")) {
        if (const CuePointer pCue = m_pTrack->findHotcueByIndex(index)) {
            m_pTrack->removeCue(pCue);
        }
    } else {
        deleteMemory(index);
    }
}

void QmlPreparation::renamePoint(const QString& kind, int index, const QString& name) {
    const QString text = name.simplified().left(32);
    if (!m_pTrack) {
        return;
    }
    if (kind == QStringLiteral("hot")) {
        if (const CuePointer pCue = m_pTrack->findHotcueByIndex(index)) {
            pCue->setLabel(text);
            m_currentTimer.start();
        }
    } else if (index >= 0 && index < static_cast<int>(m_memory.size())) {
        m_memory[index].name = text;
        storeMemory();
    }
}

QStringList QmlPreparation::hotcueNames() const {
    QStringList names;
    for (int i = 0; i < kPads; ++i) {
        const CuePointer pCue = m_pTrack ? m_pTrack->findHotcueByIndex(i) : CuePointer();
        names << (pCue ? pCue->getLabel() : QString());
    }
    return names;
}

QVariantList QmlPreparation::points() const {
    if (!m_pTrack || m_pTrack->getSampleRate().toDouble() <= 0) {
        return {};
    }
    const double rate = m_pTrack->getSampleRate().toDouble();
    std::vector<std::pair<double, QVariantMap>> list;
    const auto add = [&list, rate](double frame,
                             const QString& kind,
                             int index,
                             const QString& name,
                             const QColor& color,
                             bool loop) {
        list.emplace_back(frame,
                QVariantMap{{QStringLiteral("kind"), kind},
                        {QStringLiteral("index"), index},
                        {QStringLiteral("name"), name},
                        {QStringLiteral("color"), color},
                        {QStringLiteral("loop"), loop},
                        {QStringLiteral("seconds"), frame / rate}});
    };
    for (const CuePointer& pCue : m_pTrack->getCuePoints()) {
        if (pCue->getHotCue() == Cue::kNoHotCue || !pCue->getPosition().isValid()) {
            continue;
        }
        add(pCue->getPosition().value(),
                QStringLiteral("hot"),
                pCue->getHotCue(),
                pCue->getLabel(),
                RgbColor::toQColor(pCue->getColor()),
                pCue->getType() == CueType::Loop);
    }
    for (std::size_t i = 0; i < m_memory.size(); ++i) {
        add(m_memory[i].frame,
                QStringLiteral("memory"),
                static_cast<int>(i),
                m_memory[i].name,
                QColor(0xd8, 0xd8, 0xd8),
                m_memory[i].end > m_memory[i].frame);
    }
    std::stable_sort(list.begin(), list.end(), [](const auto& a, const auto& b) {
        return a.first < b.first;
    });
    QVariantList points;
    for (const auto& point : list) {
        points << point.second;
    }
    return points;
}

// --------------------------------------------------------------- phrases

void QmlPreparation::showAutomaticPhrases() {
    m_phrases.clear();
    if (m_pTrack) {
        for (const StructurePart& part : TrackStructure::instance()->get(m_pTrack->getId())) {
            int kind = 0;
            switch (part.kind) {
            case kPhraseIntro:
                kind = 1;
                break;
            case kPhraseVerse:
            case kPhraseBuild:
                kind = 2;
                break;
            case kPhraseDrop:
                kind = 3;
                break;
            case kPhraseBreak:
                kind = 4;
                break;
            case kPhraseOutro:
                kind = 5;
                break;
            default:
                break;
            }
            if (kind > 0 && (m_phrases.empty() || m_phrases.back().kind != kind)) {
                m_phrases.push_back({std::max(0.0, part.startFrame), kind});
            }
        }
    }
    emit phrasesChanged();
}

QVariantList QmlPreparation::phrases() const {
    QVariantList list;
    const double frames = m_pTrack
            ? m_pTrack->getDuration() * m_pTrack->getSampleRate().toDouble()
            : 0.0;
    if (frames <= 0) {
        return list;
    }
    for (std::size_t i = 0; i < m_phrases.size(); ++i) {
        const double end = i + 1 < m_phrases.size() ? m_phrases[i + 1].frame : frames;
        list << QVariantMap{{QStringLiteral("start"), std::min(1.0, m_phrases[i].frame / frames)},
                {QStringLiteral("end"), std::min(1.0, end / frames)},
                {QStringLiteral("kind"), m_phrases[i].kind},
                {QStringLiteral("name"), kPhraseNames[m_phrases[i].kind]}};
    }
    return list;
}

int QmlPreparation::phraseAt(double frame) const {
    int kind = 0;
    for (const Phrase& phrase : m_phrases) {
        if (phrase.frame > frame) {
            break;
        }
        kind = phrase.kind;
    }
    return kind;
}

void QmlPreparation::storePhrases() {
    m_phrasesEdited = true;
    QJsonArray phrases;
    for (const Phrase& phrase : m_phrases) {
        phrases << QJsonArray{phrase.frame, phrase.kind};
    }
    store(currentId(), QStringLiteral("phrases"), toJson(phrases));
    emit phrasesChanged();
}

void QmlPreparation::setPhrase(int kind) {
    if (!m_pTrack || kind < 1 || kind > 5) {
        return;
    }
    const double frame = playFrame() + 1.0;
    Phrase* pPhrase = nullptr;
    for (Phrase& phrase : m_phrases) {
        if (phrase.frame > frame) {
            break;
        }
        pPhrase = &phrase;
    }
    if (pPhrase) {
        pPhrase->kind = kind;
    } else {
        m_phrases.insert(m_phrases.begin(), Phrase{0.0, kind});
    }
    storePhrases();
}

void QmlPreparation::cutPhrase() {
    if (!m_pTrack) {
        return;
    }
    // On the closest 1 of a bar
    double frame = playFrame();
    const std::vector<double> lines = gridLines();
    if (const int line = lineAt(lines, frame); line >= 0) {
        const int bar = static_cast<int>(std::lround(line / 4.0)) * 4;
        frame = lines[std::min(bar, static_cast<int>(lines.size()) - 1)];
    }
    if (m_phrases.empty()) {
        m_phrases.push_back({0.0, 1});
    }
    std::size_t at = 0;
    while (at < m_phrases.size() && m_phrases[at].frame <= frame + 1.0) {
        ++at;
    }
    if (at == 0) {
        return;
    }
    if (frame - m_phrases[at - 1].frame < 1000.0) {
        say(QStringLiteral("There is already a cut here"));
        return;
    }
    m_phrases.insert(m_phrases.begin() + at, Phrase{frame, m_phrases[at - 1].kind});
    storePhrases();
}

void QmlPreparation::stepPhrase(int direction) {
    const double frame = playFrame();
    if (direction > 0) {
        for (const Phrase& phrase : m_phrases) {
            if (phrase.frame > frame + 2000.0) {
                goTo(phrase.frame);
                return;
            }
        }
    } else {
        // Shortly after a start: the one before it
        const double margin = get(kDeck, "play") > 0 ? 44100.0 : 2000.0;
        for (auto it = m_phrases.rbegin(); it != m_phrases.rend(); ++it) {
            if (it->frame < frame - margin) {
                goTo(it->frame);
                return;
            }
        }
    }
}

void QmlPreparation::resetPhrases() {
    if (m_pTrack && m_phrasesEdited) {
        store(currentId(), QStringLiteral("phrases"), QVariant());
        m_phrasesEdited = false;
        showAutomaticPhrases();
    }
}

// ------------------------------------------------------------- the grid

void QmlPreparation::setWholeTrack(bool wholeTrack) {
    if (m_wholeTrack != wholeTrack) {
        m_wholeTrack = wholeTrack;
        m_taps.clear();
        emit gridChanged();
    }
}

bool QmlPreparation::gridEditable() {
    if (!m_pTrack || !m_pTrack->getBeats()) {
        return false;
    }
    if (m_pTrack->isBpmLocked()) {
        say(QStringLiteral("The grid is locked: press LOCK to change it"));
        return false;
    }
    return true;
}

std::vector<double> QmlPreparation::gridLines() const {
    std::vector<double> lines;
    const BeatsPointer pBeats = m_pTrack ? m_pTrack->getBeats() : nullptr;
    if (!pBeats) {
        return lines;
    }
    const double end = m_pTrack->getDuration() * m_pTrack->getSampleRate().toDouble();
    auto it = pBeats->iteratorFrom(audio::kStartFramePos);
    // The first line is a 1: the bars are counted from it
    while (((it - pBeats->cfirstmarker()) % 4 + 4) % 4 != 0) {
        ++it;
    }
    for (; it != pBeats->cend() && it->value() <= end && lines.size() < 40000; ++it) {
        lines.push_back(it->value());
    }
    return lines;
}

int QmlPreparation::lineAt(const std::vector<double>& lines, double frame) const {
    if (lines.empty()) {
        return -1;
    }
    const auto it = std::lower_bound(lines.begin(), lines.end(), frame);
    if (it == lines.end()) {
        return static_cast<int>(lines.size()) - 1;
    }
    const auto index = static_cast<int>(it - lines.begin());
    return index > 0 && frame - lines[index - 1] < *it - frame ? index - 1 : index;
}

void QmlPreparation::setGridLines(const std::vector<double>& lines) {
    if (lines.size() < 8) {
        return;
    }
    QVector<audio::FramePos> positions;
    positions.reserve(static_cast<int>(lines.size()));
    for (const double line : lines) {
        if (!positions.isEmpty() && line - positions.back().value() < 2000.0) {
            say(QStringLiteral("The beats would be too close to each other"));
            return;
        }
        positions.push_back(audio::FramePos(line));
    }
    const BeatsPointer pOld = m_pTrack->getBeats();
    const BeatsPointer pBeats = Beats::fromBeatPositions(
            pOld->getSampleRate(), positions, pOld->getSubVersion());
    if (!pBeats) {
        return;
    }
    // Every line has to come out where it was asked for
    double worst = 0.0;
    auto it = pBeats->iteratorFrom(audio::FramePos(lines.front() - 10.0));
    for (const double line : lines) {
        worst = std::max(worst, std::abs(it->value() - line));
        ++it;
    }
    qInfo() << "Preparation: grid of" << lines.size() << "lines, largest distance in frames"
            << worst;
    setBeats(pBeats);
}

void QmlPreparation::setBeats(const BeatsPointer& pBeats) {
    m_pTrack->trySetBeats(markEdited(pBeats));
}

void QmlPreparation::moveGrid(double ms) {
    if (!gridEditable()) {
        return;
    }
    if (m_wholeTrack) {
        // The keys of the decks: every beat, also of a flexible grid
        const bool fine = std::abs(ms) < 5.0;
        press(kDeck,
                ms < 0 ? (fine ? "beats_translate_earlier_fine" : "beats_translate_earlier")
                       : (fine ? "beats_translate_later_fine" : "beats_translate_later"));
        return;
    }
    std::vector<double> lines = gridLines();
    const int from = lineAt(lines, playFrame());
    const double frames = ms * m_pTrack->getSampleRate().toDouble() / 1000.0;
    for (int i = std::max(0, from); i < static_cast<int>(lines.size()); ++i) {
        lines[i] += frames;
    }
    setGridLines(lines);
}

void QmlPreparation::scaleGrid(double factor) {
    if (!gridEditable()) {
        return;
    }
    if (m_wholeTrack) {
        press(kDeck, factor < 1.0 ? "beats_set_halve" : "beats_set_double");
        return;
    }
    const std::vector<double> lines = gridLines();
    const int from = std::max(0, lineAt(lines, playFrame()));
    std::vector<double> scaled(lines.begin(), lines.begin() + std::min<int>(from, lines.size()));
    for (int i = from; i < static_cast<int>(lines.size()); ++i) {
        if (factor < 1.0) {
            if ((i - from) % 2 == 0) {
                scaled.push_back(lines[i]);
            }
            continue;
        }
        scaled.push_back(lines[i]);
        if (i + 1 < static_cast<int>(lines.size())) {
            scaled.push_back((lines[i] + lines[i + 1]) / 2.0);
        }
    }
    setGridLines(scaled);
}

void QmlPreparation::tapGrid() {
    if (!gridEditable()) {
        return;
    }
    if (m_wholeTrack) {
        press(kDeck, "bpm_tap");
        return;
    }
    if (!m_tapClock.isValid()) {
        m_tapClock.start();
    }
    const qint64 now = m_tapClock.elapsed();
    if (!m_taps.empty() && now - m_taps.back() > 2500) {
        m_taps.clear();
    }
    m_taps.push_back(now);
    if (m_taps.size() > 16) {
        m_taps.erase(m_taps.begin());
    }
    if (m_taps.size() < 5) {
        return;
    }
    const double seconds = (m_taps.back() - m_taps.front()) / 1000.0 / (m_taps.size() - 1);
    if (seconds < 0.2 || seconds > 1.5) {
        return;
    }
    const double beat = seconds * m_pTrack->getSampleRate().toDouble();
    std::vector<double> lines = gridLines();
    const int from = lineAt(lines, playFrame());
    if (from < 0) {
        return;
    }
    const double end = lines.back();
    lines.resize(from + 1);
    while (lines.back() + beat <= end) {
        lines.push_back(lines.back() + beat);
    }
    setGridLines(lines);
}

void QmlPreparation::setGrid() {
    if (!gridEditable()) {
        return;
    }
    if (m_wholeTrack) {
        press(kDeck, "beats_translate_curpos");
        return;
    }
    std::vector<double> lines = gridLines();
    const double frame = playFrame();
    const int from = lineAt(lines, frame);
    if (from < 0) {
        return;
    }
    const double distance = frame - lines[from];
    for (int i = from; i < static_cast<int>(lines.size()); ++i) {
        lines[i] += distance;
    }
    setGridLines(lines);
}

void QmlPreparation::checkGridAgain() {
    startGridCheck();
}

void QmlPreparation::startGridCheck() {
    if (!m_open || !m_pTrack || !m_pTrack->getBeats()) {
        return;
    }
    struct Job {
        TrackPointer pTrack;
        BeatsPointer pBeats;
        GridCheck result;
    };
    auto pJob = std::make_shared<Job>();
    pJob->pTrack = m_pTrack;
    pJob->pBeats = m_pTrack->getBeats();
    const int turn = ++m_gridTurn;
    m_gridBusy = true;
    emit gridChanged();
    // The track comes back with the result: its last reference is never
    // dropped in the other thread
    QtConcurrent::run(&m_pool, [pJob] {
        pJob->result = checkGrid(pJob->pTrack, pJob->pBeats);
        return pJob;
    }).then(this, [this, turn](std::shared_ptr<Job> pDone) {
        if (turn != m_gridTurn || pDone->pTrack != m_pTrack) {
            return;
        }
        m_gridBusy = false;
        m_grid = pDone->result;
        if (m_grid.percent >= 0) {
            store(currentId(), QStringLiteral("grid"), m_grid.percent);
            if (PreparationRow* pRow = findRow(currentId())) {
                pRow->grid = m_grid.percent;
                pRow->gridChecked = true;
                m_pTracks->updateRow(*pRow);
            }
        }
        emit gridChanged();
        emit currentChanged();
    });
}

QVariantList QmlPreparation::gridSpots() const {
    QVariantList list;
    for (int i = 0; i < 4; ++i) {
        const bool known = i < static_cast<int>(m_grid.spots.size());
        list << QVariantMap{{QStringLiteral("seconds"), known ? m_grid.spots[i].seconds : 0.0},
                {QStringLiteral("ms"), known ? m_grid.spots[i].ms : 0.0},
                {QStringLiteral("measured"), known && m_grid.spots[i].kicks > 0}};
    }
    return list;
}

// --------------------------------------------------------- ready, copies

void QmlPreparation::setReady(const QList<int>& ids, bool ready) {
    ScopedTransaction transaction(database());
    for (const int id : ids) {
        store(id, QStringLiteral("ready"), ready ? 1 : 0);
        if (PreparationRow* pRow = findRow(id)) {
            pRow->ready = ready;
        }
    }
    transaction.commit();
}

void QmlPreparation::toggleSelectionReady() {
    QList<int> ids(m_pTracks->selection().begin(), m_pTracks->selection().end());
    if (ids.isEmpty() && currentId() > 0) {
        ids << currentId();
    }
    if (ids.isEmpty()) {
        return;
    }
    const bool ready = !std::all_of(ids.begin(), ids.end(), [this](int id) {
        const PreparationRow* pRow = findRow(id);
        return pRow && pRow->ready;
    });
    setReady(ids, ready);
    applyList();
    emit currentChanged();
}

void QmlPreparation::analyzeSelection() {
    Library* pLibrary = QmlLibraryProxy::get();
    QList<AnalyzerScheduledTrack> tracks;
    for (const int id : m_pTracks->selection()) {
        tracks << AnalyzerScheduledTrack(TrackId(QVariant(id)));
    }
    if (tracks.isEmpty() && currentId() > 0) {
        tracks << AnalyzerScheduledTrack(m_pTrack->getId());
    }
    if (pLibrary && !tracks.isEmpty()) {
        emit pLibrary->analyzeTracks(tracks);
        say(tracks.size() == 1 ? QStringLiteral("Analyzing 1 track")
                               : QStringLiteral("Analyzing %1 tracks").arg(tracks.size()));
    }
}

void QmlPreparation::readyAndNext() {
    const int id = currentId();
    if (id <= 0) {
        step(1);
        return;
    }
    // The next one that is not ready, in the order of the list
    const auto& rows = m_pTracks->rows();
    const int count = static_cast<int>(rows.size());
    const int current = m_pTracks->rowOf(id);
    int next = 0;
    for (int i = 1; i <= count && next == 0; ++i) {
        const PreparationRow& row = rows[(std::max(-1, current) + i) % count];
        if (!row.ready && row.id != id) {
            next = row.id;
        }
    }
    setReady({id}, true);
    if (m_saveToFolder) {
        copyToFolder(id);
    }
    if (next > 0) {
        load(next);
    } else {
        stopPreview();
        set(kDeck, "play", 0.0);
        press(kDeck, "eject");
        say(QStringLiteral("All the tracks of this list are ready"));
    }
    applyList();
    emit currentChanged();
}

void QmlPreparation::copyToFolder(int trackId) {
    const PreparationRow* pRow = findRow(trackId);
    if (!pRow) {
        return;
    }
    const QString source = pRow->location;
    const QString folder = m_folder;
    if (QFileInfo(source).absoluteDir() == QDir(folder)) {
        return; // already there
    }
    if (!QDir().mkpath(folder)) {
        say(QStringLiteral("The folder %1 cannot be used").arg(QDir::toNativeSeparators(folder)));
        return;
    }
    const QString temporary = QDir(folder).filePath(
            QStringLiteral("%1.%2.preparing").arg(QFileInfo(source).fileName()).arg(trackId));
    ++m_copying;
    emit foldersChanged();
    QtConcurrent::run(&m_pool, [source, temporary] {
        return copyFile(source, temporary);
    }).then(this, [this, trackId, source, folder, temporary](bool copied) {
        --m_copying;
        const QString name = QFileInfo(source).fileName();
        if (!copied) {
            say(QStringLiteral("%1 was not copied: check the folder and the free space").arg(name));
        } else if (isRemovable(folder)) {
            // The library keeps the original: the pen drive comes and goes
            const QString target = freePath(folder, name);
            if (QFile::rename(temporary, target)) {
                say(QStringLiteral("Copied to %1").arg(QDir::toNativeSeparators(folder)));
            }
        } else {
            // The library changes to the copy when no deck uses the track
            store(trackId,
                    QStringLiteral("pending"),
                    toJson(QJsonArray{temporary, folder, name}));
            if (const auto pConfig = settings()) {
                pConfig->setValue(ConfigKey(kGroup, QStringLiteral("pending_copies")), true);
            }
            m_copyTimer.start();
        }
        emit foldersChanged();
    });
}

void QmlPreparation::finishCopies() {
    const QSqlDatabase db = database();
    if (!db.isOpen()) {
        return;
    }
    struct Pending {
        int trackId;
        QString temporary;
        QString folder;
        QString name;
    };
    std::vector<Pending> list;
    {
        QSqlQuery query(db);
        query.prepare(QStringLiteral(
                "SELECT track_id,pending FROM prep_track WHERE pending IS NOT NULL"));
        if (!run(query, "pending")) {
            m_copyTimer.stop();
            return;
        }
        while (query.next()) {
            const auto parts = QJsonDocument::fromJson(query.value(1).toByteArray()).array();
            list.push_back({query.value(0).toInt(),
                    parts.at(0).toString(),
                    parts.at(1).toString(),
                    parts.at(2).toString()});
        }
    }
    const QSet<TrackId> used = GlobalTrackCacheLocker().getCachedTrackIds();
    bool waiting = false;
    for (const Pending& pending : list) {
        if (!QFile::exists(pending.temporary)) {
            store(pending.trackId, QStringLiteral("pending"), QVariant());
            continue;
        }
        if (used.contains(TrackId(QVariant(pending.trackId)))) {
            waiting = true;
            continue;
        }
        const QString target = freePath(pending.folder, pending.name);
        if (!QFile::rename(pending.temporary, target)) {
            waiting = true;
            continue;
        }
        if (!moveLibraryTrack(pending.trackId, target)) {
            // The library stays with the original, the copy is in the folder
            qWarning() << "Preparation: the library keeps the original of" << pending.name;
        }
        store(pending.trackId, QStringLiteral("pending"), QVariant());
        say(QStringLiteral("Saved in %1").arg(QDir::toNativeSeparators(pending.folder)));
    }
    if (!waiting) {
        m_copyTimer.stop();
        if (const auto pConfig = settings()) {
            pConfig->setValue(ConfigKey(kGroup, QStringLiteral("pending_copies")), false);
        }
    }
}

bool QmlPreparation::moveLibraryTrack(int trackId, const QString& newLocation) {
    const QSqlDatabase db = database();
    ScopedTransaction transaction(db);
    QSqlQuery query(db);
    query.prepare(QStringLiteral(
            "SELECT track_locations.id,track_locations.location,directory,filename,filesize,"
            "title,artist,coverart_type,coverart_location FROM library INNER JOIN "
            "track_locations ON library.location=track_locations.id WHERE library.id=:id"));
    query.bindValue(QStringLiteral(":id"), trackId);
    if (!run(query, "place") || !query.next()) {
        return false;
    }
    const int locationId = query.value(0).toInt();
    const QString oldLocation = query.value(1).toString();
    const QString directory = query.value(2).toString();
    const QString fileName = query.value(3).toString();
    const QVariant fileSize = query.value(4);
    const QVariant title = query.value(5);
    const QVariant artist = query.value(6);
    const int coverType = query.value(7).toInt();
    const QString cover = query.value(8).toString();
    query.finish();

    const QFileInfo target(newLocation);
    query.prepare(QStringLiteral("UPDATE track_locations SET location=:location,"
                                 "directory=:directory,filename=:filename,fs_deleted=0,"
                                 "needs_verification=0 WHERE id=:id"));
    query.bindValue(QStringLiteral(":location"), newLocation);
    query.bindValue(QStringLiteral(":directory"), target.absolutePath());
    query.bindValue(QStringLiteral(":filename"), target.fileName());
    query.bindValue(QStringLiteral(":id"), locationId);
    if (!run(query, "move")) {
        return false;
    }
    // A picture next to the original stays the cover
    if (coverType == CoverInfoRelative::FILE && !cover.isEmpty() &&
            QFileInfo(cover).isRelative()) {
        query.prepare(QStringLiteral("UPDATE library SET coverart_location=:cover WHERE id=:id"));
        query.bindValue(QStringLiteral(":cover"), QDir(directory).filePath(cover));
        query.bindValue(QStringLiteral(":id"), trackId);
        run(query, "cover");
    }
    // The original stays known, hidden: a scan does not add it a second time
    query.prepare(QStringLiteral(
            "INSERT INTO track_locations (location,directory,filename,filesize,fs_deleted,"
            "needs_verification) VALUES (:location,:directory,:filename,:filesize,0,0)"));
    query.bindValue(QStringLiteral(":location"), oldLocation);
    query.bindValue(QStringLiteral(":directory"), directory);
    query.bindValue(QStringLiteral(":filename"), fileName);
    query.bindValue(QStringLiteral(":filesize"), fileSize);
    if (!run(query, "original")) {
        return false;
    }
    const QVariant originalId = query.lastInsertId();
    query.prepare(QStringLiteral("INSERT INTO library (title,artist,location,mixxx_deleted,"
                                 "played,header_parsed) VALUES (:title,:artist,:location,1,0,1)"));
    query.bindValue(QStringLiteral(":title"), title);
    query.bindValue(QStringLiteral(":artist"), artist);
    query.bindValue(QStringLiteral(":location"), originalId);
    if (!run(query, "hidden original") || !transaction.commit()) {
        return false;
    }
    qInfo() << "Preparation: the library uses the copy of" << fileName;
    collections()->internalCollection()->getTrackDAO().slotDatabaseTracksChanged(
            {TrackId(QVariant(trackId))});
    return true;
}

void QmlPreparation::saveSettings() {
    if (const auto pConfig = settings()) {
        pConfig->setValue(ConfigKey(kGroup, QStringLiteral("save_to_folder")), m_saveToFolder);
        pConfig->setValue(ConfigKey(kGroup, QStringLiteral("folder")), m_folder);
        pConfig->setValue(ConfigKey(kGroup, QStringLiteral("folders")), m_folders.join(QChar('|')));
        pConfig->setValue(ConfigKey(kGroup, QStringLiteral("sort")), m_sortKey);
        pConfig->setValue(
                ConfigKey(kGroup, QStringLiteral("sort_descending")), m_sortDescending);
    }
}

void QmlPreparation::setSaveToFolder(bool on) {
    if (m_saveToFolder != on) {
        m_saveToFolder = on;
        saveSettings();
        emit foldersChanged();
    }
}

QString QmlPreparation::folderName() const {
    const QString name = QDir(m_folder).dirName();
    return name.isEmpty() ? QDir::toNativeSeparators(m_folder) : name;
}

QVariantList QmlPreparation::folders() const {
    QVariantList list;
    if (!m_open) {
        return list;
    }
    QStringList seen;
    const auto add = [&](const QString& path, const QString& name, int level, bool own) {
        const QString clean = QDir::cleanPath(path);
        if (seen.contains(clean, Qt::CaseInsensitive)) {
            return;
        }
        seen << clean;
        list << QVariantMap{{QStringLiteral("path"), clean},
                {QStringLiteral("name"), name},
                {QStringLiteral("level"), level},
                {QStringLiteral("own"), own},
                {QStringLiteral("used"),
                        clean.compare(QDir::cleanPath(m_folder), Qt::CaseInsensitive) == 0}};
    };
    const QString base = baseFolder();
    add(base, QStringLiteral("Prepared"), 0, false);
    const auto subfolders = QDir(base).entryInfoList(
            QDir::Dirs | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase);
    for (const QFileInfo& subfolder : subfolders.mid(0, 24)) {
        add(subfolder.absoluteFilePath(), subfolder.fileName(), 1, false);
    }
    for (const QString& path : m_folders) {
        if (QFile::exists(path)) {
            add(path, QDir(path).dirName(), 0, true);
        }
    }
    if (QFile::exists(m_folder)) {
        add(m_folder, folderName(), 0, false);
    }
    for (const QStorageInfo& volume : QStorageInfo::mountedVolumes()) {
        if (volume.isValid() && volume.isReady() && !volume.isReadOnly() &&
                isRemovable(volume.rootPath())) {
            add(QDir(volume.rootPath()).filePath(QStringLiteral("Prepared")),
                    QStringLiteral("%1 (%2)").arg(volume.displayName(), volume.rootPath().left(2)),
                    0,
                    false);
        }
    }
    return list;
}

void QmlPreparation::useFolder(const QString& path) {
    if (path.isEmpty()) {
        return;
    }
    m_folder = QDir::cleanPath(path);
    m_saveToFolder = true;
    saveSettings();
    emit foldersChanged();
}

bool QmlPreparation::newFolder(const QString& name) {
    QString clean = name.simplified().left(60);
    clean.remove(QRegularExpression(QStringLiteral("[\\\\/:*?\"<>|]")));
    while (clean.endsWith(QChar('.')) || clean.endsWith(QChar(' '))) {
        clean.chop(1);
    }
    if (clean.isEmpty()) {
        return false;
    }
    const QString path = QDir(baseFolder()).filePath(clean);
    if (!QDir().mkpath(path)) {
        say(QStringLiteral("The folder could not be created"));
        return false;
    }
    useFolder(path);
    return true;
}

void QmlPreparation::chooseFolder() {
    const QString path = QFileDialog::getExistingDirectory(nullptr,
            QStringLiteral("Folder for the prepared tracks"),
            QFile::exists(m_folder)
                    ? m_folder
                    : QStandardPaths::writableLocation(QStandardPaths::MusicLocation));
    if (path.isEmpty()) {
        return;
    }
    const QString clean = QDir::cleanPath(path);
    m_folders.removeAll(clean);
    m_folders.prepend(clean);
    m_folders = m_folders.mid(0, 8);
    useFolder(clean);
}

void QmlPreparation::forgetFolder(const QString& path) {
    m_folders.removeAll(path);
    saveSettings();
    emit foldersChanged();
}

// --------------------------------------------------------------- preview

void QmlPreparation::preview(int trackId, double position) {
    if (!m_open || !collections() || !s_pPlayerManager) {
        return;
    }
    position = std::clamp(position, 0.0, 0.98);
    if (trackId == m_previewId) {
        set(kPreviewDeck, "playposition", position);
        set(kPreviewDeck, "play", 1.0);
        return;
    }
    const TrackPointer pTrack = collections()->getTrackById(TrackId(QVariant(trackId)));
    if (!pTrack || !QFile::exists(pTrack->getLocation())) {
        say(QStringLiteral("The file of this track was not found"));
        return;
    }
    set(kDeck, "play", 0.0);
    set(kPreviewDeck, "play", 0.0);
    m_previewId = trackId;
    m_watched.resize(1);
    // From the place of the click, once the track is there
    auto pLoaded = std::make_unique<ControlProxy>(kPreviewDeck, QStringLiteral("track_loaded"));
    pLoaded->connectValueChanged(this, [this, trackId, position](double loaded) {
        if (loaded > 0 && m_previewId == trackId) {
            set(kPreviewDeck, "playposition", position);
            set(kPreviewDeck, "play", 1.0);
        }
    });
    m_watched.push_back(std::move(pLoaded));
    s_pPlayerManager->slotLoadTrackToPlayer(pTrack, kPreviewDeck, false);
    emit previewChanged();
}

void QmlPreparation::stopPreview() {
    if (!m_previewId) {
        return;
    }
    m_previewId = 0;
    set(kPreviewDeck, "play", 0.0);
    press(kPreviewDeck, "eject");
    emit previewChanged();
}

// --------------------------------------------- the waveforms of the list

PreparationOverview::PreparationOverview(QQuickItem* parent)
        : QQuickPaintedItem(parent) {
    if (OverviewCache* pCache = OverviewCache::instance()) {
        connect(pCache,
                &OverviewCache::overviewReady,
                this,
                [this](const QObject*, TrackId trackId, bool) {
                    if (trackId == TrackId(QVariant(m_trackId))) {
                        update();
                    }
                });
        connect(pCache, &OverviewCache::overviewChanged, this, [this](TrackId trackId) {
            if (trackId == TrackId(QVariant(m_trackId))) {
                update();
            }
        });
    }
}

void PreparationOverview::setTrackId(int trackId) {
    if (m_trackId != trackId) {
        m_trackId = trackId;
        update();
        emit trackIdChanged();
    }
}

void PreparationOverview::setCues(const QVariantList& cues) {
    if (m_cues != cues) {
        m_cues = cues;
        update();
        emit cuesChanged();
    }
}

void PreparationOverview::paint(QPainter* pPainter) {
    OverviewCache* pCache = OverviewCache::instance();
    if (!pCache || m_trackId <= 0 || !window()) {
        return;
    }
    const double scale = window()->effectiveDevicePixelRatio();
    const QSize size = (QSizeF(width(), height()) * scale).toSize();
    const TrackId trackId{QVariant(m_trackId)};
    QPixmap pixmap = pCache->requestCachedOverview(OverviewType::RGB, trackId, this, size);
    if (pixmap.isNull()) {
        pixmap = pCache->requestUncachedOverview(
                OverviewType::RGB, WaveformSignalColors(), trackId, this, size);
    }
    if (!pixmap.isNull()) {
        // The overviews of the library show one half of the signal: here both
        const QRectF half(0, 0, width(), height() / 2.0);
        pPainter->setRenderHint(QPainter::SmoothPixmapTransform);
        pPainter->drawPixmap(half, pixmap, QRectF(pixmap.rect()));
        pPainter->save();
        pPainter->translate(0, height());
        pPainter->scale(1, -1);
        pPainter->drawPixmap(half, pixmap, QRectF(pixmap.rect()));
        pPainter->restore();
    }
    // The hot cues as small flags
    const double unit = height() / 28.0;
    for (int i = 0; i + 1 < m_cues.size(); i += 2) {
        const double x = std::clamp(m_cues[i].toDouble(), 0.0, 1.0) * (width() - 6 * unit);
        const QColor color = m_cues[i + 1].value<QColor>();
        pPainter->fillRect(QRectF(x, 0, 2 * unit, 8 * unit), color);
        pPainter->fillRect(QRectF(x, 0, 6 * unit, 4 * unit), color);
    }
}

} // namespace qml
} // namespace mixxx

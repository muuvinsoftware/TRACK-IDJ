#include "library/smartcrates/smartcratefeature.h"

#include <QAction>
#include <QColorDialog>
#include <QInputDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QMessageBox>
#include <QPainter>
#include <QPixmap>
#include <QSqlQuery>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <vector>

#include "control/controlpushbutton.h"
#include "library/basetracktablemodel.h"
#include "library/library.h"
#include "library/librarytablemodel.h"
#include "library/trackcollection.h"
#include "library/trackcollectionmanager.h"
#include "library/treeitem.h"
#include "library/treeitemmodel.h"
#include "mixer/playerinfo.h"
#include "moc_smartcratefeature.cpp"
#include "track/keyutils.h"
#include "track/track.h"
#include "widget/wlibrarysidebar.h"

namespace {

const ConfigKey kSmartCratesConfigKey =
        ConfigKey(QStringLiteral("[Library]"), QStringLiteral("SmartCrates"));

// Sidebar item data for the built-in suggestions item. Smart crates use their
// index in m_smartCrates.
constexpr int kSuggestionsItemData = -1;

// Sidebar item data of the automatic crates ("auto:" + query) and of their
// group items
const QString kAutoCratePrefix = QStringLiteral("auto:");
const QString kAutoGroupData = QStringLiteral("group:");

QList<SmartCrateFeature::SmartCrate> defaultSmartCrates() {
    return {
            {QObject::tr("Top Rated"),
                    QStringLiteral("rating:>=4"),
                    QColor(0xFFC400),
                    QStringLiteral("\u2B50")},
            {QObject::tr("Never Played"),
                    QStringLiteral("played:0"),
                    QColor(0x00C8FF),
                    QStringLiteral("\U0001F195")},
            {QObject::tr("Warm-up (100-120 BPM)"),
                    QStringLiteral("bpm:100-120"),
                    QColor(0xFF7A00),
                    QStringLiteral("\U0001F305")},
            {QObject::tr("Peak Time (124-130 BPM)"),
                    QStringLiteral("bpm:124-130"),
                    QColor(0xFF1A1A),
                    QStringLiteral("\U0001F525")},
    };
}

// Emojis to choose from for a smart crate
QStringList crateEmojis() {
    return {
            QString(),
            QStringLiteral("\U0001F525"), // fire
            QStringLiteral("\u26A1"),     // high voltage
            QStringLiteral("\U0001F319"), // moon
            QStringLiteral("\U0001F305"), // sunrise
            QStringLiteral("\U0001F389"), // party popper
            QStringLiteral("\U0001F48E"), // gem
            QStringLiteral("\U0001F3A7"), // headphones
            QStringLiteral("\U0001F680"), // rocket
            QStringLiteral("\u2764\uFE0F"), // heart
            QStringLiteral("\u2B50"),     // star
            QStringLiteral("\U0001F334"), // palm tree
            QStringLiteral("\U0001F3C6"), // trophy
            QStringLiteral("\U0001F3B9"), // keyboard
            QStringLiteral("\U0001F941"), // drum
            QStringLiteral("\U0001F30A"), // wave
            QStringLiteral("\U0001F308"), // rainbow
            QStringLiteral("\U0001F4BF"), // disc
    };
}

// Round colored dot used as the sidebar icon of a crate
QIcon colorDotIcon(const QColor& color) {
    if (!color.isValid()) {
        return QIcon();
    }
    QPixmap pixmap(32, 32);
    pixmap.fill(Qt::transparent);
    QPainter painter(&pixmap);
    painter.setRenderHint(QPainter::Antialiasing);
    painter.setPen(QPen(color.darker(160), 2));
    painter.setBrush(color);
    painter.drawEllipse(QRectF(5, 5, 22, 22));
    return QIcon(pixmap);
}

// Tempo colors from blue (slow) to red (fast), like a heat map
QColor bpmColor(int bpm) {
    const double hue = std::clamp(220.0 - (bpm - 95) * 220.0 / 50.0, 0.0, 220.0);
    return QColor::fromHsvF(static_cast<float>(hue / 360.0), 0.85f, 1.0f);
}

QString bpmEmoji(int bpm) {
    if (bpm < 110) {
        return QStringLiteral("\U0001F319"); // moon: warm-up, downtempo
    }
    if (bpm < 120) {
        return QStringLiteral("\U0001F305"); // sunrise
    }
    if (bpm < 128) {
        return QStringLiteral("\U0001F525"); // fire: peak time house
    }
    if (bpm < 136) {
        return QStringLiteral("\u26A1"); // high voltage: techno
    }
    return QStringLiteral("\U0001F680"); // rocket
}

// Camelot wheel colors: each number has its own hue, minor keys (A) are
// deeper and major keys (B) lighter
QColor camelotColor(int number, bool major) {
    const double hue = std::fmod((number - 1) * 30.0, 360.0);
    return major
            ? QColor::fromHsvF(static_cast<float>(hue / 360.0), 0.45f, 1.0f)
            : QColor::fromHsvF(static_cast<float>(hue / 360.0), 0.85f, 0.95f);
}

QString queryHelpText() {
    return QObject::tr(
            "Enter the rule using the library search syntax, e.g.\n"
            "  bpm:124-128 rating:>=4 genre:house\n"
            "  ~key:8A ~bpm:126   (compatible key, similar tempo)\n"
            "  played:0 -genre:techno   (never played, not techno)\n"
            "  year:>2015 | genre:disco   (\"|\" means OR)");
}

} // anonymous namespace

SmartCrateFeature::SmartCrateFeature(Library* pLibrary, UserSettingsPointer pConfig)
        : LibraryFeature(pLibrary, pConfig, QStringLiteral("smartcrates")),
          m_suggestionsTitle(tr("Track Radar")),
          m_pSidebarModel(make_parented<TreeItemModel>(this)),
          m_pTableModel(new LibraryTableModel(this,
                  pLibrary->trackCollectionManager(),
                  "mixxx.db.model.smartcrates")),
          m_activeView(ActiveView::None),
          m_activeCrateIndex(-1) {
    loadFromConfig();
    rebuildChildModel();

    connect(&PlayerInfo::instance(),
            &PlayerInfo::currentPlayingTrackChanged,
            this,
            &SmartCrateFeature::slotCurrentPlayingTrackChanged);
    connect(&PlayerInfo::instance(),
            &PlayerInfo::currentPlayingTempoChanged,
            this,
            &SmartCrateFeature::slotCurrentPlayingTrackChanged);

    m_pShowMatches = std::make_unique<ControlPushButton>(
            ConfigKey(QStringLiteral("[Library]"), QStringLiteral("show_matches")));
    m_pShowMatches->setButtonMode(mixxx::control::ButtonMode::Toggle);
    connect(m_pShowMatches.get(),
            &ControlObject::valueChanged,
            this,
            &SmartCrateFeature::slotShowMatches);
    connect(pLibrary,
            &Library::showTrackModel,
            this,
            &SmartCrateFeature::slotShowTrackModel);
    connect(pLibrary,
            &Library::switchToView,
            this,
            &SmartCrateFeature::slotSwitchToView);

    // Automatic BPM and key crates, rebuilt a moment after library changes
    m_autoCratesTimer.setSingleShot(true);
    m_autoCratesTimer.setInterval(3000);
    connect(&m_autoCratesTimer,
            &QTimer::timeout,
            this,
            &SmartCrateFeature::slotUpdateAutoCrates);
    TrackCollection* pTrackCollection =
            pLibrary->trackCollectionManager()->internalCollection();
    const auto scheduleUpdate = [this]() {
        m_autoCratesTimer.start();
    };
    connect(pTrackCollection, &TrackCollection::tracksAdded, this, scheduleUpdate);
    connect(pTrackCollection, &TrackCollection::tracksChanged, this, scheduleUpdate);
    connect(pTrackCollection, &TrackCollection::tracksRemoved, this, scheduleUpdate);
    slotUpdateAutoCrates();
}

SmartCrateFeature::~SmartCrateFeature() = default;

void SmartCrateFeature::setActiveView(ActiveView view) {
    m_activeView = view;
    // Does not come back to slotShowMatches
    m_pShowMatches->set(view == ActiveView::Suggestions ? 1.0 : 0.0);
}

void SmartCrateFeature::slotShowMatches(double value) {
    const bool shown = m_activeView == ActiveView::Suggestions;
    if (value > 0.0 && !shown) {
        m_pLibrary->showFeature(QStringLiteral("SmartCrateFeature"));
    } else if (value <= 0.0 && shown) {
        m_pLibrary->showFeature(QStringLiteral("MixxxLibraryFeature"));
    }
}

void SmartCrateFeature::slotShowTrackModel(QAbstractItemModel* pModel) {
    if (pModel != m_pTableModel) {
        setActiveView(ActiveView::None);
    }
}

void SmartCrateFeature::slotSwitchToView(const QString& view) {
    if (view != Library::trackViewName()) {
        setActiveView(ActiveView::None);
    }
}

void SmartCrateFeature::slotUpdateAutoCrates() {
    const QSqlDatabase database =
            m_pLibrary->trackCollectionManager()->internalCollection()->database();
    QList<AutoCrate> bpmCrates;
    QList<AutoCrate> keyCrates;
    {
        QSqlQuery query(database);
        query.prepare(QStringLiteral(
                "SELECT CAST(library.bpm AS INTEGER) AS tempo, COUNT(*) "
                "FROM library JOIN track_locations "
                "ON library.location = track_locations.id "
                "WHERE library.mixxx_deleted = 0 AND track_locations.fs_deleted = 0 "
                "AND library.bpm >= 1 GROUP BY tempo ORDER BY tempo"));
        if (query.exec()) {
            while (query.next()) {
                const int bpm = query.value(0).toInt();
                const int count = query.value(1).toInt();
                bpmCrates.append({QStringLiteral("%1 %2 BPM (%3)")
                                          .arg(bpmEmoji(bpm),
                                                  QString::number(bpm),
                                                  QString::number(count)),
                        QStringLiteral("bpm:=%1").arg(bpm),
                        bpmColor(bpm)});
            }
        }
    }
    {
        QSqlQuery query(database);
        query.prepare(QStringLiteral(
                "SELECT library.key_id, COUNT(*) "
                "FROM library JOIN track_locations "
                "ON library.location = track_locations.id "
                "WHERE library.mixxx_deleted = 0 AND track_locations.fs_deleted = 0 "
                "AND library.key_id > 0 GROUP BY library.key_id"));
        struct KeyEntry {
            int number;
            bool major;
            AutoCrate crate;
        };
        std::vector<KeyEntry> keys;
        if (query.exec()) {
            while (query.next()) {
                const auto key = static_cast<mixxx::track::io::key::ChromaticKey>(
                        query.value(0).toInt());
                const int count = query.value(1).toInt();
                const QString camelot = KeyUtils::keyToString(key, KeyUtils::KeyNotation::Lancelot);
                const QString traditional =
                        KeyUtils::keyToString(key, KeyUtils::KeyNotation::Traditional);
                const bool major = camelot.endsWith(QChar('B'));
                const int number = camelot.left(camelot.size() - 1).toInt();
                if (number < 1 || number > 12) {
                    continue;
                }
                keys.push_back({number,
                        major,
                        {QStringLiteral("%1 %2 \u00B7 %3 (%4)")
                                        .arg(QStringLiteral("\U0001F3B9"),
                                                camelot,
                                                traditional,
                                                QString::number(count)),
                                QStringLiteral("key:%1").arg(camelot),
                                camelotColor(number, major)}});
            }
        }
        // Around the Camelot wheel: 1A 1B 2A 2B ...
        std::sort(keys.begin(), keys.end(), [](const KeyEntry& a, const KeyEntry& b) {
            return a.number != b.number ? a.number < b.number : !a.major && b.major;
        });
        for (const KeyEntry& entry : keys) {
            keyCrates.append(entry.crate);
        }
    }
    const auto sameCrates = [](const QList<AutoCrate>& a, const QList<AutoCrate>& b) {
        if (a.size() != b.size()) {
            return false;
        }
        for (int i = 0; i < a.size(); ++i) {
            if (a.at(i).label != b.at(i).label) {
                return false;
            }
        }
        return true;
    };
    if (sameCrates(bpmCrates, m_bpmCrates) && sameCrates(keyCrates, m_keyCrates)) {
        return;
    }
    // While tracks are analysed only the counters in the labels change:
    // rename the items in place. Rebuilding the tree resets the whole
    // sidebar (closing what the user opened) and stalls the GUI thread,
    // which draws the waveforms, every few seconds.
    const auto sameQueries = [](const QList<AutoCrate>& a, const QList<AutoCrate>& b) {
        if (a.size() != b.size()) {
            return false;
        }
        for (int i = 0; i < a.size(); ++i) {
            if (a.at(i).query != b.at(i).query) {
                return false;
            }
        }
        return true;
    };
    if (sameQueries(bpmCrates, m_bpmCrates) && sameQueries(keyCrates, m_keyCrates) &&
            relabelAutoCrates(QStringLiteral("bpm"), bpmCrates) &&
            relabelAutoCrates(QStringLiteral("key"), keyCrates)) {
        m_bpmCrates = bpmCrates;
        m_keyCrates = keyCrates;
        return;
    }
    m_bpmCrates = bpmCrates;
    m_keyCrates = keyCrates;
    rebuildChildModel();
}

bool SmartCrateFeature::relabelAutoCrates(const QString& name, const QList<AutoCrate>& crates) {
    if (crates.isEmpty()) {
        return true;
    }
    TreeItem* pRoot = m_pSidebarModel->getRootItem();
    if (!pRoot) {
        return false;
    }
    const QVariant groupData(QString(kAutoGroupData + name));
    for (int groupRow = 0; groupRow < pRoot->childRows(); ++groupRow) {
        TreeItem* pGroup = pRoot->child(groupRow);
        if (!pGroup || pGroup->getData() != groupData) {
            continue;
        }
        if (pGroup->childRows() != crates.size()) {
            return false;
        }
        const QModelIndex groupIndex = m_pSidebarModel->index(groupRow, 0, QModelIndex());
        for (int row = 0; row < crates.size(); ++row) {
            TreeItem* pItem = pGroup->child(row);
            if (pItem->getLabel() != crates.at(row).label) {
                pItem->setLabel(crates.at(row).label);
                m_pSidebarModel->triggerRepaint(m_pSidebarModel->index(row, 0, groupIndex));
            }
        }
        return true;
    }
    return false;
}

QVariant SmartCrateFeature::title() {
    return tr("Smart Crates");
}

TreeItemModel* SmartCrateFeature::sidebarModel() const {
    return m_pSidebarModel;
}

void SmartCrateFeature::bindSidebarWidget(WLibrarySidebar* pSidebarWidget) {
    m_pSidebarWidget = pSidebarWidget;
}

// static
QString SmartCrateFeature::buildSuggestionQuery(const TrackPointer& pTrack) {
    if (!pTrack) {
        return QString();
    }
    QStringList terms;
    const auto key = PlayerInfo::instance().getPlayingKey(pTrack);
    if (key != mixxx::track::io::key::INVALID) {
        // Open Key notation is notation-independent for the parser and
        // fuzzy (~) matching expands to all harmonically compatible keys.
        terms << QStringLiteral("~key:") +
                        KeyUtils::keyToString(key, KeyUtils::KeyNotation::OpenKey);
    }
    const double bpm = PlayerInfo::instance().getPlayingBpm(pTrack);
    if (bpm > 0.0) {
        // Fuzzy BPM matching uses the range configured in the library
        // preferences and also matches half/double tempo.
        terms << QStringLiteral("~bpm:") + QString::number(bpm, 'f', 1);
    }
    if (terms.isEmpty()) {
        return QString();
    }
    if (pTrack->getId().isValid()) {
        terms << QStringLiteral("-id:") + pTrack->getId().toString();
    }
    return terms.join(QChar(' '));
}

QString SmartCrateFeature::buildRadarQuery(const TrackPointer& pTrack) const {
    if (!pTrack) {
        return QString();
    }
    const auto playingKey = PlayerInfo::instance().getPlayingKey(pTrack);
    const double playingBpm = PlayerInfo::instance().getPlayingBpm(pTrack);
    if (playingKey == mixxx::track::io::key::INVALID || playingBpm <= 0.0) {
        return QString();
    }
    const int playingEnergy = pTrack->getEnergy();
    QSet<qint64> excluded;
    if (pTrack->getId().isValid()) {
        excluded.insert(pTrack->getId().toVariant().toLongLong());
    }
    const QMap<QString, TrackPointer> loaded = PlayerInfo::instance().getLoadedTracks();
    for (const TrackPointer& pLoaded : loaded) {
        if (pLoaded && pLoaded->getId().isValid()) {
            excluded.insert(pLoaded->getId().toVariant().toLongLong());
        }
    }
    struct Ranked {
        qint64 id;
        int score;
        double bpmGap;
    };
    std::vector<Ranked> ranked;
    QSqlQuery query(m_pLibrary->trackCollectionManager()->internalCollection()->database());
    query.setForwardOnly(true);
    // Not played in the last 6 hours (this set)
    query.prepare(QStringLiteral(
            "SELECT library.id, library.key_id, library.bpm, library.energy "
            "FROM library JOIN track_locations ON library.location = track_locations.id "
            "WHERE library.mixxx_deleted = 0 AND track_locations.fs_deleted = 0 "
            "AND library.bpm > 0 AND library.key_id > 0 "
            "AND (library.last_played_at IS NULL OR "
            "library.last_played_at < datetime('now', '-6 hours'))"));
    if (!query.exec()) {
        return QString();
    }
    while (query.next()) {
        const qint64 id = query.value(0).toLongLong();
        if (excluded.contains(id)) {
            continue;
        }
        const auto key = KeyUtils::keyFromNumericValue(query.value(1).toInt());
        const double bpm = query.value(2).toDouble();
        const int score = BaseTrackTableModel::mixScore(
                key, bpm, query.value(3).toInt(), playingKey, playingBpm, playingEnergy);
        // Only good matches (the ones colored in the library)
        if (score < 45) {
            continue;
        }
        double ratio = bpm / playingBpm;
        if (ratio > 1.5) {
            ratio /= 2.0;
        } else if (ratio < 0.75) {
            ratio *= 2.0;
        }
        ranked.push_back({id, score, std::abs(ratio - 1.0)});
    }
    if (ranked.empty()) {
        return QString();
    }
    std::sort(ranked.begin(), ranked.end(), [](const Ranked& a, const Ranked& b) {
        if (a.score != b.score) {
            return a.score > b.score;
        }
        return a.bpmGap < b.bpmGap;
    });
    constexpr std::size_t kRadarSize = 50;
    if (ranked.size() > kRadarSize) {
        ranked.resize(kRadarSize);
    }
    QStringList ids;
    for (const Ranked& track : ranked) {
        ids << QString::number(track.id);
    }
    if (ids.size() == 1) {
        // The ranked form is a list (two values)
        ids << ids.first();
    }
    return QStringLiteral("id:") + ids.join(QChar(','));
}

void SmartCrateFeature::activate() {
    // The root item shows the suggestions; this is the most useful view
    // while performing.
    showSuggestions();
}

void SmartCrateFeature::activateChild(const QModelIndex& index) {
    TreeItem* pItem = m_pSidebarModel->getItem(index);
    if (!pItem) {
        return;
    }
    const QVariant data = pItem->getData();
    if (data.typeId() == QMetaType::QString) {
        const QString text = data.toString();
        if (text.startsWith(kAutoCratePrefix)) {
            showQuery(text.mid(kAutoCratePrefix.size()));
        }
        // The group items only open and close
        return;
    }
    if (data.toInt() == kSuggestionsItemData) {
        showSuggestions();
        return;
    }
    showSmartCrate(crateIndexFromModelIndex(index));
}

QString SmartCrateFeature::buildMatchesQuery() const {
    TrackPointer pTrack = PlayerInfo::instance().getCurrentPlayingTrack();
    if (!pTrack) {
        // Nothing plays: the track waiting on a deck
        const QMap<QString, TrackPointer> loaded = PlayerInfo::instance().getLoadedTracks();
        pTrack = loaded.value(QStringLiteral("[Channel1]"));
        if (!pTrack) {
            pTrack = loaded.value(QStringLiteral("[Channel2]"));
        }
    }
    QString query = buildRadarQuery(pTrack);
    if (query.isEmpty()) {
        query = buildSuggestionQuery(pTrack);
    }
    // No track (or not analyzed yet): match nothing instead of showing the
    // whole library
    return query.isEmpty() ? QStringLiteral("id:0") : query;
}

void SmartCrateFeature::showSuggestions() {
    const QString query = buildMatchesQuery();
    m_matchesQuery = query;
    setActiveView(ActiveView::Suggestions);
    m_activeCrateIndex = -1;
    emit saveModelState();
    m_pTableModel->setExtraFilter(query);
    m_pTableModel->select();
    emit showTrackModel(m_pTableModel);
    emit enableCoverArtDisplay(true);
}

void SmartCrateFeature::showSmartCrate(int crateIndex) {
    if (crateIndex < 0 || crateIndex >= m_smartCrates.size()) {
        return;
    }
    setActiveView(ActiveView::SmartCrate);
    m_activeCrateIndex = crateIndex;
    emit saveModelState();
    m_pTableModel->setExtraFilter(m_smartCrates.at(crateIndex).query);
    m_pTableModel->select();
    emit showTrackModel(m_pTableModel);
    emit enableCoverArtDisplay(true);
}

void SmartCrateFeature::showQuery(const QString& query) {
    setActiveView(ActiveView::AutoCrate);
    m_activeCrateIndex = -1;
    emit saveModelState();
    m_pTableModel->setExtraFilter(query);
    m_pTableModel->select();
    emit showTrackModel(m_pTableModel);
    emit enableCoverArtDisplay(true);
}

void SmartCrateFeature::slotCurrentPlayingTrackChanged(TrackPointer pTrack) {
    // Keep the matches in sync with the deck that is audible. With the music
    // stopped the last list stays; a list that did not change is not reloaded,
    // so the selection is kept.
    if (!pTrack || m_activeView != ActiveView::Suggestions) {
        return;
    }
    const QString query = buildMatchesQuery();
    if (query == m_matchesQuery) {
        return;
    }
    m_matchesQuery = query;
    m_pTableModel->setExtraFilter(query);
    m_pTableModel->select();
}

void SmartCrateFeature::onRightClick(const QPoint& globalPos) {
    QMenu menu(m_pSidebarWidget);
    QAction* pCreateAction = menu.addAction(tr("Create New Smart Crate..."));
    connect(pCreateAction,
            &QAction::triggered,
            this,
            &SmartCrateFeature::slotCreateSmartCrate);
    menu.exec(globalPos);
}

void SmartCrateFeature::onRightClickChild(
        const QPoint& globalPos, const QModelIndex& index) {
    const int crateIndex = crateIndexFromModelIndex(index);
    QMenu menu(m_pSidebarWidget);
    QAction* pCreateAction = menu.addAction(tr("Create New Smart Crate..."));
    connect(pCreateAction,
            &QAction::triggered,
            this,
            &SmartCrateFeature::slotCreateSmartCrate);
    if (crateIndex >= 0) {
        menu.addSeparator();
        QAction* pEditAction = menu.addAction(tr("Edit Rule..."));
        connect(pEditAction, &QAction::triggered, this, [this, crateIndex]() {
            if (crateIndex >= m_smartCrates.size()) {
                return;
            }
            SmartCrate crate = m_smartCrates.at(crateIndex);
            if (editSmartCrate(&crate, tr("Edit Smart Crate"))) {
                m_smartCrates[crateIndex] = crate;
                saveToConfig();
                rebuildChildModel();
                if (m_activeView == ActiveView::SmartCrate &&
                        m_activeCrateIndex == crateIndex) {
                    showSmartCrate(crateIndex);
                }
            }
        });
        QAction* pColorAction = menu.addAction(tr("Change Color..."));
        connect(pColorAction, &QAction::triggered, this, [this, crateIndex]() {
            if (crateIndex >= m_smartCrates.size()) {
                return;
            }
            const QColor current = m_smartCrates.at(crateIndex).color;
            const QColor color = QColorDialog::getColor(
                    current.isValid() ? current : QColor(0xFF2D95),
                    nullptr,
                    tr("Smart Crate Color"));
            if (!color.isValid()) {
                return;
            }
            m_smartCrates[crateIndex].color = color;
            saveToConfig();
            rebuildChildModel();
        });
        if (m_smartCrates.at(crateIndex).color.isValid()) {
            QAction* pNoColorAction = menu.addAction(tr("Remove Color"));
            connect(pNoColorAction, &QAction::triggered, this, [this, crateIndex]() {
                if (crateIndex >= m_smartCrates.size()) {
                    return;
                }
                m_smartCrates[crateIndex].color = QColor();
                saveToConfig();
                rebuildChildModel();
            });
        }
        QAction* pEmojiAction = menu.addAction(tr("Choose Emoji..."));
        connect(pEmojiAction, &QAction::triggered, this, [this, crateIndex]() {
            if (crateIndex >= m_smartCrates.size()) {
                return;
            }
            QStringList emojis = crateEmojis();
            emojis[0] = tr("(none)");
            const QString current = m_smartCrates.at(crateIndex).emoji;
            int currentIndex = emojis.indexOf(current);
            if (current.isEmpty()) {
                currentIndex = 0;
            } else if (currentIndex < 0) {
                emojis.append(current);
                currentIndex = static_cast<int>(emojis.size()) - 1;
            }
            bool ok = false;
            // Editable, so any emoji can be typed or pasted too
            const QString emoji = QInputDialog::getItem(nullptr,
                    tr("Smart Crate Emoji"),
                    tr("Emoji shown before the name:"),
                    emojis,
                    currentIndex,
                    true,
                    &ok)
                                          .trimmed();
            if (!ok) {
                return;
            }
            m_smartCrates[crateIndex].emoji = emoji == tr("(none)") ? QString() : emoji;
            saveToConfig();
            rebuildChildModel();
        });
        menu.addSeparator();
        QAction* pRenameAction = menu.addAction(tr("Rename"));
        connect(pRenameAction, &QAction::triggered, this, [this, index]() {
            renameItem(index);
        });
        QAction* pDeleteAction = menu.addAction(tr("Remove"));
        connect(pDeleteAction, &QAction::triggered, this, [this, index]() {
            deleteItem(index);
        });
    }
    menu.exec(globalPos);
}

void SmartCrateFeature::renameItem(const QModelIndex& index) {
    const int crateIndex = crateIndexFromModelIndex(index);
    if (crateIndex < 0) {
        return;
    }
    bool ok = false;
    const QString newName = QInputDialog::getText(nullptr,
            tr("Rename Smart Crate"),
            tr("Enter new name for smart crate:"),
            QLineEdit::Normal,
            m_smartCrates.at(crateIndex).name,
            &ok)
                                    .trimmed();
    if (!ok || newName.isEmpty()) {
        return;
    }
    m_smartCrates[crateIndex].name = newName;
    saveToConfig();
    rebuildChildModel();
}

void SmartCrateFeature::deleteItem(const QModelIndex& index) {
    const int crateIndex = crateIndexFromModelIndex(index);
    if (crateIndex < 0) {
        return;
    }
    const QString name = m_smartCrates.at(crateIndex).name;
    const auto answer = QMessageBox::question(nullptr,
            tr("Remove Smart Crate"),
            tr("Do you really want to remove the smart crate \"%1\"?\n"
               "No tracks will be deleted.")
                    .arg(name));
    if (answer != QMessageBox::Yes) {
        return;
    }
    m_smartCrates.removeAt(crateIndex);
    saveToConfig();
    rebuildChildModel();
    if (m_activeView == ActiveView::SmartCrate) {
        if (m_activeCrateIndex == crateIndex) {
            showSuggestions();
        } else if (m_activeCrateIndex > crateIndex) {
            --m_activeCrateIndex;
        }
    }
}

void SmartCrateFeature::slotCreateSmartCrate() {
    SmartCrate crate;
    // Prefill with the current search so users can turn a search into a
    // smart crate in one step.
    crate.query = m_pTableModel->currentSearch();
    if (!editSmartCrate(&crate, tr("Create New Smart Crate"))) {
        return;
    }
    m_smartCrates.append(crate);
    saveToConfig();
    rebuildChildModel();
    showSmartCrate(m_smartCrates.size() - 1);
}

bool SmartCrateFeature::editSmartCrate(SmartCrate* pCrate, const QString& dialogTitle) {
    bool ok = false;
    const QString name = QInputDialog::getText(nullptr,
            dialogTitle,
            tr("Name:"),
            QLineEdit::Normal,
            pCrate->name,
            &ok)
                                 .trimmed();
    if (!ok || name.isEmpty()) {
        return false;
    }
    const QString query = QInputDialog::getText(nullptr,
            dialogTitle,
            queryHelpText(),
            QLineEdit::Normal,
            pCrate->query,
            &ok)
                                  .trimmed();
    if (!ok || query.isEmpty()) {
        return false;
    }
    pCrate->name = name;
    pCrate->query = query;
    return true;
}

int SmartCrateFeature::crateIndexFromModelIndex(const QModelIndex& index) const {
    if (!index.isValid()) {
        return -1;
    }
    TreeItem* pItem = m_pSidebarModel->getItem(index);
    if (!pItem) {
        return -1;
    }
    bool ok = false;
    const int data = pItem->getData().toInt(&ok);
    if (!ok || data < 0 || data >= m_smartCrates.size()) {
        return -1;
    }
    return data;
}

void SmartCrateFeature::loadFromConfig() {
    const QString json = m_pConfig->getValueString(kSmartCratesConfigKey);
    if (json.isEmpty()) {
        m_smartCrates = defaultSmartCrates();
        saveToConfig();
        return;
    }
    m_smartCrates.clear();
    const QJsonArray array = QJsonDocument::fromJson(json.toUtf8()).array();
    for (const auto& value : array) {
        const QJsonObject object = value.toObject();
        SmartCrate crate{object.value(QStringLiteral("name")).toString(),
                object.value(QStringLiteral("query")).toString(),
                QColor(object.value(QStringLiteral("color")).toString()),
                object.value(QStringLiteral("emoji")).toString()};
        if (!crate.name.isEmpty() && !crate.query.isEmpty()) {
            m_smartCrates.append(crate);
        }
    }
}

void SmartCrateFeature::saveToConfig() const {
    QJsonArray array;
    for (const auto& crate : std::as_const(m_smartCrates)) {
        QJsonObject object;
        object.insert(QStringLiteral("name"), crate.name);
        object.insert(QStringLiteral("query"), crate.query);
        if (crate.color.isValid()) {
            object.insert(QStringLiteral("color"), crate.color.name());
        }
        if (!crate.emoji.isEmpty()) {
            object.insert(QStringLiteral("emoji"), crate.emoji);
        }
        array.append(object);
    }
    m_pConfig->setValue(kSmartCratesConfigKey,
            QString::fromUtf8(QJsonDocument(array).toJson(QJsonDocument::Compact)));
}

QString SmartCrateFeature::smartCrateLabel(const SmartCrate& crate) const {
    return crate.emoji.isEmpty() ? crate.name : crate.emoji + QChar(' ') + crate.name;
}

void SmartCrateFeature::rebuildChildModel() {
    std::unique_ptr<TreeItem> pRootItem = TreeItem::newRoot(this);
    pRootItem->appendChild(m_suggestionsTitle, kSuggestionsItemData);
    for (int i = 0; i < m_smartCrates.size(); ++i) {
        TreeItem* pItem = pRootItem->appendChild(smartCrateLabel(m_smartCrates.at(i)), i);
        pItem->setIcon(colorDotIcon(m_smartCrates.at(i).color));
    }
    // Automatic organization of the whole library by tempo and by key
    const auto appendGroup = [&pRootItem](const QString& title,
                                     const QString& name,
                                     const QList<AutoCrate>& crates) {
        if (crates.isEmpty()) {
            return;
        }
        TreeItem* pGroup = pRootItem->appendChild(title, QVariant(QString(kAutoGroupData + name)));
        for (const AutoCrate& crate : crates) {
            TreeItem* pItem = pGroup->appendChild(
                    crate.label, QVariant(QString(kAutoCratePrefix + crate.query)));
            pItem->setIcon(colorDotIcon(crate.color));
        }
    };
    appendGroup(QStringLiteral("\U0001F39A ") + tr("By BPM"), QStringLiteral("bpm"), m_bpmCrates);
    appendGroup(QStringLiteral("\U0001F3B9 ") + tr("By Key (Camelot)"),
            QStringLiteral("key"),
            m_keyCrates);
    m_pSidebarModel->setRootItem(std::move(pRootItem));
}

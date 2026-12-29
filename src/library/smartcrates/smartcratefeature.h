#pragma once

#include <QColor>
#include <QList>
#include <QPointer>
#include <QString>
#include <QTimer>
#include <memory>

#include "library/libraryfeature.h"
#include "preferences/usersettings.h"
#include "track/track_decl.h"
#include "util/parented_ptr.h"

class ControlPushButton;
class LibraryTableModel;
class QAbstractItemModel;
class TreeItemModel;
class WLibrarySidebar;

/// Smart crates are named, saved search queries (e.g. "bpm:124-128 rating:>=4").
/// Their content is evaluated live against the library, so tracks show up or
/// disappear automatically when their metadata changes.
///
/// The first child item is a built-in "Harmonic Suggestions" crate that lists
/// tracks in a compatible key (Camelot/Open Key neighbors) and a similar tempo
/// to the track that is currently playing.
///
/// Two automatic groups organize the whole library by BPM and by key
/// (Camelot), one crate per tempo and per key that is in the library, with
/// its number of tracks. They follow the library when tracks are added,
/// changed or removed. Smart crates can have a color and an emoji.
class SmartCrateFeature final : public LibraryFeature {
    Q_OBJECT
  public:
    struct SmartCrate {
        QString name;
        QString query;
        // Optional color of the sidebar icon and emoji before the name
        QColor color = QColor();
        QString emoji = QString();
    };

    SmartCrateFeature(Library* pLibrary, UserSettingsPointer pConfig);
    ~SmartCrateFeature() override;

    QVariant title() override;
    TreeItemModel* sidebarModel() const override;
    void bindSidebarWidget(WLibrarySidebar* pSidebarWidget) override;
    bool hasTrackTable() override {
        return true;
    }

    /// Builds the search query used for harmonic suggestions for the given
    /// track. Returns an empty string if the track has neither key nor BPM.
    static QString buildSuggestionQuery(const TrackPointer& pTrack);
    /// The ranked radar, or the plain suggestions without key or BPM
    QString buildMatchesQuery() const;
    /// Track Radar (like the Collection Radar of rekordbox): the tracks of
    /// the library that mix best after the one playing, ranked by key
    /// (Camelot), BPM (also half/double) and energy, without the tracks
    /// played in this set or loaded in a deck; "id:a,b,c" in rank order.
    /// Empty when the playing track has no key or BPM.
    QString buildRadarQuery(const TrackPointer& pTrack) const;

  public slots:
    void activate() override;
    void activateChild(const QModelIndex& index) override;
    void onRightClick(const QPoint& globalPos) override;
    void onRightClickChild(const QPoint& globalPos, const QModelIndex& index) override;
    void renameItem(const QModelIndex& index) override;
    void deleteItem(const QModelIndex& index) override;

  private slots:
    void slotCreateSmartCrate();
    void slotCurrentPlayingTrackChanged(TrackPointer pTrack);
    /// The MATCHES key of the library: [Library],show_matches
    void slotShowMatches(double value);
    void slotShowTrackModel(QAbstractItemModel* pModel);
    void slotSwitchToView(const QString& view);
    /// Rebuilds the automatic BPM and key crates when the library changed
    void slotUpdateAutoCrates();

  private:
    enum class ActiveView {
        None,
        Suggestions,
        SmartCrate,
        AutoCrate,
    };

    // A crate of the automatic BPM / key groups
    struct AutoCrate {
        QString label;
        QString query;
        QColor color;
    };

    void loadFromConfig();
    void saveToConfig() const;
    void rebuildChildModel();
    bool relabelAutoCrates(const QString& name, const QList<AutoCrate>& crates);
    /// Returns the index into m_smartCrates for a sidebar index, or -1 for
    /// the suggestions item / invalid indexes.
    int crateIndexFromModelIndex(const QModelIndex& index) const;
    bool editSmartCrate(SmartCrate* pCrate, const QString& dialogTitle);
    void showSuggestions();
    void setActiveView(ActiveView view);
    void showSmartCrate(int crateIndex);
    void showQuery(const QString& query);
    QString smartCrateLabel(const SmartCrate& crate) const;

    const QString m_suggestionsTitle;
    parented_ptr<TreeItemModel> m_pSidebarModel;
    LibraryTableModel* m_pTableModel;
    QPointer<WLibrarySidebar> m_pSidebarWidget;
    QList<SmartCrate> m_smartCrates;
    ActiveView m_activeView;
    // Lit while the matches of the playing track are shown
    std::unique_ptr<ControlPushButton> m_pShowMatches;
    QString m_matchesQuery;
    int m_activeCrateIndex;
    QList<AutoCrate> m_bpmCrates;
    QList<AutoCrate> m_keyCrates;
    // Library changes are collected for a moment before the automatic
    // crates are rebuilt
    QTimer m_autoCratesTimer;
};

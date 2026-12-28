#pragma once

#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QHash>
#include <QJSEngine>
#include <QPointer>
#include <QQmlEngine>
#include <QQuickPaintedItem>
#include <QSet>
#include <QSqlDatabase>
#include <QThreadPool>
#include <QTimer>
#include <QVariant>
#include <memory>
#include <vector>

#include "track/beats.h"
#include "track/gridcheck.h"
#include "track/track_decl.h"
#include "track/trackid.h"

class PlayerManager;
class ControlProxy;
class Cue;

namespace mixxx {
namespace qml {

/// One track of the list of the PREPARATION screen
struct PreparationRow {
    int id = 0;
    QString title;
    QString artist;
    QString genre;
    QString comment;
    QString location;
    QString directory;
    double bpm = 0.0;
    int keyId = 0;
    int rating = 0;
    int color = -1;
    double seconds = 0.0;
    double sampleRate = 0.0;
    bool ready = false;
    /// Kicks on the line in percent; -2: not looked up yet, -1: unknown
    mutable int grid = -2;
    /// Checked on the audio by this screen (else from the analysis)
    bool gridChecked = false;
    QStringList tags;
    /// Hot cues: place (0..1) and color, two values each
    QVariantList cues;
    int cueCount = 0;
    QString added;
};

/// The tracks of the PREPARATION screen, filtered and sorted
class PreparationTracks : public QAbstractListModel {
    Q_OBJECT
  public:
    enum Role {
        TrackIdRole = Qt::UserRole + 1,
        TitleRole,
        ArtistRole,
        BpmRole,
        KeyRole,
        KeyFitsRole,
        GridRole,
        CuesRole,
        CueCountRole,
        RatingRole,
        TodoRole,
        ReadyRole,
        CoverRole,
        CurrentRole,
        SelectedRole,
        ColorRole,
    };

    explicit PreparationTracks(QObject* parent = nullptr);

    int rowCount(const QModelIndex& parent = {}) const override;
    QVariant data(const QModelIndex& index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    void setRows(std::vector<PreparationRow> rows);
    const std::vector<PreparationRow>& rows() const {
        return m_rows;
    }
    int rowOf(int trackId) const;
    /// New values of one track, in its place
    void updateRow(const PreparationRow& row) {
        const int at = rowOf(row.id);
        if (at >= 0) {
            m_rows[at] = row;
            emit dataChanged(index(at), index(at));
        }
    }
    void setCurrent(int trackId, const QSet<int>& compatibleKeys);
    void setSelection(const QSet<int>& ids);
    const QSet<int>& selection() const {
        return m_selected;
    }

    static int gridOf(const PreparationRow& row);
    /// What is missing, "" when nothing is
    static QString todo(const PreparationRow& row);

  private:
    std::vector<PreparationRow> m_rows;
    int m_current = 0;
    QSet<int> m_compatibleKeys;
    QSet<int> m_selected;
};

/// The PREPARATION screen of TRACK IDJ (Mixxx.Preparation): the tracks to
/// prepare one by one on deck 1, with what only this screen keeps (ready,
/// memory cues, edited phrases, tags, checked grids) in its own tables of
/// the library, and the copies of the ready tracks in another folder.
/// It does not touch the sync engine nor the audio thread.
class QmlPreparation : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool open READ isOpen NOTIFY openChanged)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)
    Q_PROPERTY(mixxx::qml::PreparationTracks* tracks READ tracks CONSTANT)
    Q_PROPERTY(int prepareCount READ prepareCount NOTIFY listChanged)
    Q_PROPERTY(int readyCount READ readyCount NOTIFY listChanged)
    Q_PROPERTY(int allCount READ allCount NOTIFY listChanged)
    Q_PROPERTY(int stage READ stage WRITE setStage NOTIFY listChanged)
    Q_PROPERTY(QString search READ search WRITE setSearch NOTIFY listChanged)
    Q_PROPERTY(QString source READ source WRITE setSource NOTIFY listChanged)
    Q_PROPERTY(QString sourceName READ sourceName NOTIFY listChanged)
    Q_PROPERTY(QVariantMap filter READ filter WRITE setFilter NOTIFY listChanged)
    Q_PROPERTY(bool filtered READ isFiltered NOTIFY listChanged)
    Q_PROPERTY(QString sortKey READ sortKey NOTIFY listChanged)
    Q_PROPERTY(bool sortDescending READ sortDescending NOTIFY listChanged)
    Q_PROPERTY(bool selectionReady READ selectionReady NOTIFY selectionChanged)
    Q_PROPERTY(int selectionCount READ selectionCount NOTIFY selectionChanged)

    Q_PROPERTY(int currentId READ currentId NOTIFY currentChanged)
    Q_PROPERTY(bool currentReady READ currentReady NOTIFY currentChanged)
    Q_PROPERTY(int currentGrid READ currentGrid NOTIFY currentChanged)
    Q_PROPERTY(QVariantList checklist READ checklist NOTIFY currentChanged)
    Q_PROPERTY(QVariantMap info READ info NOTIFY currentChanged)
    Q_PROPERTY(QVariantList memory READ memory NOTIFY pointsChanged)
    Q_PROPERTY(QVariantList points READ points NOTIFY pointsChanged)
    Q_PROPERTY(QStringList hotcueNames READ hotcueNames NOTIFY pointsChanged)
    Q_PROPERTY(QVariantList phrases READ phrases NOTIFY phrasesChanged)
    Q_PROPERTY(bool phrasesEdited READ phrasesEdited NOTIFY phrasesChanged)
    Q_PROPERTY(QStringList tags READ tags NOTIFY tagsChanged)
    Q_PROPERTY(QStringList allTags READ allTags NOTIFY tagsChanged)
    Q_PROPERTY(QVariantList gridSpots READ gridSpots NOTIFY gridChanged)
    Q_PROPERTY(bool gridBusy READ gridBusy NOTIFY gridChanged)
    Q_PROPERTY(bool wholeTrack READ wholeTrack WRITE setWholeTrack NOTIFY gridChanged)

    Q_PROPERTY(bool saveToFolder READ saveToFolder WRITE setSaveToFolder NOTIFY foldersChanged)
    Q_PROPERTY(QString folder READ folder NOTIFY foldersChanged)
    Q_PROPERTY(QString folderName READ folderName NOTIFY foldersChanged)
    Q_PROPERTY(QVariantList folders READ folders NOTIFY foldersChanged)
    Q_PROPERTY(int copying READ copying NOTIFY foldersChanged)
    Q_PROPERTY(int previewId READ previewId NOTIFY previewChanged)
    QML_NAMED_ELEMENT(Preparation)
    QML_SINGLETON
  public:
    explicit QmlPreparation(QObject* parent = nullptr);
    ~QmlPreparation() override;

    static QmlPreparation* create(QQmlEngine* pQmlEngine, QJSEngine* pJsEngine);
    static void registerPlayerManager(std::shared_ptr<PlayerManager> pPlayerManager) {
        s_pPlayerManager = std::move(pPlayerManager);
    }

    bool isOpen() const {
        return m_open;
    }
    QString message() const {
        return m_message;
    }
    PreparationTracks* tracks() const {
        return m_pTracks;
    }
    int prepareCount() const {
        return m_prepareCount;
    }
    int readyCount() const {
        return m_readyCount;
    }
    int allCount() const {
        return m_prepareCount + m_readyCount;
    }
    int stage() const {
        return m_stage;
    }
    void setStage(int stage);
    QString search() const {
        return m_search;
    }
    void setSearch(const QString& search);
    QString source() const {
        return m_source;
    }
    void setSource(const QString& source);
    QString sourceName() const;
    QVariantMap filter() const {
        return m_filter;
    }
    void setFilter(const QVariantMap& filter);
    bool isFiltered() const;
    QString sortKey() const {
        return m_sortKey;
    }
    bool sortDescending() const {
        return m_sortDescending;
    }
    bool selectionReady() const;
    int selectionCount() const {
        return static_cast<int>(m_pTracks->selection().size());
    }
    int currentId() const;
    bool currentReady() const;
    int currentGrid() const;
    QVariantList checklist() const;
    QVariantMap info() const;
    QVariantList memory() const;
    QVariantList points() const;
    QStringList hotcueNames() const;
    QVariantList phrases() const;
    bool phrasesEdited() const {
        return m_phrasesEdited;
    }
    QStringList tags() const;
    QStringList allTags() const;
    QVariantList gridSpots() const;
    bool gridBusy() const {
        return m_gridBusy;
    }
    bool wholeTrack() const {
        return m_wholeTrack;
    }
    void setWholeTrack(bool wholeTrack);
    bool saveToFolder() const {
        return m_saveToFolder;
    }
    void setSaveToFolder(bool on);
    QString folder() const {
        return m_folder;
    }
    QString folderName() const;
    QVariantList folders() const;
    int copying() const {
        return m_copying;
    }
    int previewId() const {
        return m_previewId;
    }

    /// Opens the screen; not while something plays
    Q_INVOKABLE bool enter();
    Q_INVOKABLE void leave();
    Q_INVOKABLE void say(const QString& text);

    Q_INVOKABLE int rowOfCurrent() const {
        return m_pTracks->rowOf(currentId());
    }
    Q_INVOKABLE void sortBy(const QString& key);
    Q_INVOKABLE QVariantList sources() const;
    Q_INVOKABLE void select(int row, bool add, bool range);
    Q_INVOKABLE void load(int trackId);
    /// The track after (1) or before (-1) the loaded one in the list
    Q_INVOKABLE void step(int direction);
    Q_INVOKABLE void readyAndNext();
    Q_INVOKABLE void toggleSelectionReady();
    Q_INVOKABLE void analyzeSelection();
    Q_INVOKABLE void preview(int trackId, double position);
    Q_INVOKABLE void stopPreview();

    Q_INVOKABLE void setGenre(const QString& genre);
    Q_INVOKABLE void setComment(const QString& comment);
    Q_INVOKABLE void setRating(int rating);
    /// -1: no color
    Q_INVOKABLE void setColor(int color);
    Q_INVOKABLE void setTag(const QString& tag, bool on);

    /// An empty pad keeps the play position (or the loop), a used one goes there
    Q_INVOKABLE void memoryPad(int index);
    Q_INVOKABLE void deleteMemory(int index);
    Q_INVOKABLE void goTo(double frame);
    /// A line of points(): kind "hot" or "memory"
    Q_INVOKABLE void goToPoint(const QString& kind, int index);
    Q_INVOKABLE void deletePoint(const QString& kind, int index);
    Q_INVOKABLE void renamePoint(const QString& kind, int index, const QString& name);

    Q_INVOKABLE void setPhrase(int kind);
    Q_INVOKABLE void cutPhrase();
    Q_INVOKABLE void stepPhrase(int direction);
    Q_INVOKABLE void resetPhrases();
    Q_INVOKABLE int phraseAt(double frame) const;

    Q_INVOKABLE void moveGrid(double ms);
    Q_INVOKABLE void scaleGrid(double factor);
    Q_INVOKABLE void tapGrid();
    Q_INVOKABLE void setGrid();
    Q_INVOKABLE void checkGridAgain();

    Q_INVOKABLE void useFolder(const QString& path);
    Q_INVOKABLE bool newFolder(const QString& name);
    Q_INVOKABLE void chooseFolder();
    Q_INVOKABLE void forgetFolder(const QString& path);

  signals:
    void openChanged();
    void messageChanged();
    void listChanged();
    void selectionChanged();
    void currentChanged();
    void pointsChanged();
    void phrasesChanged();
    void tagsChanged();
    void gridChanged();
    void foldersChanged();
    void previewChanged();

  private:
    struct Memory {
        double frame = 0.0;
        double end = -1.0;
        QString name;
    };
    struct Phrase {
        double frame = 0.0;
        int kind = 0;
    };

    QSqlDatabase database() const;
    void createTables();
    void setTrack(TrackPointer pTrack);
    void reload();
    void reloadSoon();
    void applyList();
    void readCurrentData();
    void updateCurrentRow();
    PreparationRow* findRow(int trackId);
    const PreparationRow* findRow(int trackId) const;
    void setReady(const QList<int>& ids, bool ready);
    void store(int trackId, const QString& column, const QVariant& value);
    void storeMemory();
    void storePhrases();
    void showAutomaticPhrases();
    double playFrame() const;
    double snapped(double frame) const;
    void startGridCheck();
    /// The lines of the grid, from the first 1 of a bar to the end
    std::vector<double> gridLines() const;
    void setGridLines(const std::vector<double>& lines);
    void setBeats(const BeatsPointer& pBeats);
    int lineAt(const std::vector<double>& lines, double frame) const;
    bool gridEditable();
    void copyToFolder(int trackId);
    void finishCopies();
    bool moveLibraryTrack(int trackId, const QString& newLocation);
    void saveSettings();

    inline static std::shared_ptr<PlayerManager> s_pPlayerManager;

    PreparationTracks* m_pTracks;
    std::vector<PreparationRow> m_all;
    QHash<int, int> m_index;
    TrackPointer m_pTrack;
    bool m_open = false;
    QString m_message;
    QTimer m_messageTimer;
    QTimer m_reloadTimer;
    QTimer m_gridTimer;
    QTimer m_copyTimer;
    QTimer m_currentTimer;
    int m_prepareCount = 0;
    int m_readyCount = 0;
    int m_stage = 0;
    QString m_search;
    QString m_source = QStringLiteral("all");
    QSet<int> m_sourceIds;
    QVariantMap m_filter;
    QString m_sortKey = QStringLiteral("added");
    bool m_sortDescending = true;
    int m_anchorId = 0;

    std::vector<Memory> m_memory;
    std::vector<Phrase> m_phrases;
    bool m_phrasesEdited = false;

    GridCheck m_grid;
    bool m_gridBusy = false;
    int m_gridTurn = 0;
    bool m_wholeTrack = true;
    std::vector<qint64> m_taps;
    QElapsedTimer m_tapClock;

    bool m_saveToFolder = false;
    QString m_folder;
    QStringList m_folders;
    int m_copying = 0;
    int m_previewId = 0;
    QThreadPool m_pool;

    /// What the screen changed on deck 1 to hear it at full level
    double m_oldVolume = 1.0;
    double m_oldOrientation = 0.0;
    double m_oldSync = 0.0;
    double m_oldRate = 0.0;
    double m_oldPreviewMain = 0.0;
    std::vector<std::unique_ptr<ControlProxy>> m_watched;
};

/// The whole waveform of a track in a row of the list
class PreparationOverview : public QQuickPaintedItem {
    Q_OBJECT
    Q_PROPERTY(int trackId READ trackId WRITE setTrackId NOTIFY trackIdChanged)
    Q_PROPERTY(QVariantList cues READ cues WRITE setCues NOTIFY cuesChanged)
    QML_NAMED_ELEMENT(PreparationOverview)
  public:
    explicit PreparationOverview(QQuickItem* parent = nullptr);
    int trackId() const {
        return m_trackId;
    }
    void setTrackId(int trackId);
    QVariantList cues() const {
        return m_cues;
    }
    void setCues(const QVariantList& cues);
    void paint(QPainter* pPainter) override;

  signals:
    void trackIdChanged();
    void cuesChanged();

  private:
    int m_trackId = 0;
    QVariantList m_cues;
};

} // namespace qml
} // namespace mixxx

#pragma once
#include <qqmlintegration.h>

#include <QObject>
#include <QPointer>
#include <QTimer>
#include <QQmlEngine>
#include <QString>
#include <Qt>
#include <memory>

#include "library/dao/directorydao.h"
#include "library/scanner/libraryscanner.h"
#include "library/trackcollectionmanager.h"
#include "qml/qmllibrarysource.h"
#include "qml/qmllibrarytracklistmodel.h"
#include "util/parented_ptr.h"

class Library;
class KeyboardEventFilter;

namespace mixxx {
class LibraryExporter;
namespace qml {

class QmlLibrarySource : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString path MEMBER m_path CONSTANT)
    Q_PROPERTY(uint totalSecond MEMBER m_totalSecond CONSTANT)
    Q_PROPERTY(uint trackCount MEMBER m_trackCount CONSTANT)
    QML_NAMED_ELEMENT(LibrarySource)
    QML_UNCREATABLE("Only accessible via Mixxx.Library.sources")
  public:
    QmlLibrarySource(const DirectoryDAO::RootDirectoryInfo& record)
            : m_path(record.path),
              m_totalSecond(record.totalSecond),
              m_trackCount(record.trackCount) {
    }

  private:
    QString m_path;
    uint m_totalSecond;
    uint m_trackCount;
};

class QmlLibraryScannerProxy : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool running READ isRunning NOTIFY stateChanged)
    Q_PROPERTY(bool cancelling READ isCancelling NOTIFY stateChanged)
    QML_NAMED_ELEMENT(LibraryScanner)
    QML_UNCREATABLE("Only accessible via Mixxx.Library.scanner")
  public:
    QmlLibraryScannerProxy(
            LibraryScanner* libraryScanner,
            TrackCollectionManager* trackCollectionManager,
            QObject* parent);

    bool isRunning() const {
        return m_running;
    }

    bool isCancelling() const {
        return m_cancelling;
    }

    Q_INVOKABLE void start() {
        m_running = true;
        m_pLibraryScanner->scan();
        emit stateChanged();
    }

    Q_INVOKABLE void cancel() {
        m_cancelling = true;
        emit stateChanged();
        emit requestCancel();
    }

  signals:
    void progress(const QString& path);
    void started();
    void finished();

    void stateChanged();

    void requestStart();
    void requestCancel();

  private:
    LibraryScanner* m_pLibraryScanner;
    bool m_running;
    bool m_cancelling;
};

class QmlLibraryProxy : public QObject {
    Q_OBJECT
    Q_PROPERTY(mixxx::qml::QmlLibraryTrackListModel* model MEMBER m_pModelProperty CONSTANT)
    Q_PROPERTY(QQmlListProperty<mixxx::qml::QmlLibrarySource> sources READ sources CONSTANT)
    Q_PROPERTY(mixxx::qml::QmlLibraryScannerProxy* scanner MEMBER m_pScanner CONSTANT)
    Q_PROPERTY(bool libraryScanActive READ libraryScanActive NOTIFY libraryScanActiveChanged)
    Q_PROPERTY(bool enginePrimeExportAvailable READ enginePrimeExportAvailable CONSTANT)
    Q_PROPERTY(QString waveformCacheDiskUsage READ waveformCacheDiskUsage NOTIFY
                    waveformCacheDiskUsageChanged)
    /// Tracks of the list shown now (folder, playlist, search) and their
    /// whole length in seconds, for the bottom bar of the skins
    Q_PROPERTY(int viewTrackCount READ viewTrackCount NOTIFY viewSummaryChanged)
    Q_PROPERTY(double viewSeconds READ viewSeconds NOTIFY viewSummaryChanged)
    QML_NAMED_ELEMENT(Library)
    QML_SINGLETON

  public:
    enum class AddResult {
        Ok,
        AlreadyWatching,
        InvalidOrMissingDirectory,
        UnreadableDirectory,
        SqlError,
    };
    Q_ENUM(AddResult);
    enum class RemoveResult {
        Ok,
        NotFound,
        SqlError,
    };
    Q_ENUM(RemoveResult);
    enum class RelocateResult {
        Ok,
        InvalidOrMissingDirectory,
        UnreadableDirectory,
        SqlError,
    };
    Q_ENUM(RelocateResult);
    enum class SourceRemovalType {
        KeepTracks,
        HideTracks,
        PurgeTracks
    };
    Q_ENUM(SourceRemovalType);
    enum class JumpDirection {
        Impossible,
        Forward,
        Backward,
    };
    Q_ENUM(JumpDirection);

    explicit QmlLibraryProxy(QObject* parent = nullptr);
    ~QmlLibraryProxy() override;

    static QmlLibraryProxy* create(QQmlEngine* pQmlEngine, QJSEngine* pJsEngine);
    static void registerLibrary(std::shared_ptr<Library> pLibrary) {
        s_pLibrary = std::move(pLibrary);
        migrateCueColorsToCitrus();
        updateAutoMp3Conversion();
    }
    /// Once: the hot cues of the library get the citrus colors of TRACK IDJ
    /// (the nearest one), with no color twice in a track
    static void migrateCueColorsToCitrus();

    static Library* get() {
        return s_pLibrary.get();
    }

    QString waveformCacheDiskUsage() const {
        return m_waveformCacheDiskUsage;
    }
    int viewTrackCount() const {
        return m_viewTrackCount;
    }
    double viewSeconds() const {
        return m_viewSeconds;
    }
    Q_INVOKABLE void refreshWaveformCacheDiskUsage();
    Q_INVOKABLE bool clearCachedWaveforms();

    QQmlListProperty<QmlLibrarySource> sources() {
        return {this,
                nullptr,
                nullptr,
                &QmlLibraryProxy::sources_count,
                &QmlLibraryProxy::sources_at,
                &QmlLibraryProxy::sources_clear};
    }

    Q_INVOKABLE mixxx::qml::QmlLibraryProxy::AddResult addSource(const QUrl& newPath);
    Q_INVOKABLE mixxx::qml::QmlLibraryProxy::RemoveResult removeSource(
            const QUrl& oldPath,
            mixxx::qml::QmlLibraryProxy::SourceRemovalType type);
    Q_INVOKABLE mixxx::qml::QmlLibraryProxy::RelocateResult relinkSource(
            const QUrl& oldPath, const QUrl& newPath);

    static void registerKeyboardEventFilter(std::shared_ptr<KeyboardEventFilter> pKeyboard) {
        s_pKeyboard = std::move(pKeyboard);
    }

    static KeyboardEventFilter* getKeyboard() {
        return s_pKeyboard.get();
    }

    QmlLibraryTrackListModel* model() const;
    bool libraryScanActive() const {
        return m_pTrackCollectionManager &&
                m_pTrackCollectionManager->isLibraryScanActive();
    }
    bool enginePrimeExportAvailable() const;

    Q_INVOKABLE void analyze(const mixxx::qml::QmlTrackProxy* track) const;
    Q_INVOKABLE void createCrate();
    Q_INVOKABLE void createPlaylist();
    Q_INVOKABLE void exportLibrary();
    /// Saves the tracks of the last set (the latest history session) with
    /// the time each one was played, as CSV, text or M3U playlist
    Q_INVOKABLE void exportSetHistory();
    /// Scans the library folders and the library for the same song more
    /// than once (identical files, also outside the library; same artist and
    /// title with the same length; or the same file size and length) and
    /// lists them with the extra copies checked. The checked copies go to
    /// the Recycle Bin and are purged from the library, or are only hidden
    /// from the library.
    Q_INVOKABLE void removeDuplicateTracks() {
        runDuplicateRemoval(false);
    }
    /// The same search; automatic: without dialogs, every extra copy goes to
    /// the Recycle Bin (the best copy of each song stays). Copies loaded in
    /// a deck wait for the next time. Not run by itself any more.
    static void runDuplicateRemoval(bool automatic);
    /// Converts every music file of the library folders that is not MP3
    /// 320 kbps into an MP3 320 kbps next to it, with the tags and cover.
    /// Library tracks move to the MP3 keeping cues, loops, grid, playlists
    /// and history (positions shifted by the encoder delay). When all are
    /// done the user picks: the originals go to the Recycle Bin or stay.
    Q_INVOKABLE void convertFolderToMp3();
    /// Stops the automatic MP3 conversion (it is off: the files are only
    /// converted from the menu, with convertFolderToMp3())
    static void updateAutoMp3Conversion();
    /// Saves the library database (grids, cues, playlists, crates,
    /// history) and the settings into Documents/MIXXX DJ Backups
    Q_INVOKABLE void createBackup();
    /// Picks a backup folder; it is restored at the next start of the app
    Q_INVOKABLE void restoreBackup();
    Q_INVOKABLE void rescanLibrary();
    Q_INVOKABLE void searchInCurrentView();
    Q_INVOKABLE void searchInTracksLibrary();
    Q_INVOKABLE void showAutoDJ();
    Q_INVOKABLE bool showFeature(const QString& featureClassName);
    Q_INVOKABLE QString deckHotcueLabel(
            mixxx::qml::QmlTrackProxy* track,
            int hotcueNumber) const;
    Q_INVOKABLE bool setDeckHotcueLabel(
            mixxx::qml::QmlTrackProxy* track,
            int hotcueNumber,
            const QString& label);
    Q_INVOKABLE bool setDeckHotcueType(
            mixxx::qml::QmlTrackProxy* track,
            const QString& group,
            int hotcueNumber,
            const QString& action);
    Q_INVOKABLE mixxx::qml::QmlLibraryProxy::JumpDirection deckHotcueJumpDirection(
            mixxx::qml::QmlTrackProxy* track,
            const QString& group,
            int hotcueNumber) const;
    Q_INVOKABLE void cleanupDeckHotcuePopup(
            mixxx::qml::QmlTrackProxy* track,
            int hotcueNumber);

  signals:
    void viewSummaryChanged();
    void libraryScanActiveChanged();
    void waveformCacheDiskUsageChanged();
    void libraryScanSummaryAvailable(
            const QString& title,
            const QString& text,
            const QString& informativeText);

  private:
    void deliverPendingLibraryScanSummary();
    void setViewModel(QAbstractItemModel* pModel);
    void updateViewSummary();

    QPointer<QAbstractItemModel> m_pViewModel;
    QTimer m_viewSummaryTimer;
    int m_viewTrackCount{0};
    double m_viewSeconds{0};
    static inline std::shared_ptr<Library> s_pLibrary;

    QString m_waveformCacheDiskUsage;

    /// This needs to be a plain pointer because it's used as a `Q_PROPERTY` member variable.
    QmlLibraryTrackListModel* m_pModelProperty;
    QmlLibraryScannerProxy* m_pScanner;
    TrackCollectionManager* m_pTrackCollectionManager;

    static qsizetype sources_count(QQmlListProperty<QmlLibrarySource>* property);
    static QmlLibrarySource* sources_at(
            QQmlListProperty<QmlLibrarySource>* property, qsizetype index);
    static void sources_clear(QQmlListProperty<QmlLibrarySource>* property);
    static inline std::shared_ptr<KeyboardEventFilter> s_pKeyboard;
#ifdef __ENGINEPRIME__
    std::unique_ptr<mixxx::LibraryExporter> m_pLibraryExporter;
#endif
};

} // namespace qml
} // namespace mixxx

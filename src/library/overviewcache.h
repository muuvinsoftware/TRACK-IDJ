#pragma once

#include <QColor>
#include <QList>
#include <QPointer>
#include <QSqlDatabase>
#include <optional>
#include <vector>

#include "analyzer/analyzerprogress.h"
#include "preferences/usersettings.h"
#include "track/trackid.h"
#include "util/db/dbconnectionpool.h"
#include "util/singleton.h"
#include "waveform/overviewtype.h"
#include "waveform/renderers/cuecoloredsections.h"
#include "waveform/renderers/wavelook.h"

class Track;
class WaveformSignalColors;

class OverviewCache : public QObject, public Singleton<OverviewCache> {
    Q_OBJECT
  public:
    void onTrackSummaryChanged(TrackId);

    /// Lows, mids and highs as solid layers in exactly these three colors,
    /// like the waveforms of the decks of the skin; empty: the normal look
    void setLayerColors(const QList<QColor>& colors);
    /// PRISM, HORIZON or COMET like the decks of the skin, before the colors
    void setLook(mixxx::wavelook::Look look);

    QPixmap requestCachedOverview(
            mixxx::OverviewType type,
            TrackId trackId,
            const QObject* pRequester,
            QSize desiredSize);
    QPixmap requestUncachedOverview(
            mixxx::OverviewType type,
            const WaveformSignalColors& signalColors,
            TrackId trackId,
            const QObject* pRequester,
            QSize desiredSize);

    struct FutureResult {
        FutureResult()
                : requester(nullptr) {
        }

        TrackId trackId;
        mixxx::OverviewType type;
        QImage image;
        QSize resizedToSize;
        const QObject* requester;
        QList<QColor> layerColors;
        mixxx::wavelook::Look look{mixxx::wavelook::Look::None};
    };

  public slots:
    void overviewPrepared();
    void onTrackAnalysisProgress(TrackId trackId, AnalyzerProgress analyzerProgress);

  signals:
    void overviewReady(
            const QObject* pRequester,
            TrackId trackId,
            bool pixmapValid);

    void overviewChanged(TrackId);

  protected:
    OverviewCache(UserSettingsPointer pConfig,
            mixxx::DbConnectionPoolPtr m_pDbConnectionPool);
    virtual ~OverviewCache() override = default;
    friend class Singleton<OverviewCache>;

    static FutureResult prepareOverview(
            UserSettingsPointer pConfig,
            mixxx::DbConnectionPoolPtr pDbConnectionPool,
            mixxx::OverviewType type,
            const WaveformSignalColors& signalColors,
            TrackId trackId,
            const QObject* pRequester,
            QSize desiredSize,
            std::optional<std::vector<mixxx::CueColoredSection>> cueSections,
            const QList<QColor>& layerColors,
            mixxx::wavelook::Look look);

  private:
    /// Hot cue sections of a track loaded in a deck (its cues may not be
    /// saved yet), watching its cues so the overview follows them
    std::optional<std::vector<mixxx::CueColoredSection>> loadedTrackCueSections(
            TrackId trackId);

    /// Every overview is drawn again when it is shown
    void dropOverviews();

    QList<QColor> m_layerColors;
    mixxx::wavelook::Look m_look{mixxx::wavelook::Look::None};
    UserSettingsPointer m_pConfig;
    mixxx::DbConnectionPoolPtr m_pDbConnectionPool;

    QSet<TrackId> m_currentlyLoading;
    QSet<TrackId> m_tracksWithoutOverview;
    QMultiHash<TrackId, QString> m_cacheKeysByTrackId;
    // Last overview rendered per track and type. QPixmapCache may evict
    // entries at any time (covers share it) and a new cell size misses it;
    // rescaling this one avoids a blank cell and a database reload, so the
    // library does not flicker when it is repainted.
    QHash<QString, QPixmap> m_lastOverviews;
    // Loaded tracks whose cue changes redraw their overview
    QHash<TrackId, QPointer<Track>> m_watchedTracks;
};

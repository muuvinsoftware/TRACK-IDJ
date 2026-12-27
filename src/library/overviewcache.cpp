#include "library/overviewcache.h"

#include <QFutureWatcher>
#include <algorithm>
#include <QPixmapCache>
#include <QSqlDatabase>
#include <QtConcurrentRun>

#include "library/dao/analysisdao.h"
#include "library/dao/cuedao.h"
#include "moc_overviewcache.cpp"
#include "util/db/dbconnectionpooled.h"
#include "util/db/dbconnectionpooler.h"
#include "track/globaltrackcache.h"
#include "util/logger.h"
#include "waveform/renderers/waveformoverviewrenderer.h"
#include "waveform/renderers/waveformsignalcolors.h"
#include "waveform/waveformfactory.h"

namespace {

mixxx::Logger kLogger("OverviewCache");

QString pixmapCacheKey(TrackId trackId, QSize size, mixxx::OverviewType type) {
    return QString("Overview_%1_%2_%3_%4")
            .arg(QString::number(static_cast<int>(type)),
                    trackId.toString(),
                    QString::number(size.width()),
                    QString::number(size.height()));
}

QString lastOverviewKey(TrackId trackId, mixxx::OverviewType type) {
    return QString::number(static_cast<int>(type)) + QChar('_') + trackId.toString();
}

// The transformation mode when scaling images
const Qt::TransformationMode kTransformationMode = Qt::SmoothTransformation;

/// Colors the overview like the waveforms of the decks: from each hot cue to
/// the next one the waveform takes the color of that cue, its quiet parts in
/// the cue color and its loud parts lighter. Each column of the full size
/// image is one visual sample of the waveform.
void colorCueSections(QImage* pImage,
        double audioVisualRatio,
        const std::vector<mixxx::CueColoredSection>& sections) {
    if (sections.empty() || audioVisualRatio <= 0.0) {
        return;
    }
    if (pImage->format() != QImage::Format_ARGB32_Premultiplied) {
        *pImage = pImage->convertToFormat(QImage::Format_ARGB32_Premultiplied);
    }
    const int width = pImage->width();
    const int height = pImage->height();
    std::size_t next = 0;
    const mixxx::CueColoredSection* pSection = nullptr;
    for (int x = 0; x < width; ++x) {
        const double frame = x * audioVisualRatio;
        while (next < sections.size() && sections[next].startFrame <= frame) {
            pSection = &sections[next];
            ++next;
        }
        if (!pSection || pSection->normalColors) {
            continue;
        }
        const QColor low = pSection->low;
        const QColor high = pSection->mid;
        for (int y = 0; y < height; ++y) {
            QRgb* pPixel = reinterpret_cast<QRgb*>(pImage->scanLine(y)) + x;
            const int alpha = qAlpha(*pPixel);
            if (alpha == 0) {
                continue;
            }
            // Brightness of the original color (premultiplied)
            const double light = std::min(1.0,
                    std::max({qRed(*pPixel), qGreen(*pPixel), qBlue(*pPixel)}) /
                            static_cast<double>(alpha));
            const double mix = light * light;
            const double opacity = alpha / 255.0;
            const auto channel = [mix, opacity](double lowValue, double highValue) {
                return static_cast<int>(std::lround(
                        (lowValue + (highValue - lowValue) * mix) * 255.0 * opacity));
            };
            *pPixel = qRgba(channel(low.redF(), high.redF()),
                    channel(low.greenF(), high.greenF()),
                    channel(low.blueF(), high.blueF()),
                    alpha);
        }
    }
}

inline QImage resizeImageSize(const QImage& image, QSize size) {
    return image.scaled(size, Qt::IgnoreAspectRatio, kTransformationMode);
}
} // anonymous namespace

OverviewCache::OverviewCache(UserSettingsPointer pConfig,
        mixxx::DbConnectionPoolPtr pDbConnectionPool)
        : m_pConfig(pConfig),
          m_pDbConnectionPool(std::move(pDbConnectionPool)) {
}

void OverviewCache::setLayerColors(const QList<QColor>& colors) {
    if (m_layerColors == colors) {
        return;
    }
    m_layerColors = colors;
    dropOverviews();
}

void OverviewCache::setLook(mixxx::wavelook::Look look) {
    if (m_look == look) {
        return;
    }
    m_look = look;
    dropOverviews();
}

void OverviewCache::dropOverviews() {
    for (const QString& cacheKey : std::as_const(m_cacheKeysByTrackId)) {
        QPixmapCache::remove(cacheKey);
    }
    m_cacheKeysByTrackId.clear();
    m_lastOverviews.clear();
}

void OverviewCache::onTrackAnalysisProgress(TrackId trackId, AnalyzerProgress analyzerProgress) {
    if (analyzerProgress < 1.0) {
        return;
    }
    m_tracksWithoutOverview.remove(trackId);
    // request update independent from paint events
    emit overviewChanged(trackId);
}

void OverviewCache::onTrackSummaryChanged(TrackId trackId) {
    // kLogger.warning() << "onTrackSummaryChanged" << trackId;
    // The waveform has been removed, created or changed.
    // Find all cache keys for this id and remove the entries from the pixmap cache
    while (m_cacheKeysByTrackId.contains(trackId)) {
        const auto cacheKey = m_cacheKeysByTrackId.take(trackId);
        DEBUG_ASSERT(!cacheKey.isEmpty());
        QPixmapCache::remove(cacheKey);
    }
    const QString trackPrefix = QChar('_') + trackId.toString();
    for (auto it = m_lastOverviews.begin(); it != m_lastOverviews.end();) {
        if (it.key().endsWith(trackPrefix)) {
            it = m_lastOverviews.erase(it);
        } else {
            ++it;
        }
    }
    // try remove the id from the ignore list
    m_tracksWithoutOverview.remove(trackId);
    // then let users request an update independent from paint events
    emit overviewChanged(trackId);
}

QPixmap OverviewCache::requestCachedOverview(
        mixxx::OverviewType type,
        TrackId trackId,
        const QObject* pRequester,
        QSize desiredSize) {
    Q_UNUSED(pRequester);
    if (!trackId.isValid()) {
        return QPixmap();
    }

    if (m_currentlyLoading.contains(trackId)) {
        return QPixmap();
    }

    if (m_tracksWithoutOverview.contains(trackId)) {
        return QPixmap();
    }

    // kLogger.info() << "requestCachedOverview()" << trackId << pRequester << desiredSize;

    const QString cacheKey = pixmapCacheKey(trackId, desiredSize, type);
    QPixmap pixmap;
    if (QPixmapCache::find(cacheKey, &pixmap) || desiredSize.isEmpty()) {
        return pixmap;
    }
    // Evicted or new cell size: rescale the last rendered overview
    const auto last = m_lastOverviews.constFind(lastOverviewKey(trackId, type));
    if (last != m_lastOverviews.constEnd()) {
        pixmap = last->size() == desiredSize
                ? *last
                : last->scaled(desiredSize, Qt::IgnoreAspectRatio, kTransformationMode);
        QPixmapCache::insert(cacheKey, pixmap);
        m_cacheKeysByTrackId.insert(trackId, cacheKey);
    }
    return pixmap;
}

QPixmap OverviewCache::requestUncachedOverview(
        mixxx::OverviewType type,
        const WaveformSignalColors& signalColors,
        TrackId trackId,
        const QObject* pRequester,
        QSize desiredSize) {
    if (!trackId.isValid()) {
        return QPixmap();
    }

    if (m_currentlyLoading.contains(trackId)) {
        return QPixmap();
    }

    if (m_tracksWithoutOverview.contains(trackId)) {
        return QPixmap();
    }

    // kLogger.info() << "requestUncachedOverview()" << trackId << pRequester << desiredSize;

    const QString cacheKey = pixmapCacheKey(trackId, desiredSize, type);
    QPixmap pixmap;
    // Maybe it has been cached since the request for cached image?
    if (QPixmapCache::find(cacheKey, &pixmap)) {
        return pixmap;
    }

    // no cached overview, request preparation
    m_currentlyLoading.insert(trackId);
    auto cueSections = loadedTrackCueSections(trackId);

    QFutureWatcher<FutureResult>* watcher = new QFutureWatcher<FutureResult>(this);
    QFuture<FutureResult> future = QtConcurrent::run(
            &OverviewCache::prepareOverview,
            m_pConfig,
            m_pDbConnectionPool,
            type,
            signalColors,
            trackId,
            pRequester,
            desiredSize,
            std::move(cueSections),
            m_layerColors,
            m_look);
    connect(watcher,
            &QFutureWatcher<FutureResult>::finished,
            this,
            &OverviewCache::overviewPrepared);
    watcher->setFuture(future);

    return QPixmap();
}

// static
OverviewCache::FutureResult OverviewCache::prepareOverview(
        const UserSettingsPointer pConfig,
        const mixxx::DbConnectionPoolPtr pDbConnectionPool,
        mixxx::OverviewType type,
        const WaveformSignalColors& signalColors,
        TrackId trackId,
        const QObject* pRequester,
        QSize desiredSize,
        std::optional<std::vector<mixxx::CueColoredSection>> cueSections,
        const QList<QColor>& layerColors,
        mixxx::wavelook::Look look) {
    // kLogger.warning() << "prepareOverview" << trackId;
    FutureResult result;
    result.trackId = trackId;
    result.type = type;
    result.requester = pRequester;
    result.layerColors = layerColors;
    result.look = look;
    result.image = QImage();
    result.resizedToSize = desiredSize;

    if (!trackId.isValid() || desiredSize.isEmpty()) {
        return result;
    }

    mixxx::DbConnectionPooler dbConnectionPooler(pDbConnectionPool);

    AnalysisDao analysisDao(pConfig);
    analysisDao.initialize(mixxx::DbConnectionPooled(pDbConnectionPool));

    QList<AnalysisDao::AnalysisInfo> analyses =
            analysisDao.getAnalysesForTrackByType(
                    trackId, AnalysisDao::AnalysisType::TYPE_WAVESUMMARY);

    if (!analyses.isEmpty()) {
        ConstWaveformPointer pLoadedTrackWaveformSummary = ConstWaveformPointer(
                WaveformFactory::loadWaveformFromAnalysis(analyses.first()));

        if (!pLoadedTrackWaveformSummary.isNull() && look != mixxx::wavelook::Look::None) {
            result.image = mixxx::wavelook::renderTrack(*pLoadedTrackWaveformSummary,
                    pLoadedTrackWaveformSummary->getDataSize(),
                    desiredSize,
                    look);
        } else if (!pLoadedTrackWaveformSummary.isNull()) {
            const bool layered = layerColors.size() == 3;
            WaveformSignalColors colors = signalColors;
            if (layered) {
                colors.setBandColors(layerColors[0], layerColors[1], layerColors[2]);
            }
            QImage image = waveformOverviewRenderer::render(
                    pLoadedTrackWaveformSummary,
                    layered ? mixxx::OverviewType::Filtered : type,
                    colors,
                    true /* mono, bottom-aligned */);

            if (layered && !image.isNull()) {
                image = resizeImageSize(image, desiredSize);
            } else if (!image.isNull()) {
                if (!cueSections) {
                    // Not loaded in a deck: the hot cues saved in the library
                    CueDAO cueDao;
                    cueDao.initialize(mixxx::DbConnectionPooled(pDbConnectionPool));
                    cueSections = mixxx::cueColoredSections(cueDao.getCuesForTrack(trackId));
                }
                colorCueSections(&image,
                        pLoadedTrackWaveformSummary->getAudioVisualRatio(),
                        *cueSections);
                // Waveforms are never white
                mixxx::waveformImageWithoutWhite(&image, signalColors.getLowColor());
                image = resizeImageSize(image, desiredSize);
            }
            result.image = image;
        }
    }

    return result;
}

std::optional<std::vector<mixxx::CueColoredSection>> OverviewCache::loadedTrackCueSections(
        TrackId trackId) {
    TrackPointer pTrack = GlobalTrackCacheLocker().lookupTrackById(trackId);
    if (!pTrack) {
        m_watchedTracks.remove(trackId);
        return std::nullopt;
    }
    QPointer<Track>& pWatched = m_watchedTracks[trackId];
    if (pWatched != pTrack.get()) {
        pWatched = pTrack.get();
        connect(pTrack.get(), &Track::cuesUpdated, this, [this, trackId]() {
            onTrackSummaryChanged(trackId);
        });
    }
    return mixxx::cueColoredSections(pTrack->getCuePoints());
}

// watcher
void OverviewCache::overviewPrepared() {
    QFutureWatcher<FutureResult>* watcher = static_cast<QFutureWatcher<FutureResult>*>(sender());
    FutureResult res = watcher->result();
    watcher->deleteLater();
    // kLogger.warning() << "overviewPrepared" << res.trackId;

    if (res.layerColors != m_layerColors || res.look != m_look) {
        // Drawn for the look of before: it is asked for again
        m_currentlyLoading.remove(res.trackId);
        emit overviewReady(res.requester, res.trackId, true);
        return;
    }

    // Create pixmap, GUI thread only
    QPixmap pixmap = QPixmap::fromImage(res.image);
    if (!pixmap.isNull() && !res.resizedToSize.isEmpty()) {
        // we have to be sure that cacheKey is unique
        // because insert replaces the images with the same key
        const QString cacheKey = pixmapCacheKey(
                res.trackId, res.resizedToSize, res.type);
        QPixmapCache::insert(cacheKey, pixmap);
        // Store the cached track id so we can clear ALL pixmaps of a track
        // in case the waveform has been cleared/updated.
        // This is a QMultiHash because we want to store pixmap keys of all
        // OverviewDelegates with different widths in various library features.
        m_cacheKeysByTrackId.insert(res.trackId, cacheKey);
        // Only a fallback while repainting: a bounded number, so scrolling a
        // large library does not keep every overview in memory
        if (m_lastOverviews.size() >= 400) {
            m_lastOverviews.clear();
        }
        m_lastOverviews.insert(lastOverviewKey(res.trackId, res.type), pixmap);
    }

    if (pixmap.isNull()) {
        // Avoid (too many) repeated lookups.
        // (there may still be identical request be processed due to
        // asynchronous processing)
        // kLogger.warning() << "--> empty pixmap, add to ignore list";
        m_tracksWithoutOverview.insert(res.trackId);
    }
    m_currentlyLoading.remove(res.trackId);

    emit overviewReady(res.requester, res.trackId, !pixmap.isNull());
}

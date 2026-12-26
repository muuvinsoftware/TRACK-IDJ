#include "qml/qmlwaveformdisplay.h"

#include <QQuickWindow>
#include <QScreen>
#include <QSGFlatColorMaterial>
#include <QSGSimpleRectNode>
#include <QSGVertexColorMaterial>
#include <Qt>
#include <QtQuick/QSGGeometryNode>
#include <QtQuick/QSGMaterial>
#include <QtQuick/QSGRectangleNode>
#include <QtQuick/QSGTexture>
#include <QtQuick/QSGTextureProvider>
#include <algorithm>
#include <cmath>

#include "library/library.h"
#include "mixer/basetrackplayer.h"
#include "moc_qmlwaveformdisplay.cpp"
#include "qml/qmlconfigproxy.h"
#include "qml/qmlplayerproxy.h"
#include "qmllibraryproxy.h"
#include "rendergraph/context.h"
#include "rendergraph/node.h"
#include "util/assert.h"
#include "waveform/visualplayposition.h"

using namespace allshader;

namespace {
constexpr int kDefaultFrameRate = 60;
// A waveform that stands still for this long is drawn less often...
constexpr qint64 kStillAfterMillis = 1500;
// ...at this interval, for the marks and colors that may change
constexpr qint64 kStillFrameMillis = 66;
// How often a still waveform looks if it moves again
constexpr int kStillPollMillis = 16;
} // namespace

namespace mixxx {
namespace qml {

QmlWaveformDisplay::QmlWaveformDisplay(QQuickItem* parent)
        : QQuickItem(parent),
          WaveformWidgetRenderer(),
          m_syncInterval(1'000'000 / kDefaultFrameRate),
          m_frameRate(kDefaultFrameRate),
          m_pPlayer(nullptr),
          m_pTrack(nullptr),
          m_visualPlayPosition(QSharedPointer<VisualPlayPosition>::create()) {
    m_visualPlayPosition->set(0.0,
            0.0,
            0.0,
            0.0,
            0.0,
            SlipModeState::Disabled,
            false,
            false,
            false,
            0.0,
            0.0,
            0.0,
            0.0);
    setFlag(QQuickItem::ItemHasContents, true);

    m_frameRateTimer.setSingleShot(true);
    m_frameRateTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_frameRateTimer, &QTimer::timeout, this, [this]() {
        if (!isMoving() && m_stillFrameTimer.isValid() &&
                m_stillFrameTimer.elapsed() < kStillFrameMillis) {
            m_frameRateTimer.start(kStillPollMillis);
            return;
        }
        m_stillFrameTimer.restart();
        m_frameRequestTimer.restart();
        update();
    });

    connect(this,
            &QmlWaveformDisplay::windowChanged,
            this,
            &QmlWaveformDisplay::slotWindowChanged,
            Qt::DirectConnection);
    slotWindowChanged(window());
}

void QmlWaveformDisplay::setFrameRate(int frameRate) {
    const int clampedFrameRate = std::clamp(frameRate, 1, 240);
    if (m_frameRate == clampedFrameRate) {
        return;
    }
    m_frameRate = clampedFrameRate;
    m_syncInterval = std::chrono::microseconds(
            std::max(1, 1'000'000 / m_frameRate));
    if (window()) {
        m_frameRateTimer.stop();
        requestUpdateAtFrameRate();
    }
    emit frameRateChanged();
}

QmlWaveformDisplay::~QmlWaveformDisplay() {
    // The stack contains references to Renderer that are owned and cleared by a BaseNode
    m_rendererStack.clear();
}

void QmlWaveformDisplay::componentComplete() {
    if (!getGroup().isEmpty()) {
        qDebug() << "QmlWaveformDisplay ready for group" << getGroup() << "with"
                 << m_waveformRenderers.count() << "renderer(s)";
    } else if (m_pTrack && m_pTrack->internal()) {
        qDebug() << "QmlWaveformDisplay ready for track" << m_pTrack->internal().get() << "with"
                 << m_waveformRenderers.count() << "renderer(s)";
    } else {
        qWarning() << "QmlWaveformDisplay initialised with neither a track nor a group!";
    }

    if (auto* pConfig = qobject_cast<QmlConfigProxy*>(QmlConfigProxyBase::s_pInstance)) {
        const auto refreshRenderers = [this]() {
            this->refreshRenderers();
        };
        constexpr auto connectionType = Qt::QueuedConnection;
        connect(pConfig,
                &QmlConfigProxy::waveformDefaultZoomChanged,
                this,
                refreshRenderers,
                connectionType);
        connect(pConfig,
                &QmlConfigProxy::waveformPlayMarkerPositionChanged,
                this,
                refreshRenderers,
                connectionType);
        connect(pConfig,
                &QmlConfigProxy::waveformEnabledChanged,
                this,
                refreshRenderers,
                connectionType);
        connect(pConfig,
                &QmlConfigProxy::waveformFrameRateChanged,
                this,
                refreshRenderers,
                connectionType);
        connect(pConfig,
                &QmlConfigProxy::waveformUntilMarkShowBeatsChanged,
                this,
                refreshRenderers,
                connectionType);
        connect(pConfig,
                &QmlConfigProxy::waveformUntilMarkShowTimeChanged,
                this,
                refreshRenderers,
                connectionType);
        connect(pConfig,
                &QmlConfigProxy::waveformUntilMarkAlignChanged,
                this,
                refreshRenderers,
                connectionType);
        connect(pConfig,
                &QmlConfigProxy::waveformUntilMarkTextPointSizeChanged,
                this,
                refreshRenderers,
                connectionType);
        connect(pConfig,
                &QmlConfigProxy::waveformUntilMarkTextHeightLimitChanged,
                this,
                refreshRenderers,
                connectionType);
        connect(pConfig,
                &QmlConfigProxy::waveformVisualGainAllChanged,
                this,
                refreshRenderers,
                connectionType);
        connect(pConfig,
                &QmlConfigProxy::waveformVisualGainLowChanged,
                this,
                refreshRenderers,
                connectionType);
        connect(pConfig,
                &QmlConfigProxy::waveformVisualGainMediumChanged,
                this,
                refreshRenderers,
                connectionType);
        connect(pConfig,
                &QmlConfigProxy::waveformVisualGainHighChanged,
                this,
                refreshRenderers,
                connectionType);
        connect(pConfig,
                &QmlConfigProxy::waveformEndOfTrackWarningTimeChanged,
                this,
                refreshRenderers,
                connectionType);
        connect(pConfig,
                &QmlConfigProxy::waveformTypeChanged,
                this,
                refreshRenderers,
                connectionType);
        connect(pConfig,
                &QmlConfigProxy::waveformOptionsChanged,
                this,
                refreshRenderers,
                connectionType);
        connect(pConfig,
                &QmlConfigProxy::waveformBeatGridAlphaChanged,
                this,
                refreshRenderers,
                connectionType);
    }
    QQuickItem::componentComplete();
}

double QmlWaveformDisplay::getPosition() const {
    return m_visualPlayPosition->getEnginePlayPos();
}

void QmlWaveformDisplay::setPosition(double value) {
    if (!m_pTrack || !m_pTrack->internal()) {
        return;
    }
    m_visualPlayPosition->set(std::clamp(value, 0.0, 1.0),
            1.0,
            0,
            0.0,
            0.0,
            SlipModeState::Disabled,
            false,
            false,
            false,
            0,
            0,
            m_pTrack->internal()->getDuration(),
            0);
    update();
}

void QmlWaveformDisplay::setStaticTrack(QmlTrackProxy* track) {
    m_pTrack = track;
    if (!m_pTrack) {
        if (!m_pPlayer) {
            setCurrentTrack(nullptr);
        }
        return;
    }
    if (!track->internal()) {
        return;
    }
    if (!track->internal()->getWaveform()) {
        emit QmlLibraryProxy::get() -> analyzeTracks({track->internal()->getId()});
    }
    setVisualPlayPosition(m_visualPlayPosition);
    m_visualPlayPosition->set(0.0,
            1.0,
            1024. /
                    static_cast<double>(m_pTrack->internal()->getBitrate()) *
                    m_pTrack->internal()->getDuration(),
            0.0,
            0.0,
            SlipModeState::Disabled,
            false,
            false,
            false,
            0,
            0,
            m_pTrack->internal()->getDuration(),
            1024. / static_cast<double>(mixxx::kEngineChannelOutputCount) /
                    static_cast<double>(m_pTrack->internal()->getSampleRate()) * 1000000.0);
    setCurrentTrack(track->internal());
    emit trackChanged(track);
    emit groupChanged("");
    update();
}

void QmlWaveformDisplay::slotWindowChanged(QQuickWindow* window) {
    m_dirtyFlag.setFlag(DirtyFlag::Window, true);
    if (window) {
        connect(window,
                &QQuickWindow::afterFrameEnd,
                this,
                &QmlWaveformDisplay::slotFrameSwapped,
                static_cast<Qt::ConnectionType>(
                        Qt::DirectConnection | Qt::UniqueConnection));
        connect(window,
                &QQuickWindow::beforeSynchronizing,
                this,
                &QmlWaveformDisplay::slotBeforeSynchronizing,
                static_cast<Qt::ConnectionType>(
                        Qt::DirectConnection | Qt::UniqueConnection));
    }
    m_timer.restart();
    m_frameRateTimer.stop();
    m_frameRequestTimer.restart();
}

void QmlWaveformDisplay::setOptions(mixxx::qml::WaveformRendererSignalBaseOptions options) {
    m_options = options;
    emit optionsChanged(options);

    m_dirtyFlag.setFlag(DirtyFlag::Window, true);
    update();
}

void QmlWaveformDisplay::refreshRenderers() {
    // Renderer objects and their render-graph nodes live on the scene-graph
    // thread. Only mark the item dirty here; updatePaintNode() clears and
    // rebuilds the stack on that thread.
    m_dirtyFlag.setFlag(DirtyFlag::Window, true);
    update();
}

std::chrono::microseconds QmlWaveformDisplay::fromTimerToNextSync(const PerformanceTimer& timer) {
    // TODO @m0dB probably better to use a singleton instead of deriving QmlWaveformDisplay from
    // ISyncTimeProvider and have each keep track of this.
    if (m_pTrack) {
        return m_syncInterval;
    }
    // The frame being prepared is shown at the first vsync that is still
    // ahead of us. Assuming it is always one interval after the last frame
    // end gives a stale target whenever a frame is late, which makes the
    // waveform and beat grid jump back and catch up (jitter).
    const qint64 intervalMicros = std::max<qint64>(1, m_syncInterval.count());
    const qint64 sinceFrameEndMicros =
            std::max<qint64>(0, m_timer.elapsed().toIntegerMicros());
    const qint64 frameEndToNextSyncMicros =
            (sinceFrameEndMicros / intervalMicros + 1) * intervalMicros;
    return std::chrono::microseconds(
            m_timer.difference(timer).toIntegerMicros() + frameEndToNextSyncMicros);
}

void QmlWaveformDisplay::slotFrameSwapped() {
    // Called directly on the render thread so the vsync reference is taken
    // when the frame actually ends, not when the GUI thread gets around to
    // processing a queued signal. That delay made the scrolling waveform
    // jitter whenever the GUI thread was busy.
    m_timer.restart();
    QMetaObject::invokeMethod(
            this,
            [this]() {
                if (!m_trackRequestPending) {
                    m_retiredTracks.clear();
                }
                requestUpdateAtFrameRate();
            },
            Qt::QueuedConnection);
}

void QmlWaveformDisplay::slotBeforeSynchronizing() {
    // Scene graph thread, GUI thread blocked. Also reached when this item is
    // hidden and gets no updatePaintNode()
    applyRequestedTrack();
}

void QmlWaveformDisplay::applyRequestedTrack() {
    if (!m_trackRequestPending) {
        return;
    }
    m_trackRequestPending = false;
    setTrack(m_pRequestedTrack);
}

bool QmlWaveformDisplay::isMoving() {
    if (m_pTrack || getGroup().isEmpty()) {
        return true;
    }
    const double position =
            VisualPlayPosition::getVisualPlayPosition(getGroup())->getEnginePlayPos();
    const double zoom = getZoom();
    const void* pTrack = m_pRequestedTrack.get();
    if (position != m_seenPosition || zoom != m_seenZoom ||
            pTrack != m_pSeenTrack || !m_movedTimer.isValid()) {
        m_seenPosition = position;
        m_seenZoom = zoom;
        m_pSeenTrack = pTrack;
        m_movedTimer.start();
    }
    return m_movedTimer.elapsed() < kStillAfterMillis;
}

void QmlWaveformDisplay::requestUpdateAtFrameRate() {
    if (!window()) {
        return;
    }

    if (!isMoving()) {
        // Nothing moves on this deck: no need to draw at every refresh of the
        // screen. The timer sees a deck that starts within one refresh.
        if (!m_frameRateTimer.isActive()) {
            m_frameRateTimer.start(kStillPollMillis);
        }
        return;
    }

    if (!m_frameRequestTimer.isValid()) {
        m_frameRequestTimer.start();
    }

    // When the screen refreshes no faster than the requested frame rate,
    // follow its vsync directly: every frame end requests the next frame.
    // Timer based pacing below a faster screen's refresh shows frames for an
    // uneven number of refreshes (e.g. 2 or 3 at 120 Hz), which judders.
    const QScreen* pScreen = window()->screen();
    const double screenRate = pScreen ? pScreen->refreshRate() : 0.0;
    if (screenRate > 0.0 && screenRate <= m_frameRate * 2.5) {
        const auto screenInterval = std::chrono::microseconds(
                static_cast<qint64>(1'000'000.0 / screenRate));
        if (m_syncInterval != screenInterval) {
            m_syncInterval = screenInterval;
        }
        m_frameRateTimer.stop();
        m_frameRequestTimer.restart();
        update();
        return;
    }

    const qint64 elapsedMicros = m_frameRequestTimer.nsecsElapsed() / 1000;
    const qint64 intervalMicros = m_syncInterval.count();
    // Accept a frame that is slightly early, otherwise a timer that wakes up
    // a little late skips a whole vsync and the waveform stutters.
    const qint64 toleranceMicros = std::min<qint64>(4000, intervalMicros / 4);
    if (elapsedMicros + toleranceMicros >= intervalMicros) {
        m_frameRateTimer.stop();
        m_frameRequestTimer.restart();
        update();
        return;
    }

    const qint64 remainingMicros = intervalMicros - elapsedMicros;
    const int remainingMillis = static_cast<int>(
            std::max<qint64>(1, (remainingMicros + 999) / 1000));
    m_frameRateTimer.start(remainingMillis);
}

void QmlWaveformDisplay::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    m_dirtyFlag.setFlag(DirtyFlag::Geometry, true);
    update();
    QQuickItem::geometryChange(newGeometry, oldGeometry);
}

QSGNode* QmlWaveformDisplay::updatePaintNode(QSGNode* node, UpdatePaintNodeData*) {
    applyRequestedTrack();

    if (m_dirtyFlag.testFlag(DirtyFlag::Window)) {
        delete node;
        node = nullptr;
        m_dirtyFlag.setFlag(DirtyFlag::Window, false);
    }

    DEBUG_ASSERT(!node || node->childCount() == 1);

    auto* pClipNode = dynamic_cast<QSGClipNode*>(node);
    auto* pBgNode = pClipNode ? dynamic_cast<QSGSimpleRectNode*>(pClipNode->lastChild()) : nullptr;

    if (!pBgNode) {
        if (pClipNode) {
            delete pClipNode;
        }
        pClipNode = new QSGClipNode();
        pBgNode = new QSGSimpleRectNode();
        m_dirtyFlag.setFlag(DirtyFlag::Background, true);
        m_dirtyFlag.setFlag(DirtyFlag::Geometry, true);

        pClipNode->setIsRectangular(true);
        pClipNode->setGeometry(pBgNode->geometry());

        pClipNode->setClipRect(boundingRect());
        pBgNode->setRect(boundingRect());

        if (getContext()) {
            delete getContext();
        }
        setContext(new rendergraph::Context(window()));
        rendergraph::Node* pTopNode = new rendergraph::Node;

        m_rendererStack.clear();
        for (auto* pQmlRenderer : std::as_const(m_waveformRenderers)) {
            if (!pQmlRenderer->isEnabled()) {
                continue;
            }
            if (!pQmlRenderer->isSupported()) {
                qWarning() << "Ignoring the unsupported" << pQmlRenderer << "renderer";
                continue;
            }
            auto renderer = pQmlRenderer->create(this, m_options);
            // FIXME Some renderer will return nullptr till
            // WaveformRendererTextured is supported (#14990)
            // It is also expected for the stem renderer to return a null value in
            // case STEM are not enabled.
            if (!renderer.renderer) {
                continue;
            }
            addRenderer(renderer.renderer);
            pTopNode->appendChildNode(std::move(renderer.node));
        }

        pBgNode->appendChildNode(pTopNode);
        pClipNode->appendChildNode(pBgNode);
        init();
        // The track can be assigned before the scene-graph renderer stack is
        // created. Replay it after renderer initialization so marks and STEM
        // renderers receive their onSetTrack() setup on the render thread.
        if (getTrackInfo()) {
            setTrack(getTrackInfo());
        }
    }

    if (m_dirtyFlag.testFlag(DirtyFlag::Background)) {
        m_dirtyFlag.setFlag(DirtyFlag::Background, false);
        pBgNode->setColor(m_backgroundColor);
    }

    if (m_dirtyFlag.testFlag(DirtyFlag::Geometry)) {
        m_dirtyFlag.setFlag(DirtyFlag::Geometry, false);
        pBgNode->setRect(boundingRect());
        pClipNode->setClipRect(boundingRect());
        pBgNode->markDirty(QSGNode::DirtyGeometry);
        pClipNode->markDirty(QSGNode::DirtyGeometry);
        resizeRenderer(boundingRect().width(),
                boundingRect().height(),
                window()->devicePixelRatio());
    }

    onPreRender(this);

    for (auto* pRenderer : std::as_const(m_rendererStack)) {
        pRenderer->update();
    }

    pBgNode->markDirty(QSGNode::DirtyForceUpdate);
    return pClipNode;
}

QmlPlayerProxy* QmlWaveformDisplay::getPlayer() const {
    return m_pPlayer;
}

void QmlWaveformDisplay::setPlayer(QmlPlayerProxy* pPlayer) {
    if (m_pPlayer == pPlayer) {
        return;
    }

    if (m_pPlayer != nullptr) {
        m_pPlayer->internalTrackPlayer()->disconnect(this);
    }

    m_pPlayer = pPlayer;

    if (m_pPlayer != nullptr) {
        setGroup(m_pPlayer->internalTrackPlayer()->getGroup());
        setCurrentTrack(m_pPlayer->internalTrackPlayer()->getLoadedTrack());
        connect(m_pPlayer->internalTrackPlayer(),
                &BaseTrackPlayer::newTrackLoaded,
                this,
                &QmlWaveformDisplay::slotTrackLoaded);
        connect(m_pPlayer->internalTrackPlayer(),
                &BaseTrackPlayer::loadingTrack,
                this,
                &QmlWaveformDisplay::slotTrackLoading);
        connect(m_pPlayer->internalTrackPlayer(),
                &BaseTrackPlayer::playerEmpty,
                this,
                &QmlWaveformDisplay::slotTrackUnloaded);
    }

    emit playerChanged();
    update();
}

void QmlWaveformDisplay::setGroup(const QString& group) {
    if (getGroup() == group) {
        return;
    }

    WaveformWidgetRenderer::setGroup(group);
    emit groupChanged(group);
}

void QmlWaveformDisplay::slotTrackLoaded(TrackPointer pTrack) {
    // TODO: Investigate if it's a bug that this debug assertion fails when
    // passing tracks on the command line
    // DEBUG_ASSERT(m_pCurrentTrack == pTrack);
    setCurrentTrack(pTrack);
}

void QmlWaveformDisplay::slotTrackLoading(TrackPointer pNewTrack, TrackPointer pOldTrack) {
    Q_UNUSED(pOldTrack); // only used in DEBUG_ASSERT
    DEBUG_ASSERT(m_pRequestedTrack == pOldTrack);
    setCurrentTrack({});
}

void QmlWaveformDisplay::slotTrackUnloaded() {
    setCurrentTrack(nullptr);
}

void QmlWaveformDisplay::setCurrentTrack(TrackPointer pTrack) {
    const TrackPointer pCurrentTrack = m_pRequestedTrack;
    // TODO: Check if this is actually possible
    if (pCurrentTrack == pTrack) {
        return;
    }

    if (pCurrentTrack != nullptr) {
        disconnect(pCurrentTrack.get(), nullptr, this, nullptr);
        m_retiredTracks.append(pCurrentTrack);
    }

    // Not setTrack() here: it rebuilds the lists of cue marks, which the scene
    // graph thread uses at the same time. Doing it on both threads corrupted
    // the memory and crashed the app some seconds after loading a track.
    m_pRequestedTrack = pTrack;
    m_trackRequestPending = true;
    if (window()) {
        window()->update();
    }
    if (pTrack != nullptr) {
        connect(pTrack.get(),
                &Track::waveformSummaryUpdated,
                this,
                &QmlWaveformDisplay::slotWaveformUpdated);
    }
    slotWaveformUpdated();
}

void QmlWaveformDisplay::slotWaveformUpdated() {
    update();
}

QQmlListProperty<QmlWaveformRendererFactory> QmlWaveformDisplay::renderers() {
    return {this,
            nullptr,
            &QmlWaveformDisplay::renderers_append,
            &QmlWaveformDisplay::renderers_count,
            &QmlWaveformDisplay::renderers_at,
            &QmlWaveformDisplay::renderers_clear};
}

// Static
void QmlWaveformDisplay::renderers_append(
        QQmlListProperty<QmlWaveformRendererFactory>* pList,
        QmlWaveformRendererFactory* value) {
    QmlWaveformDisplay* pWaveform = static_cast<QmlWaveformDisplay*>(pList->object);
    VERIFY_OR_DEBUG_ASSERT(pWaveform) {
        return;
    }
    pWaveform->m_dirtyFlag.setFlag(DirtyFlag::Window, true);
    pWaveform->m_waveformRenderers.append(value);
    QObject::connect(value,
            &QmlWaveformRendererFactory::enabledChanged,
            pWaveform,
            [pWaveform]() {
                pWaveform->m_dirtyFlag.setFlag(DirtyFlag::Window, true);
                pWaveform->update();
            });
}

// Static
qsizetype QmlWaveformDisplay::renderers_count(QQmlListProperty<QmlWaveformRendererFactory>* pList) {
    QmlWaveformDisplay* pWaveform = static_cast<QmlWaveformDisplay*>(pList->object);
    VERIFY_OR_DEBUG_ASSERT(pWaveform) {
        return 0;
    }
    pWaveform->m_dirtyFlag.setFlag(DirtyFlag::Window, true);
    return pWaveform->m_waveformRenderers.count();
}

// Static
QmlWaveformRendererFactory* QmlWaveformDisplay::renderers_at(
        QQmlListProperty<QmlWaveformRendererFactory>* pList, qsizetype index) {
    VERIFY_OR_DEBUG_ASSERT(pList && pList->object) {
        return nullptr;
    }
    QmlWaveformDisplay* pWaveform = static_cast<QmlWaveformDisplay*>(pList->object);
    VERIFY_OR_DEBUG_ASSERT(pWaveform) {
        return nullptr;
    }
    pWaveform->m_dirtyFlag.setFlag(DirtyFlag::Window, true);
    return pWaveform->m_waveformRenderers.at(index);
}

// Static
void QmlWaveformDisplay::renderers_clear(QQmlListProperty<QmlWaveformRendererFactory>* pList) {
    QmlWaveformDisplay* pWaveform = static_cast<QmlWaveformDisplay*>(pList->object);
    VERIFY_OR_DEBUG_ASSERT(pWaveform) {
        return;
    }
    pWaveform->m_dirtyFlag.setFlag(DirtyFlag::Window, true);
    return pWaveform->m_waveformRenderers.clear();
}

} // namespace qml
} // namespace mixxx

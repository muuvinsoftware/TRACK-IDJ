#include "qml/qmlwaveformoverview.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "control/controlproxy.h"
#include "moc_qmlwaveformoverview.cpp"
#include "qmlconfigproxy.h"
#include "qmltrackproxy.h"
#include "track/track.h"
#include "util/math.h"
#include "waveform/renderers/cuecoloredsections.h"
#include "track/trackstructure.h"
#include "waveform/renderers/tracksections.h"
#include "waveform/renderers/wavelook.h"
#include "waveform/waveformwidgetfactory.h"

namespace {
constexpr double kDesiredChannelHeight = 255;
// Filled overview: this part of the track fits in the height, the few louder
// peaks are cut at the edge instead of making all the rest thin
constexpr double kFilledQuantile = 0.97;
constexpr double kFilledHeight = 0.94;
} // namespace

namespace mixxx {
namespace qml {

QmlWaveformOverview::QmlWaveformOverview(QQuickItem* parent)
        : QQuickPaintedItem(parent),
          m_group(),
          m_pTrack(nullptr),
          m_channels(ChannelFlag::BothChannels),
          m_renderer(Renderer::RGB),
          m_stereo(true),
          m_normalized(false),
          m_minuteMarkers(true),
          m_colorHigh(0xFF0000),
          m_colorMid(0x00FF00),
          m_colorLow(0x0000FF) {
    // TrackSense: the structure of the track arrives after the analysis
    connect(TrackStructure::instance(), &TrackStructure::changed, this, [this](TrackId trackId) {
        if (m_pTrack && m_pTrack->internal() && m_pTrack->internal()->getId() == trackId) {
            slotCuesUpdated();
        }
    });
    connect(this, &QmlWaveformOverview::layeredChanged, this, [this]() {
        update();
    });
    connect(this, &QmlWaveformOverview::lookChanged, this, [this]() {
        update();
    });
    connect(this, &QmlWaveformOverview::fillHeightChanged, this, [this]() {
        update();
    });
    connect(this, &QmlWaveformOverview::cueColoredSectionsChanged, this, [this]() {
        update();
    });
}

void QmlWaveformOverview::componentComplete() {
    // Overview gain is shared with the scrolling waveform settings. The
    // legacy preferences page updates the QML config proxy explicitly, so
    // subscribe here to invalidate the painted item when that value changes.
    if (auto* pConfig = qobject_cast<QmlConfigProxy*>(QmlConfigProxyBase::s_pInstance)) {
        connect(pConfig,
                &QmlConfigProxy::waveformVisualGainAllChanged,
                this,
                &QmlWaveformOverview::slotWaveformUpdated,
                Qt::UniqueConnection);
    }
    QQuickPaintedItem::componentComplete();
}

void QmlWaveformOverview::setGroup(const QString& group) {
    if (m_group == group) {
        return;
    }

    m_group = group;
    m_pReplayGain.reset();
    m_pReplayGainEnabled.reset();
    m_pReplayGainBoost.reset();
    m_pReplayGainDefaultBoost.reset();
    m_pPlayPosition.reset();
    m_pPhraseBar.reset();

    if (!m_group.isEmpty()) {
        // TrackSense: follow the play position and the bar of the phrase
        m_pPlayPosition = std::make_unique<ControlProxy>(
                m_group, QStringLiteral("playposition"), this, ControlFlag::NoAssertIfMissing);
        m_pPhraseBar = std::make_unique<ControlProxy>(
                m_group, QStringLiteral("phrase_bar"), this, ControlFlag::NoAssertIfMissing);
        m_pPlayPosition->connectValueChanged(this, &QmlWaveformOverview::slotPlayPositionChanged);
        m_pPhraseBar->connectValueChanged(this, &QmlWaveformOverview::slotPlayPositionChanged);
        m_pReplayGain = std::make_unique<ControlProxy>(
                m_group, QStringLiteral("replaygain"), this);
        m_pReplayGainEnabled = std::make_unique<ControlProxy>(
                QStringLiteral("[ReplayGain]"), QStringLiteral("ReplayGainEnabled"), this);
        m_pReplayGainBoost = std::make_unique<ControlProxy>(
                QStringLiteral("[ReplayGain]"), QStringLiteral("ReplayGainBoost"), this);
        m_pReplayGainDefaultBoost = std::make_unique<ControlProxy>(
                QStringLiteral("[ReplayGain]"), QStringLiteral("DefaultBoost"), this);

        m_pReplayGain->connectValueChanged(this, &QmlWaveformOverview::slotWaveformUpdated);
        m_pReplayGainEnabled->connectValueChanged(this, &QmlWaveformOverview::slotWaveformUpdated);
        m_pReplayGainBoost->connectValueChanged(this, &QmlWaveformOverview::slotWaveformUpdated);
        m_pReplayGainDefaultBoost->connectValueChanged(
                this, &QmlWaveformOverview::slotWaveformUpdated);
    }

    emit groupChanged();
    update();
}

QmlTrackProxy* QmlWaveformOverview::getTrack() const {
    return m_pTrack;
}

void QmlWaveformOverview::setTrack(QmlTrackProxy* pTrack) {
    if (m_pTrack == pTrack) {
        return;
    }

    if (m_pTrack != nullptr && m_pTrack->internal() != nullptr) {
        m_pTrack->internal()->disconnect(this);
    }

    m_pTrack = pTrack;

    if (m_pTrack != nullptr && pTrack->internal() != nullptr) {
        connect(pTrack->internal().get(),
                &Track::waveformSummaryUpdated,
                this,
                &QmlWaveformOverview::slotWaveformUpdated);
        // The hot cue sections follow the cues
        connect(pTrack->internal().get(),
                &Track::cuesUpdated,
                this,
                &QmlWaveformOverview::slotCuesUpdated);
    }
    emit trackChanged();
    slotCuesUpdated();
}

void QmlWaveformOverview::slotCuesUpdated() {
    // The sections only change with the cues: computed here, not per frame
    TrackPointer pTrack = m_pTrack ? m_pTrack->internal() : TrackPointer();
    m_sections = trackSections(pTrack);
    m_trackFrames = pTrack ? pTrack->getDuration() * pTrack->getSampleRate() : 0.0;
    m_sectionPosition = currentSectionPosition();
    update();
}

TrackSectionPosition QmlWaveformOverview::currentSectionPosition() const {
    if (m_sections.empty() || m_trackFrames <= 0 || !m_pPlayPosition || !m_pTrack ||
            !m_pTrack->internal()) {
        return {};
    }
    return trackSectionPosition(m_sections,
            m_pTrack->internal()->getBeats(),
            m_pPlayPosition->get() * m_trackFrames,
            m_pPhraseBar ? static_cast<int>(m_pPhraseBar->get()) : 0);
}

void QmlWaveformOverview::slotPlayPositionChanged() {
    // Redraw only when the section, the bars to the next one or the bar of
    // the phrase change, not on every position update
    const TrackSectionPosition position = currentSectionPosition();
    if (position != m_sectionPosition) {
        m_sectionPosition = position;
        update();
    }
}

double QmlWaveformOverview::sectionPositionAt(double x, double y) const {
    const double start = trackSectionStartAt(
            QRectF(0, 0, width(), height()), m_sections, m_trackFrames, QPointF(x, y));
    return start >= 0 && m_trackFrames > 0 ? start / m_trackFrames : -1.0;
}

QmlWaveformOverview::Channels QmlWaveformOverview::getChannels() const {
    return m_channels;
}

void QmlWaveformOverview::setChannels(QmlWaveformOverview::Channels channels) {
    if (m_channels == channels) {
        return;
    }

    m_channels = channels;
    emit channelsChanged(channels);
    update();
}

void QmlWaveformOverview::setRenderer(Renderer renderer) {
    if (m_renderer == renderer) {
        return;
    }
    m_renderer = renderer;
    emit rendererChanged(renderer);
    update();
}

void QmlWaveformOverview::setStereo(bool stereo) {
    if (m_stereo == stereo) {
        return;
    }
    m_stereo = stereo;
    emit stereoChanged();
    update();
}

void QmlWaveformOverview::setNormalized(bool normalized) {
    if (m_normalized == normalized) {
        return;
    }
    m_normalized = normalized;
    emit normalizedChanged();
    update();
}

void QmlWaveformOverview::setMinuteMarkers(bool minuteMarkers) {
    if (m_minuteMarkers == minuteMarkers) {
        return;
    }
    m_minuteMarkers = minuteMarkers;
    emit minuteMarkersChanged();
    update();
}

void QmlWaveformOverview::setAnalyzerProgress(double analyzerProgress) {
    if (m_analyzerProgress == analyzerProgress) {
        return;
    }

    m_analyzerProgress = analyzerProgress;
    emit analyzerProgressChanged();
    update();
}

void QmlWaveformOverview::slotWaveformUpdated() {
    update();
}

void QmlWaveformOverview::paint(QPainter* pPainter) {
    if (!m_pTrack) {
        return;
    }
    TrackPointer pTrack = m_pTrack->internal();
    if (!pTrack) {
        return;
    }

    ConstWaveformPointer pWaveform = pTrack->getWaveformSummary();
    if (!pWaveform) {
        return;
    }

    const int dataSize = pWaveform->getDataSize();
    if (dataSize <= 0) {
        return;
    }

    const int waveformCompletion =
            std::clamp(pWaveform->getCompletion(), 0, dataSize) & ~1;
    if (waveformCompletion <= 0) {
        return;
    }

    const wavelook::Look look = wavelook::fromName(m_look);
    if (look != wavelook::Look::None) {
        // One column per pixel of the screen, also with Windows scaling
        const double pixelScale = std::max(1.0, std::abs(pPainter->combinedTransform().m11()));
        const QSize size(static_cast<int>(std::floor(width() * pixelScale)),
                static_cast<int>(std::floor(height() * pixelScale)));
        pPainter->drawImage(QRectF(0, 0, size.width() / pixelScale, size.height() / pixelScale),
                wavelook::renderTrack(*pWaveform, waveformCompletion, size, look));
        if (m_minuteMarkers) {
            drawMinuteMarkers(pPainter, m_pTrack->getDuration());
        }
        return;
    }

    if (m_fillHeight && m_renderer != Renderer::HSV) {
        drawFilled(pPainter,
                *pWaveform,
                waveformCompletion,
                m_cueColoredSections ? cueColoredSections(pTrack)
                                     : std::vector<CueColoredSection>{});
        if (m_minuteMarkers) {
            drawMinuteMarkers(pPainter, m_pTrack->getDuration());
        }
        return;
    }

    const double desiredWidth = static_cast<double>(dataSize) / 2.0;
    double amplitudeScale = 1.0;
    if (m_normalized) {
        unsigned char peak = 0;
        for (int i = 0; i < waveformCompletion; ++i) {
            peak = std::max(peak, pWaveform->getAll(i));
        }
        if (peak > 0) {
            amplitudeScale = 255.0 / peak;
        }
    } else if (m_pReplayGainEnabled && m_pReplayGainBoost &&
            m_pReplayGainDefaultBoost && m_pReplayGain) {
        // Match the legacy overview's non-normalized scaling: apply the
        // track's ReplayGain (or its default boost before analysis) together
        // with the global visual gain used by scrolling waveforms.
        double trackGainRatio = 1.0;
        if (m_pReplayGainEnabled->toBool()) {
            const double replayGain = m_pReplayGain->get();
            trackGainRatio = replayGain == 0.0
                    ? 0.5
                    // Without the boost of the playing level (+6 dB), the
                    // drawing would not fit in its field
                    : replayGain;
        }
        const double visualGain = WaveformWidgetFactory::isCreated()
                ? WaveformWidgetFactory::instance()->getVisualGain(BandIndex::AllBand)
                : 1.0;
        amplitudeScale = std::max(0.0, trackGainRatio * visualGain);
    }

    pPainter->save();
    if (!m_stereo) {
        pPainter->translate(0.0, height());
        pPainter->scale(width() / desiredWidth,
                -height() / (2.0 * kDesiredChannelHeight) * amplitudeScale);
    } else {
        switch (static_cast<int>(m_channels)) {
        case static_cast<int>(ChannelFlag::LeftChannel):
            pPainter->translate(0.0, height());
            pPainter->scale(width() / desiredWidth,
                    height() / kDesiredChannelHeight * amplitudeScale);
            break;
        case static_cast<int>(ChannelFlag::RightChannel):
            pPainter->scale(width() / desiredWidth,
                    height() / kDesiredChannelHeight * amplitudeScale);
            break;
        default:
            pPainter->translate(0.0, height() / 2.0);
            pPainter->scale(width() / desiredWidth,
                    height() / (2.0 * kDesiredChannelHeight) * amplitudeScale);
            break;
        }
    }

    // Hot cue sections: from each hot cue to the next one the waveform takes
    // the color of that cue
    const std::vector<CueColoredSection> cueSections = m_cueColoredSections
            ? cueColoredSections(pTrack)
            : std::vector<CueColoredSection>{};
    const double audioVisualRatio = pWaveform->getAudioVisualRatio();
    std::size_t nextCueSection = 0;
    // Waveforms are never white: a white or gray band takes the hue of the
    // band below it (white highs the hue of the mids)
    const QColor normalColorLow = waveformColorWithoutWhite(m_colorLow);
    const QColor normalColorMid = waveformColorWithoutWhite(m_colorMid, normalColorLow);
    const QColor normalColorHigh = waveformColorWithoutWhite(m_colorHigh, normalColorMid);
    m_paintColorLow = normalColorLow;
    m_paintColorMid = normalColorMid;
    m_paintColorHigh = normalColorHigh;

    for (int currentCompletion = 0;
            currentCompletion < waveformCompletion;
            currentCompletion += 2) {
        if (!cueSections.empty() && audioVisualRatio > 0.0) {
            const double frame = (currentCompletion / 2) * audioVisualRatio;
            bool changed = false;
            while (nextCueSection < cueSections.size() &&
                    cueSections[nextCueSection].startFrame <= frame) {
                ++nextCueSection;
                changed = true;
            }
            if (changed) {
                const CueColoredSection& section = cueSections[nextCueSection - 1];
                m_paintColorLow = section.normalColors ? normalColorLow : section.low;
                m_paintColorMid = section.normalColors ? normalColorMid : section.mid;
                m_paintColorHigh = section.normalColors ? normalColorHigh : section.high;
            }
        }
        switch (m_renderer) {
        case Renderer::Filtered:
            if (m_layered) {
                drawLayered(pPainter, m_channels, pWaveform, currentCompletion);
            } else {
                drawFiltered(pPainter, m_channels, pWaveform, currentCompletion);
            }
            break;
        case Renderer::HSV:
            drawHsv(pPainter, m_channels, pWaveform, currentCompletion);
            break;
        default:
            drawRgb(pPainter, m_channels, pWaveform, currentCompletion);
        }
    }
    pPainter->restore();

    if (m_minuteMarkers) {
        drawMinuteMarkers(pPainter, m_pTrack->getDuration());
    }

    // The named sections (Intro, Verse, Drop...) are not drawn on the
    // overview: the user wants the static waveform clean, in every skin
}

void QmlWaveformOverview::drawFilled(QPainter* pPainter,
        const Waveform& waveform,
        int completion,
        const std::vector<CueColoredSection>& cueSections) {
    // One column per pixel of the screen, also with Windows scaling
    const double pixelScale = std::max(1.0, std::abs(pPainter->combinedTransform().m11()));
    const int columnCount = static_cast<int>(std::floor(width() * pixelScale));
    const int pointCount = waveform.getDataSize() / 2;
    const int completedPoints = completion / 2;
    if (columnCount <= 0 || pointCount <= 0) {
        return;
    }

    const bool filtered = m_renderer == Renderer::Filtered;
    const double midGain = m_layered ? 1.0 : 1.5;
    const double highGain = m_layered ? 1.0 : 2.0;
    // Loudest low, mid, high and all of the points of each column
    struct Column {
        std::array<double, 4> left{};
        std::array<double, 4> right{};
    };
    std::vector<Column> columns;
    columns.reserve(columnCount);
    std::vector<double> peaks;
    peaks.reserve(columnCount);
    const auto addPoint = [&](std::array<double, 4>* pBands, int index) {
        (*pBands)[0] = std::max<double>((*pBands)[0], waveform.getLow(index));
        (*pBands)[1] = std::max<double>((*pBands)[1], waveform.getMid(index) * midGain);
        (*pBands)[2] = std::max<double>((*pBands)[2], waveform.getHigh(index) * highGain);
        (*pBands)[3] = std::max<double>((*pBands)[3], waveform.getAll(index));
    };
    const auto columnHeight = [&](const std::array<double, 4>& bands) {
        return filtered ? std::max({bands[0], bands[1], bands[2]}) : bands[3];
    };
    for (int x = 0; x < columnCount; ++x) {
        const int first = static_cast<int>(static_cast<qint64>(x) * pointCount / columnCount);
        const int last = std::max(first + 1,
                static_cast<int>(static_cast<qint64>(x + 1) * pointCount / columnCount));
        if (first >= completedPoints) {
            break;
        }
        Column column;
        for (int i = first; i < std::min(last, completedPoints); ++i) {
            addPoint(&column.left, 2 * i);
            addPoint(&column.right, 2 * i + 1);
        }
        const double peak = std::max(columnHeight(column.left), columnHeight(column.right));
        if (peak > 0) {
            peaks.push_back(peak);
        }
        columns.push_back(column);
    }
    if (peaks.empty()) {
        return;
    }
    const auto quantile = peaks.begin() +
            static_cast<std::ptrdiff_t>((peaks.size() - 1) * kFilledQuantile);
    std::nth_element(peaks.begin(), quantile, peaks.end());
    const double available = m_stereo ? height() / 2.0 : height();
    const double scale = available * kFilledHeight / *quantile;

    const QColor normalColorLow = waveformColorWithoutWhite(m_colorLow);
    const QColor normalColorMid = waveformColorWithoutWhite(m_colorMid, normalColorLow);
    const QColor normalColorHigh = waveformColorWithoutWhite(m_colorHigh, normalColorMid);
    m_paintColorLow = normalColorLow;
    m_paintColorMid = normalColorMid;
    m_paintColorHigh = normalColorHigh;
    const double audioVisualRatio = waveform.getAudioVisualRatio();
    std::size_t nextCueSection = 0;

    pPainter->save();
    pPainter->setRenderHint(QPainter::Antialiasing, false);
    const double columnWidth = 1.0 / pixelScale;
    for (int x = 0; x < static_cast<int>(columns.size()); ++x) {
        const double frame = static_cast<double>(x) * pointCount / columnCount * audioVisualRatio;
        while (audioVisualRatio > 0.0 && nextCueSection < cueSections.size() &&
                cueSections[nextCueSection].startFrame <= frame) {
            const CueColoredSection& section = cueSections[nextCueSection++];
            m_paintColorLow = section.normalColors ? normalColorLow : section.low;
            m_paintColorMid = section.normalColors ? normalColorMid : section.mid;
            m_paintColorHigh = section.normalColors ? normalColorHigh : section.high;
        }
        const Column& column = columns[x];
        const auto drawBar = [&](const QColor& color, double left, double right) {
            const double up = std::min(available, left * scale);
            const double down = std::min(available, right * scale);
            if (m_stereo) {
                pPainter->fillRect(
                        QRectF(x * columnWidth, available - up, columnWidth, up + down), color);
            } else {
                const double bar = std::max(up, down);
                pPainter->fillRect(
                        QRectF(x * columnWidth, height() - bar, columnWidth, bar), color);
            }
        };
        if (filtered) {
            // Lows, mids, highs in front, like the scrolling waveforms
            const std::array<QColor, 3> colors = m_layered
                    ? std::array<QColor, 3>{m_colorLow, m_colorMid, m_colorHigh}
                    : std::array<QColor, 3>{m_paintColorLow, m_paintColorMid, m_paintColorHigh};
            for (std::size_t band = 0; band < colors.size(); ++band) {
                drawBar(colors[band], column.left[band], column.right[band]);
            }
        } else {
            const QColor color = getRgbPenColor(column.left[0] + column.right[0],
                    column.left[1] + column.right[1],
                    column.left[2] + column.right[2]);
            if (color.isValid()) {
                drawBar(color, column.left[3], column.right[3]);
            }
        }
    }
    pPainter->restore();
}

void QmlWaveformOverview::drawRgb(QPainter* pPainter,
        Channels channels,
        ConstWaveformPointer pWaveform,
        int completion) const {
    const double offsetX = completion / 2.0;

    if (!m_stereo) {
        const uint8_t leftValue = pWaveform->getAll(completion);
        const uint8_t rightValue = pWaveform->getAll(completion + 1);
        const QColor color = getRgbPenColor(
                static_cast<qreal>(pWaveform->getLow(completion)) +
                        pWaveform->getLow(completion + 1),
                static_cast<qreal>(pWaveform->getMid(completion)) +
                        pWaveform->getMid(completion + 1),
                static_cast<qreal>(pWaveform->getHigh(completion)) +
                        pWaveform->getHigh(completion + 1));
        if (color.isValid()) {
            pPainter->setPen(color);
            pPainter->drawLine(QPointF(offsetX, 0),
                    QPointF(offsetX, leftValue + rightValue));
        }
        return;
    }

    if (channels.testFlag(ChannelFlag::LeftChannel)) {
        // Draw left channel
        const QColor leftColor = getRgbPenColor(pWaveform, completion);
        if (leftColor.isValid()) {
            const uint8_t leftValue = pWaveform->getAll(completion);
            pPainter->setPen(leftColor);
            pPainter->drawLine(QPointF(offsetX, -leftValue), QPointF(offsetX, 0.0));
        }
    }

    if (channels.testFlag(ChannelFlag::RightChannel)) {
        // Draw right channel
        QColor rightColor = getRgbPenColor(pWaveform, completion + 1);
        if (rightColor.isValid()) {
            const uint8_t rightValue = pWaveform->getAll(completion + 1);
            pPainter->setPen(rightColor);
            pPainter->drawLine(QPointF(offsetX, 0.0), QPointF(offsetX, rightValue));
        }
    }
}

void QmlWaveformOverview::drawLayered(QPainter* pPainter,
        Channels channels,
        ConstWaveformPointer pWaveform,
        int completion) const {
    const double offsetX = completion / 2.0;
    const auto drawBand = [&](const QColor& color, uint8_t left, uint8_t right) {
        pPainter->setPen(color);
        if (!m_stereo) {
            pPainter->drawLine(QPointF(offsetX, 0), QPointF(offsetX, left + right));
            return;
        }
        pPainter->drawLine(
                QPointF(offsetX, channels.testFlag(ChannelFlag::LeftChannel) ? -left : 0),
                QPointF(offsetX, channels.testFlag(ChannelFlag::RightChannel) ? right : 0));
    };
    drawBand(m_colorLow, pWaveform->getLow(completion), pWaveform->getLow(completion + 1));
    drawBand(m_colorMid, pWaveform->getMid(completion), pWaveform->getMid(completion + 1));
    drawBand(m_colorHigh, pWaveform->getHigh(completion), pWaveform->getHigh(completion + 1));
}

void QmlWaveformOverview::drawFiltered(QPainter* pPainter,
        Channels channels,
        ConstWaveformPointer pWaveform,
        int completion) const {
    const double offsetX = completion / 2.0;

    if (!m_stereo) {
        const uint8_t leftHigh = pWaveform->getHigh(completion);
        const uint8_t rightHigh = pWaveform->getHigh(completion + 1);
        const uint8_t leftMid = pWaveform->getMid(completion);
        const uint8_t rightMid = pWaveform->getMid(completion + 1);
        const uint8_t leftLow = pWaveform->getLow(completion);
        const uint8_t rightLow = pWaveform->getLow(completion + 1);
        pPainter->setPen(m_colorHigh);
        pPainter->drawLine(QPointF(offsetX, 0),
                QPointF(offsetX, 2 * (leftHigh + rightHigh)));
        pPainter->setPen(m_colorMid);
        pPainter->drawLine(QPointF(offsetX, 0),
                QPointF(offsetX, 1.5 * (leftMid + rightMid)));
        pPainter->setPen(m_colorLow);
        pPainter->drawLine(QPointF(offsetX, 0),
                QPointF(offsetX, leftLow + rightLow));
        return;
    }

    if (channels.testFlag(ChannelFlag::LeftChannel)) {
        const uint8_t leftHigh = pWaveform->getHigh(completion);
        pPainter->setPen(m_colorHigh);
        pPainter->drawLine(QPointF(offsetX, 2 * -leftHigh), QPointF(offsetX, 0.0));

        const uint8_t leftMid = pWaveform->getMid(completion);
        pPainter->setPen(m_colorMid);
        pPainter->drawLine(QPointF(offsetX, 1.5 * -leftMid), QPointF(offsetX, 0.0));

        const uint8_t leftLow = pWaveform->getLow(completion);
        pPainter->setPen(m_colorLow);
        pPainter->drawLine(QPointF(offsetX, -leftLow), QPointF(offsetX, 0.0));
    }

    if (channels.testFlag(ChannelFlag::RightChannel)) {
        const uint8_t rightHigh = pWaveform->getHigh(completion + 1);
        pPainter->setPen(m_colorHigh);
        pPainter->drawLine(QPointF(offsetX, 0), QPointF(offsetX, 2 * rightHigh));

        const uint8_t rightMid = pWaveform->getMid(completion + 1) * 2;
        pPainter->setPen(m_colorMid);
        pPainter->drawLine(QPointF(offsetX, 0), QPointF(offsetX, 1.5 * rightMid));

        const uint8_t rightLow = pWaveform->getLow(completion + 1);
        pPainter->setPen(m_colorLow);
        pPainter->drawLine(QPointF(offsetX, 0), QPointF(offsetX, rightLow));
    }
}

void QmlWaveformOverview::drawHsv(QPainter* pPainter,
        Channels channels,
        ConstWaveformPointer pWaveform,
        int completion) const {
    const double offsetX = completion / 2.0;
    float hue = 0;
    float saturation = 0;
    float value = 0;
    waveformColorWithoutWhite(m_colorLow).getHsvF(&hue, &saturation, &value);
    const int leftAll = pWaveform->getAll(completion);
    const int rightAll = pWaveform->getAll(completion + 1);
    const int leftLow = pWaveform->getLow(completion);
    const int rightLow = pWaveform->getLow(completion + 1);
    const int leftHigh = pWaveform->getHigh(completion);
    const int rightHigh = pWaveform->getHigh(completion + 1);
    const int total = leftLow + rightLow + pWaveform->getMid(completion) +
            pWaveform->getMid(completion + 1) + leftHigh + rightHigh;
    if (total == 0) {
        return;
    }
    QColor color;
    // Never white: at least the minimum saturation of the waveforms
    color.setHsvF(hue,
            std::max(kWaveformMinSaturation,
                    1.0f - static_cast<float>(leftHigh + rightHigh) / (1.2f * total)),
            1.0f - static_cast<float>(leftLow + rightLow) / (1.2f * total));

    pPainter->setPen(color);
    if (!m_stereo) {
        pPainter->drawLine(QPointF(offsetX, 0), QPointF(offsetX, leftAll + rightAll));
    } else {
        if (channels.testFlag(ChannelFlag::LeftChannel)) {
            pPainter->drawLine(QPointF(offsetX, -leftAll), QPointF(offsetX, 0));
        }
        if (channels.testFlag(ChannelFlag::RightChannel)) {
            pPainter->drawLine(QPointF(offsetX, 0), QPointF(offsetX, rightAll));
        }
    }
}

void QmlWaveformOverview::drawMinuteMarkers(QPainter* pPainter, double duration) const {
    if (duration <= 60.0 || width() <= 0) {
        return;
    }
    pPainter->save();
    pPainter->setPen(QPen(QColor(245, 245, 245, 180), 1));
    const double markerHeight = height() * 0.08;
    for (double seconds = 60.0; seconds < duration; seconds += 60.0) {
        const double x = width() * seconds / duration;
        pPainter->drawLine(QPointF(x, 0), QPointF(x, markerHeight));
        if (m_stereo) {
            pPainter->drawLine(QPointF(x, height() - markerHeight),
                    QPointF(x, height()));
        }
    }
    pPainter->restore();
}

QColor QmlWaveformOverview::getRgbPenColor(
        ConstWaveformPointer pWaveform, int completion) const {
    // Retrieve "raw" LMH values from waveform
    return getRgbPenColor(
            pWaveform->getLow(completion),
            pWaveform->getMid(completion),
            pWaveform->getHigh(completion));
}

QColor QmlWaveformOverview::getRgbPenColor(
        qreal low, qreal mid, qreal high) const {
    // Do matrix multiplication
    qreal red = low * m_paintColorLow.redF() + mid * m_paintColorMid.redF() +
            high * m_paintColorHigh.redF();
    qreal green = low * m_paintColorLow.greenF() + mid * m_paintColorMid.greenF() +
            high * m_paintColorHigh.greenF();
    qreal blue = low * m_paintColorLow.blueF() + mid * m_paintColorMid.blueF() +
            high * m_paintColorHigh.blueF();

    // Normalize and draw
    qreal max = math_max3(red, green, blue);
    if (max > 0.0) {
        auto normRed = static_cast<float>(red / max);
        auto normGreen = static_cast<float>(green / max);
        auto normBlue = static_cast<float>(blue / max);
        // The band mix is never white: pale pixels keep the hue of the mix,
        // gray ones take the hue of the lows
        waveformAvoidWhite(&normRed,
                &normGreen,
                &normBlue,
                static_cast<float>(m_paintColorLow.redF()),
                static_cast<float>(m_paintColorLow.greenF()),
                static_cast<float>(m_paintColorLow.blueF()));
        QColor color;
        color.setRgbF(normRed, normGreen, normBlue);
        return color;
    }
    return QColor();
}

} // namespace qml
} // namespace mixxx

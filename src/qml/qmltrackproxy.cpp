#include "qml/qmltrackproxy.h"

#include <QBuffer>
#include <algorithm>
#include <vector>

#include "mixer/basetrackplayer.h"
#include "moc_qmltrackproxy.cpp"
#include "qml/asyncimageprovider.h"
#include "qml/qmlconfigproxy.h"
#include "track/gridconfidence.h"
#include "track/beats.h"
#include "track/track.h"
#include "util/parented_ptr.h"
#include "waveform/waveform.h"

#define PROPERTY_IMPL_GETTER(TYPE, NAME, GETTER) \
    TYPE QmlTrackProxy::GETTER() const {         \
        const TrackPointer pTrack = m_pTrack;    \
        if (pTrack == nullptr) {                 \
            return TYPE();                       \
        }                                        \
        return pTrack->GETTER();                 \
    }

#define PROPERTY_IMPL(TYPE, NAME, GETTER, SETTER)   \
    PROPERTY_IMPL_GETTER(TYPE, NAME, GETTER)        \
    void QmlTrackProxy::SETTER(const TYPE& value) { \
        const TrackPointer pTrack = m_pTrack;       \
        if (pTrack != nullptr) {                    \
            pTrack->SETTER(value);                  \
        }                                           \
    }

namespace mixxx {
namespace qml {

QmlTrackProxy::QmlTrackProxy(TrackPointer track, QObject* parent)
        : QObject(parent),
          m_pTrack(track),
          m_pBeatsModel(make_parented<QmlBeatsModel>(this)),
          m_pHotcuesModel(make_parented<QmlCuesModel>(this))
{
    if (m_pTrack == nullptr) {
        return;
    }
    connect(m_pTrack.get(),
            &Track::artistChanged,
            this,
            &QmlTrackProxy::artistChanged);
    connect(m_pTrack.get(),
            &Track::titleChanged,
            this,
            &QmlTrackProxy::titleChanged);
    connect(m_pTrack.get(),
            &Track::albumChanged,
            this,
            &QmlTrackProxy::albumChanged);
    connect(m_pTrack.get(),
            &Track::albumArtistChanged,
            this,
            &QmlTrackProxy::albumArtistChanged);
    connect(m_pTrack.get(),
            &Track::genreChanged,
            this,
            &QmlTrackProxy::genreChanged);
    connect(m_pTrack.get(),
            &Track::composerChanged,
            this,
            &QmlTrackProxy::composerChanged);
    connect(m_pTrack.get(),
            &Track::groupingChanged,
            this,
            &QmlTrackProxy::groupingChanged);
    connect(m_pTrack.get(),
            &Track::yearChanged,
            this,
            &QmlTrackProxy::yearChanged);
    connect(m_pTrack.get(),
            &Track::trackNumberChanged,
            this,
            &QmlTrackProxy::trackNumberChanged);
    connect(m_pTrack.get(),
            &Track::trackTotalChanged,
            this,
            &QmlTrackProxy::trackTotalChanged);
    connect(m_pTrack.get(),
            &Track::commentChanged,
            this,
            &QmlTrackProxy::commentChanged);
    connect(m_pTrack.get(),
            &Track::keyChanged,
            this,
            &QmlTrackProxy::keyTextChanged);
    connect(m_pTrack.get(),
            &Track::colorUpdated,
            this,
            &QmlTrackProxy::colorChanged);
    connect(m_pTrack.get(),
            &Track::beatsUpdated,
            this,
            &QmlTrackProxy::slotBeatsChanged);
    connect(m_pTrack.get(),
            &Track::cuesUpdated,
            this,
            &QmlTrackProxy::slotHotcuesChanged);
    connect(m_pTrack.get(),
            &Track::durationChanged,
            this,
            &QmlTrackProxy::durationChanged);
    slotBeatsChanged();
    slotHotcuesChanged();
}

void QmlTrackProxy::slotBeatsChanged() {
    VERIFY_OR_DEBUG_ASSERT(m_pBeatsModel) {
        return;
    }

    const TrackPointer pTrack = m_pTrack;
    if (pTrack) {
        const auto trackEndPosition = mixxx::audio::FramePos{
                pTrack->getDuration() * pTrack->getSampleRate()};
        const auto pBeats = pTrack->getBeats();
        m_pBeatsModel->setBeats(pBeats, trackEndPosition);
        updateTempoRange(pBeats, trackEndPosition, pTrack->getSampleRate());
    } else {
        m_pBeatsModel->setBeats(nullptr, audio::kStartFramePos);
        updateTempoRange(nullptr, audio::kStartFramePos, audio::SampleRate());
    }
}

void QmlTrackProxy::updateTempoRange(const mixxx::BeatsPointer& pBeats,
        mixxx::audio::FramePos trackEndPosition,
        mixxx::audio::SampleRate sampleRate) {
    double bpmMin = 0;
    double bpmMax = 0;
    if (pBeats && sampleRate.isValid() && trackEndPosition.isValid()) {
        std::vector<double> positions;
        for (auto it = pBeats->iteratorFrom(audio::kStartFramePos);
                it != pBeats->cend() && *it <= trackEndPosition;
                ++it) {
            positions.push_back(it->value());
        }
        // Tempo of 8 beat windows, so single unsteady beats don't count
        constexpr std::size_t kWindowBeats = 8;
        std::vector<double> tempos;
        for (std::size_t i = 0; i + kWindowBeats < positions.size(); i += kWindowBeats / 2) {
            const double frames = positions[i + kWindowBeats] - positions[i];
            if (frames > 0) {
                tempos.push_back(60.0 * sampleRate.value() * kWindowBeats / frames);
            }
        }
        if (!tempos.empty()) {
            // Without the 5 % most extreme windows (unsteady intros, outros)
            std::sort(tempos.begin(), tempos.end());
            const std::size_t trim = tempos.size() / 20;
            bpmMin = tempos[trim];
            bpmMax = tempos[tempos.size() - 1 - trim];
        }
    }
    if (bpmMin != m_bpmMin || bpmMax != m_bpmMax) {
        m_bpmMin = bpmMin;
        m_bpmMax = bpmMax;
        emit tempoRangeChanged();
    }
}


void QmlTrackProxy::slotHotcuesChanged() {
    VERIFY_OR_DEBUG_ASSERT(m_pHotcuesModel) {
        return;
    }

    QList<CuePointer> hotcues;

    if (m_pTrack) {
        const auto& cuePoints = m_pTrack->getCuePoints();
        for (const auto& cuePoint : cuePoints) {
            if (cuePoint->getHotCue() == Cue::kNoHotCue) {
                continue;
            }
            hotcues.append(cuePoint);
        }
    }
    m_pHotcuesModel->setCues(hotcues);
    emit cuesChanged();
}

PROPERTY_IMPL(QString, artist, getArtist, setArtist)
PROPERTY_IMPL(QString, title, getTitle, setTitle)
PROPERTY_IMPL(QString, album, getAlbum, setAlbum)
PROPERTY_IMPL(QString, albumArtist, getAlbumArtist, setAlbumArtist)
PROPERTY_IMPL_GETTER(QString, genre, getGenre)
PROPERTY_IMPL(QString, composer, getComposer, setComposer)
PROPERTY_IMPL(QString, grouping, getGrouping, setGrouping)
PROPERTY_IMPL(QString, year, getYear, setYear)
PROPERTY_IMPL(QString, trackNumber, getTrackNumber, setTrackNumber)
PROPERTY_IMPL(QString, trackTotal, getTrackTotal, setTrackTotal)
PROPERTY_IMPL(QString, comment, getComment, setComment)
PROPERTY_IMPL(QString, keyText, getKeyText, setKeyText)

QColor QmlTrackProxy::getColor() const {
    if (m_pTrack == nullptr) {
        return QColor();
    }
    return RgbColor::toQColor(m_pTrack->getColor());
}

double QmlTrackProxy::getDuration() const {
    if (m_pTrack == nullptr) {
        return -1;
    }
    return m_pTrack->getDuration();
}

int QmlTrackProxy::getSampleRate() const {
    if (m_pTrack == nullptr) {
        return 0;
    }
    return m_pTrack->getSampleRate();
}

void QmlTrackProxy::setColor(const QColor& value) {
    if (m_pTrack) {
        std::optional<RgbColor> color = RgbColor::fromQColor(value);
        m_pTrack->setColor(color);
    }
}

int QmlTrackProxy::getStars() const {
    if (m_pTrack == nullptr) {
        return -1;
    }
    return m_pTrack->getRating();
}

void QmlTrackProxy::setStars(int value) {
    if (m_pTrack && value <= mixxx::TrackRecord::kMaxRating &&
            value >= mixxx::TrackRecord::kMinRating) {
        m_pTrack->setRating(value);
    }
}

QUrl QmlTrackProxy::getCoverArtUrl() const {
    if (m_pTrack == nullptr) {
        return QUrl();
    }

    const CoverInfo coverInfo = m_pTrack->getCoverInfoWithLocation();
    return AsyncImageProvider::trackLocationToCoverArtUrl(coverInfo.trackLocation);
}

QUrl QmlTrackProxy::getTrackLocationUrl() const {
    if (m_pTrack == nullptr) {
        return QUrl();
    }

    return QUrl::fromLocalFile(m_pTrack->getLocation());
}

QString QmlTrackProxy::gridConfidence() const {
    const TrackPointer pTrack = m_pTrack;
    if (!pTrack || !pTrack->getId().isValid()) {
        return {};
    }
    return mixxx::gridconfidence::read(QmlConfigProxy::get(),
            mixxx::gridconfidence::kGrid,
            pTrack->getId().toString());
}

double QmlTrackProxy::bassPresence(double position) const {
    const TrackPointer pTrack = m_pTrack;
    if (!pTrack) {
        return -1.0;
    }
    const ConstWaveformPointer pWaveform = pTrack->getWaveform();
    const double duration = pTrack->getDuration();
    if (!pWaveform || duration <= 0.0) {
        return -1.0;
    }
    const int size = pWaveform->getDataSize();
    // Not analyzed yet (or still being analyzed)
    if (size < 4 || pWaveform->getCompletion() < size - 4) {
        return -1.0;
    }
    if (m_pBassWaveform != pWaveform.get()) {
        // The low of the loud parts: the 90th percentile of the low band of
        // the whole track (sampled, it is the same for all purposes)
        std::vector<unsigned char> lows;
        const int step = std::max(2, (size / 4000) & ~1);
        lows.reserve(size / step + 1);
        for (int i = 0; i + 1 < size; i += step) {
            lows.push_back(std::max(pWaveform->getLow(i), pWaveform->getLow(i + 1)));
        }
        if (lows.empty()) {
            return -1.0;
        }
        const auto p90 = lows.begin() + static_cast<long>(lows.size() * 9 / 10);
        std::nth_element(lows.begin(), p90, lows.end());
        m_bassReference = std::max(8.0, static_cast<double>(*p90));
        m_pBassWaveform = pWaveform.get();
    }
    if (!(position >= 0.0) || position > 1.0) {
        return 0.0;
    }
    // Half a second around the point: at least one kick at any dance tempo
    const double perSecond = size / duration;
    const int half = std::max(2, static_cast<int>(perSecond * 0.25));
    const int center = static_cast<int>(position * size);
    const int from = std::max(0, center - half) & ~1;
    const int to = std::min(size - 1, center + half);
    unsigned char peak = 0;
    for (int i = from; i <= to; ++i) {
        peak = std::max(peak, pWaveform->getLow(i));
    }
    return std::min(2.0, peak / m_bassReference);
}

} // namespace qml
} // namespace mixxx

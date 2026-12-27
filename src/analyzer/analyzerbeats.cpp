#include "analyzer/analyzerbeats.h"

#include <QHash>
#include <algorithm>
#include <cmath>
#include <limits>
#include <QString>
#include <QVector>
#include <QTextStream>
#include <QtDebug>

#include "analyzer/analyzertrack.h"
#include "analyzer/constants.h"
#include "analyzer/plugins/analyzerqueenmarybeats.h"
#include "analyzer/plugins/analyzersoundtouchbeats.h"
#include "library/rekordbox/rekordboxconstants.h"
#include "sources/soundsourceproxy.h"
#include "track/beatfactory.h"
#include "track/beatutils.h"
#include "track/track.h"
#include "track/gridalign.h"
#include "track/gridattack.h"
#include "track/gridconfidence.h"
#include "util/math.h"

namespace {

// The start of the kicks is measured on the low band of the audio, up to
// 250 Hz so the attack of a kick (which starts higher and falls to its
// fundamental) is in. Low passed forward while the track is analyzed and
// backward afterwards, the band has no phase lag: its envelope rises where
// the kick starts. Tested on kicks of 45 to 80 Hz with attacks of 0.5 to
// 5 ms, the start at 15 % of the rise is within 1.5 ms of the real start.
constexpr double kKickCutoffHz = 250.0;
constexpr double kKickOnsetLevel = 0.15;
// The click of the kicks and the rest of the drums are above this
constexpr double kAttackCutoffHz = 400.0;
// Butterworth of 4th order: two sections with these Q
constexpr std::array<double, 2> kButterworthQ{0.54119610, 1.30656296};
// Rate of the stored band (one value every hop of frames)
constexpr double kKickBandRate = 2756.25;
// At most this many stored values (a long mix gets a longer hop)
constexpr SINT kMaxKickBandValues = 6000000;
// The grid is moved to another place in the beat (the detector locked onto
// the off beat) when the attack of the low band there is this much stronger
// than next to the lines
constexpr double kKickPhaseDominance = 1.5;
// Tag of the grids put on the kicks this way (in the sub version). onset3:
// the tempo and phase fitted along the kicks of the whole track. onset4: also
// the tracks whose kicks are spread (a slightly wrong tempo). onset5: beat maps
// follow every tempo change, and a grid that a straight line does not fit too;
// the lines are on the whole attack of the drums, not on the bass of the kicks
const QString kGridAlignKey = QStringLiteral("grid_align");
const QString kGridAlignValue = QStringLiteral("onset5");

} // namespace

void AnalyzerBeats::Biquad::setLowPass(double cutoff, double q, double sampleRate) {
    // Audio EQ Cookbook (R. Bristow-Johnson) low pass
    const double w0 = 2.0 * M_PI * cutoff / sampleRate;
    const double alpha = std::sin(w0) / (2.0 * q);
    const double cosW0 = std::cos(w0);
    const double a0 = 1.0 + alpha;
    b0 = (1.0 - cosW0) / 2.0 / a0;
    b1 = (1.0 - cosW0) / a0;
    b2 = b0;
    a1 = -2.0 * cosW0 / a0;
    a2 = (1.0 - alpha) / a0;
    z1 = 0.0;
    z2 = 0.0;
}

void AnalyzerBeats::Biquad::setHighPass(double cutoff, double sampleRate) {
    const double w0 = 2.0 * M_PI * cutoff / sampleRate;
    const double alpha = std::sin(w0) / std::sqrt(2.0);
    const double cosW0 = std::cos(w0);
    const double a0 = 1.0 + alpha;
    b0 = (1.0 + cosW0) / 2.0 / a0;
    b1 = -(1.0 + cosW0) / a0;
    b2 = b0;
    a1 = -2.0 * cosW0 / a0;
    a2 = (1.0 - alpha) / a0;
    z1 = 0.0;
    z2 = 0.0;
}

// static
QList<mixxx::AnalyzerPluginInfo> AnalyzerBeats::availablePlugins() {
    QList<mixxx::AnalyzerPluginInfo> plugins;
    // First one below is the default
    plugins.append(mixxx::AnalyzerQueenMaryBeats::pluginInfo());
    plugins.append(mixxx::AnalyzerSoundTouchBeats::pluginInfo());
    return plugins;
}

// static
mixxx::AnalyzerPluginInfo AnalyzerBeats::defaultPlugin() {
    const auto plugins = availablePlugins();
    DEBUG_ASSERT(!plugins.isEmpty());
    return plugins.at(0);
}

AnalyzerBeats::AnalyzerBeats(UserSettingsPointer pConfig, bool enforceBpmDetection)
        : m_pConfig(pConfig),
          m_bpmSettings(pConfig),
          m_enforceBpmDetection(enforceBpmDetection),
          m_bPreferencesReanalyzeOldBpm(false),
          m_bPreferencesReanalyzeImported(false),
          m_bPreferencesFixedTempo(true),
          m_bPreferencesFastAnalysis(false),
          m_maxFramesToProcess(0),
          m_currentFrame(0) {
}

bool AnalyzerBeats::initialize(const AnalyzerTrack& track,
        mixxx::audio::SampleRate sampleRate,
        mixxx::audio::ChannelCount channelCount,
        SINT frameLength) {
    m_confidenceOnly = false;
    if (frameLength <= 0) {
        return false;
    }

    bool bPreferencesBeatDetectionEnabled =
            m_enforceBpmDetection || m_bpmSettings.getBpmDetectionEnabled();
    if (!bPreferencesBeatDetectionEnabled) {
        qDebug() << "Beat calculation is deactivated";
        return false;
    }

    bool bpmLock = track.getTrack()->isBpmLocked();
    if (bpmLock) {
        qDebug() << "Track is BpmLocked: Beat calculation will not start";
        return false;
    }

    // The flexible beat grid is on for every track, whatever the
    // preferences say: the analysis itself makes a steady grid for a steady
    // tempo and a beat map that follows the music when the tempo changes.
    // Only a track set to a fixed grid in the track menu (Set Beatgrid, like
    // Serato) gets one BPM. Fast analysis (only the first minute) cannot
    // follow the tempo of the whole track, so it is always off too.
    const QString trackId = track.getTrack()->getId().isValid()
            ? track.getTrack()->getId().toString()
            : QString();
    if (track.getOptions().useFixedTempo) {
        m_bPreferencesFixedTempo = *track.getOptions().useFixedTempo;
    } else {
        m_bPreferencesFixedTempo = m_bpmSettings.isTrackGridFixed(trackId);
    }
    m_bPreferencesReanalyzeOldBpm = m_bpmSettings.getReanalyzeWhenSettingsChange();
    m_bPreferencesReanalyzeImported = m_bpmSettings.getReanalyzeImported();
    m_bPreferencesFastAnalysis = false;

    const auto plugins = availablePlugins();
    if (!plugins.isEmpty()) {
        m_pluginId = defaultPlugin().id();
        QString pluginId = m_bpmSettings.getBeatPluginId();
        for (const auto& info : plugins) {
            if (info.id() == pluginId) {
                m_pluginId = pluginId; // configured Plug-In available
                break;
            }
        }
    }

    qDebug() << "AnalyzerBeats preference settings:"
             << "\nPlugin:" << m_pluginId
             << "\nFixed tempo assumption:" << m_bPreferencesFixedTempo
             << "\nRe-analyze when settings change:" << m_bPreferencesReanalyzeOldBpm
             << "\nRe-analyze imported from other software:" << m_bPreferencesReanalyzeImported
             << "\nFast analysis:" << m_bPreferencesFastAnalysis;

    // The BPM of the file tags (what the music was released or tagged with)
    m_originalBpm = mixxx::Bpm();
    {
        mixxx::TrackMetadata metadata;
        const auto [result, sourceSynchronizedAt] =
                SoundSourceProxy(track.getTrack())
                        .importTrackMetadataAndCoverImage(&metadata, nullptr, false);
        Q_UNUSED(sourceSynchronizedAt);
        if (result == mixxx::MetadataSource::ImportResult::Succeeded) {
            m_originalBpm = metadata.getTrackInfo().getBpm();
        }
    }

    m_sampleRate = sampleRate;
    m_channelCount = channelCount;
    // In fast analysis mode, skip processing after
    // kFastAnalysisSecondsToAnalyze seconds are analyzed.
    if (m_bPreferencesFastAnalysis) {
        m_maxFramesToProcess =
                mixxx::kFastAnalysisSecondsToAnalyze * m_sampleRate;
    } else {
        m_maxFramesToProcess = frameLength;
    }
    m_currentFrame = 0;

    // The kick band for the start of the kicks
    m_onsetHop = std::max<SINT>(1, std::lround(m_sampleRate.toDouble() / kKickBandRate));
    m_onsetHop = std::max<SINT>(m_onsetHop, m_maxFramesToProcess / kMaxKickBandValues + 1);
    m_onsetFrame = 0;
    for (std::size_t i = 0; i < m_kickFilter.size(); ++i) {
        m_kickFilter[i].setLowPass(kKickCutoffHz, kButterworthQ[i], m_sampleRate.toDouble());
    }
    m_kickBand.clear();
    m_kickBand.reserve(static_cast<std::size_t>(m_maxFramesToProcess / m_onsetHop + 1));
    m_attackFilter.setHighPass(kAttackCutoffHz, m_sampleRate.toDouble());
    m_attackEnergy = 0.0;
    m_attackBand.clear();
    m_attackBand.reserve(static_cast<std::size_t>(m_maxFramesToProcess / m_onsetHop + 1));

    // if we can load a stored track don't reanalyze it
    bool bShouldAnalyze = shouldAnalyze(track.getTrack());

    DEBUG_ASSERT(!m_pPlugin);
    if (bShouldAnalyze) {
        if (m_pluginId == mixxx::AnalyzerQueenMaryBeats::pluginInfo().id()) {
            m_pPlugin = std::make_unique<mixxx::AnalyzerQueenMaryBeats>();
        } else if (m_pluginId == mixxx::AnalyzerSoundTouchBeats::pluginInfo().id()) {
            m_pPlugin = std::make_unique<mixxx::AnalyzerSoundTouchBeats>();
        } else {
            // This must not happen, because we have already verified above
            // that the PlugInId is valid
            DEBUG_ASSERT(false);
        }

        if (m_pPlugin) {
            if (m_pPlugin->initialize(m_sampleRate)) {
                qDebug() << "Beat calculation started with plugin" << m_pluginId;
            } else {
                qDebug() << "Beat calculation will not start.";
                m_pPlugin.reset();
                bShouldAnalyze = false;
            }
        } else {
            bShouldAnalyze = false;
        }
    }
    // A grid that stays (already on the kicks, adjusted by hand, imported)
    // and has no measure of how sure it is yet: the audio is read once to
    // measure it, the grid is not touched
    if (!bShouldAnalyze && track.getTrack()->getBeats() && trackId.size() > 0 &&
            !mixxx::gridconfidence::exists(m_pConfig, mixxx::gridconfidence::kGrid, trackId)) {
        m_confidenceOnly = true;
        return true;
    }
    return bShouldAnalyze;
}

bool AnalyzerBeats::shouldAnalyze(TrackPointer pTrack) const {
    bool bpmLock = pTrack->isBpmLocked();
    if (bpmLock) {
        qDebug() << "Track is BpmLocked: Beat calculation will not start";
        return false;
    }

    QString pluginID = m_bpmSettings.getBeatPluginId();
    if (pluginID.isEmpty()) {
        pluginID = defaultPlugin().id();
    }

    // If the track already has a Beats object then we need to decide whether to
    // analyze this track or not.
    const mixxx::BeatsPointer pBeats = pTrack->getBeats();
    if (!pBeats) {
        return true;
    }
    if (!pBeats->getBpmInRange(mixxx::audio::kStartFramePos,
                       mixxx::audio::FramePos{
                               pTrack->getDuration() * pBeats->getSampleRate()})
                    .isValid()) {
        // Tracks with an invalid bpm <= 0 should be re-analyzed,
        // independent of the preference settings. We expect that
        // all tracks have a bpm > 0 when analyzed. Users that want
        // to keep their zero bpm tracks could lock them to prevent
        // this re-analysis (see the check above).
        qDebug() << "Re-analyzing track with invalid BPM despite preference settings.";
        return true;
    }

    QString subVersion = pBeats->getSubVersion();
    if (subVersion == mixxx::rekordboxconstants::beatsSubversion) {
        return m_bPreferencesReanalyzeImported;
    }

    if (subVersion.isEmpty() && pBeats->firstBeat() <= mixxx::audio::kStartFramePos &&
            m_pluginId != mixxx::AnalyzerSoundTouchBeats::pluginInfo().id()) {
        // This happens if the beat grid was created from the metadata BPM value.
        qDebug() << "First beat is 0 for grid so analyzing track to find first beat.";
        return true;
    }

    // A grid adjusted by hand is kept: only an explicit reanalysis (which
    // clears the beats first) replaces it
    if (subVersion.split(QChar('|')).contains(QStringLiteral("edited=1"))) {
        qDebug() << "Beat calculation skipped: the beat grid was adjusted by hand";
        return false;
    }

    // A grid of this analysis from before the grid was put on the start of
    // the kicks measured on the audio is done again (only the analysis
    // grids: imported grids and grids set by hand are kept)
    if (subVersion.contains(QStringLiteral("vamp_plugin_id=")) &&
            !subVersion.contains(kGridAlignKey + QChar('=') + kGridAlignValue)) {
        qInfo() << "Beat calculation: grid analyzed again to sit on the start of the kicks";
        return true;
    }

    QString version = pBeats->getVersion();
    QHash<QString, QString> extraVersionInfo = getExtraVersionInfo(
            pluginID,
            m_bPreferencesFastAnalysis);
    QString newVersion = BeatFactory::getPreferredVersion(
            m_bPreferencesFixedTempo);
    QString newSubVersion = BeatFactory::getPreferredSubVersion(
            extraVersionInfo);

    if (version == newVersion && subVersion == newSubVersion) {
        // If the version and settings have not changed then if the world is
        // sane, re-analyzing will do nothing.
        return false;
    }
    // A grid of the other kind (an older fixed grid, or the track was set to
    // the other kind in the track menu) is analyzed again
    if (version != newVersion) {
        qDebug() << "Beat calculation: grid replaced by the"
                 << (m_bPreferencesFixedTempo ? "fixed" : "flexible") << "beat grid";
        return true;
    }
    // Beat grid exists but version and settings differ
    if (!m_bPreferencesReanalyzeOldBpm) {
        qDebug() << "Beat calculation skips analyzing because the track has"
                << "a BPM computed by a previous Mixxx version and user"
                << "preferences indicate we should not change it.";
        return false;
    }

    return true;
}

bool AnalyzerBeats::processSamples(const CSAMPLE* pIn, SINT count) {
    VERIFY_OR_DEBUG_ASSERT(m_pPlugin || m_confidenceOnly) {
        return false;
    }

    SINT numFrames = count / m_channelCount;
    const CSAMPLE* pBeatInput = pIn;
    CSAMPLE* pDrumChannel = nullptr;

    // Only mono / stereo sources
    if (m_channelCount > mixxx::audio::ChannelCount::stereo()) {
        DEBUG_ASSERT(!"Unsupported channel count");
        return false;
    }

    m_currentFrame += numFrames;
    if (m_currentFrame > m_maxFramesToProcess) {
        return true; // silently ignore all remaining samples
    }

    // Kick band (mono, low passed), one value at the start of every hop
    const int channels = m_channelCount.value();
    for (SINT frame = 0; frame < numFrames; ++frame) {
        double mono = pIn[frame * channels];
        if (channels > 1) {
            mono = 0.5 * (mono + pIn[frame * channels + 1]);
        }
        double low = mono;
        for (auto& section : m_kickFilter) {
            low = section.process(low);
        }
        if (m_onsetFrame % m_onsetHop == 0) {
            m_kickBand.push_back(static_cast<float>(low));
        }
        // Loudness of everything above the bass: the click of the kicks
        const double high = m_attackFilter.process(mono);
        m_attackEnergy += high * high;
        if (m_onsetFrame % m_onsetHop == m_onsetHop - 1) {
            m_attackBand.push_back(static_cast<float>(std::sqrt(m_attackEnergy / m_onsetHop)));
            m_attackEnergy = 0.0;
        }
        ++m_onsetFrame;
    }

    if (!m_pPlugin) {
        // Only the kick band is needed to measure the grid
        return true;
    }
    bool ret = m_pPlugin->processSamples(pBeatInput, count);
    if (pDrumChannel) {
        SampleUtil::free(pDrumChannel);
    }
    return ret;
}

void AnalyzerBeats::cleanup() {
    m_pPlugin.reset();
    m_confidenceOnly = false;
    m_kickBand.clear();
    m_kickBand.shrink_to_fit();
    m_attackBand.clear();
    m_attackBand.shrink_to_fit();
}

std::vector<double> AnalyzerBeats::kickEnvelope() const {
    const double rate = m_sampleRate.toDouble() / m_onsetHop;
    const auto values = static_cast<int>(m_kickBand.size());
    // Backward pass with the same filter at the rate of the band: the phase
    // of the forward pass is undone (the band has no lag)
    std::vector<double> band(m_kickBand.begin(), m_kickBand.end());
    for (std::size_t i = 0; i < kButterworthQ.size(); ++i) {
        Biquad section;
        section.setLowPass(kKickCutoffHz, kButterworthQ[i], rate);
        for (int n = values - 1; n >= 0; --n) {
            band[n] = section.process(band[n]);
        }
    }
    // Envelope: the band and its derivative (a quarter of a cycle later at
    // 60 Hz) together, so it does not drop to zero in every cycle
    const double omega = 2.0 * M_PI * 60.0;
    std::vector<double> envelope(values, 0.0);
    for (int n = 1; n + 1 < values; ++n) {
        const double slope = (band[n + 1] - band[n - 1]) * rate / 2.0 / omega;
        envelope[n] = std::sqrt(band[n] * band[n] + slope * slope);
    }
    return envelope;
}

mixxx::BeatsPointer AnalyzerBeats::alignToKickOnsets(const mixxx::BeatsPointer& pBeats) const {
    const double sampleRate = m_sampleRate.toDouble();
    const auto values = static_cast<int>(m_kickBand.size());
    if (!pBeats || sampleRate <= 0 || values < 64) {
        return pBeats;
    }
    const double rate = sampleRate / m_onsetHop;
    const std::vector<double> envelope = kickEnvelope();

    // The beat lines between 10 % and 90 % of the track (intros and outros
    // often have no kick)
    const double trackFrames = static_cast<double>(values) * m_onsetHop;
    const auto first = mixxx::audio::FramePos(trackFrames * 0.1);
    const auto last = mixxx::audio::FramePos(trackFrames * 0.9);
    std::vector<double> beats;
    for (auto it = pBeats->iteratorFrom(first); it != pBeats->cend() && *it <= last; ++it) {
        beats.push_back(it->value());
    }
    if (beats.size() < 32) {
        qInfo().noquote() << QStringLiteral("Grade: poucas batidas para medir os bumbos (%1)")
                                     .arg(beats.size());
        return pBeats;
    }
    const double beatFrames = (beats.back() - beats.front()) / (beats.size() - 1);

    // Where in the beat the kicks are: the low band of all the beats folded
    // onto one beat, and the place where it rises the most (the attack of
    // the kicks). The beat detector sometimes locks onto the off beat (the
    // hi-hat between the kicks): then the steepest rise is half a beat away
    // from the lines and the whole grid moves there first.
    constexpr int kPhaseBins = 200;
    std::vector<double> folded(kPhaseBins, 0.0);
    for (std::size_t i = 0; i + 1 < beats.size(); ++i) {
        const double length = beats[i + 1] - beats[i];
        for (int bin = 0; bin < kPhaseBins; ++bin) {
            const auto at = static_cast<int>(
                    (beats[i] + length * bin / kPhaseBins) / m_onsetHop);
            if (at >= 0 && at < values) {
                folded[bin] += envelope[at];
            }
        }
    }
    constexpr int kRiseBins = kPhaseBins / 40;
    std::vector<double> rise(kPhaseBins, 0.0);
    for (int bin = 0; bin < kPhaseBins; ++bin) {
        rise[bin] = folded[(bin + kRiseBins) % kPhaseBins] -
                folded[(bin - kRiseBins + kPhaseBins) % kPhaseBins];
    }
    int steepest = 0;
    double riseNearLine = 0.0;
    for (int bin = 0; bin < kPhaseBins; ++bin) {
        if (rise[bin] > rise[steepest]) {
            steepest = bin;
        }
        if (bin < kPhaseBins / 8 || bin >= kPhaseBins - kPhaseBins / 8) {
            riseNearLine = std::max(riseNearLine, rise[bin]);
        }
    }
    double phase = static_cast<double>(steepest) / kPhaseBins;
    if (phase >= 0.5) {
        phase -= 1.0;
    }
    double coarseShift = 0.0;
    if (std::abs(phase) > 0.125 && rise[steepest] >= kKickPhaseDominance * riseNearLine) {
        coarseShift = phase * beatFrames;
        for (double& beat : beats) {
            beat += coarseShift;
        }
        qInfo().noquote() << QStringLiteral(
                "Grade fora dos bumbos (%1 de batida, ataque %2x mais forte): movida para eles")
                                     .arg(QString::number(phase, 'f', 2),
                                             QString::number(rise[steepest] /
                                                             std::max(riseNearLine, 1e-12),
                                                     'f',
                                                     1));
    }

    // Only the move onto the kicks, when the start of the kicks cannot be
    // measured beat by beat
    const auto coarseOnly = [&pBeats, coarseShift]() {
        if (coarseShift == 0.0) {
            return pBeats;
        }
        const auto moved = pBeats->tryTranslate(coarseShift);
        return moved ? *moved : pBeats;
    };

    // At every beat line: the kick next to it (up to 60 ms away, less on very
    // fast tracks) and where it starts, 15 % of the way up from the level
    // before it to its peak
    const int reach = static_cast<int>(std::min(0.06 * sampleRate, 0.3 * beatFrames) / m_onsetHop);
    const int back = static_cast<int>(0.04 * rate);
    struct Kick {
        double peak;
        double offset; // frames from the beat line to the start of the kick
    };
    // The kick next to a beat line: its peak (0 when there is no attack
    // there: a break, a held bass) and the frame where it starts
    const auto measureKick = [&](double line, double* pStart) {
        const int center = static_cast<int>(std::lround(line / m_onsetHop));
        const int from = center - reach;
        const int to = center + reach;
        if (from - back < 1 || to + 1 >= values) {
            return 0.0;
        }
        int peakAt = from;
        for (int n = from; n <= to; ++n) {
            if (envelope[n] > envelope[peakAt]) {
                peakAt = n;
            }
        }
        const double peak = envelope[peakAt];
        double floorLevel = peak;
        for (int n = peakAt - back; n <= peakAt; ++n) {
            floorLevel = std::min(floorLevel, envelope[n]);
        }
        if (peak < 3.0 * floorLevel || peak <= 0.0) {
            return 0.0;
        }
        const double threshold = floorLevel + kKickOnsetLevel * (peak - floorLevel);
        int n = peakAt;
        while (n > peakAt - back && envelope[n - 1] > threshold) {
            --n;
        }
        // Between two values: where the envelope crosses the threshold
        const double step = envelope[n] - envelope[n - 1];
        const double crossing = step > 0.0
                ? n - 1 + (threshold - envelope[n - 1]) / step
                : static_cast<double>(n);
        *pStart = crossing * m_onsetHop;
        return peak;
    };
    std::vector<Kick> kicks;
    kicks.reserve(beats.size());
    for (const double beat : beats) {
        double start = 0.0;
        const double peak = measureKick(beat, &start);
        if (peak > 0.0) {
            kicks.push_back(Kick{peak, start - beat});
        }
    }
    if (kicks.size() < 32) {
        qInfo().noquote() << QStringLiteral("Grade: sem bumbos para medir (%1 de %2 batidas)")
                                     .arg(QString::number(kicks.size()),
                                             QString::number(beats.size()));
        return coarseOnly();
    }
    // Only the real kicks: the quiet attacks of breaks and fills are left out
    std::vector<double> peaks;
    peaks.reserve(kicks.size());
    for (const auto& kick : kicks) {
        peaks.push_back(kick.peak);
    }
    std::nth_element(peaks.begin(), peaks.begin() + peaks.size() * 3 / 4, peaks.end());
    const double strong = 0.3 * peaks[peaks.size() * 3 / 4];
    std::vector<double> offsets;
    for (const auto& kick : kicks) {
        if (kick.peak >= strong) {
            offsets.push_back(kick.offset);
        }
    }
    const auto medianOf = [](std::vector<double> list) {
        std::nth_element(list.begin(), list.begin() + list.size() / 2, list.end());
        return list[list.size() / 2];
    };
    if (offsets.size() < 32 || offsets.size() < beats.size() / 5) {
        qInfo().noquote() << QStringLiteral("Grade: poucos bumbos marcados (%1 de %2 batidas)")
                                     .arg(QString::number(offsets.size()),
                                             QString::number(beats.size()));
        return coarseOnly();
    }
    // The kicks of a track fall at the same place in every beat: the
    // median is where the grid belongs, the spread says how sure it is
    const double shift = medianOf(offsets);
    std::vector<double> deviations;
    deviations.reserve(offsets.size());
    for (const double offset : offsets) {
        deviations.push_back(std::abs(offset - shift));
    }
    const double spreadMs = medianOf(deviations) * 1000.0 / sampleRate;
    const double shiftMs = shift * 1000.0 / sampleRate;
    // A wide spread is no reason to keep the grid off the kicks: most of the
    // time it is a tempo a few hundredths of a BPM off (the kicks slide along
    // the lines over the track), which the fit along the whole track below
    // corrects. The median puts the grid on the kicks in any case.
    if (spreadMs > 4.0) {
        qInfo().noquote() << QStringLiteral(
                "Grade: bumbos espalhados (%1 ms de dispersao), cravada na mediana "
                "e ajustada ao longo da musica")
                                     .arg(QString::number(spreadMs, 'f', 1));
    }
    const auto aligned = pBeats->tryTranslate(coarseShift + shift);
    if (!aligned) {
        return pBeats;
    }
    qInfo().noquote() << QStringLiteral(
            "Grade cravada no inicio dos bumbos: %1 ms (%2 de %3 batidas, dispersao %4 ms)")
                                 .arg(QString::number(shiftMs, 'f', 1),
                                         QString::number(offsets.size()),
                                         QString::number(beats.size()),
                                         QString::number(spreadMs, 'f', 1));

    // The move above puts the grid on the kicks on average. A tempo a few
    // hundredths of a BPM off still drifts along the track (0.02 BPM is 50 ms
    // after 6 minutes at 124 BPM): the lines then sit early on the kicks at
    // the start and late at the end. So the start of the kick at every line
    // of the whole track is measured and the grid is fitted to them: one
    // straight line (tempo and phase) for a steady grid, a line through the
    // kicks around every beat for a beat map that follows the tempo.
    const mixxx::BeatsPointer pAligned = *aligned;
    std::vector<double> lines;
    for (auto it = pAligned->iteratorFrom(mixxx::audio::kStartFramePos);
            it != pAligned->cend() && it->value() <= trackFrames;
            ++it) {
        lines.push_back(it->value());
    }
    if (lines.size() < 64) {
        return pAligned;
    }
    // The beat tracker wanders where there are no drums (a talk, a pad): the
    // tempo of an intro came out at 162 BPM on a track of 119. When most of
    // the track holds one tempo, the beats before and after that part follow
    // it, unless the kicks there say that the tempo really is another one.
    {
        std::vector<double> gaps;
        for (std::size_t i = 0; i + 1 < lines.size(); ++i) {
            gaps.push_back(lines[i + 1] - lines[i]);
        }
        const double usual = medianOf(gaps);
        int runFrom = 0;
        int runTo = 0;
        int from = 0;
        for (int i = 0; i <= static_cast<int>(gaps.size()); ++i) {
            if (i == static_cast<int>(gaps.size()) || std::abs(gaps[i] / usual - 1.0) > 0.04) {
                if (i - from > runTo - runFrom) {
                    runFrom = from;
                    runTo = i;
                }
                from = i + 1;
            }
        }
        // Kicks on the lines (up to 15 ms away), of all the lines there
        const auto onKicks = [&](const std::vector<double>& some) {
            int hits = 0;
            for (const double line : some) {
                double start = 0.0;
                if (measureKick(line, &start) >= strong &&
                        std::abs(start - line) < 0.015 * sampleRate) {
                    ++hits;
                }
            }
            return hits / std::max(1.0, static_cast<double>(some.size()));
        };
        constexpr int kEdge = 32;
        if (runTo - runFrom >= std::max<int>(2 * kEdge, gaps.size() * 6 / 10) &&
                (runFrom > 0 || runTo < static_cast<int>(gaps.size()))) {
            const std::vector<double> middle(lines.begin() + runFrom, lines.begin() + runTo + 1);
            std::vector<double> head(lines.begin(), lines.begin() + runFrom);
            std::vector<double> tail(lines.begin() + runTo + 1, lines.end());
            if (!head.empty()) {
                const double step = (middle[kEdge] - middle[0]) / kEdge;
                std::vector<double> steadyHead;
                for (double line = middle.front() - step; line >= 0.0; line -= step) {
                    steadyHead.push_back(line);
                }
                std::reverse(steadyHead.begin(), steadyHead.end());
                if (onKicks(steadyHead) >= onKicks(head)) {
                    head = std::move(steadyHead);
                }
            }
            if (!tail.empty()) {
                const double step =
                        (middle.back() - middle[middle.size() - 1 - kEdge]) / kEdge;
                std::vector<double> steadyTail;
                for (double line = middle.back() + step; line <= trackFrames; line += step) {
                    steadyTail.push_back(line);
                }
                if (onKicks(steadyTail) >= onKicks(tail)) {
                    tail = std::move(steadyTail);
                }
            }
            lines = std::move(head);
            lines.insert(lines.end(), middle.begin(), middle.end());
            lines.insert(lines.end(), tail.begin(), tail.end());
        }
    }
    const int lineCount = static_cast<int>(lines.size());
    // Start of the kick at each line (NaN where there is no strong kick)
    std::vector<double> starts(lineCount, std::numeric_limits<double>::quiet_NaN());
    int measured = 0;
    for (int i = 0; i < lineCount; ++i) {
        double start = 0.0;
        if (measureKick(lines[i], &start) >= strong) {
            starts[i] = start;
            ++measured;
        }
    }
    if (measured < 32) {
        return pAligned;
    }
    std::vector<double> intervals;
    intervals.reserve(lineCount - 1);
    for (int i = 0; i + 1 < lineCount; ++i) {
        intervals.push_back(lines[i + 1] - lines[i]);
    }
    const double lineLength = medianOf(intervals);
    bool steady = true;
    for (const double interval : intervals) {
        if (std::abs(interval - lineLength) > std::max(2.0, 0.002 * lineLength)) {
            steady = false;
            break;
        }
    }
    const double maxMiss = 0.0015 * sampleRate; // 1.5 ms
    // Distance of the lines from the kicks
    const auto missOf = [&](const std::vector<double>& grid) {
        std::vector<double> misses;
        for (int i = 0; i < lineCount; ++i) {
            if (!std::isnan(starts[i])) {
                misses.push_back(std::abs(starts[i] - grid[i]));
            }
        }
        return medianOf(misses);
    };
    // Robust straight line through the kicks: least squares, then the kicks
    // far from the line (fills, ghost notes) are left out and the line is
    // fitted again. Only a small tempo correction (up to 0.3 %, 0.37 BPM at
    // 124): more than that is not a drift but another tempo, left to the
    // analysis (false: the grid is not touched).
    const auto fitLine = [&](std::vector<double>* pGrid) {
        std::vector<int> used;
        for (int i = 0; i < lineCount; ++i) {
            if (!std::isnan(starts[i])) {
                used.push_back(i);
            }
        }
        double phase = lines[0];
        double length = lineLength;
        for (int pass = 0; pass < 4 && used.size() >= 32; ++pass) {
            double meanK = 0.0;
            double meanP = 0.0;
            for (const int i : used) {
                meanK += i;
                meanP += starts[i];
            }
            meanK /= used.size();
            meanP /= used.size();
            double covariance = 0.0;
            double variance = 0.0;
            for (const int i : used) {
                covariance += (i - meanK) * (starts[i] - meanP);
                variance += (i - meanK) * (i - meanK);
            }
            if (variance <= 0.0) {
                break;
            }
            length = covariance / variance;
            phase = meanP - length * meanK;
            std::vector<double> residuals;
            for (int i = 0; i < lineCount; ++i) {
                if (!std::isnan(starts[i])) {
                    residuals.push_back(std::abs(starts[i] - (phase + length * i)));
                }
            }
            const double limit = std::max(maxMiss, 4.0 * 1.4826 * medianOf(residuals));
            used.clear();
            for (int i = 0; i < lineCount; ++i) {
                if (!std::isnan(starts[i]) &&
                        std::abs(starts[i] - (phase + length * i)) <= limit) {
                    used.push_back(i);
                }
            }
        }
        if (used.size() < 32 || std::abs(length / lineLength - 1.0) > 0.003) {
            return false;
        }
        for (int i = 0; i < lineCount; ++i) {
            (*pGrid)[i] = phase + length * i;
        }
        return true;
    };

    // Offset of the kicks from the line at beat i: a straight line through the
    // kicks of the `window` beats on each side (nearer kicks count more), so a
    // missing or odd kick is bridged by its neighbours. Without the kick of the
    // beat itself (skipSelf) it says how well the neighbours predict it.
    const auto localOffset = [&](const std::vector<double>& grid,
                                     int i,
                                     int window,
                                     bool skipSelf) {
        double sumW = 0.0;
        double sumK = 0.0;
        double sumP = 0.0;
        double sumKK = 0.0;
        double sumKP = 0.0;
        int count = 0;
        for (int j = std::max(0, i - window); j <= std::min(lineCount - 1, i + window); ++j) {
            if (std::isnan(starts[j]) || (skipSelf && j == i)) {
                continue;
            }
            // Offset from the line: the tempo of the map itself is followed
            const double p = starts[j] - grid[j];
            if (std::abs(p) > 0.045 * sampleRate) {
                continue;
            }
            const double d = static_cast<double>(std::abs(j - i)) / (window + 1);
            const double w = std::pow(1.0 - d * d * d, 3.0);
            const double k = j - i;
            sumW += w;
            sumK += w * k;
            sumP += w * p;
            sumKK += w * k * k;
            sumKP += w * k * p;
            ++count;
        }
        if (count < std::min(5, window + 1) || sumW <= 0.0) {
            return std::numeric_limits<double>::quiet_NaN();
        }
        const double meanK = sumK / sumW;
        const double meanP = sumP / sumW;
        const double varK = sumKK / sumW - meanK * meanK;
        const double slope = varK > 1e-9 ? (sumKP / sumW - meanK * meanP) / varK : 0.0;
        return meanP - slope * meanK;
    };
    const auto percentile80 = [](std::vector<double> list) {
        const auto at = list.begin() + list.size() * 4 / 5;
        std::nth_element(list.begin(), at, list.end());
        return *at;
    };
    // How many beats to look at is measured on the track itself: the window
    // whose neighbours predict each kick best. Kicks of a machine whose tempo
    // moves get a short one (the grid follows every change), kicks played by
    // hand a long one (the grid does not jump with every hit).
    const auto bestWindow = [&](const std::vector<double>& grid, double* pError) {
        int best = 8;
        *pError = std::numeric_limits<double>::max();
        for (const int window : {8, 5, 3, 2}) {
            std::vector<double> errors;
            for (int i = 0; i < lineCount; ++i) {
                if (std::isnan(starts[i]) || std::abs(starts[i] - grid[i]) > 0.045 * sampleRate) {
                    continue;
                }
                const double offset = localOffset(grid, i, window, true);
                if (!std::isnan(offset)) {
                    errors.push_back(std::abs(starts[i] - grid[i] - offset));
                }
            }
            if (errors.size() < 32) {
                continue;
            }
            const double error = percentile80(std::move(errors));
            if (error < 0.9 * *pError) {
                *pError = error;
                best = window;
            }
        }
        return best;
    };

    // The kicks around every beat bend the grid onto them
    const auto fitLocal = [&](std::vector<double>* pGrid) {
        for (int pass = 0; pass < 3; ++pass) {
            double error = 0.0;
            const int window = bestWindow(*pGrid, &error);
            std::vector<double> next(*pGrid);
            for (int i = 0; i < lineCount; ++i) {
                const double offset = localOffset(*pGrid, i, window, false);
                if (!std::isnan(offset) && std::abs(offset) <= 0.1 * lineLength) {
                    next[i] = (*pGrid)[i] + offset;
                }
            }
            // The beats stay in order and evenly spaced: a beat closer than
            // 80 % or further than 125 % of the beat before keeps its place
            for (int i = 1; i < lineCount; ++i) {
                const double spacing = next[i] - next[i - 1];
                const double original = lines[i] - lines[i - 1];
                if (spacing < 0.8 * original || spacing > 1.25 * original) {
                    next[i] = lines[i] + (next[i - 1] - lines[i - 1]);
                }
            }
            if (missOf(next) >= missOf(*pGrid)) {
                break;
            }
            *pGrid = std::move(next);
        }
    };
    // The beats without drums (intro, break, outro) follow the ones that have
    // them, without a step in the tempo
    const auto bridgeGaps = [&](std::vector<double>* pGrid, const std::vector<double>& base) {
        int last = -1;
        for (int i = 0; i < lineCount; ++i) {
            if (std::isnan(starts[i])) {
                continue;
            }
            const double here = (*pGrid)[i] - base[i];
            if (last < 0) {
                for (int k = 0; k < i; ++k) {
                    (*pGrid)[k] = base[k] + here;
                }
            } else if (i - last > 8) {
                const double there = (*pGrid)[last] - base[last];
                for (int k = last + 1; k < i; ++k) {
                    (*pGrid)[k] = base[k] + there + (here - there) * (k - last) / (i - last);
                }
            }
            last = i;
        }
        for (int k = last + 1; last >= 0 && k < lineCount; ++k) {
            (*pGrid)[k] = base[k] + (*pGrid)[last] - base[last];
        }
    };

    // First on the bass of the kicks: near enough for the exact measure
    std::vector<double> fitted(lines);
    if (steady) {
        fitLine(&fitted);
    } else {
        fitLocal(&fitted);
    }

    // Then on the whole attack of the drums (click and body): the bass of a
    // kick can come 15 ms after its click, and two tracks whose grids sit one
    // on the bass and the other on the click sound out of sync
    const std::vector<double> highBand(m_attackBand.begin(), m_attackBand.end());
    const auto measureAttacks = [&](const std::vector<double>& grid) {
        std::vector<double> places(grid);
        for (double& place : places) {
            place /= m_onsetHop;
        }
        const auto result = gridattack::measure(envelope, highBand, rate, places);
        if (result.measured < std::max(32, lineCount / 8)) {
            return false;
        }
        for (int i = 0; i < lineCount; ++i) {
            starts[i] = result.starts[i] * m_onsetHop;
        }
        measured = result.measured;
        return true;
    };
    bool flexible = !steady;
    const bool attacks = measureAttacks(fitted);
    const double missBefore = missOf(lines);
    if (steady) {
        const std::vector<double> line(fitted);
        if (!fitLine(&fitted)) {
            fitted = line;
        }
        // Drums that leave the straight line together (a tempo that moves a
        // little: tape, vinyl, a live set) get a flexible grid; when the
        // neighbours do not predict them better, the line is the right grid
        std::vector<double> lineErrors;
        for (int i = 0; i < lineCount; ++i) {
            if (!std::isnan(starts[i]) &&
                    std::abs(starts[i] - fitted[i]) <= 0.045 * sampleRate) {
                lineErrors.push_back(std::abs(starts[i] - fitted[i]));
            }
        }
        if (attacks && lineErrors.size() >= 32) {
            const double lineError = percentile80(std::move(lineErrors));
            double localError = 0.0;
            bestWindow(fitted, &localError);
            flexible = lineError > 0.0015 * sampleRate && localError < 0.5 * lineError;
        }
    }
    if (flexible) {
        for (int pass = 0; pass < 3; ++pass) {
            const std::vector<double> base(fitted);
            fitLocal(&fitted);
            bridgeGaps(&fitted, base);
            // Measured again from the new lines: closer lines, sharper hits
            if (!attacks || pass == 2 || !measureAttacks(fitted)) {
                break;
            }
        }
    }
    const double missAfter = missOf(fitted);
    if (missAfter >= missBefore) {
        return pAligned;
    }

    mixxx::BeatsPointer pFitted;
    const double length = (fitted.back() - fitted.front()) / (lineCount - 1);
    if (flexible) {
        QVector<mixxx::audio::FramePos> positions;
        positions.reserve(lineCount);
        for (const double line : fitted) {
            positions.append(mixxx::audio::FramePos(line).toNearestFrameBoundary());
        }
        pFitted = mixxx::Beats::fromBeatPositions(
                m_sampleRate, positions, pAligned->getSubVersion());
    } else {
        // First line at or after the start of the track
        const double phase = fitted.front();
        const double firstLine = phase + length * std::ceil(-phase / length);
        if (pAligned->hasConstantTempo()) {
            pFitted = mixxx::Beats::fromConstTempo(m_sampleRate,
                    mixxx::audio::FramePos(firstLine),
                    mixxx::Bpm(60.0 * sampleRate / length),
                    pAligned->getSubVersion());
        } else {
            QVector<mixxx::audio::FramePos> positions;
            for (double line = firstLine; line <= lines.back() + 0.5 * length; line += length) {
                positions.append(mixxx::audio::FramePos(line).toNearestFrameBoundary());
            }
            pFitted = mixxx::Beats::fromBeatPositions(
                    m_sampleRate, positions, pAligned->getSubVersion());
        }
    }
    if (!pFitted) {
        return pAligned;
    }
    qInfo().noquote() << QStringLiteral(
            "Grade cravada no ataque: %1, %2 -> %3 BPM, distancia da bateria "
            "%4 -> %5 ms (%6 de %7 batidas)")
                                 .arg(flexible ? QStringLiteral("flexivel")
                                               : QStringLiteral("reta"),
                                         QString::number(60.0 * sampleRate / lineLength, 'f', 3),
                                         QString::number(60.0 * sampleRate / length, 'f', 3),
                                         QString::number(missBefore * 1000.0 / sampleRate, 'f', 2),
                                         QString::number(missAfter * 1000.0 / sampleRate, 'f', 2),
                                         QString::number(measured),
                                         QString::number(lineCount));
    return pFitted;
}

mixxx::BeatsPointer AnalyzerBeats::alignWholeTrack(const mixxx::BeatsPointer& pBeats) const {
    const double sampleRate = m_sampleRate.toDouble();
    if (!pBeats || sampleRate <= 0 || m_kickBand.size() < 64) {
        return pBeats;
    }
    const double rate = sampleRate / m_onsetHop;
    const std::vector<double> low = kickEnvelope();
    const std::vector<double> high(m_attackBand.begin(), m_attackBand.end());
    const double trackFrames = static_cast<double>(low.size()) * m_onsetHop;
    std::vector<double> old;
    for (auto it = pBeats->iteratorFrom(mixxx::audio::kStartFramePos);
            it != pBeats->cend() && it->value() < trackFrames;
            ++it) {
        old.push_back(it->value() / m_onsetHop);
    }
    gridalign::Result result = gridalign::align(low,
            high,
            rate,
            old,
            -1.0,
            gridattack::oneByOne,
            !m_bPreferencesFixedTempo);
    if (result.lines.size() < 64 || (m_bPreferencesFixedTempo && !result.constant)) {
        return pBeats;
    }
    // Only a grid that sits better on the drums replaces the other one, and
    // another tempo only when it is much better
    const auto bpmOf = [&](const std::vector<double>& lines) {
        // The usual beat: a grid that lost some beats on the way still has it
        std::vector<double> gaps;
        for (std::size_t i = 0; i + 1 < lines.size(); ++i) {
            gaps.push_back(lines[i + 1] - lines[i]);
        }
        return 60.0 * rate / gridalign::detail::median(std::move(gaps));
    };
    const double oldBpm = bpmOf(old);
    const double newBpm = result.constant ? 60.0 * rate / result.length : bpmOf(result.lines);
    const gridalign::Fit fit(low, high, rate);
    const double oldFit = fit.of(old);
    const double newFit = fit.of(result.lines);
    // On the start of the kicks, and not some milliseconds next to it
    const double oldChange = fit.changeAt(old);
    const double newChange = fit.changeAt(result.lines);
    const bool isBetter = newFit >= 0.95 * oldFit &&
            newFit + 0.5 * newChange >= oldFit + 0.5 * oldChange;
    const bool sameTempo = std::abs(newBpm - oldBpm) <= 0.015 * oldBpm;
    // The BPM of the file is kept
    const bool otherThanFile = m_originalBpm.isValid() &&
            std::abs(newBpm - m_originalBpm.value()) > 0.015 * m_originalBpm.value();
    if (otherThanFile || !(sameTempo ? isBetter : newFit >= 1.15 * oldFit)) {
        qInfo().noquote() << QStringLiteral(
                "Grade da musica inteira: mantida a da analise (%1 e %2 BPM, encaixe %3 e %4, bumbo %5 e %6%7)")
                                     .arg(QString::number(oldBpm, 'f', 3),
                                             QString::number(newBpm, 'f', 3),
                                             QString::number(oldFit, 'f', 3),
                                             QString::number(newFit, 'f', 3),
                                             QString::number(oldChange, 'f', 3),
                                             QString::number(newChange, 'f', 3),
                                             otherThanFile ? QStringLiteral(", BPM do arquivo")
                                                           : QString());
        return pBeats;
    }
    // The bars start on the same beat as before
    std::size_t first = 0;
    const double middle = old[old.size() / 8 * 4];
    std::size_t nearest = 0;
    for (std::size_t i = 0; i < result.lines.size(); ++i) {
        if (std::abs(result.lines[i] - middle) < std::abs(result.lines[nearest] - middle)) {
            nearest = i;
        }
    }
    first = nearest % 4;
    while (first < result.lines.size() && result.lines[first] < 0.0) {
        first += 4;
    }
    mixxx::BeatsPointer pAligned;
    if (result.constant && pBeats->hasConstantTempo()) {
        pAligned = mixxx::Beats::fromConstTempo(m_sampleRate,
                mixxx::audio::FramePos(result.lines[first] * m_onsetHop).toNearestFrameBoundary(),
                mixxx::Bpm(newBpm),
                pBeats->getSubVersion());
    } else {
        QVector<mixxx::audio::FramePos> positions;
        for (std::size_t i = first; i < result.lines.size(); ++i) {
            const auto position = mixxx::audio::FramePos(result.lines[i] * m_onsetHop)
                                          .toNearestFrameBoundary();
            if (!positions.isEmpty() && position <= positions.back()) {
                return pBeats;
            }
            positions.append(position);
        }
        pAligned = mixxx::Beats::fromBeatPositions(
                m_sampleRate, positions, pBeats->getSubVersion());
    }
    if (!pAligned) {
        return pBeats;
    }
    qInfo().noquote() << QStringLiteral(
            "Grade da musica inteira: %1, %2 -> %3 BPM, encaixe na bateria %4 -> %5, bumbo %6 -> %7")
                                 .arg(result.constant ? QStringLiteral("reta")
                                                      : QStringLiteral("flexivel"),
                                         QString::number(oldBpm, 'f', 3),
                                         QString::number(newBpm, 'f', 3),
                                         QString::number(oldFit, 'f', 3),
                                         QString::number(newFit, 'f', 3),
                                         QString::number(oldChange, 'f', 3),
                                         QString::number(newChange, 'f', 3));
    return pAligned;
}

void AnalyzerBeats::storeResults(TrackPointer pTrack) {
    if (m_confidenceOnly) {
        storeGridConfidence(pTrack, pTrack->getBeats());
        return;
    }
    VERIFY_OR_DEBUG_ASSERT(m_pPlugin) {
        return;
    }

    if (!m_pPlugin->finalize()) {
        qWarning() << "Beat/BPM analysis failed";
        return;
    }

    mixxx::BeatsPointer pBeats;
    if (m_pPlugin->supportsBeatTracking()) {
        QVector<mixxx::audio::FramePos> beats = m_pPlugin->getBeats();
        QHash<QString, QString> extraVersionInfo = getExtraVersionInfo(
                m_pluginId, m_bPreferencesFastAnalysis);
        pBeats = BeatFactory::makePreferredBeats(
                beats,
                extraVersionInfo,
                m_bPreferencesFixedTempo,
                m_sampleRate);
        qDebug() << "AnalyzerBeats plugin detected" << beats.size()
                 << "beats. Predominant BPM:"
                 << (pBeats ? pBeats->getBpmInRange(
                                      mixxx::audio::kStartFramePos,
                                      mixxx::audio::FramePos{
                                              pTrack->getDuration() *
                                              pBeats->getSampleRate()})
                            : mixxx::Bpm());
    } else {
        mixxx::Bpm bpm = m_pPlugin->getBpm();
        qDebug() << "AnalyzerBeats plugin detected constant BPM: " << bpm;
        pBeats = mixxx::Beats::fromConstTempo(m_sampleRate, mixxx::audio::kStartFramePos, bpm);
    }

    // The BPM of the file is kept: an analysis that finds another tempo
    // (a beat tracker locked on the wrong pulse) never replaces it. The
    // grid then gets the original BPM, on the kicks of the track.
    if (pBeats && m_originalBpm.isValid()) {
        const mixxx::Bpm analysedBpm = pBeats->getBpmInRange(mixxx::audio::kStartFramePos,
                mixxx::audio::FramePos{pTrack->getDuration() * pBeats->getSampleRate()});
        if (!analysedBpm.isValid() ||
                std::abs(analysedBpm.value() - m_originalBpm.value()) >
                        0.015 * m_originalBpm.value()) {
            mixxx::Bpm gridBpm = m_originalBpm;
            mixxx::audio::FramePos start =
                    BeatUtils::kickGridNearBpm(pTrack, m_originalBpm, &gridBpm);
            if (!start.isValid()) {
                start = mixxx::audio::kStartFramePos;
                gridBpm = m_originalBpm;
            }
            const auto pOriginal = mixxx::Beats::fromConstTempo(
                    m_sampleRate, start, gridBpm, pBeats->getSubVersion());
            if (pOriginal) {
                qInfo().noquote() << QStringLiteral(
                        "Analise de BPM: %1 BPM achado, mantido o BPM original do arquivo "
                        "(%2 BPM, grade nos bumbos a %3 BPM)")
                                             .arg(analysedBpm.isValid()
                                                             ? QString::number(analysedBpm.value(), 'f', 2)
                                                             : QStringLiteral("nenhum"),
                                                     QString::number(m_originalBpm.value(), 'f', 2),
                                                     QString::number(gridBpm.value(), 'f', 2));
                pBeats = pOriginal;
            }
        }
    }

    // The grid or beat map (that follows the tempo changes) on the start of
    // the kicks, measured on the audio itself
    pBeats = alignWholeTrack(alignToKickOnsets(pBeats));
    if (BeatUtils::isWholeTrackAligned(pTrack->getBeats())) {
        // The DJ pressed ALIGN while this analysis was running (a new
        // analysis asked for clears the grid first): that grid stays
        pBeats = pTrack->getBeats();
    } else {
        pTrack->trySetBeats(pBeats);
    }
    storeGridConfidence(pTrack, pBeats);
}

void AnalyzerBeats::storeGridConfidence(
        const TrackPointer& pTrack, const mixxx::BeatsPointer& pBeats) const {
    if (!pTrack || !pBeats || !pTrack->getId().isValid()) {
        return;
    }
    const double sampleRate = m_sampleRate.toDouble();
    const auto values = static_cast<int>(m_kickBand.size());
    if (sampleRate <= 0 || values < 64) {
        return;
    }
    const QString trackId = pTrack->getId().toString();
    const double trackFrames = static_cast<double>(values) * m_onsetHop;
    const mixxx::audio::FramePos firstBeat = pBeats->firstBeat();
    if (!firstBeat.isValid()) {
        return;
    }
    // Every beat line of the track
    std::vector<double> lines;
    for (auto it = pBeats->iteratorFrom(firstBeat);
            it != pBeats->cend() && it->value() < trackFrames;
            ++it) {
        lines.push_back(it->value());
    }
    if (lines.size() < 8) {
        return;
    }

    // Grid: a kick starts on the line (the peak of its bass from 20 ms before
    // to 45 ms after it, clearly above the level before it) at how many of the 4 beats of each bar
    const std::vector<double> envelope = kickEnvelope();
    const int reach = std::max(1, static_cast<int>(0.02 * sampleRate / m_onsetHop));
    const int ahead = std::max(1, static_cast<int>(0.045 * sampleRate / m_onsetHop));
    const int back = std::max(1, static_cast<int>(0.04 * sampleRate / m_onsetHop));
    std::vector<double> peaks(lines.size(), 0.0);
    std::vector<double> found;
    for (std::size_t i = 0; i < lines.size(); ++i) {
        const int center = static_cast<int>(std::lround(lines[i] / m_onsetHop));
        if (center - reach - back < 0 || center + ahead >= values) {
            continue;
        }
        int peakAt = center - reach;
        for (int n = center - reach; n <= center + ahead; ++n) {
            if (envelope[n] > envelope[peakAt]) {
                peakAt = n;
            }
        }
        double floorLevel = envelope[peakAt];
        for (int n = peakAt - back; n <= peakAt; ++n) {
            floorLevel = std::min(floorLevel, envelope[n]);
        }
        if (envelope[peakAt] > 0.0 && envelope[peakAt] >= 3.0 * floorLevel) {
            peaks[i] = envelope[peakAt];
            found.push_back(envelope[peakAt]);
        }
    }
    double strong = std::numeric_limits<double>::max();
    if (!found.empty()) {
        std::nth_element(found.begin(), found.begin() + found.size() * 3 / 4, found.end());
        strong = 0.3 * found[found.size() * 3 / 4];
    }
    QString grid;
    QTextStream gridOut(&grid);
    int sure = 0;
    int bars = 0;
    for (std::size_t bar = 0; bar < lines.size(); bar += 4) {
        int kicks = 0;
        for (std::size_t i = bar; i < std::min(bar + 4, lines.size()); ++i) {
            if (peaks[i] >= strong) {
                ++kicks;
            }
        }
        sure += kicks >= 3 ? 1 : 0;
        ++bars;
        gridOut << QString::number(lines[bar] / trackFrames, 'f', 5) << ' ' << kicks << '\n';
    }
    gridOut.flush();
    mixxx::gridconfidence::write(m_pConfig, mixxx::gridconfidence::kGrid, trackId, grid);

    qInfo().noquote() << QStringLiteral(
            "Confianca do grid: kick na linha em %1 de %2 compassos")
                                 .arg(QString::number(sure), QString::number(bars));
}

// static
QHash<QString, QString> AnalyzerBeats::getExtraVersionInfo(
        const QString& pluginId, bool bPreferencesFastAnalysis) {
    QHash<QString, QString> extraVersionInfo;
    extraVersionInfo["vamp_plugin_id"] = pluginId;
    extraVersionInfo[kGridAlignKey] = kGridAlignValue;
    if (bPreferencesFastAnalysis) {
        extraVersionInfo["fast_analysis"] = "1";
    }
    return extraVersionInfo;
}

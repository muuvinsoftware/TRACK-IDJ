#include <QStringList>
#include <QtDebug>
#include <algorithm>
#include <cmath>
#include <vector>

#include "track/beatfactory.h"
#include "track/beatutils.h"

namespace {

// V9: tempo region analysis with octave correction, grid on the start of
// the kicks with the tempo refined along them (MIXXX DJ Pro)
// Library::Library() schedules the tracks without this version for a new
// analysis at startup: update its query when this changes
const QString kRoundingVersion = QStringLiteral("V9");

// Tempo analysis of the beat map: the detected beats are split in regions of
// constant tempo (BeatUtils::retrieveConstRegions). The detector sometimes
// hooks onto the off beats, the hi-hats or every other kick in a region,
// which gives double, half, 3/2 or 2/3 tempo there, and finds no beat at all
// in breakdowns. Starting from the longest region (the anchor), every region
// is compared with its already checked neighbour: an octave error is
// corrected, a real tempo change (up to 8 % from one region to the next) is
// followed and an unreliable region is filled with beats interpolated
// between the reliable ones.
constexpr double kMaxTempoStep = 0.08;
// Tolerance for a short region (few beats are an unreliable tempo estimate)
constexpr double kMaxShortRegionStep = 0.03;
constexpr double kMinRegionBeats = 8;
// The whole track within this tolerance is a constant tempo
constexpr double kConstantTempoTolerance = 0.004;
// ... or nearly all of it (85 % of the time) within 1.5 % of the main tempo
constexpr double kSteadyTempoTolerance = 0.015;
constexpr double kSteadyTempoShare = 0.85;
constexpr double kDjRangeMaxBpm = 190;
constexpr double kDjRangeMinBpm = 65;
constexpr double kTempoCorrections[] = {1.0, 2.0, 0.5, 1.5, 2.0 / 3.0, 3.0, 1.0 / 3.0};
// A long region (8 bars or more) with a tempo of its own in the DJ range is
// a real tempo change (128 -> 90 in a mix or an edit), followed at once,
// unless it is clearly the same tempo at half or double (within 3 %)
constexpr double kAbruptChangeMinBeats = 32;
constexpr double kOctaveErrorTolerance = 0.03;

struct TempoRegion {
    double start;
    double end;
    double beatLength;
    // Beat length multiplier that fixes an octave error (2 for double tempo)
    double correction;
    bool reliable;
    // A real abrupt tempo change, followed as it is
    bool abrupt = false;
};

struct TempoAnalysis {
    QVector<mixxx::audio::FramePos> beats;
    bool constant = true;
    int regions = 0;
    int corrected = 0;
    int filled = 0;
    int abrupt = 0;
    double minBpm = 0;
    double maxBpm = 0;
};

double foldIntoDjRange(double bpm) {
    while (bpm > kDjRangeMaxBpm) {
        bpm /= 2;
    }
    while (bpm > 0 && bpm < kDjRangeMinBpm) {
        bpm *= 2;
    }
    return bpm;
}

// Checks a region against the beat length of its reliable neighbour
void fitRegion(TempoRegion* pRegion, double referenceBeatLength, double sampleRate) {
    double bestError = 1e9;
    double bestCorrection = 1.0;
    for (const double correction : kTempoCorrections) {
        const double error = std::abs(
                referenceBeatLength / (pRegion->beatLength * correction) - 1.0);
        if (error < bestError) {
            bestError = error;
            bestCorrection = correction;
        }
    }
    const double beats = (pRegion->end - pRegion->start) /
            (pRegion->beatLength * bestCorrection);
    const double maxError = beats >= kMinRegionBeats ? kMaxTempoStep : kMaxShortRegionStep;
    pRegion->correction = bestCorrection;
    pRegion->reliable = bestError <= maxError;
    pRegion->abrupt = false;
    // Far from the neighbour (or only close at 3/2, 2/3, 3, 1/3): a long
    // region at a DJ tempo is a real change, unless it is half or double
    const bool followed = pRegion->reliable && bestCorrection == 1.0;
    const double rawBeats = (pRegion->end - pRegion->start) / pRegion->beatLength;
    const double rawBpm = 60.0 * sampleRate / pRegion->beatLength;
    const bool octaveError = (bestCorrection == 2.0 || bestCorrection == 0.5) &&
            bestError <= kOctaveErrorTolerance;
    if (!followed && !octaveError && rawBeats >= kAbruptChangeMinBeats &&
            rawBpm >= kDjRangeMinBpm && rawBpm <= kDjRangeMaxBpm) {
        pRegion->correction = 1.0;
        pRegion->reliable = true;
        pRegion->abrupt = true;
    }
}

TempoAnalysis analyzeTempoRegions(
        const QVector<BeatUtils::ConstRegion>& constantRegions,
        mixxx::audio::SampleRate sampleRate) {
    TempoAnalysis analysis;
    std::vector<TempoRegion> regions;
    for (int i = 0; i + 1 < constantRegions.size(); ++i) {
        const double start = constantRegions[i].firstBeat.value();
        const double end = constantRegions[i + 1].firstBeat.value();
        const double beatLength = constantRegions[i].beatLength;
        if (beatLength > 0 && end > start) {
            regions.push_back({start, end, beatLength, 1.0, false});
        }
    }
    analysis.regions = static_cast<int>(regions.size());
    if (regions.empty()) {
        return analysis;
    }

    // Anchor: the longest region, folded into the DJ tempo range
    std::size_t anchor = 0;
    for (std::size_t i = 1; i < regions.size(); ++i) {
        if (regions[i].end - regions[i].start > regions[anchor].end - regions[anchor].start) {
            anchor = i;
        }
    }
    const double anchorBpm = 60.0 * sampleRate.value() / regions[anchor].beatLength;
    regions[anchor].correction = anchorBpm / foldIntoDjRange(anchorBpm);
    regions[anchor].reliable = true;

    // Forward and backward from the anchor, each region against its checked
    // neighbour, so gradual tempo changes are followed
    double reference = regions[anchor].beatLength * regions[anchor].correction;
    for (std::size_t i = anchor + 1; i < regions.size(); ++i) {
        fitRegion(&regions[i], reference, sampleRate.value());
        if (regions[i].reliable) {
            reference = regions[i].beatLength * regions[i].correction;
        }
    }
    reference = regions[anchor].beatLength * regions[anchor].correction;
    for (std::size_t i = anchor; i-- > 0;) {
        fitRegion(&regions[i], reference, sampleRate.value());
        if (regions[i].reliable) {
            reference = regions[i].beatLength * regions[i].correction;
        }
    }

    // Tempo range of the reliable regions
    const double anchorLength = regions[anchor].beatLength * regions[anchor].correction;
    double minLength = anchorLength;
    double maxLength = anchorLength;
    for (const TempoRegion& region : regions) {
        if (!region.reliable) {
            continue;
        }
        const double length = region.beatLength * region.correction;
        minLength = std::min(minLength, length);
        maxLength = std::max(maxLength, length);
        if (region.correction != 1.0) {
            ++analysis.corrected;
        }
        if (region.abrupt) {
            ++analysis.abrupt;
        }
    }
    analysis.minBpm = 60.0 * sampleRate.value() / maxLength;
    analysis.maxBpm = 60.0 * sampleRate.value() / minLength;
    // The detector estimates the tempo of each region with some noise (about
    // 1 %). A track that spends nearly all its time close to the anchor tempo
    // has a steady tempo: a constant grid keeps sync tight there, following
    // the noise would make the grid wobble.
    double reliableDuration = 0;
    double steadyDuration = 0;
    for (const TempoRegion& region : regions) {
        if (!region.reliable) {
            continue;
        }
        const double duration = region.end - region.start;
        reliableDuration += duration;
        const double length = region.beatLength * region.correction;
        if (std::abs(length / anchorLength - 1.0) <= kSteadyTempoTolerance) {
            steadyDuration += duration;
        }
    }
    // A real abrupt change is never smoothed into a constant grid: the
    // part at the other tempo keeps its own beats
    analysis.constant = analysis.abrupt == 0 &&
            (maxLength / minLength - 1.0 <= kConstantTempoTolerance ||
                    steadyDuration >= kSteadyTempoShare * reliableDuration);
    if (analysis.constant) {
        return analysis;
    }

    // Beats of the reliable regions, with the gaps between them filled
    QVector<mixxx::audio::FramePos> beats;
    double previousLength = 0;
    for (const TempoRegion& region : regions) {
        if (!region.reliable) {
            ++analysis.filled;
            continue;
        }
        const double length = region.beatLength * region.correction;
        double first = region.start;
        if (!beats.isEmpty()) {
            const double last = beats.last().value();
            if (region.correction > 1.0) {
                // Fewer beats than detected: take the phase that continues
                // the beats before
                double bestError = 1e9;
                double bestFirst = first;
                for (double candidate = region.start;
                        candidate < region.start + length - 1;
                        candidate += region.beatLength) {
                    const double beatsAfterLast = (candidate - last) / previousLength;
                    const double error = std::abs(beatsAfterLast - std::round(beatsAfterLast));
                    if (error < bestError) {
                        bestError = error;
                        bestFirst = candidate;
                    }
                }
                first = bestFirst;
            }
            // Fill the gap with evenly spread beats between both tempos
            const double gap = first - last;
            const double averageLength = (previousLength + length) / 2;
            if (gap > 1.5 * averageLength) {
                const int steps = static_cast<int>(std::lround(gap / averageLength));
                const double step = gap / steps;
                for (int k = 1; k < steps; ++k) {
                    beats.append(mixxx::audio::FramePos(last + k * step).toNearestFrameBoundary());
                }
            }
            while (first - beats.last().value() < 0.5 * length) {
                first += length;
            }
        } else {
            // Beats before the first reliable region, back to the first
            // detected beat
            const double trackStart = constantRegions.first().firstBeat.value();
            while (first - length >= trackStart) {
                first -= length;
            }
        }
        for (double beat = first; beat < region.end - 0.5 * length; beat += length) {
            beats.append(mixxx::audio::FramePos(beat).toNearestFrameBoundary());
        }
        previousLength = length;
    }
    // Up to the last detected beat at the tempo of the last reliable region
    if (!beats.isEmpty() && previousLength > 0) {
        const double trackEnd = constantRegions.last().firstBeat.value();
        for (double beat = beats.last().value() + previousLength;
                beat <= trackEnd + 0.5 * previousLength;
                beat += previousLength) {
            beats.append(mixxx::audio::FramePos(beat).toNearestFrameBoundary());
        }
    }
    analysis.beats = beats;
    return analysis;
}

} // namespace

// static
QString BeatFactory::getPreferredVersion(bool fixedTempo) {
    if (fixedTempo) {
        return BEAT_GRID_2_VERSION;
    }
    return BEAT_MAP_VERSION;
}

QString BeatFactory::getPreferredSubVersion(
        const QHash<QString, QString>& extraVersionInfo) {
    const char* kSubVersionKeyValueSeparator = "=";
    const char* kSubVersionFragmentSeparator = "|";
    QStringList fragments;

    QHashIterator<QString, QString> it(extraVersionInfo);
    while (it.hasNext()) {
        it.next();
        if (it.key().contains(kSubVersionKeyValueSeparator) ||
                it.key().contains(kSubVersionFragmentSeparator) ||
                it.value().contains(kSubVersionKeyValueSeparator) ||
                it.value().contains(kSubVersionFragmentSeparator)) {
            qDebug() << "ERROR: Your analyzer key/value contains invalid "
                        "characters:"
                     << it.key() << ":" << it.value() << "Skipping.";
            continue;
        }
        fragments << QString("%1%2%3").arg(
                it.key(), kSubVersionKeyValueSeparator, it.value());
    }

    fragments << QString("rounding%1%2")
                         .arg(kSubVersionKeyValueSeparator, kRoundingVersion);

    std::sort(fragments.begin(), fragments.end());
    return (fragments.size() > 0) ? fragments.join(kSubVersionFragmentSeparator)
                                  : "";
}

mixxx::BeatsPointer BeatFactory::makePreferredBeats(
        const QVector<mixxx::audio::FramePos>& beats,
        const QHash<QString, QString>& extraVersionInfo,
        bool fixedTempo,
        mixxx::audio::SampleRate sampleRate) {
    DEBUG_ASSERT(sampleRate.isValid());
#ifdef DEBUG_PRINT_BEATS
    for (mixxx::audio::FramePos beat : beats) {
        qDebug().noquote() << QString::number(beat.value(), 'g', 8);
    }
#endif

    QVector<BeatUtils::ConstRegion> constantRegions =
            BeatUtils::retrieveConstRegions(beats, sampleRate);
#ifdef DEBUG_PRINT_BEATS
    for (auto& region : constantRegions) {
        qDebug().noquote() << QString::number(region.firstBeat.value(), 'g', 8)
                           << QString::number(region.beatLength, 'g', 8);
    }
#endif
    if (constantRegions.isEmpty()) {
        return nullptr;
    }

    const QString version = getPreferredVersion(fixedTempo);
    const QString subVersion = getPreferredSubVersion(extraVersionInfo);

    if (version == BEAT_GRID_2_VERSION) {
        mixxx::audio::FramePos firstBeat = mixxx::audio::kStartFramePos;
        const mixxx::Bpm constBPM = BeatUtils::makeConstBpm(
                constantRegions, sampleRate, &firstBeat);
        if (firstBeat.isValid()) {
            firstBeat = BeatUtils::adjustPhase(firstBeat, constBPM, sampleRate, beats);
            auto pGrid = mixxx::Beats::fromConstTempo(
                    sampleRate, firstBeat.toNearestFrameBoundary(), constBPM, subVersion);
            return pGrid;
        } else {
            qWarning() << "Failed to create beat grid: Invalid first beat";
        }
    } else if (version == BEAT_MAP_VERSION) {
        const TempoAnalysis analysis = analyzeTempoRegions(constantRegions, sampleRate);
        if (analysis.beats.size() >= 2 && !analysis.constant) {
            qInfo().noquote() << QStringLiteral(
                    "Analise de BPM: andamento variavel %1-%2 BPM, %3 trechos, "
                    "%4 corrigidos (dobro/metade), %5 sem batida preenchidos, "
                    "%6 mudancas bruscas seguidas")
                                         .arg(QString::number(analysis.minBpm, 'f', 2),
                                                 QString::number(analysis.maxBpm, 'f', 2),
                                                 QString::number(analysis.regions),
                                                 QString::number(analysis.corrected),
                                                 QString::number(analysis.filled),
                                                 QString::number(analysis.abrupt));
            return mixxx::Beats::fromBeatPositions(sampleRate, analysis.beats, subVersion);
        }

        // Steady tempo (or nothing reliable to follow): a constant grid,
        // which keeps sync perfectly tight. It is stored as a beat map so it
        // is not analyzed again on every load.
        mixxx::audio::FramePos firstBeat = mixxx::audio::kStartFramePos;
        mixxx::Bpm constBpm = BeatUtils::makeConstBpm(constantRegions, sampleRate, &firstBeat);
        if (!constBpm.isValid() || !firstBeat.isValid()) {
            qWarning() << "Failed to create beat map: no valid tempo";
            return nullptr;
        }
        firstBeat = BeatUtils::adjustPhase(firstBeat, constBpm, sampleRate, beats);
        // Fold double or half tempo detections back into the DJ range
        const double foldedBpm = foldIntoDjRange(constBpm.value());
        if (foldedBpm != constBpm.value()) {
            constBpm = mixxx::Bpm(foldedBpm);
        }
        const mixxx::audio::FrameDiff_t beatLength = 60.0 * sampleRate.value() / constBpm.value();
        const mixxx::audio::FramePos lastBeat = beats.last();
        QVector<mixxx::audio::FramePos> constantBeats;
        // Constant beats from the first detected beat to the last one
        mixxx::audio::FramePos beat = firstBeat;
        while (beat - beatLength >= beats.first()) {
            beat -= beatLength;
        }
        for (; beat <= lastBeat; beat += beatLength) {
            constantBeats.append(beat.toNearestFrameBoundary());
        }
        qInfo().noquote() << QStringLiteral(
                "Analise de BPM: andamento constante, grade fixa de %1 BPM "
                "(%2 trechos, %3 corrigidos)")
                                     .arg(QString::number(constBpm.value(), 'f', 2),
                                             QString::number(analysis.regions),
                                             QString::number(analysis.corrected));
        if (constantBeats.size() < 2) {
            return mixxx::Beats::fromConstTempo(
                    sampleRate, firstBeat.toNearestFrameBoundary(), constBpm, subVersion);
        }
        return mixxx::Beats::fromBeatPositions(sampleRate, constantBeats, subVersion);
    } else {
        qDebug() << "ERROR: Could not determine what type of beatgrid to create.";
    }
    return nullptr;
}

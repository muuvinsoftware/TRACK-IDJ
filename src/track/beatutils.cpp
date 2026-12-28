#include "track/beatutils.h"

#include <QDateTime>
#include <QElapsedTimer>
#include <QFileInfo>
#include <QMutex>
#include <QStringList>
#include <QThread>
#include <QThreadPool>
#include <QtDebug>
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <deque>
#include <memory>
#include <utility>
#include <vector>

#include "sources/audiosourcestereoproxy.h"
#include "sources/soundsourceproxy.h"
#include "track/beats.h"
#include "track/cue.h"
#include "track/gridalign.h"
#include "track/kickonset.h"
#include "track/track.h"
#include "track/tracksense.h"
#include "track/trackstructure.h"
#include "util/math.h"
#include "util/samplebuffer.h"
#include "util/color/predefinedcolorpalettes.h"
#include "waveform/waveform.h"

namespace {

// When ironing the grid for long sequences of const tempo we use
// a 25 ms tolerance because this small of a difference is inaudible
// This is > 2 * 12 ms, the step width of the QM beat detector
constexpr double kMaxSecsPhaseError = 0.025;
// This is set to avoid to use a constant region during an offset shift.
// That happens for instance when the beat instrument changes.
constexpr double kMaxSecsPhaseErrorSum = 0.1;
constexpr int kMaxOutliersCount = 1;
constexpr int kMinRegionBeatCount = 16;

} // namespace

mixxx::Bpm BeatUtils::calculateAverageBpm(int numberOfBeats,
        mixxx::audio::SampleRate sampleRate,
        mixxx::audio::FramePos lowerFrame,
        mixxx::audio::FramePos upperFrame) {
    mixxx::audio::FrameDiff_t frames = upperFrame - lowerFrame;
    DEBUG_ASSERT(frames > 0);
    if (numberOfBeats < 1) {
        return {};
    }
    return mixxx::Bpm(60.0 * numberOfBeats * sampleRate / frames);
}

mixxx::Bpm BeatUtils::calculateBpm(
        const QVector<mixxx::audio::FramePos>& beats,
        mixxx::audio::SampleRate sampleRate) {
    if (beats.size() < 2) {
        return {};
    }

    // If we don't have enough beats for our regular approach, just divide the #
    // of beats by the duration in minutes.
    if (beats.size() < kMinRegionBeatCount) {
        return calculateAverageBpm(beats.size() - 1, sampleRate, beats.first(), beats.last());
    }

    QVector<BeatUtils::ConstRegion> constantRegions =
            retrieveConstRegions(beats, sampleRate);
    return makeConstBpm(constantRegions, sampleRate, nullptr);
}

QVector<BeatUtils::ConstRegion> BeatUtils::retrieveConstRegions(
        const QVector<mixxx::audio::FramePos>& coarseBeats,
        mixxx::audio::SampleRate sampleRate) {
    DEBUG_ASSERT(sampleRate.isValid());
    if (coarseBeats.size() < 2) {
        // Cannot infer a tempo for less than 2 beats
        return {};
    }

    // The QM Beat detector has a step size of 512 frames @ 44100 Hz. This means that
    // Single beats have has a jitter of +- 12 ms around the actual position.
    // Expressed in BPM it means we have for instance steps of these BPM value around 120 BPM
    // 117.454 - 120.185 - 123.046 - 126.048
    // A pure electronic 120.000 BPM track will have many 120,185 BPM beats and a few
    // 117,454 BPM beats to adjust the collected offset.
    // This function irons these adjustment beats by adjusting every beat to the average of
    // a likely constant region.

    // Therefore we loop through the coarse beats and calculate the average beat
    // length from the first beat.
    // A inner loop checks for outliers using the momentary average as beat length.
    // once we have found an average with only single outliers, we store the beats using the
    // current average to adjust them by up to +-12 ms.
    // Than we start with the region from the found beat to the end.

    const mixxx::audio::FrameDiff_t maxPhaseError = kMaxSecsPhaseError * sampleRate;
    const mixxx::audio::FrameDiff_t maxPhaseErrorSum = kMaxSecsPhaseErrorSum * sampleRate;
    int leftIndex = 0;
    int rightIndex = coarseBeats.size() - 1;

    QVector<ConstRegion> constantRegions;
    while (leftIndex < coarseBeats.size() - 1) {
        DEBUG_ASSERT(rightIndex > leftIndex);
        mixxx::audio::FrameDiff_t meanBeatLength =
                (coarseBeats[rightIndex] - coarseBeats[leftIndex]) /
                (rightIndex - leftIndex);
        int outliersCount = 0;
        mixxx::audio::FramePos ironedBeat = coarseBeats[leftIndex];
        mixxx::audio::FrameDiff_t phaseErrorSum = 0;
        int i = leftIndex + 1;
        for (; i <= rightIndex; ++i) {
            ironedBeat += meanBeatLength;
            const mixxx::audio::FrameDiff_t phaseError = ironedBeat - coarseBeats[i];
            phaseErrorSum += phaseError;
            if (fabs(phaseError) > maxPhaseError) {
                outliersCount++;
                if (outliersCount > kMaxOutliersCount ||
                        i == leftIndex + 1) { // the first beat must not be an outlier.
                    // region is not const.
                    break;
                }
            }
            if (fabs(phaseErrorSum) > maxPhaseErrorSum) {
                // we drift away in one direction, the meanBeatLength is not optimal.
                break;
            }
        }
        if (i > rightIndex) {
            // Verify that the first an the last beat are not correction beats in the same direction
            // This would bend meanBeatLength unfavorably away from the optimum.
            mixxx::audio::FrameDiff_t regionBorderError = 0;
            if (rightIndex > leftIndex + 2) {
                const mixxx::audio::FrameDiff_t firstBeatLength =
                        coarseBeats[leftIndex + 1] - coarseBeats[leftIndex];
                const mixxx::audio::FrameDiff_t lastBeatLength =
                        coarseBeats[rightIndex] - coarseBeats[rightIndex - 1];
                regionBorderError = fabs(firstBeatLength + lastBeatLength - (2 * meanBeatLength));
            }
            if (regionBorderError < maxPhaseError / 2) {
                // We have found a constant enough region.
                const mixxx::audio::FramePos firstBeat = coarseBeats[leftIndex];
                // store the regions for the later stages
                constantRegions.append({firstBeat, meanBeatLength});
                // continue with the next region.
                leftIndex = rightIndex;
                rightIndex = coarseBeats.size() - 1;
                continue;
            }
        }
        // Try a by one beat smaller region
        rightIndex--;
    }

    // Add a final region with zero length to mark the end.
    constantRegions.append({coarseBeats.last(), 0});
    return constantRegions;
}

// static
mixxx::Bpm BeatUtils::makeConstBpm(
        const QVector<BeatUtils::ConstRegion>& constantRegions,
        mixxx::audio::SampleRate sampleRate,
        mixxx::audio::FramePos* pFirstBeat) {
    DEBUG_ASSERT(!constantRegions.isEmpty());
    DEBUG_ASSERT(sampleRate.isValid());
    DEBUG_ASSERT(!pFirstBeat || pFirstBeat->isValid());
    // We assume here the track was recorded with an unhear-able static metronome.
    // This metronome is likely at a full BPM.
    // The track may has intros, outros and bridges without detectable beats.
    // In these regions the detected beat might is floating around and is just wrong.
    // The track may also has regions with different rhythm giving instruments. They
    // have a different shape of onsets and introduce a static beat offset.
    // The track may also have break beats or other issues that makes the detector
    // hook onto a beat that is by an integer fraction off the original metronome.

    // This code aims to find the static metronome and a phase offset.

    // Find the longest region somewhere in the middle of the track to start with.
    // At least this region will be have finally correct annotated beats.

    // Note: This function is channel count independent. All sample based values in
    // this functions are based on frames.

    int midRegionIndex = 0;
    mixxx::audio::FrameDiff_t longestRegionLength = 0;
    mixxx::audio::FrameDiff_t longestRegionBeatLength = 0;
    for (int i = 0; i < constantRegions.size() - 1; ++i) {
        mixxx::audio::FrameDiff_t length =
                constantRegions[i + 1].firstBeat - constantRegions[i].firstBeat;
        if (length > longestRegionLength) {
            longestRegionLength = length;
            longestRegionBeatLength = constantRegions[i].beatLength;
            midRegionIndex = i;
        }
        //qDebug() << i << length << constantRegions[i].beatLength;
    }

    if (longestRegionLength == 0) {
        // Could not infer a tempo
        return {};
    }

    int longestRegionNumberOfBeats = static_cast<int>(
            (longestRegionLength / longestRegionBeatLength) + 0.5);
    mixxx::audio::FrameDiff_t longestRegionBeatLengthMin = longestRegionBeatLength -
            ((kMaxSecsPhaseError * sampleRate) / longestRegionNumberOfBeats);
    mixxx::audio::FrameDiff_t longestRegionBeatLengthMax = longestRegionBeatLength +
            ((kMaxSecsPhaseError * sampleRate) / longestRegionNumberOfBeats);

    int startRegionIndex = midRegionIndex;

    // Find a region at the beginning of the track with a similar tempo and phase
    for (int i = 0; i < midRegionIndex; ++i) {
        const mixxx::audio::FrameDiff_t length =
                constantRegions[i + 1].firstBeat - constantRegions[i].firstBeat;
        const int numberOfBeats = static_cast<int>((length / constantRegions[i].beatLength) + 0.5);
        if (numberOfBeats < kMinRegionBeatCount) {
            // Request short regions, too unstable.
            continue;
        }
        const mixxx::audio::FrameDiff_t thisRegionBeatLengthMin = constantRegions[i].beatLength -
                ((kMaxSecsPhaseError * sampleRate) / numberOfBeats);
        const mixxx::audio::FrameDiff_t thisRegionBeatLengthMax = constantRegions[i].beatLength +
                ((kMaxSecsPhaseError * sampleRate) / numberOfBeats);
        // check if the tempo of the longest region is part of the rounding range of this region
        if (longestRegionBeatLength > thisRegionBeatLengthMin &&
                longestRegionBeatLength < thisRegionBeatLengthMax) {
            // Now check if both regions are at the same phase.
            const mixxx::audio::FrameDiff_t newLongestRegionLength =
                    constantRegions[midRegionIndex + 1].firstBeat -
                    constantRegions[i].firstBeat;

            mixxx::audio::FrameDiff_t beatLengthMin = math_max(
                    longestRegionBeatLengthMin, thisRegionBeatLengthMin);
            mixxx::audio::FrameDiff_t beatLengthMax = math_min(
                    longestRegionBeatLengthMax, thisRegionBeatLengthMax);

            const int maxNumberOfBeats =
                    static_cast<int>(round(newLongestRegionLength / beatLengthMin));
            const int minNumberOfBeats =
                    static_cast<int>(round(newLongestRegionLength / beatLengthMax));

            if (minNumberOfBeats != maxNumberOfBeats) {
                // Ambiguous number of beats, find a closer region.
                continue;
            }
            const int numberOfBeats = minNumberOfBeats;
            const mixxx::audio::FrameDiff_t newBeatLength = newLongestRegionLength / numberOfBeats;
            if (newBeatLength > longestRegionBeatLengthMin &&
                    newBeatLength < longestRegionBeatLengthMax) {
                longestRegionLength = newLongestRegionLength;
                longestRegionBeatLength = newBeatLength;
                longestRegionNumberOfBeats = numberOfBeats;
                longestRegionBeatLengthMin = longestRegionBeatLength -
                        ((kMaxSecsPhaseError * sampleRate) / longestRegionNumberOfBeats);
                longestRegionBeatLengthMax = longestRegionBeatLength +
                        ((kMaxSecsPhaseError * sampleRate) / longestRegionNumberOfBeats);
                startRegionIndex = i;
                break;
            }
        }
    }

    // Find a region at the end of the track with similar tempo and phase
    for (int i = constantRegions.size() - 2; i > midRegionIndex; --i) {
        const mixxx::audio::FrameDiff_t length =
                constantRegions[i + 1].firstBeat - constantRegions[i].firstBeat;
        const int numberOfBeats = static_cast<int>((length / constantRegions[i].beatLength) + 0.5);
        if (numberOfBeats < kMinRegionBeatCount) {
            continue;
        }
        const mixxx::audio::FrameDiff_t thisRegionBeatLengthMin = constantRegions[i].beatLength -
                ((kMaxSecsPhaseError * sampleRate) / numberOfBeats);
        const mixxx::audio::FrameDiff_t thisRegionBeatLengthMax = constantRegions[i].beatLength +
                ((kMaxSecsPhaseError * sampleRate) / numberOfBeats);
        if (longestRegionBeatLength > thisRegionBeatLengthMin &&
                longestRegionBeatLength < thisRegionBeatLengthMax) {
            // Now check if both regions are at the same phase.
            const mixxx::audio::FrameDiff_t newLongestRegionLength =
                    constantRegions[i + 1].firstBeat -
                    constantRegions[startRegionIndex].firstBeat;

            mixxx::audio::FrameDiff_t minBeatLength = math_max(
                    longestRegionBeatLengthMin, thisRegionBeatLengthMin);
            mixxx::audio::FrameDiff_t maxBeatLength = math_min(
                    longestRegionBeatLengthMax, thisRegionBeatLengthMax);

            const int maxNumberOfBeats =
                    static_cast<int>(round(newLongestRegionLength / minBeatLength));
            const int minNumberOfBeats =
                    static_cast<int>(round(newLongestRegionLength / maxBeatLength));

            if (minNumberOfBeats != maxNumberOfBeats) {
                // Ambiguous number of beats, find a closer region.
                continue;
            }
            const int numberOfBeats = minNumberOfBeats;
            const mixxx::audio::FrameDiff_t newBeatLength = newLongestRegionLength / numberOfBeats;
            if (newBeatLength > longestRegionBeatLengthMin &&
                    newBeatLength < longestRegionBeatLengthMax) {
                longestRegionLength = newLongestRegionLength;
                longestRegionBeatLength = newBeatLength;
                longestRegionNumberOfBeats = numberOfBeats;
                break;
            }
        }
    }

    longestRegionBeatLengthMin = longestRegionBeatLength -
            ((kMaxSecsPhaseError * sampleRate) / longestRegionNumberOfBeats);
    longestRegionBeatLengthMax = longestRegionBeatLength +
            ((kMaxSecsPhaseError * sampleRate) / longestRegionNumberOfBeats);

    // qDebug() << startRegion << midRegion << constantRegions.size()
    //         << longestRegionLength << "<<<<<<<<<<<<<<<<<<<<<<<<<";

    //qDebug() << "First beat" << constantRegions[startRegion].firstBeat;
    //qDebug() << longestRegionLength << longestRegionNumberOfBeats;

    // Create a const region region form the first beat of the first region to the last beat of the last region.

    const mixxx::Bpm minRoundBpm = mixxx::Bpm(60.0 * sampleRate / longestRegionBeatLengthMax);
    const mixxx::Bpm maxRoundBpm = mixxx::Bpm(60.0 * sampleRate / longestRegionBeatLengthMin);
    const mixxx::Bpm centerBpm = mixxx::Bpm(60.0 * sampleRate / longestRegionBeatLength);

    //qDebug() << "minRoundBpm" << minRoundBpm;
    //qDebug() << "maxRoundBpm" << maxRoundBpm;
    const mixxx::Bpm roundBpm = roundBpmWithinRange(minRoundBpm, centerBpm, maxRoundBpm);
    if (!roundBpm.isValid()) {
        return {};
    }

    if (pFirstBeat) {
        // Move the first beat as close to the start of the track as we can. This is
        // a constant beatgrid so "first beat" only affects the anchor point where
        // bpm adjustments are made.
        // This is a temporary fix, ideally the anchor point for the BPM grid should
        // be the first proper downbeat, or perhaps the CUE point.
        const double roundedBeatLength = 60.0 * sampleRate / roundBpm.value();
        *pFirstBeat = mixxx::audio::FramePos(
                fmod(constantRegions[startRegionIndex].firstBeat.value(),
                        roundedBeatLength));
    }
    return roundBpm;
}

// static
std::optional<mixxx::Bpm> BeatUtils::trySnap(mixxx::Bpm minBpm,
        mixxx::Bpm centerBpm,
        mixxx::Bpm maxBpm,
        double fraction) {
    mixxx::Bpm snapBpm = mixxx::Bpm(round(centerBpm.value() * fraction) / fraction);
    if (snapBpm > minBpm && snapBpm < maxBpm) {
        return snapBpm;
    }
    return std::nullopt;
};

// static
mixxx::Bpm BeatUtils::roundBpmWithinRange(
        mixxx::Bpm minBpm, mixxx::Bpm centerBpm, mixxx::Bpm maxBpm) {
    // If any BPM is invalid, return the centerBpm as-is to avoid
    // unexpected results in the following calculations
    if (!minBpm.isValid() || !centerBpm.isValid() || !maxBpm.isValid()) {
        return centerBpm;
    }

    // First try to snap to a full integer BPM
    std::optional<mixxx::Bpm> snapBpm = trySnap(minBpm, centerBpm, maxBpm, 1.0);
    if (snapBpm) {
        return *snapBpm;
    }

    // 0.5 BPM are only reasonable if the double value is not insane
    // else other factors below are more typical
    if (centerBpm < mixxx::Bpm(85.0)) {
        // this can be actually up to 175 BPM
        // allow halve BPM values
        snapBpm = trySnap(minBpm, centerBpm, maxBpm, 2.0);
        if (snapBpm) {
            return *snapBpm;
        }
    }

    if (centerBpm > mixxx::Bpm(127.0)) {
        // optimize for 2/3 going down to 85
        // else other factors below are more typical
        snapBpm = trySnap(minBpm, centerBpm, maxBpm, 2.0 / 3.0);
        if (snapBpm) {
            return *snapBpm;
        }
    }

    // try to snap to a 1/3 Bpm
    // This covers all sorts of 3/2 and 3/4 multipliers
    snapBpm = trySnap(minBpm, centerBpm, maxBpm, 3.0);
    if (snapBpm) {
        return *snapBpm;
    }

    // try to snap to a 1/12 Bpm
    // This covers all other sorts of typical multipliers
    snapBpm = trySnap(minBpm, centerBpm, maxBpm, 12.0);
    if (snapBpm) {
        return *snapBpm;
    }

    // else give up and use the original BPM value.
    return centerBpm;
}

// static
QVector<mixxx::audio::FramePos> BeatUtils::getBeats(
        const QVector<BeatUtils::ConstRegion>& constantRegions) {
    QVector<mixxx::audio::FramePos> beats;
    for (int i = 0; i < constantRegions.size() - 1; ++i) {
        mixxx::audio::FramePos beat = constantRegions[i].firstBeat;
        constexpr double epsilon = 100; // Protection against tiny beats due rounding
        while (beat < constantRegions[i + 1].firstBeat - epsilon) {
            beats.append(beat);
            beat += constantRegions[i].beatLength;
        }
    }
    if (constantRegions.size() > 0) {
        beats.append(constantRegions.last().firstBeat);
    }
    return beats;
}

// static
mixxx::audio::FramePos BeatUtils::adjustPhase(
        mixxx::audio::FramePos firstBeat,
        mixxx::Bpm bpm,
        mixxx::audio::SampleRate sampleRate,
        const QVector<mixxx::audio::FramePos>& beats) {
    if (!bpm.isValid()) {
        return firstBeat;
    }

    const double beatLength = 60 * sampleRate / bpm.value();
    const mixxx::audio::FramePos startOffset =
            mixxx::audio::FramePos(fmod(firstBeat.value(), beatLength));
    mixxx::audio::FrameDiff_t offsetAdjust = 0;
    double offsetAdjustCount = 0;
    for (const auto& beat : beats) {
        mixxx::audio::FrameDiff_t offset = fmod(beat - startOffset, beatLength);
        if (offset > beatLength / 2) {
            offset -= beatLength;
        }
        if (abs(offset) < (kMaxSecsPhaseError * sampleRate)) {
            offsetAdjust += offset;
            offsetAdjustCount++;
        }
    }
    offsetAdjust /= offsetAdjustCount;
    qDebug() << "adjusting phase by" << offsetAdjust;
    DEBUG_ASSERT(abs(offsetAdjust) < (kMaxSecsPhaseError * sampleRate));

    return firstBeat + offsetAdjust;
}

// static
mixxx::audio::FramePos BeatUtils::kickGridNearBpm(
        const TrackPointer& pTrack, mixxx::Bpm bpm, mixxx::Bpm* pFittedBpm) {
    const ConstWaveformPointer pWaveform = pTrack->getWaveform();
    const double sampleRate = pTrack->getSampleRate().toDouble();
    if (!pWaveform || !bpm.isValid() || sampleRate <= 0) {
        return mixxx::audio::kInvalidFramePos;
    }
    const int dataSize = pWaveform->getDataSize();
    const double framesPerPoint = pWaveform->getAudioVisualRatio();
    if (dataSize < 8 || pWaveform->getCompletion() < dataSize || framesPerPoint <= 0) {
        return mixxx::audio::kInvalidFramePos;
    }
    const int points = dataSize / 2;
    // Where the bass rises (the attacks of the kicks)
    std::vector<double> rise(points, 0.0);
    for (int point = 1; point < points; ++point) {
        const double now = std::max(pWaveform->getLow(2 * point), pWaveform->getLow(2 * point + 1));
        const double before = std::max(
                pWaveform->getLow(2 * point - 2), pWaveform->getLow(2 * point - 1));
        rise[point] = std::max(0.0, now - before);
    }
    // How well a grid (beat length and start, in waveform points) falls on
    // the bass attacks between 10 % and 90 % of the track. The work is
    // bounded whatever the length of the track or the waveform resolution:
    // up to 400 beats spread over the track and up to 200 starts per beat.
    const int first = static_cast<int>(points * 0.1);
    const int last = static_cast<int>(points * 0.9);
    const auto scoreAt = [&](double beatPoints, double start) {
        const double from = start + std::ceil((first - start) / beatPoints) * beatPoints;
        const int beatCount = static_cast<int>((last - from) / beatPoints);
        if (beatCount <= 0) {
            return 0.0;
        }
        const int every = std::max(1, beatCount / 400);
        double score = 0.0;
        for (int beat = 0; beat < beatCount; beat += every) {
            const int point = std::clamp(
                    static_cast<int>(from + beat * beatPoints + 0.5), 1, points - 2);
            score += rise[point] + 0.5 * (rise[point - 1] + rise[point + 1]);
        }
        return score;
    };
    const auto fit = [&](double beatPoints, double* pStart) {
        const double step = std::max(1.0, beatPoints / 200.0);
        double bestScore = -1.0;
        for (double start = 0.0; start < beatPoints; start += step) {
            const double score = scoreAt(beatPoints, start);
            if (score > bestScore) {
                bestScore = score;
                *pStart = start;
            }
        }
        // Then point by point around the best start
        const double coarse = *pStart;
        for (double start = coarse - step; start <= coarse + step; start += 0.5) {
            const double score = scoreAt(beatPoints, start < 0.0 ? start + beatPoints : start);
            if (score > bestScore) {
                bestScore = score;
                *pStart = start < 0.0 ? start + beatPoints : start;
            }
        }
        return bestScore;
    };
    const auto beatPointsOf = [&](double value) {
        return 60.0 * sampleRate / value / framesPerPoint;
    };
    // The given BPM, or the exact tempo next to it (a BPM written rounded
    // in the tags) when that one stays on the kicks clearly better: in
    // steps of 0.05 BPM, then 0.01 around the best
    double start = 0.0;
    const double givenScore = fit(beatPointsOf(bpm.value()), &start);
    double bestBpm = bpm.value();
    double bestStart = start;
    double bestScore = givenScore;
    const auto tryBpm = [&](double value) {
        double candidateStart = 0.0;
        const double score = fit(beatPointsOf(value), &candidateStart);
        if (score > bestScore) {
            bestScore = score;
            bestBpm = value;
            bestStart = candidateStart;
        }
    };
    for (double value = bpm.value() * 0.985; value <= bpm.value() * 1.015; value += 0.05) {
        tryBpm(value);
    }
    const double coarseBpm = bestBpm;
    for (double value = coarseBpm - 0.04; value <= coarseBpm + 0.04; value += 0.01) {
        tryBpm(value);
    }
    if (givenScore >= 0.97 * bestScore) {
        bestBpm = bpm.value();
        bestStart = start;
    }
    if (pFittedBpm) {
        *pFittedBpm = mixxx::Bpm(std::round(bestBpm * 100.0) / 100.0);
    }
    return mixxx::audio::FramePos(std::round(bestStart * framesPerPoint));
}

namespace {

// Smart cues: the roles of the cues, their labels and the colors they
// prefer (from the vivid hot cue palette), in order
struct SmartCueRole {
    const char* label;
    std::array<mixxx::RgbColor::code_t, 3> colors;
};
// Every role has its own color, never shared with another role: a part of
// the track (TrackSense), its cue marker and its pad have the same color
// (the 8 citrus colors of TRACK IDJ; roles of the same family share a color
// and a track never repeats one: the next free citrus color is taken)
const SmartCueRole kRoleIntro{"Intro", {0x9DFF00, 0x9DFF00, 0x9DFF00}};
const SmartCueRole kRoleMelody{"Melodia", {0x00E5FF, 0x00E5FF, 0x00E5FF}};
const SmartCueRole kRoleVocal{"Vocal", {0xFF2D95, 0xFF2D95, 0xFF2D95}};
const SmartCueRole kRoleBreak{"Break", {0x3D7BFF, 0x3D7BFF, 0x3D7BFF}};
const SmartCueRole kRoleBreakdown{"Breakdown", {0x3D7BFF, 0x3D7BFF, 0x3D7BFF}};
const SmartCueRole kRoleBuild{"Build", {0xFFF200, 0xFFF200, 0xFFF200}};
const SmartCueRole kRoleDrop{"Drop", {0xFF2A2A, 0xFF2A2A, 0xFF2A2A}};
const SmartCueRole kRoleBridge{"Bridge", {0xB04BFF, 0xB04BFF, 0xB04BFF}};
const SmartCueRole kRoleInstrumental{"Instrumental", {0x00E5FF, 0x00E5FF, 0x00E5FF}};
const SmartCueRole kRoleGroove{"Groove", {0x9DFF00, 0x9DFF00, 0x9DFF00}};
const SmartCueRole kRoleOutro{"Outro", {0xFF8C00, 0xFF8C00, 0xFF8C00}};
const SmartCueRole kRoleEnd{"Fim", {0xB04BFF, 0xB04BFF, 0xB04BFF}};
// Labels of the first version of the smart cues
const std::array<const char*, 3> kOldSmartLabels{"Entrada", "Saída", "Seção"};

bool isSmartCue(const CuePointer& pCue) {
    if (pCue->getHotCue() == Cue::kNoHotCue) {
        return false;
    }
    const QString label = pCue->getLabel();
    for (const SmartCueRole* pRole : {&kRoleIntro,
                 &kRoleMelody,
                 &kRoleVocal,
                 &kRoleBreak,
                 &kRoleBreakdown,
                 &kRoleBridge,
                 &kRoleInstrumental,
                 &kRoleBuild,
                 &kRoleDrop,
                 &kRoleGroove,
                 &kRoleOutro,
                 &kRoleEnd}) {
        if (label == QString::fromUtf8(pRole->label)) {
            return true;
        }
    }
    for (const char* pOld : kOldSmartLabels) {
        if (label == QString::fromUtf8(pOld)) {
            return true;
        }
    }
    return false;
}

} // namespace

// static
// static
int BeatUtils::trackEnergy(const ConstWaveformPointer& pWaveform, double bpm) {
    if (!pWaveform) {
        return 0;
    }
    const int dataSize = pWaveform->getDataSize();
    const double framesPerPoint = pWaveform->getAudioVisualRatio();
    if (dataSize < 1000 || pWaveform->getCompletion() < dataSize || framesPerPoint <= 0) {
        return 0;
    }
    const int points = dataSize / 2;
    std::vector<double> all(points);
    std::vector<double> low(points);
    std::vector<double> high(points);
    for (int point = 0; point < points; ++point) {
        all[point] = std::max(pWaveform->getAll(2 * point), pWaveform->getAll(2 * point + 1));
        low[point] = std::max(pWaveform->getLow(2 * point), pWaveform->getLow(2 * point + 1));
        high[point] = std::max(pWaveform->getHigh(2 * point), pWaveform->getHigh(2 * point + 1));
    }
    // The body of the track: the points above a third of the loud level
    // (the 90th percentile), without the silence and the quiet breaks
    std::vector<double> sorted = all;
    std::nth_element(sorted.begin(), sorted.begin() + points * 9 / 10, sorted.end());
    const double loud = std::max(1.0, sorted[points * 9 / 10]);
    // About 40 ms between two points compared for the hit of the bass
    const double pointsPerSecond = 44100.0 / framesPerPoint;
    const int lag = std::max(1, static_cast<int>(pointsPerSecond * 0.04));
    double bodyLevel = 0;
    double bodyHigh = 0;
    double punch = 0;
    int body = 0;
    for (int point = lag; point < points; ++point) {
        if (all[point] < loud / 3) {
            continue;
        }
        bodyLevel += all[point];
        bodyHigh += high[point];
        punch += std::max(0.0, low[point] - low[point - lag]);
        ++body;
    }
    if (body < points / 10) {
        return 1;
    }
    bodyLevel /= body;
    bodyHigh /= body;
    punch /= body;
    const auto unit = [](double value) {
        return std::clamp(value, 0.0, 1.0);
    };
    const double loudness = unit((bodyLevel - 70.0) / 130.0);
    const double hits = unit(punch / (0.12 * bodyLevel));
    const double brightness = unit(bodyHigh / bodyLevel / 0.7);
    const double tempo = bpm > 0 ? unit((bpm - 80.0) / 70.0) : 0.5;
    // How much of the track is loud: long quiet parts lower the energy
    const double share = unit(static_cast<double>(body) / points / 0.8);
    const double score = 0.35 * loudness + 0.25 * hits + 0.12 * brightness +
            0.18 * tempo + 0.10 * share;
    return std::clamp(static_cast<int>(std::lround(1.0 + 9.0 * score)), 1, 10);
}

namespace {
const QString kBarStartByHand = QStringLiteral("bar_start=1");
const QString kWholeTrackAligned = QStringLiteral("align_all=1");
} // namespace

bool BeatUtils::isBarStartByHand(const mixxx::BeatsPointer& pBeats) {
    return pBeats && pBeats->getSubVersion().split(QChar('|')).contains(kBarStartByHand);
}

mixxx::BeatsPointer BeatUtils::withBarStartByHand(const mixxx::BeatsPointer& pBeats) {
    if (isBarStartByHand(pBeats)) {
        return pBeats;
    }
    const QString subVersion = pBeats->getSubVersion();
    return pBeats->withSubVersion(
            subVersion.isEmpty() ? kBarStartByHand : subVersion + QChar('|') + kBarStartByHand);
}

// static
bool BeatUtils::isWholeTrackAligned(const mixxx::BeatsPointer& pBeats) {
    return pBeats && pBeats->getSubVersion().split(QChar('|')).contains(kWholeTrackAligned);
}

namespace {

constexpr SINT kAlignChunkFrames = 16384;

mixxx::AudioSourcePointer openStereo(const TrackPointer& pTrack) {
    mixxx::AudioSource::OpenParams params;
    params.setChannelCount(mixxx::audio::ChannelCount::stereo());
    mixxx::AudioSourcePointer pAudioSource = SoundSourceProxy(pTrack).openAudioSource(params);
    if (pAudioSource && pAudioSource->getSignalInfo().getChannelCount() != 2) {
        pAudioSource = mixxx::AudioSourceStereoProxy::create(pAudioSource, kAlignChunkFrames);
    }
    return pAudioSource;
}

/// The frames from..to of the track through the filters of the bands
void readBands(const mixxx::AudioSourcePointer& pAudioSource,
        SINT from,
        SINT to,
        gridalign::Bands* pBands,
        const std::function<bool()>& wanted) {
    const auto silence = [](int) { return 0.0; };
    const mixxx::IndexRange all = pAudioSource->frameIndexRange();
    const SINT first = std::clamp(all.start(), from, to);
    pBands->process(static_cast<int>(first - from), silence);
    mixxx::SampleBuffer buffer(kAlignChunkFrames * 2);
    mixxx::IndexRange remaining =
            mixxx::IndexRange::between(first, std::clamp(all.end(), first, to));
    while (!remaining.empty() && (!wanted || wanted())) {
        const auto chunk = remaining.splitAndShrinkFront(
                std::min(kAlignChunkFrames, remaining.length()));
        const auto frames = pAudioSource->readSampleFrames(mixxx::WritableSampleFrames(
                chunk, mixxx::SampleBuffer::WritableSlice(buffer)));
        const auto range = frames.frameIndexRange();
        // A piece that cannot be read stays silent: what follows keeps its place
        const SINT before = range.empty() ? chunk.length() : range.start() - chunk.start();
        pBands->process(static_cast<int>(before), silence);
        const CSAMPLE* pData = frames.readableData();
        pBands->process(static_cast<int>(range.length()), [pData](int i) {
            return 0.5 * (pData[2 * i] + pData[2 * i + 1]);
        });
        pBands->process(static_cast<int>(chunk.length() - before - range.length()), silence);
    }
}

struct TrackBands {
    QString file;
    double sampleRate = 0.0;
    double hop = 1.0;
    double rate = 1.0;
    std::vector<float> low;
    std::vector<float> high;
};

/// The bands of the whole track. The last tracks are kept: the second ALIGN
/// on a track does not read its file again. Stops with null as soon as it is
/// not `wanted` any more.
std::shared_ptr<const TrackBands> bandsOf(const TrackPointer& pTrack,
        const gridattack::Run& run,
        int threads,
        const std::function<bool()>& wanted = nullptr) {
    static QMutex s_mutex;
    static std::deque<std::shared_ptr<const TrackBands>> s_last;
    constexpr std::size_t kKept = 6;
    const QFileInfo info(pTrack->getLocation());
    const QString file = QStringLiteral("%1|%2|%3")
                                 .arg(info.filePath(),
                                         QString::number(info.size()),
                                         QString::number(info.lastModified().toMSecsSinceEpoch()));
    {
        const QMutexLocker locker(&s_mutex);
        for (const auto& pBands : s_last) {
            if (pBands->file == file) {
                return pBands;
            }
        }
    }
    const mixxx::AudioSourcePointer pFirst = openStereo(pTrack);
    if (!pFirst) {
        return nullptr;
    }
    const double sampleRate = pFirst->getSignalInfo().getSampleRate().toDouble();
    if (sampleRate <= 0) {
        return nullptr;
    }
    gridalign::Bands bands(sampleRate);
    const SINT hop = bands.hop();
    const SINT end = pFirst->frameIndexRange().end();
    // Read in parts at the same time, each one started a second early
    const SINT early = static_cast<SINT>(bands.rate()) * hop;
    const int parts = end > 60 * sampleRate ? std::max(1, threads) : 1;
    std::vector<gridalign::Bands> pieces(parts, gridalign::Bands(sampleRate));
    std::atomic<bool> failed{false};
    run(parts, [&](int part) {
        const SINT from = end / hop * part / parts * hop;
        const SINT to = part + 1 == parts ? end : end / hop * (part + 1) / parts * hop;
        const mixxx::AudioSourcePointer pSource = part == 0 ? pFirst : openStereo(pTrack);
        if (!pSource || pSource->frameIndexRange().end() != end) {
            failed = true;
            return;
        }
        readBands(pSource, part == 0 ? 0 : from - early, to, &pieces[part], wanted);
    });
    if (failed || (wanted && !wanted())) {
        return nullptr;
    }
    for (int part = 0; part < parts; ++part) {
        bands.append(pieces[part], part == 0 ? 0 : static_cast<int>(early / hop));
    }
    pieces.clear();
    const std::vector<double> low = bands.low();
    auto pBands = std::make_shared<TrackBands>();
    pBands->file = file;
    pBands->sampleRate = sampleRate;
    pBands->hop = static_cast<double>(hop);
    pBands->rate = bands.rate();
    pBands->low.assign(low.begin(), low.end());
    pBands->high.assign(bands.high().begin(), bands.high().end());
    const QMutexLocker locker(&s_mutex);
    std::erase_if(s_last, [&](const auto& pOther) { return pOther->file == file; });
    s_last.push_front(pBands);
    if (s_last.size() > kKept) {
        s_last.pop_back();
    }
    return pBands;
}

} // namespace

// static
void BeatUtils::prepareAlign(const TrackPointer& pTrack, const std::function<bool()>& wanted) {
    if (!pTrack || !wanted()) {
        return;
    }
    QElapsedTimer timer;
    timer.start();
    if (bandsOf(pTrack, gridattack::oneByOne, 1, wanted)) {
        qInfo().noquote() << QStringLiteral("ALIGN: musica do deck pronta em %1 ms")
                                     .arg(timer.elapsed());
    }
}

// static
mixxx::BeatsPointer BeatUtils::alignWholeTrack(const TrackPointer& pTrack,
        const mixxx::BeatsPointer& pBeats,
        mixxx::audio::FramePos pointed) {
    if (!pTrack || !pBeats || !pointed.isValid()) {
        return nullptr;
    }
    QElapsedTimer timer;
    timer.start();
    // On a few cores, below everything that plays or draws
    const int threads = std::clamp(QThread::idealThreadCount() / 2, 1, 4);
    QThreadPool pool;
    pool.setMaxThreadCount(threads);
    pool.setThreadPriority(QThread::LowPriority);
    const gridattack::Run run = [&](int count, const std::function<void(int)>& piece) {
        std::atomic<int> next{0};
        const auto work = [&]() {
            for (int i = next++; i < count; i = next++) {
                piece(i);
            }
        };
        for (int i = 1; i < std::min(threads, count); ++i) {
            pool.start(work);
        }
        work();
        pool.waitForDone();
    };
    const std::shared_ptr<const TrackBands> pBands = bandsOf(pTrack, run, threads);
    if (!pBands || std::abs(pBands->sampleRate - pBeats->getSampleRate().toDouble()) > 0.5) {
        return nullptr;
    }
    const qint64 readTime = timer.elapsed();
    const double sampleRate = pBands->sampleRate;
    const std::vector<double> low(pBands->low.begin(), pBands->low.end());
    const std::vector<double> high(pBands->high.begin(), pBands->high.end());
    const double hop = pBands->hop;
    const double trackFrames = low.size() * hop;
    std::vector<double> old;
    for (auto it = pBeats->iteratorFrom(mixxx::audio::kStartFramePos);
            it != pBeats->cend() && it->value() < trackFrames;
            ++it) {
        old.push_back(it->value() / hop);
    }
    const gridalign::Result result =
            gridalign::align(low, high, pBands->rate, old, pointed.value() / hop, run);
    if (result.lines.empty()) {
        return nullptr;
    }
    // From the first 1 of a bar: the bars are counted from the first marker
    std::size_t first = result.anchor % 4;
    while (first < result.lines.size() && result.lines[first] < 0.0) {
        first += 4;
    }
    if (first + 32 > result.lines.size()) {
        return nullptr;
    }
    QString subVersion = pBeats->getSubVersion();
    if (!isWholeTrackAligned(pBeats)) {
        subVersion += (subVersion.isEmpty() ? QString() : QStringLiteral("|")) + kWholeTrackAligned;
    }
    mixxx::BeatsPointer pAligned;
    if (result.constant) {
        pAligned = mixxx::Beats::fromConstTempo(pBeats->getSampleRate(),
                mixxx::audio::FramePos(result.lines[first] * hop).toNearestFrameBoundary(),
                mixxx::Bpm(60.0 * sampleRate / (result.length * hop)),
                subVersion);
    } else {
        QVector<mixxx::audio::FramePos> positions;
        positions.reserve(static_cast<int>(result.lines.size()));
        for (std::size_t i = first; i < result.lines.size(); ++i) {
            const auto position =
                    mixxx::audio::FramePos(result.lines[i] * hop).toNearestFrameBoundary();
            if (!positions.isEmpty() && position <= positions.back()) {
                return nullptr;
            }
            positions.append(position);
        }
        pAligned = mixxx::Beats::fromBeatPositions(
                pBeats->getSampleRate(), positions, subVersion);
    }
    if (!pAligned) {
        return nullptr;
    }
    const auto one = pAligned->findClosestBeat(
            mixxx::audio::FramePos(result.lines[result.anchor] * hop));
    qInfo().noquote() << QStringLiteral(
            "ALIGN: 1 do compasso em %1 s (clique em %2 s, %3), grade %4 de %5 batidas, "
            "%6 medidas na bateria, distancia %7 ms, em %8 ms (leitura %9 ms), "
            "%10 trechos acertados")
                                 .arg(QString::number(one.value() / sampleRate, 'f', 4),
                                         QString::number(pointed.value() / sampleRate, 'f', 4),
                                         result.kick ? QStringLiteral("no bumbo")
                                                     : QStringLiteral("sem bumbo ali"),
                                         result.constant ? QStringLiteral("reta")
                                                         : QStringLiteral("flexivel"),
                                         QString::number(result.lines.size()),
                                         QString::number(result.measured),
                                         QString::number(
                                                 result.miss * 1000.0 / pBands->rate, 'f', 2),
                                         QString::number(timer.elapsed()),
                                         QString::number(readTime),
                                         QString::number(result.moved));
    return pAligned;
}

// static
QHash<int, double> BeatUtils::nearestSmartCueBeats(const TrackPointer& pTrack) {
    QHash<int, double> result = smartCueBeats(pTrack);
    for (double& number : result) {
        number = std::round(number);
    }
    return result;
}

bool BeatUtils::placeSmartCues(const TrackPointer& pTrack,
        const QString& group,
        bool redoSmartCues,
        SmartStructure* pStructure) {
    // Never over the cues of the DJ: they stay as they are and the smart
    // cues take the free pads. Smart cues of an older version of the
    // analysis are redone, unless the DJ added cues to them. The structure of the track (phrases, mix in and
    // mix out) is analysed in any case.
    constexpr int kMaxCues = 8;
    int djHotcues = 0;
    std::vector<double> djPositions;
    std::array<bool, kMaxCues> padTaken{};
    QList<CuePointer> smartCues;
    for (const CuePointer& pCue : pTrack->getCuePoints()) {
        if (pCue->getHotCue() == Cue::kNoHotCue) {
            continue;
        }
        if (isSmartCue(pCue)) {
            smartCues << pCue;
        } else {
            ++djHotcues;
            const int pad = pCue->getHotCue() - mixxx::kFirstHotCueIndex;
            if (pad >= 0 && pad < kMaxCues) {
                padTaken[pad] = true;
            }
            if (pCue->getPosition().isValid()) {
                djPositions.push_back(pCue->getPosition().value());
            }
        }
    }
    const int freePads = static_cast<int>(
            std::count(padTaken.begin(), padTaken.end(), false));
    // With cues of the DJ only once per track (redoSmartCues): a smart cue
    // the DJ removed does not come back at every load
    const bool keepCues = freePads == 0 ||
            (djHotcues > 0 && !(pStructure && pStructure->justPlaced) &&
                    (!smartCues.isEmpty() || !redoSmartCues)) ||
            (!smartCues.isEmpty() && !redoSmartCues);
    const mixxx::BeatsPointer pBeats = pTrack->getBeats();
    const ConstWaveformPointer pWaveform = pTrack->getWaveform();
    if (!pBeats || !pWaveform) {
        return false;
    }
    const int dataSize = pWaveform->getDataSize();
    if (dataSize < 8 || pWaveform->getCompletion() < dataSize) {
        return false;
    }
    if (pTrack->getEnergy() <= 0) {
        const int energy = trackEnergy(pWaveform, pTrack->getBpm());
        if (energy > 0) {
            pTrack->setEnergy(energy);
            qInfo().noquote() << QStringLiteral("Energia de %1: %2").arg(group).arg(energy);
        }
    }
    const double framesPerPoint = pWaveform->getAudioVisualRatio();
    const int points = dataSize / 2;
    const double sampleRate = pTrack->getSampleRate().toDouble();
    if (framesPerPoint <= 0 || sampleRate <= 0) {
        return true;
    }
    const auto trackEnd = mixxx::audio::FramePos(points * framesPerPoint);

    // The beats of the whole track, read only: the grid and the BPM of the
    // track are never changed here
    std::vector<double> beats;
    // Beats from the first marker to beats[0] (the grid counts its bars
    // from the first marker)
    int firstIndex = 0;
    const auto firstMarker = pBeats->cfirstmarker();
    for (auto it = pBeats->iteratorFrom(mixxx::audio::kStartFramePos);
            it != pBeats->cend() && *it < trackEnd;
            ++it) {
        if (it->value() >= 0) {
            if (beats.empty()) {
                firstIndex = static_cast<int>(it - firstMarker);
            }
            beats.push_back(it->value());
        }
    }
    const int beatCount = static_cast<int>(beats.size());
    if (beatCount < 96) {
        qInfo().noquote() << QStringLiteral("Cues inteligentes de %1: musica curta demais (%2 batidas)")
                                     .arg(group, QString::number(beatCount));
        return true;
    }
    const auto beatLength = [&](int beat) {
        return beat + 1 < beatCount ? beats[beat + 1] - beats[beat] : beats[beat] - beats[beat - 1];
    };

    // Each beat in five measures (the waveform bands: bass < 600 Hz, mids
    // 600 Hz - 4 kHz where the voices are, highs > 4 kHz):
    // - kLow: bass level (kick and bass line)
    // - kMid, kHigh, kAll: level of the mids, the highs and the whole sound
    // - kKick: the hit of the kick on the beat, the bass right after the
    //   beat against right before it. A bass line holds its level, a kick
    //   hits: drums are told apart from bass and from instruments.
    const auto lowAt = [&pWaveform](int point) {
        return static_cast<double>(std::max(
                pWaveform->getLow(2 * point), pWaveform->getLow(2 * point + 1)));
    };
    enum Band { kLow, kMid, kHigh, kAll, kKick, kBands };
    std::array<std::vector<double>, kBands> beatLevel;
    for (auto& level : beatLevel) {
        level.assign(beatCount, 0.0);
    }
    for (int beat = 0; beat < beatCount; ++beat) {
        const int from = std::clamp(static_cast<int>(beats[beat] / framesPerPoint), 0, points - 1);
        const int to = std::clamp(static_cast<int>((beats[beat] + beatLength(beat)) / framesPerPoint),
                from + 1,
                points);
        std::array<double, kBands> sum{};
        for (int point = from; point < to; ++point) {
            sum[kLow] += lowAt(point);
            sum[kMid] += std::max(pWaveform->getMid(2 * point), pWaveform->getMid(2 * point + 1));
            sum[kHigh] += std::max(pWaveform->getHigh(2 * point), pWaveform->getHigh(2 * point + 1));
            sum[kAll] += std::max(pWaveform->getAll(2 * point), pWaveform->getAll(2 * point + 1));
        }
        for (int band = kLow; band <= kAll; ++band) {
            beatLevel[band][beat] = sum[band] / (to - from);
        }
        const int window = std::max(2, static_cast<int>(0.12 * beatLength(beat) / framesPerPoint));
        double hit = 0.0;
        for (int point = from; point < std::min(points, from + window); ++point) {
            hit = std::max(hit, lowAt(point));
        }
        double before = 0.0;
        int count = 0;
        for (int point = std::max(0, from - window); point < from; ++point) {
            before += lowAt(point);
            ++count;
        }
        beatLevel[kKick][beat] = std::max(0.0, hit - (count > 0 ? before / count : hit));
    }
    // Relative to the loud parts of the track (95th percentile)
    for (auto& level : beatLevel) {
        std::vector<double> sorted = level;
        std::sort(sorted.begin(), sorted.end());
        const double top = std::max(1.0, sorted[static_cast<std::size_t>(sorted.size() * 0.95)]);
        for (double& value : level) {
            value = std::min(1.2, value / top);
        }
    }
    const auto beatMean = [&beatLevel, beatCount](int band, int from, int to) {
        from = std::max(0, from);
        to = std::min(beatCount, to);
        if (to <= from) {
            return 0.0;
        }
        double sum = 0.0;
        for (int beat = from; beat < to; ++beat) {
            sum += beatLevel[band][beat];
        }
        return sum / (to - from);
    };

    // The "1" of the bars, counted like Serato and Traktor count from their
    // downbeat marker: the parts of a track (kick in or out, a new
    // instrument, the voice) start on the 1, so of the 4 beats of a bar the
    // one with the most changes is the 1. The grid's own count is kept
    // when the music does not tell.
    std::vector<double> beatChange(beatCount, 0.0);
    for (int beat = 4; beat + 4 <= beatCount; ++beat) {
        beatChange[beat] =
                1.5 * std::abs(beatMean(kKick, beat, beat + 4) - beatMean(kKick, beat - 4, beat)) +
                std::abs(beatMean(kLow, beat, beat + 4) - beatMean(kLow, beat - 4, beat)) +
                0.7 * std::abs(beatMean(kMid, beat, beat + 4) - beatMean(kMid, beat - 4, beat)) +
                0.7 * std::abs(beatMean(kHigh, beat, beat + 4) - beatMean(kHigh, beat - 4, beat));
    }
    std::array<double, 4> downbeatScore{};
    for (int beat = 5; beat + 5 <= beatCount; ++beat) {
        // Only the sharp changes: a beat that stands out of its neighbours
        const double peak = beatChange[beat] - 0.5 * (beatChange[beat - 1] + beatChange[beat + 1]);
        if (peak > 0.0) {
            downbeatScore[beat % 4] += peak;
        }
    }
    // Where the kick starts playing, beat by beat: the first kick of a run
    // (6 of the next 8 beats with a kick) after 2 beats or more without kick
    // (the start of the track, a break, the end of a build up). Like Serato,
    // rekordbox and Traktor, the cue goes on that kick itself, never on the
    // bar or the phrase after it.
    const auto kickOnBeat = [&](int beat) {
        return beat >= 0 && beat < beatCount && beatLevel[kKick][beat] >= 0.25;
    };
    const auto kicksIn = [&](int from, int to) {
        int count = 0;
        for (int beat = std::max(0, from); beat < std::min(beatCount, to); ++beat) {
            count += kickOnBeat(beat) ? 1 : 0;
        }
        return count;
    };
    std::vector<int> kickReturns;
    for (int beat = 0; beat + 8 <= beatCount; ++beat) {
        if (kickOnBeat(beat) && kicksIn(beat, beat + 8) >= 6 && kicksIn(beat - 2, beat) == 0) {
            kickReturns.push_back(beat);
        }
    }
    const int firstKickBeat = kickReturns.empty() ? -1 : kickReturns.front();

    const int gridDownbeat = (((-firstIndex) % 4) + 4) % 4;
    int downbeat = gridDownbeat;
    if (isBarStartByHand(pBeats)) {
        // The DJ chose the 1 with the red button of the grid: it stays
    } else if (firstKickBeat >= 0) {
        // The drums come in on the 1 of the bar
        downbeat = firstKickBeat % 4;
    } else {
        const auto best = std::max_element(downbeatScore.begin(), downbeatScore.end());
        double second = 0.0;
        for (int i = 0; i < 4; ++i) {
            if (i != best - downbeatScore.begin()) {
                second = std::max(second, downbeatScore[i]);
            }
        }
        if (*best > 1.2 * second) {
            downbeat = static_cast<int>(best - downbeatScore.begin());
        }
    }
    // Like the AutoGrid of Traktor: the grid marker goes on the 1 of the
    // music, so the bars of the grid (the wide lines of the waveform, the
    // beat count of sync and of the loops) start where the music starts its
    // bars. Only the first marker changes: every beat stays where it is.
    bool gridPinned = false;
    if (downbeat != gridDownbeat && downbeat < beatCount) {
        const auto anchor = mixxx::audio::FramePos(beats[downbeat]);
        mixxx::BeatsPointer pPinned;
        if (pBeats->hasConstantTempo()) {
            const mixxx::Bpm bpm = pBeats->getBpmInRange(
                    mixxx::audio::kStartFramePos, trackEnd);
            if (bpm.isValid()) {
                pPinned = mixxx::Beats::fromConstTempo(pBeats->getSampleRate(),
                        anchor,
                        bpm,
                        pBeats->getSubVersion());
            }
        } else {
            QVector<mixxx::audio::FramePos> positions;
            positions.reserve(beatCount - downbeat);
            for (int beat = downbeat; beat < beatCount; ++beat) {
                positions.append(mixxx::audio::FramePos(beats[beat]));
            }
            pPinned = mixxx::Beats::fromBeatPositions(
                    pBeats->getSampleRate(), positions, pBeats->getSubVersion());
        }
        if (pPinned && pTrack->trySetBeats(pPinned)) {
            gridPinned = true;
        }
    }

    // The bars: the beat each one starts on (its 1) and its levels
    std::vector<int> barBeat;
    for (int beat = downbeat; beat < beatCount; beat += 4) {
        barBeat.push_back(beat);
    }
    const int barCount = static_cast<int>(barBeat.size());
    if (barCount < 24) {
        return true;
    }
    std::array<std::vector<double>, kBands> bar;
    for (int band = 0; band < kBands; ++band) {
        bar[band].assign(barCount, 0.0);
        for (int b = 0; b < barCount; ++b) {
            bar[band][b] = beatMean(band, barBeat[b], barBeat[b] + 4);
        }
    }
    const auto meanOf = [&bar, barCount](int band, int from, int to) {
        from = std::max(0, from);
        to = std::min(barCount, to);
        if (to <= from) {
            return 0.0;
        }
        double sum = 0.0;
        for (int b = from; b < to; ++b) {
            sum += bar[band][b];
        }
        return sum / (to - from);
    };
    const auto rise = [&](int band, int b, int span) {
        return meanOf(band, b, b + span) - meanOf(band, b - span, b);
    };
    // How much the track changes at the start of a bar: 4 bars after
    // against 4 bars before, the drums counting most
    const auto changeAt = [&](int b) {
        return 1.5 * std::abs(rise(kKick, b, 4)) + std::abs(rise(kLow, b, 4)) +
                0.5 * std::abs(rise(kMid, b, 4)) + 0.5 * std::abs(rise(kHigh, b, 4)) +
                0.5 * std::abs(rise(kAll, b, 4));
    };

    // Where the phrases (8 bars) start: of the 8 possible bars, the one
    // whose phrase boundaries carry the biggest changes
    int phase = 0;
    double bestScore = -1.0;
    for (int offset = 0; offset < 8; ++offset) {
        double score = 0.0;
        for (int b = offset + 8; b + 4 <= barCount; b += 8) {
            score += changeAt(b);
        }
        if (score > bestScore) {
            bestScore = score;
            phase = offset;
        }
    }
    const auto onPhrase = [phase](int b) {
        return (((b - phase) % 8) + 8) % 8 == 0;
    };
    // A change found a bar or two away from a 4 bar boundary of the
    // phrases goes onto it, unless the change itself is much bigger there
    const auto snapToPhrase = [&](int b) {
        int best = b;
        double bestValue = -1.0;
        for (int candidate = b - 2; candidate <= b + 2; ++candidate) {
            if (candidate < 0 || candidate >= barCount ||
                    (((candidate - phase) % 4) + 4) % 4 != 0) {
                continue;
            }
            const double value = changeAt(candidate) * (onPhrase(candidate) ? 1.3 : 1.0);
            if (value > bestValue) {
                bestValue = value;
                best = candidate;
            }
        }
        // Never past the last bar (a silent track has no first sound)
        return std::clamp(changeAt(b) > 1.6 * bestValue ? b : best, 0, barCount - 1);
    };

    // Drums: the kick hits over two bars
    const auto drumsOn = [&](int b) {
        return meanOf(kKick, b, b + 2) >= 0.4;
    };
    // Music without drums: instruments, pads, a melody or a voice playing
    const auto musicOn = [&](int b) {
        return meanOf(kAll, b, b + 2) >= 0.3 || meanOf(kMid, b, b + 2) >= 0.35;
    };
    int firstSound = 0;
    while (firstSound < barCount - 1 && !musicOn(firstSound) && !drumsOn(firstSound)) {
        ++firstSound;
    }
    // The bar of a beat
    const auto barOf = [&](int beat) {
        return std::clamp((beat - downbeat) / 4, 0, barCount - 1);
    };
    int firstKick = 0;
    if (firstKickBeat >= downbeat) {
        firstKick = barOf(firstKickBeat);
    } else {
        while (firstKick < barCount && !(drumsOn(firstKick) && drumsOn(firstKick + 2))) {
            ++firstKick;
        }
    }
    // The kick that comes back nearest to a bar (4 bars or less away)
    const auto kickReturnNear = [&](int b) {
        int found = -1;
        for (const int beat : kickReturns) {
            const int distance = std::abs(beat - barBeat[b]);
            if (distance <= 16 && (found < 0 || distance < std::abs(found - barBeat[b]))) {
                found = beat;
            }
        }
        return found;
    };
    int lastKick = barCount - 1;
    while (lastKick > firstKick && meanOf(kKick, lastKick, lastKick + 1) < 0.35) {
        --lastKick;
    }
    const bool hasDrums = firstKick < barCount && lastKick - firstKick >= 16;

    // The bars where the mix in and the mix out start
    int introBar = -1;
    int outroBar = -1;

    struct Candidate {
        int bar;
        const SmartCueRole* role;
        double priority;
        // The beat of its kick, when it starts on one (else the 1 of bar)
        int beat = -1;
        // Its color (TrackSense), else the color of its role
        int color = -1;
    };
    std::vector<Candidate> candidates;
    std::vector<std::pair<int, double>> drops;
    std::vector<std::pair<int, double>> breaks;
    int mainDrop = -1;
    const auto dedupe = [](std::vector<std::pair<int, double>>* pList) {
        std::sort(pList->begin(), pList->end());
        std::vector<std::pair<int, double>> unique;
        for (const auto& item : *pList) {
            if (!unique.empty() && item.first - unique.back().first < 4) {
                unique.back().second = std::max(unique.back().second, item.second);
            } else {
                unique.push_back(item);
            }
        }
        *pList = unique;
    };

    if (hasDrums) {
        // Intro: the first kick, where the mix in starts
        candidates.push_back({firstKick, &kRoleIntro, 100.0, firstKickBeat >= downbeat ? firstKickBeat : -1});
        introBar = firstKick;
        // A melodic intro before the drums (8 bars or more): its start
        if (firstKick - firstSound >= 8) {
            candidates.push_back({snapToPhrase(firstSound), &kRoleMelody, 85.0});
        }

        // Breaks (the kick leaves) and drops (it comes back), at every bar
        // where the drums change, then onto their phrase
        for (int b = firstKick + 4; b + 2 <= lastKick + 1; ++b) {
            const double before = meanOf(kKick, b - 4, b);
            const double after = meanOf(kKick, b, b + 4);
            if (before < 0.3 && after > 0.5 && after - before > 0.25 &&
                    bar[kKick][b] > bar[kKick][b - 1] + 0.15) {
                drops.push_back({snapToPhrase(b), after - before + meanOf(kAll, b, b + 8)});
            } else if (before > 0.5 && after < 0.3 && before - after > 0.25 &&
                    bar[kKick][b] < bar[kKick][b - 1] - 0.15) {
                breaks.push_back({snapToPhrase(b), before - after});
            }
        }
        dedupe(&drops);
        dedupe(&breaks);
        double mainStrength = -1.0;
        for (const auto& [b, strength] : drops) {
            if (strength > mainStrength) {
                mainStrength = strength;
                mainDrop = b;
            }
        }
        for (const auto& [b, strength] : drops) {
            // On the first kick after the break or the build up
            const int kickBeat = kickReturnNear(b);
            candidates.push_back({kickBeat >= 0 ? barOf(kickBeat) : b,
                    &kRoleDrop,
                    (b == mainDrop ? 80.0 : 60.0) + strength,
                    kickBeat});
            // Its break: the last one before it
            int breakBar = -1;
            for (const auto& item : breaks) {
                if (item.first < b) {
                    breakBar = item.first;
                }
            }
            if (breakBar < 0 || b - breakBar < 8) {
                continue;
            }
            // Build: the phrase of the break where highs and level rise the
            // most toward the drop (risers, snare rolls)
            int build = -1;
            double bestRise = 0.08;
            for (int candidate = b - 16; candidate <= b - 4; candidate += 4) {
                if (candidate < breakBar + 4) {
                    continue;
                }
                const double up = meanOf(kHigh, candidate, b) + meanOf(kAll, candidate, b) -
                        meanOf(kHigh, breakBar, candidate) - meanOf(kAll, breakBar, candidate);
                if (up > bestRise) {
                    bestRise = up;
                    build = candidate;
                }
            }
            if (build >= 0) {
                candidates.push_back({build, &kRoleBuild, b == mainDrop ? 70.0 : 40.0});
            }
            // Melodia: inside the break, the instruments come in or grow
            // without the drums (a melodic drop, a theme alone)
            for (int candidate = breakBar + 4; candidate <= b - 4; candidate += 4) {
                if (!drumsOn(candidate) && rise(kAll, candidate, 4) + rise(kMid, candidate, 4) > 0.3 &&
                        candidate != build) {
                    candidates.push_back({candidate, &kRoleMelody, b == mainDrop ? 65.0 : 35.0});
                    break;
                }
            }
        }
        for (const auto& [b, strength] : breaks) {
            const bool beforeMain = mainDrop >= 0 && b < mainDrop &&
                    std::none_of(breaks.begin(), breaks.end(), [&](const auto& other) {
                        return other.first > b && other.first < mainDrop;
                    });
            candidates.push_back({b, &kRoleBreakdown, (beforeMain ? 75.0 : 50.0) + strength});
        }

        // Outro: the last phrase where the track starts to thin out, 8 bars
        // or more before the last kick (time to mix out)
        int outro = -1;
        const int lastDrop = drops.empty() ? firstKick : drops.back().first;
        for (int b = phase + 8 * ((lastKick - phase) / 8); b > std::max(lastDrop, barCount / 2); b -= 8) {
            if (b > lastKick - 8) {
                continue;
            }
            const double before = meanOf(kAll, b - 8, b) + meanOf(kHigh, b - 8, b) + meanOf(kMid, b - 8, b);
            const double after = meanOf(kAll, b, b + 8) + meanOf(kHigh, b, b + 8) + meanOf(kMid, b, b + 8);
            if (after < before * 0.85 || b <= lastKick - 32) {
                outro = b;
                break;
            }
        }
        if (outro >= 0) {
            candidates.push_back({outro, &kRoleOutro, 90.0});
        }
        // Fim: the last 8 bars with kick, the mix must be done there
        const int end = snapToPhrase(lastKick - 7);
        if (end > firstKick + 16) {
            candidates.push_back({end, &kRoleEnd, 45.0});
        }
        outroBar = outro >= 0 ? outro : (end > firstKick + 16 ? end : -1);
        // Groove: other big changes with the drums playing, on phrases
        for (int b = firstKick + 8; b < lastKick - 4; ++b) {
            if (onPhrase(b) && drumsOn(b) && drumsOn(b - 2) && changeAt(b) > 0.25) {
                candidates.push_back({b, &kRoleGroove, 20.0 + changeAt(b)});
            }
        }
    } else {
        // A track without drums (ambient, a melodic intro tool): its start
        // and the phrases where the music changes the most
        candidates.push_back({snapToPhrase(firstSound), &kRoleMelody, 100.0});
        introBar = snapToPhrase(firstSound);
        for (int b = firstSound + 8; b < barCount - 8; ++b) {
            if (onPhrase(b) && changeAt(b) > 0.2) {
                const bool up = rise(kAll, b, 4) > 0;
                candidates.push_back({b, up ? &kRoleDrop : &kRoleBreakdown, 30.0 + changeAt(b)});
            }
        }
    }

    // Vocal: the voice comes in, the mids rise with the drums and the bass
    // the same (a new instrument in the mids looks alike: it is marked
    // only where the mids rise a lot)
    for (int b = std::max(4, firstSound + 4); b < barCount - 4; ++b) {
        if ((((b - phase) % 4) + 4) % 4 != 0) {
            continue;
        }
        const double midUp = rise(kMid, b, 4);
        const bool steady = std::abs(rise(kKick, b, 4)) < 0.15 && std::abs(rise(kLow, b, 4)) < 0.15 &&
                std::abs(rise(kHigh, b, 4)) < midUp * 0.6;
        if (midUp > 0.18 && steady && meanOf(kMid, b, b + 4) > 0.5) {
            candidates.push_back({b, &kRoleVocal, 55.0 + midUp});
        }
    }

    // TrackSense: the structure of the whole track. A model trained on the
    // phrase analysis of rekordbox (track/tracksense.cpp) finds where the
    // sections start on the 4 bar grid of the phrases (counted from the
    // first bar with sound) and what they are. The pads go on the surest
    // section starts; a section, its pad and its part of the waveform have
    // one color, never the same as another section of the track.
    std::vector<Candidate> structureCues;
    if (mixxx::tracksense::kEnabled && hasDrums && pTrack->getId().isValid()) {
        mixxx::tracksense::BarLevels levels;
        for (int band = 0; band < kBands; ++band) {
            levels[band] = bar[band];
        }
        const auto sense = mixxx::tracksense::analyse(levels, 8);
        if (sense && !sense->parts.empty()) {
            const int partCount = static_cast<int>(sense->parts.size());
            const auto partEnd = [&](int j) {
                return j + 1 < partCount ? sense->parts[j + 1].first : sense->last;
            };
            std::vector<double> sortedMid(bar[kMid].begin(), bar[kMid].end());
            std::sort(sortedMid.begin(), sortedMid.end());
            const double medianMid = sortedMid[sortedMid.size() / 2];
            using mixxx::tracksense::Section;
            const auto roleOf = [&](int j) -> const SmartCueRole* {
                const int s = sense->parts[j].first;
                const int e = partEnd(j);
                const Section kind = sense->parts[j].second;
                const bool nextIsPeak = j + 1 < partCount &&
                        sense->parts[j + 1].second == Section::Chorus;
                switch (kind) {
                case Section::Intro:
                    return &kRoleIntro;
                case Section::Outro:
                    return &kRoleOutro;
                case Section::Chorus:
                    return &kRoleDrop;
                case Section::Down: {
                    // With the drums still playing between two peaks: a
                    // bridge; without them: the breakdown
                    const bool betweenPeaks = j > 0 && nextIsPeak &&
                            sense->parts[j - 1].second == Section::Chorus;
                    return betweenPeaks && meanOf(kKick, s, e) >= 0.5 ? &kRoleBridge
                                                                     : &kRoleBreakdown;
                }
                case Section::Up:
                    break;
                }
                // Up: the rise into a peak, the voice, or the groove
                if (nextIsPeak && e - s <= 8) {
                    return &kRoleBuild;
                }
                if (meanOf(kMid, s, e) >= std::max(0.55, 1.2 * medianMid)) {
                    return &kRoleVocal;
                }
                return &kRoleInstrumental;
            };
            // One color per section: the color of its name the first time,
            // then one of the extra colors. The pads are colored first, so
            // the 8 pads never share a color (14 colors for 8 pads); the
            // other sections take the colors left.
            constexpr std::array<mixxx::RgbColor::code_t, 8> kExtraColors{
                    0xFF2A2A, 0xFF8C00, 0xFFF200, 0x9DFF00, 0x00E5FF, 0x3D7BFF, 0xB04BFF, 0xFF2D95};
            const std::array<const SmartCueRole*, 8> kPartRoles{&kRoleIntro,
                    &kRoleInstrumental,
                    &kRoleVocal,
                    &kRoleBuild,
                    &kRoleDrop,
                    &kRoleBreakdown,
                    &kRoleBridge,
                    &kRoleOutro};
            std::vector<const SmartCueRole*> roles(partCount);
            std::vector<bool> hasPad(partCount, false);
            for (int j = 0; j < partCount; ++j) {
                roles[j] = roleOf(j);
                const int padBar = j == 0 ? sense->anchor : sense->parts[j].first;
                hasPad[j] = std::find(sense->pads.begin(), sense->pads.end(), padBar) !=
                        sense->pads.end();
            }
            std::vector<mixxx::RgbColor::code_t> used;
            const auto isFree = [&used](mixxx::RgbColor::code_t color) {
                return std::find(used.begin(), used.end(), color) == used.end();
            };
            const auto pickColor = [&](const SmartCueRole* pRole, bool mustBeNew) {
                std::vector<mixxx::RgbColor::code_t> choices{pRole->colors[0]};
                choices.insert(choices.end(), kExtraColors.begin(), kExtraColors.end());
                if (mustBeNew) {
                    // Out of extra colors: any color of another section name
                    for (const SmartCueRole* pOther : kPartRoles) {
                        choices.push_back(pOther->colors[0]);
                    }
                }
                for (const auto color : choices) {
                    if (isFree(color)) {
                        used.push_back(color);
                        return color;
                    }
                }
                return pRole->colors[0];
            };
            std::vector<mixxx::RgbColor::code_t> colors(partCount, 0);
            for (int pass = 0; pass < 2; ++pass) {
                for (int j = 0; j < partCount; ++j) {
                    if (hasPad[j] == (pass == 0)) {
                        colors[j] = pickColor(roles[j], hasPad[j]);
                    }
                }
            }
            std::vector<mixxx::StructurePart> parts;
            QStringList log;
            for (int j = 0; j < partCount; ++j) {
                const SmartCueRole* pRole = roles[j];
                const mixxx::RgbColor::code_t color = colors[j];
                const int b = sense->parts[j].first;
                const double start = j == 0 ? 0.0 : beats[barBeat[std::min(b, barCount - 1)]];
                const QString name = QString::fromUtf8(pRole->label);
                parts.push_back({start, name, color});
                log << QStringLiteral("%1 c%2 (%3%)")
                                .arg(name,
                                        QString::number(b + 1),
                                        QString::number(std::lround(100.0 * sense->strength[j])));
                if (hasPad[j]) {
                    const int padBar = j == 0 ? sense->anchor : b;
                    Candidate cue{std::min(padBar, barCount - 1),
                            pRole,
                            j == 0 ? 1000.0 : 100.0 * sense->strength[j]};
                    cue.color = static_cast<int>(color);
                    structureCues.push_back(cue);
                }
            }            mixxx::TrackStructure::instance()->set(pTrack->getId(), std::move(parts));
            qInfo().noquote() << QStringLiteral("Estrutura de %1: %2")
                                         .arg(group, log.join(QStringLiteral(", ")));
        }
    }
    // The 8 pads: the most important points, 4 bars or more apart (a
    // Groove 16)
    std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
        return a.priority > b.priority;
    });
    if (!structureCues.empty()) {
        candidates = structureCues;
        std::sort(candidates.begin(), candidates.end(), [](const Candidate& a, const Candidate& b) {
            return a.priority > b.priority;
        });
    }
    std::vector<Candidate> chosen;
    for (const Candidate& candidate : candidates) {
        if (static_cast<int>(chosen.size()) >= freePads) {
            break;
        }
        if (candidate.bar < 0 || candidate.bar >= barCount) {
            continue;
        }
        // A Groove only marks a long part without other points: 16 bars
        // from any other cue, so grooves do not fill the pads 8 bars apart
        const int minGap = candidate.role == &kRoleGroove ? 16 : 4;
        const bool farEnough = std::none_of(chosen.begin(), chosen.end(), [&](const Candidate& other) {
            return std::abs(other.bar - candidate.bar) < minGap;
        });
        // The DJ marked this point already (within half a bar)
        const int candidateBeat = candidate.beat >= 0 ? candidate.beat : barBeat[candidate.bar];
        const bool marked = std::any_of(djPositions.begin(), djPositions.end(), [&](double position) {
            return std::abs(position - beats[candidateBeat]) < 2 * beatLength(candidateBeat);
        });
        if (farEnough && !marked) {
            chosen.push_back(candidate);
        }
    }
    std::sort(chosen.begin(), chosen.end(), [](const Candidate& a, const Candidate& b) {
        return a.bar < b.bar;
    });

    // Each cue starts on the kick: the attack of the kick of each of the 4
    // beats of its bar, measured one by one; when they agree (within 8 ms)
    // the cue goes their median distance from the 1 of the bar. Without
    // drums or a clear attack it stays on the grid line.
    const int span = std::max(1, static_cast<int>(std::lround(0.004 * sampleRate / framesPerPoint)));
    const auto attackNear = [&](int beat) -> std::optional<double> {
        const int half = std::max(4, static_cast<int>(0.2 * beatLength(beat) / framesPerPoint));
        const double center = beats[beat] / framesPerPoint;
        const int first = static_cast<int>(std::floor(center)) - half;
        const int bins = 2 * half + 1;
        std::vector<double> profile(bins, 0.0);
        for (int bin = 0; bin < bins; ++bin) {
            const int point = std::clamp(first + bin, 0, points - 1);
            profile[bin] = lowAt(point);
        }
        int best = -1;
        double bestRise = 0.0;
        for (int bin = span; bin < bins; ++bin) {
            const double up = profile[bin] - profile[bin - span];
            if (up > bestRise) {
                bestRise = up;
                best = bin;
            }
        }
        const double top = *std::max_element(profile.begin(), profile.end());
        // At the edge of the window it is not this beat's kick
        if (best < 2 * span || best > bins - 2 * span || top <= 0.0 || bestRise < 0.3 * top) {
            return std::nullopt;
        }
        const int before = std::max(0, best - 3 * span);
        double floorLevel = profile[before];
        for (int bin = before; bin < best; ++bin) {
            floorLevel = std::min(floorLevel, profile[bin]);
        }
        double peak = profile[best];
        for (int bin = best; bin < std::min(bins, best + 2 * span); ++bin) {
            peak = std::max(peak, profile[bin]);
        }
        const double threshold = floorLevel + 0.2 * (peak - floorLevel);
        int bin = best;
        while (bin > before && profile[bin - 1] > threshold) {
            --bin;
        }
        double crossing = bin;
        if (bin > 0 && profile[bin] != profile[bin - 1]) {
            crossing = bin - 1 + (threshold - profile[bin - 1]) / (profile[bin] - profile[bin - 1]);
        }
        return (first + crossing) * framesPerPoint - beats[beat];
    };
    const auto kickAt = [&](int beat, bool drums) {
        if (!drums) {
            return beats[beat];
        }
        // The grid sits on the start of the kicks already: an attack found
        // more than 15 ms away from its line is not this kick
        const double maxOffset = 0.015 * sampleRate;
        const auto onKick = [&](double offset) {
            return std::abs(offset) <= maxOffset ? std::max(0.0, std::round(beats[beat] + offset))
                                                 : beats[beat];
        };
        // Without 4 kicks that agree, the attack of this kick alone
        const auto own = attackNear(beat);
        const double alone = own ? onKick(*own) : beats[beat];
        std::vector<double> offsets;
        for (int i = beat; i < std::min(beatCount, beat + 4); ++i) {
            if (const auto offset = attackNear(i)) {
                offsets.push_back(*offset);
            }
        }
        if (offsets.size() < 3) {
            return alone;
        }
        std::sort(offsets.begin(), offsets.end());
        if ((offsets.back() - offsets.front()) * 1000.0 / sampleRate > 8.0) {
            // Drop the one that disagrees most and check again
            const double median = offsets[offsets.size() / 2];
            offsets.erase(std::abs(offsets.front() - median) > std::abs(offsets.back() - median)
                            ? offsets.begin()
                            : offsets.end() - 1);
            if (offsets.size() < 3 || (offsets.back() - offsets.front()) * 1000.0 / sampleRate > 8.0) {
                return alone;
            }
        }
        return onKick(offsets[offsets.size() / 2]);
    };
    // The kick itself, for the log: how far it hits from its grid line
    const auto kickHit = [&](const Candidate& candidate) {
        return candidate.beat >= 0 ? kickAt(candidate.beat, true)
                                   : kickAt(barBeat[candidate.bar], drumsOn(candidate.bar));
    };
    // Like Traktor (cues snapped to the grid), the cues go on the grid line
    // of their kick: the grid sits on the start of the kicks, so cue, grid
    // and kick are one, and a quantized hot cue keeps the phase exact
    const auto kickPosition = [&](int b) {
        return beats[barBeat[std::clamp(b, 0, barCount - 1)]];
    };
    const auto candidatePosition = [&](const Candidate& candidate) {
        return candidate.beat >= 0 ? beats[candidate.beat] : kickPosition(candidate.bar);
    };

    // The structure: a phrase start to count the phrases from, the mix in
    // and the mix out on the kick. The intro and outro markers (used by
    // Auto DJ) get them too, 8 bars long, unless the DJ set those markers.
    const double phraseBeatFrames = beatLength(barBeat[phase]);
    const double mixIn = introBar < 0 ? -1.0
            : firstKickBeat >= downbeat && introBar == firstKick
            ? beats[firstKickBeat]
            : kickPosition(introBar);
    const double mixOut = outroBar >= 0 ? kickPosition(outroBar) : -1.0;

    // The phrase map: the whole track part by part (Intro, Verse, Build,
    // Drop, Break, Outro), on the bars of the phrases, from the drops,
    // breaks, builds and the outro found above. The waveform strips, the
    // phrase jumps of the decks, the auto mix and the lights (OSC) read it.
    // The pads and the grid are not touched by it.
    if (pTrack->getId().isValid()) {
        using PhraseKind = mixxx::PhraseKind;
        std::vector<std::pair<int, PhraseKind>> events;
        events.push_back({0, mixxx::kPhraseIntro});
        int firstChange = barCount;
        const auto addEvent = [&](int b, PhraseKind kind) {
            if (b > 0 && b < barCount) {
                events.push_back({b, kind});
                firstChange = std::min(firstChange, b);
            }
        };
        if (hasDrums) {
            for (const auto& item : drops) {
                // On the bar where the kick comes back
                const int kickBeat = kickReturnNear(item.first);
                addEvent(kickBeat >= 0 ? barOf(kickBeat) : item.first, mixxx::kPhraseDrop);
            }
            for (const auto& item : breaks) {
                addEvent(item.first, mixxx::kPhraseBreak);
            }
            for (const Candidate& candidate : candidates) {
                if (candidate.role == &kRoleBuild) {
                    addEvent(candidate.bar, mixxx::kPhraseBuild);
                }
            }
            if (outroBar >= 0) {
                addEvent(outroBar, mixxx::kPhraseOutro);
            }
            // A long intro: the groove after 16 bars of drums
            const int introEnd = phase + 8 * ((firstKick + 16 - phase + 7) / 8);
            if (firstChange > introEnd + 16 && introEnd < barCount) {
                addEvent(introEnd, mixxx::kPhraseVerse);
            }
        } else {
            for (const Candidate& candidate : candidates) {
                if (candidate.role == &kRoleDrop) {
                    addEvent(candidate.bar, mixxx::kPhraseDrop);
                } else if (candidate.role == &kRoleBreakdown) {
                    addEvent(candidate.bar, mixxx::kPhraseBreak);
                }
            }
        }
        std::sort(events.begin(), events.end(), [](const auto& a, const auto& b) {
            return a.first < b.first;
        });
        // One part per bar: the outro, a drop, a build, a break, in that order
        const auto rank = [](PhraseKind kind) {
            switch (kind) {
            case mixxx::kPhraseOutro:
                return 6;
            case mixxx::kPhraseDrop:
                return 5;
            case mixxx::kPhraseBuild:
                return 4;
            case mixxx::kPhraseBreak:
                return 3;
            case mixxx::kPhraseVerse:
                return 2;
            default:
                return 1;
            }
        };
        std::vector<std::pair<int, PhraseKind>> map;
        for (const auto& event : events) {
            if (!map.empty() && event.first - map.back().first < 4 && map.back().first > 0) {
                // Too close to the part before (less than 4 bars): the more
                // important one stays, on the earlier bar
                if (rank(event.second) > rank(map.back().second)) {
                    map.back().second = event.second;
                }
                continue;
            }
            if (!map.empty() && map.back().first == event.first) {
                if (rank(event.second) > rank(map.back().second)) {
                    map.back().second = event.second;
                }
                continue;
            }
            // Nothing comes after the outro but the outro
            if (!map.empty() && map.back().second == mixxx::kPhraseOutro) {
                break;
            }
            map.push_back(event);
        }
        // Long drops go on as groove after 32 bars
        for (std::size_t i = 0; i < map.size(); ++i) {
            const int end = i + 1 < map.size() ? map[i + 1].first : barCount;
            if (map[i].second == mixxx::kPhraseDrop && end - map[i].first > 40) {
                map.insert(map.begin() + static_cast<long>(i) + 1,
                        {map[i].first + 32, mixxx::kPhraseVerse});
            }
        }
        // Two parts of the same kind in a row are one
        std::vector<std::pair<int, PhraseKind>> merged;
        for (const auto& part : map) {
            if (merged.empty() || merged.back().second != part.second) {
                merged.push_back(part);
            }
        }
        struct KindInfo {
            const char* label;
            mixxx::RgbColor::code_t color;
        };
        const auto infoOf = [](PhraseKind kind) -> KindInfo {
            switch (kind) {
            case mixxx::kPhraseIntro:
                return {"Intro", 0x9DFF00};
            case mixxx::kPhraseVerse:
                return {"Verse", 0x00E5FF};
            case mixxx::kPhraseBuild:
                return {"Build", 0xFFF200};
            case mixxx::kPhraseDrop:
                return {"Drop", 0xFF2A2A};
            case mixxx::kPhraseBreak:
                return {"Break", 0x3D7BFF};
            case mixxx::kPhraseOutro:
                return {"Outro", 0xFF8C00};
            default:
                return {"", 0x808080};
            }
        };
        std::vector<mixxx::StructurePart> parts;
        QStringList log;
        for (const auto& [b, kind] : merged) {
            const KindInfo info = infoOf(kind);
            const double start = b == 0 ? 0.0 : beats[barBeat[std::min(b, barCount - 1)]];
            parts.push_back({start, QString::fromLatin1(info.label), info.color, kind});
            log << QStringLiteral("%1 c%2").arg(QString::fromLatin1(info.label), QString::number(b + 1));
        }
        if (!parts.empty()) {
            mixxx::TrackStructure::instance()->set(pTrack->getId(), std::move(parts));
            qInfo().noquote() << QStringLiteral("Mapa de frases de %1: %2")
                                         .arg(group, log.join(QStringLiteral(", ")));
        }
    }

    if (pStructure) {
        pStructure->phraseAnchor = beats[barBeat[phase]];
        pStructure->beatFrames = phraseBeatFrames;
        pStructure->mixIn = mixIn;
        pStructure->mixOut = mixOut;
    }
    const double markerLength = 32 * phraseBeatFrames;
    if (mixIn >= 0) {
        const CuePointer pIntro = pTrack->findCueByType(mixxx::CueType::Intro);
        if (!pIntro) {
            pTrack->createAndAddCue(mixxx::CueType::Intro,
                    Cue::kNoHotCue,
                    mixxx::audio::FramePos(mixIn),
                    mixxx::audio::FramePos(mixIn + markerLength));
        } else if (!pIntro->getEndPosition().isValid()) {
            pIntro->setStartAndEndPosition(mixxx::audio::FramePos(mixIn),
                    mixxx::audio::FramePos(mixIn + markerLength));
        }
    }
    if (mixOut >= 0) {
        const CuePointer pOutro = pTrack->findCueByType(mixxx::CueType::Outro);
        const double outroEnd = std::min(mixOut + markerLength, trackEnd.value());
        if (!pOutro) {
            pTrack->createAndAddCue(mixxx::CueType::Outro,
                    Cue::kNoHotCue,
                    mixxx::audio::FramePos(mixOut),
                    mixxx::audio::FramePos(outroEnd));
        } else if (!pOutro->getPosition().isValid()) {
            pOutro->setStartAndEndPosition(mixxx::audio::FramePos(mixOut),
                    mixxx::audio::FramePos(outroEnd));
        }
    }
    if (keepCues) {
        if (djHotcues > 0) {
            qInfo().noquote() << QStringLiteral(
                    "Cues inteligentes de %1: a musica ja tem %2 hot cue(s), mantidos")
                                         .arg(group, QString::number(djHotcues));
        }
        return true;
    }

    // The color of the role: the same as its part in TrackSense, and no
    // other role has it
    const auto colorFor = [](const SmartCueRole& role) {
        return mixxx::RgbColor(role.colors[0]);
    };

    for (const CuePointer& pCue : std::as_const(smartCues)) {
        pTrack->removeCue(pCue);
    }
    QStringList summary;
    int pad = 0;
    // Citrus colors only, never the same one twice in a track (the hot cues
    // of the DJ that stay count too)
    QList<mixxx::RgbColor> usedColors;
    for (const CuePointer& pCue : pTrack->getCuePoints()) {
        if (pCue->getHotCue() != Cue::kNoHotCue && !smartCues.contains(pCue)) {
            usedColors.append(pCue->getColor());
        }
    }
    for (const Candidate& candidate : chosen) {
        // The free pads, in the order of the track
        while (pad < kMaxCues && padTaken[pad]) {
            ++pad;
        }
        const int hotcue = mixxx::kFirstHotCueIndex + pad;
        const double position = candidatePosition(candidate);
        const mixxx::RgbColor color = mixxx::PredefinedColorPalettes::citrusColor(
                candidate.color >= 0
                        ? mixxx::RgbColor(static_cast<mixxx::RgbColor::code_t>(candidate.color))
                        : colorFor(*candidate.role),
                usedColors);
        usedColors.append(color);
        const CuePointer pCue = pTrack->createAndAddCue(mixxx::CueType::HotCue,
                hotcue,
                mixxx::audio::FramePos(position),
                mixxx::audio::kInvalidFramePos,
                color);
        if (pCue) {
            pCue->setLabel(QString::fromUtf8(candidate.role->label));
        }
        const double seconds = position / sampleRate;
        const int cueBeat = candidate.beat >= 0 ? candidate.beat : barBeat[candidate.bar];
        const double kickMs = (kickHit(candidate) - beats[cueBeat]) * 1000.0 / sampleRate;
        summary << QStringLiteral("%1 %2 (%3:%4, compasso %5, kick %6 ms)")
                           .arg(QString::number(hotcue - mixxx::kFirstHotCueIndex + 1),
                                   QString::fromUtf8(candidate.role->label),
                                   QString::number(static_cast<int>(seconds) / 60),
                                   QString::number(static_cast<int>(seconds) % 60)
                                           .rightJustified(2, QLatin1Char('0')),
                                   QString::number(candidate.bar + 1),
                                   QString::number(kickMs, 'f', 1));
        ++pad;
    }
    if (pStructure) {
        pStructure->cuesPlaced = !chosen.empty();
    }
    qInfo().noquote() << QStringLiteral(
            "Cues inteligentes de %1%2: 1 do compasso na batida %3 do grid (%4), "
            "bateria %5, %6")
                                 .arg(group,
                                         smartCues.isEmpty() ? QString()
                                                             : QStringLiteral(" (refeitos)"),
                                         QString::number((downbeat - gridDownbeat + 4) % 4 + 1),
                                         downbeat == gridDownbeat
                                                 ? QStringLiteral("igual ao grid")
                                                 : gridPinned
                                                 ? QStringLiteral("grid cravado no 1 da musica")
                                                 : QStringLiteral("corrigido pela musica"),
                                         hasDrums ? QStringLiteral("compassos %1-%2")
                                                            .arg(QString::number(firstKick + 1),
                                                                    QString::number(lastKick + 1))
                                                  : QStringLiteral("nenhuma"),
                                         summary.join(QStringLiteral(", ")));
    return true;
}

// static
std::vector<BeatUtils::ExactCue> BeatUtils::measureSmartCues(const TrackPointer& pTrack) {
    std::vector<ExactCue> cues;
    const mixxx::BeatsPointer pBeats = pTrack->getBeats();
    if (!pBeats) {
        return cues;
    }
    for (const CuePointer& pCue : pTrack->getCuePoints()) {
        if (isSmartCue(pCue) && pCue->getPosition().isValid()) {
            const double position = pCue->getPosition().value();
            cues.push_back({pCue->getHotCue(), position, position});
        }
    }
    if (cues.empty()) {
        return cues;
    }
    std::sort(cues.begin(), cues.end(), [](const ExactCue& a, const ExactCue& b) {
        return a.from < b.from;
    });
    constexpr SINT kChunkFrames = 8192;
    mixxx::AudioSource::OpenParams params;
    params.setChannelCount(mixxx::audio::ChannelCount::stereo());
    mixxx::AudioSourcePointer pAudioSource = SoundSourceProxy(pTrack).openAudioSource(params);
    if (pAudioSource && pAudioSource->getSignalInfo().getChannelCount() != 2) {
        pAudioSource = mixxx::AudioSourceStereoProxy::create(pAudioSource, kChunkFrames);
    }
    if (!pAudioSource) {
        return {};
    }
    const double sampleRate = pAudioSource->getSignalInfo().getSampleRate().toDouble();
    const double trackRate = pTrack->getSampleRate().toDouble();
    if (sampleRate <= 0 || std::abs(sampleRate - trackRate) > 0.5) {
        return {};
    }
    mixxx::SampleBuffer buffer(kChunkFrames * 2);
    const auto readMono = [&](SINT start, SINT count) {
        std::vector<float> mono;
        mixxx::IndexRange remaining = mixxx::IndexRange::forward(start, count);
        if (intersect(remaining, pAudioSource->frameIndexRange()).length() != count) {
            return mono;
        }
        mono.reserve(static_cast<std::size_t>(count));
        while (!remaining.empty()) {
            const auto chunk = remaining.splitAndShrinkFront(
                    std::min(kChunkFrames, remaining.length()));
            const auto frames = pAudioSource->readSampleFrames(mixxx::WritableSampleFrames(
                    chunk, mixxx::SampleBuffer::WritableSlice(buffer)));
            if (frames.frameIndexRange() != chunk) {
                return std::vector<float>();
            }
            for (SINT i = 0; i < chunk.length(); ++i) {
                mono.push_back(0.5f *
                        (frames.readableData()[2 * i] + frames.readableData()[2 * i + 1]));
            }
        }
        return mono;
    };
    // How far the kick of a beat starts from the grid line, in frames
    const double margin = 0.1 * sampleRate;
    const double reach = 0.02 * sampleRate;
    const auto kickOffset = [&](double beatFrame) -> std::optional<double> {
        const SINT start = static_cast<SINT>(std::floor(beatFrame - margin));
        const std::vector<float> mono = readMono(start, static_cast<SINT>(2 * margin) + 1);
        const auto kick = kickonset::findAttack(mono, beatFrame - start, reach, sampleRate);
        return kick ? std::optional<double>(start + *kick - beatFrame) : std::nullopt;
    };
    const double agree = 0.004 * sampleRate;
    std::vector<double> all;
    std::vector<bool> exact(cues.size(), false);
    for (std::size_t i = 0; i < cues.size(); ++i) {
        const auto own = kickOffset(cues[i].from);
        // The kicks of the 3 beats after it: a hit that is not a kick (a
        // tom, a loud bass note) does not agree with them
        std::vector<double> next;
        auto beat = pBeats->iteratorFrom(mixxx::audio::FramePos(cues[i].from + reach));
        for (int count = 0; count < 3; ++count, ++beat) {
            if (const auto offset = kickOffset(beat->value())) {
                next.push_back(*offset);
            }
        }
        if (next.size() < 2) {
            continue;
        }
        std::sort(next.begin(), next.end());
        const double median = next[next.size() / 2];
        // Hits that do not agree say nothing: the cue stays on the grid,
        // which sits on the attack of the drums
        if (std::count_if(next.begin(), next.end(), [&](double offset) {
                return std::abs(offset - median) <= agree;
            }) < 2) {
            continue;
        }
        all.push_back(median);
        if (own) {
            cues[i].to = cues[i].from + (std::abs(*own - median) <= agree ? *own : median);
            exact[i] = true;
        }
    }
    // A cue without drums (a break, a melody): on the same line as the
    // kicks of the track, when they agree on where it is
    if (all.size() >= 3) {
        std::sort(all.begin(), all.end());
        const double low = all[all.size() / 4];
        const double high = all[all.size() * 3 / 4];
        if (high - low <= agree) {
            for (std::size_t i = 0; i < cues.size(); ++i) {
                if (!exact[i]) {
                    cues[i].to = cues[i].from + all[all.size() / 2];
                }
            }
        }
    }
    for (ExactCue& cue : cues) {
        // Within 1 ms of the line: cue and grid are the same point, so a
        // jump to the cue keeps the phase of the sync exact. Never after
        // the line: a cue that starts late cuts the attack of the hit.
        if (cue.to >= cue.from - 0.001 * sampleRate) {
            cue.to = cue.from;
        } else {
            cue.to = std::max(0.0, std::round(cue.to));
        }
    }
    return cues;
}

// static
void BeatUtils::applyExactCues(const TrackPointer& pTrack,
        const std::vector<ExactCue>& cues,
        const QString& label) {
    const double sampleRate = pTrack->getSampleRate().toDouble();
    QStringList moved;
    for (const ExactCue& cue : cues) {
        const CuePointer pCue = pTrack->findHotcueByIndex(cue.hotcue);
        if (!pCue || !isSmartCue(pCue) || !pCue->getPosition().isValid() ||
                std::abs(pCue->getPosition().value() - cue.from) > 0.5) {
            continue;
        }
        if (cue.to != cue.from) {
            pCue->setStartPosition(mixxx::audio::FramePos(cue.to));
        }
        moved << QStringLiteral("%1 %2 ms")
                         .arg(pCue->getLabel(),
                                 QString::number((cue.to - cue.from) * 1000.0 / sampleRate, 'f', 2));
    }
    if (!moved.isEmpty()) {
        qInfo().noquote() << QStringLiteral("Cues no inicio do kick em %1: %2")
                                     .arg(label, moved.join(QStringLiteral(", ")));
    }
}

// static
QHash<int, double> BeatUtils::smartCueBeats(const TrackPointer& pTrack) {
    QHash<int, double> result;
    const mixxx::BeatsPointer pBeats = pTrack->getBeats();
    if (!pBeats) {
        return result;
    }
    const auto firstMarker = pBeats->cfirstmarker();
    for (const CuePointer& pCue : pTrack->getCuePoints()) {
        const auto position = pCue->getPosition();
        if (!isSmartCue(pCue) || !position.isValid()) {
            continue;
        }
        // Between the beat before the cue (or on it) and the next one
        auto next = pBeats->iteratorFrom(position);
        auto previous = next - 1;
        const double length = next->value() - previous->value();
        if (length <= 0) {
            continue;
        }
        double number = (previous - firstMarker) + (position.value() - previous->value()) / length;
        // On a beat: a whole number of beats
        if (std::abs(number - std::round(number)) < 0.001) {
            number = std::round(number);
        }
        result.insert(pCue->getHotCue(), number);
    }
    return result;
}

// static
void BeatUtils::moveSmartCuesToBeats(const TrackPointer& pTrack,
        const QHash<int, double>& beats) {
    const mixxx::BeatsPointer pBeats = pTrack->getBeats();
    if (!pBeats || beats.isEmpty()) {
        return;
    }
    const auto firstMarker = pBeats->cfirstmarker();
    std::vector<std::pair<CuePointer, double>> places;
    for (const CuePointer& pCue : pTrack->getCuePoints()) {
        const auto found = beats.constFind(pCue->getHotCue());
        if (!isSmartCue(pCue) || found == beats.constEnd()) {
            continue;
        }
        const double whole = std::floor(found.value());
        const double fraction = found.value() - whole;
        auto beat = firstMarker;
        beat += static_cast<int>(whole);
        double position = beat->value();
        auto next = beat;
        ++next;
        const double length = next->value() - position;
        if (fraction > 0.0) {
            position += fraction * length;
        }
        const double distance = std::abs(position - pCue->getPosition().value());
        if (distance > 0.6 * length) {
            // Another tempo (TAP, half, double): the numbers of the beats
            // are other hits of the music now, the cues stay where they are
            return;
        }
        if (distance > 0.5) {
            places.emplace_back(pCue, position);
        }
    }
    for (const auto& [pCue, position] : places) {
        pCue->setStartPosition(mixxx::audio::FramePos(position));
    }
    const int moved = static_cast<int>(places.size());
    if (moved > 0) {
        qInfo().noquote() << QStringLiteral("Cues inteligentes: %1 seguiram a grade corrigida")
                                     .arg(QString::number(moved));
    }
}

// static
double BeatUtils::beatNumberAt(const mixxx::BeatsPointer& pBeats, double frame) {
    // Between the beat before the position (or on it) and the next one
    auto next = pBeats->iteratorFrom(mixxx::audio::FramePos(frame));
    auto previous = next - 1;
    const double whole = static_cast<double>(previous - pBeats->cfirstmarker());
    const double length = next->value() - previous->value();
    if (length <= 0) {
        return whole;
    }
    return whole + (frame - previous->value()) / length;
}

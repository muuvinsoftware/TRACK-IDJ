#include "track/gridcheck.h"

#include <algorithm>
#include <cmath>

#include "sources/audiosourcestereoproxy.h"
#include "sources/soundsourceproxy.h"
#include "track/kickonset.h"
#include "track/track.h"
#include "util/samplebuffer.h"

namespace mixxx {

namespace {

constexpr int kBeatsPerSpot = 16;
constexpr SINT kChunkFrames = 16384;
/// A kick this near to its line is on it
constexpr double kOnLineMs = 6.0;

std::vector<float> readMono(const AudioSourcePointer& pSource, SINT from, SINT to) {
    std::vector<float> mono(std::max<SINT>(0, to - from), 0.0f);
    SampleBuffer buffer(kChunkFrames * 2);
    const IndexRange all = pSource->frameIndexRange();
    IndexRange remaining = IndexRange::between(
            std::clamp(from, all.start(), all.end()), std::clamp(to, all.start(), all.end()));
    while (!remaining.empty()) {
        const auto chunk = remaining.splitAndShrinkFront(
                std::min(kChunkFrames, remaining.length()));
        const auto frames = pSource->readSampleFrames(
                WritableSampleFrames(chunk, SampleBuffer::WritableSlice(buffer)));
        const auto range = frames.frameIndexRange();
        const CSAMPLE* pData = frames.readableData();
        for (SINT i = 0; i < range.length(); ++i) {
            const SINT at = range.start() + i - from;
            if (at >= 0 && at < static_cast<SINT>(mono.size())) {
                mono[at] = 0.5f * (pData[2 * i] + pData[2 * i + 1]);
            }
        }
    }
    return mono;
}

/// Where the kicks of some beats are, seen from their lines, in frames.
/// All the beats are laid over each other: what repeats at every beat with a
/// hit AND a jump of the bass is the kick. A hi-hat has no bass, a bass line
/// or a side chain swells slowly: neither can take its place.
std::vector<double> foldedHits(const std::vector<float>& audio,
        const std::vector<double>& lines,
        double beat,
        double sampleRate) {
    const int ms = std::max(1, static_cast<int>(std::lround(sampleRate / 1000.0)));
    const int bins = static_cast<int>(audio.size()) / ms;
    if (bins < 200) {
        return {};
    }
    const std::vector<double> bass = kickonset::lowPass(audio, 130.0, sampleRate);
    std::vector<double> peak(bins, 0.0);
    std::vector<double> energy(bins + 1, 0.0);
    for (int bin = 0; bin < bins; ++bin) {
        double sum = 0.0;
        for (int i = bin * ms; i < (bin + 1) * ms; ++i) {
            peak[bin] = std::max(peak[bin], static_cast<double>(std::abs(audio[i])));
            sum += bass[i] * bass[i];
        }
        energy[bin + 1] = energy[bin] + sum / ms;
    }
    const auto highest = [&](int from, int to) {
        return *std::max_element(peak.begin() + from, peak.begin() + to);
    };
    const auto bassLevel = [&](int from, int to) {
        return std::sqrt((energy[to] - energy[from]) / (to - from));
    };
    std::vector<double> hit(bins, 0.0);
    for (int bin = 32; bin < bins - 46; ++bin) {
        const double jump = highest(bin, bin + 5) - highest(bin - 12, bin);
        const double low = bassLevel(bin + 4, bin + 34) - bassLevel(bin - 25, bin);
        if (jump > 0.0 && low > 0.0) {
            hit[bin] = std::sqrt(jump * low);
        }
    }
    const int half = static_cast<int>(beat / ms / 2.0);
    std::vector<double> folded(2 * half + 1, 0.0);
    for (int lag = -half; lag <= half; ++lag) {
        for (const double line : lines) {
            const int at = static_cast<int>(line / ms) + lag;
            double value = 0.0;
            for (int bin = std::max(0, at - 2); bin <= std::min(bins - 1, at + 2); ++bin) {
                value = std::max(value, hit[bin]);
            }
            folded[lag + half] += value;
        }
    }
    for (double& value : folded) {
        value /= static_cast<double>(lines.size());
    }
    return folded;
}

/// The strongest place at most `reach` milliseconds from the line
struct Place {
    int lag = 0;
    double strength = 0.0;
};
Place strongest(const std::vector<double>& folded, int reach) {
    Place best;
    const int half = static_cast<int>(folded.size()) / 2;
    for (int lag = -std::min(reach, half); lag <= std::min(reach, half); ++lag) {
        if (folded[lag + half] > best.strength) {
            best = {lag, folded[lag + half]};
        }
    }
    return best;
}

/// 16 beats of the track
struct Piece {
    double seconds = 0.0;
    double beat = 0.0;
    std::vector<float> audio;
    std::vector<double> places;
    std::vector<double> folded;
};

/// To the sample, beat by beat: from the lines to the hits around `lag`, in
/// milliseconds. Nothing when the hits do not agree with each other.
std::vector<double> hitDistances(const Piece& piece, int lag, double sampleRate) {
    std::vector<double> distances;
    const int window = static_cast<int>(0.1 * sampleRate);
    for (const double place : piece.places) {
        const double expected = place + lag * sampleRate / 1000.0;
        const int begin = std::max(0, static_cast<int>(expected) - window);
        const int finish = std::min(
                static_cast<int>(piece.audio.size()), static_cast<int>(expected) + window);
        if (finish - begin < window) {
            continue;
        }
        const std::vector<float> audio(piece.audio.begin() + begin, piece.audio.begin() + finish);
        const auto attack = kickonset::findAttack(
                audio, expected - begin, 0.012 * sampleRate, sampleRate);
        if (attack) {
            distances.push_back((*attack + begin - place) * 1000.0 / sampleRate);
        }
    }
    std::sort(distances.begin(), distances.end());
    if (distances.size() < 6) {
        return {};
    }
    const double middle = distances[distances.size() / 2];
    const auto agree = std::count_if(
            distances.begin(), distances.end(), [middle](double distance) {
                return std::abs(distance - middle) <= 4.0;
            });
    if (agree * 10 < static_cast<int>(distances.size()) * 6) {
        return {};
    }
    return distances;
}

} // namespace

GridCheck checkGrid(const TrackPointer& pTrack, const BeatsPointer& pBeats) {
    GridCheck result;
    if (!pTrack || !pBeats) {
        return result;
    }
    AudioSource::OpenParams params;
    params.setChannelCount(audio::ChannelCount::stereo());
    AudioSourcePointer pSource = SoundSourceProxy(pTrack).openAudioSource(params);
    if (pSource && pSource->getSignalInfo().getChannelCount() != 2) {
        pSource = AudioSourceStereoProxy::create(pSource, kChunkFrames);
    }
    if (!pSource) {
        return result;
    }
    const double sampleRate = pSource->getSignalInfo().getSampleRate().toDouble();
    if (sampleRate <= 0 ||
            std::abs(sampleRate - pBeats->getSampleRate().toDouble()) > 0.5) {
        return result;
    }
    const double end = static_cast<double>(pSource->frameIndexRange().end());
    std::vector<double> lines;
    for (auto it = pBeats->iteratorFrom(audio::kStartFramePos);
            it != pBeats->cend() && it->value() < end - sampleRate;
            ++it) {
        if (it->value() > 0.1 * sampleRate) {
            lines.push_back(it->value());
        }
        if (lines.size() > 20000) {
            return result;
        }
    }
    const int count = static_cast<int>(lines.size());
    if (count < 2 * kBeatsPerSpot) {
        return result;
    }
    const auto margin = static_cast<SINT>(0.09 * sampleRate);
    constexpr int kTries = 4;
    std::vector<Piece> pieces(4 * kTries);
    double loudest = 0.0;
    for (int i = 0; i < 4 * kTries; ++i) {
        Piece& piece = pieces[i];
        const int first = std::min(i * count / (4 * kTries), count - kBeatsPerSpot);
        piece.beat = (lines[first + kBeatsPerSpot - 1] - lines[first]) / (kBeatsPerSpot - 1);
        piece.seconds = lines[first] / sampleRate;
        const auto from = static_cast<SINT>(lines[first] - 0.5 * piece.beat) - margin;
        const auto to = static_cast<SINT>(
                                lines[first + kBeatsPerSpot - 1] + 0.5 * piece.beat) +
                margin;
        piece.audio = readMono(pSource, from, to);
        for (int line = first; line < first + kBeatsPerSpot; ++line) {
            piece.places.push_back(lines[line] - from);
        }
        piece.folded = foldedHits(piece.audio, piece.places, piece.beat, sampleRate);
        loudest = std::max(loudest, strongest(piece.folded, 100000).strength);
    }
    // The kicks of a track are about as strong everywhere: what is weaker (a
    // bass note in a break, a tom) is not one. Seen near the lines at most
    // places, far from them only what is as strong as the strongest counts.
    const auto nearMs = [sampleRate](const Piece& piece) {
        return static_cast<int>(0.15 * piece.beat * 1000.0 / sampleRate);
    };
    int nearPieces = 0;
    int farPieces = 0;
    for (const Piece& piece : pieces) {
        if (strongest(piece.folded, nearMs(piece)).strength >= 0.35 * loudest) {
            ++nearPieces;
        } else if (strongest(piece.folded, 100000).strength >= 0.6 * loudest) {
            ++farPieces;
        }
    }
    const double farLimit = nearPieces > farPieces ? 0.95 : 0.6;
    int measured = 0;
    int onLine = 0;
    for (int spot = 0; spot < 4; ++spot) {
        GridCheck::Spot place4;
        place4.seconds = pieces[spot * kTries].seconds;
        // Without kicks there (an intro, a break): a little further on
        for (int attempt = 0; loudest > 0.02 && attempt < kTries; ++attempt) {
            const Piece& piece = pieces[spot * kTries + attempt];
            Place place = strongest(piece.folded, nearMs(piece));
            if (place.strength < 0.35 * loudest) {
                place = strongest(piece.folded, 100000);
                if (place.strength < farLimit * loudest) {
                    continue;
                }
            }
            const std::vector<double> distances = hitDistances(piece, place.lag, sampleRate);
            if (distances.empty()) {
                continue;
            }
            place4.seconds = piece.seconds;
            place4.ms = distances[distances.size() / 2];
            place4.kicks = static_cast<int>(distances.size());
            for (const double distance : distances) {
                if (std::abs(distance - place4.ms) <= 4.0) {
                    ++measured;
                    onLine += std::abs(distance) <= kOnLineMs ? 1 : 0;
                }
            }
            break;
        }
        result.spots.push_back(place4);
    }
    if (measured > 0) {
        result.percent = static_cast<int>(std::lround(100.0 * onLine / measured));
    }
    return result;
}

} // namespace mixxx

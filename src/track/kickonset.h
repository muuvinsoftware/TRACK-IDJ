#pragma once

#include <algorithm>
#include <cmath>
#include <optional>
#include <vector>

/// Where a kick starts, to the sample, measured on the audio itself (the
/// waveform only has a point every few milliseconds). Pure math on a mono
/// piece of audio, without the rest of the app: easy to test.
namespace kickonset {

/// Second order low-pass (Butterworth), once forward and once backward: the
/// attack stays where it is in the audio, without the delay of a filter
inline std::vector<double> lowPass(
        const std::vector<float>& audio, double cutoff, double sampleRate) {
    const double k = std::tan(M_PI * std::min(cutoff, 0.45 * sampleRate) / sampleRate);
    const double norm = 1.0 / (1.0 + std::sqrt(2.0) * k + k * k);
    const double b0 = k * k * norm;
    const double a1 = 2.0 * (k * k - 1.0) * norm;
    const double a2 = (1.0 - std::sqrt(2.0) * k + k * k) * norm;
    std::vector<double> out(audio.begin(), audio.end());
    for (int pass = 0; pass < 2; ++pass) {
        double z1 = 0.0;
        double z2 = 0.0;
        for (double& sample : out) {
            const double in = sample;
            const double y = b0 * in + z1;
            z1 = 2.0 * b0 * in - a1 * y + z2;
            z2 = b0 * in - a2 * y;
            sample = y;
        }
        std::reverse(out.begin(), out.end());
    }
    return out;
}

/// The start of the kick nearest to the sample `expected` (at most
/// `maxDistance` samples away), as a sample of `audio`. Nothing when there
/// is no clear kick there. The audio has to reach 60 ms or more past both
/// ends of the search.
inline std::optional<double> find(const std::vector<float>& audio,
        double expected,
        double maxDistance,
        double sampleRate) {
    const int size = static_cast<int>(audio.size());
    const int ms = std::max(1, static_cast<int>(std::lround(sampleRate / 1000.0)));
    if (size < 130 * ms) {
        return std::nullopt;
    }
    // Loudness of the bass, over 18 ms (a whole
    // cycle of a 55 Hz bass line): a kick rises, a bass line holds
    const std::vector<double> bass = lowPass(audio, 160.0, sampleRate);
    std::vector<double> energy(size + 1, 0.0);
    for (int i = 0; i < size; ++i) {
        energy[i + 1] = energy[i] + bass[i] * bass[i];
    }
    const int window = 18 * ms;
    const auto level = [&](int from, int to) {
        from = std::clamp(from, 0, size);
        to = std::clamp(to, 0, size);
        return to > from ? std::sqrt((energy[to] - energy[from]) / (to - from)) : 0.0;
    };
    const int first = std::max(window, static_cast<int>(expected - maxDistance));
    const int last = std::min(size - 40 * ms, static_cast<int>(expected + maxDistance));
    int attack = -1;
    double bestRise = 0.0;
    for (int i = first; i <= last; ++i) {
        const double rise = level(i, i + window) - level(i - window, i);
        if (rise > bestRise) {
            bestRise = rise;
            attack = i;
        }
    }
    if (attack < 0) {
        return std::nullopt;
    }
    const double top = level(attack, attack + 30 * ms);
    if (top < 0.01 || bestRise < 0.25 * top) {
        // Silence, or a bass that was already playing: no kick
        return std::nullopt;
    }
    // The first sample of the hit: the body and the click of the kick (up
    // to 2 kHz, without hi-hats) leave the level they had before it
    const std::vector<double> body = lowPass(audio, 2000.0, sampleRate);
    const int from = std::max(0, attack - 30 * ms);
    const int quietEnd = std::max(from + ms, attack - 12 * ms);
    double before = 0.0;
    for (int i = from; i < quietEnd; ++i) {
        before = std::max(before, std::abs(body[i]));
    }
    double peak = 0.0;
    for (int i = attack; i < std::min(size, attack + 25 * ms); ++i) {
        peak = std::max(peak, std::abs(body[i]));
    }
    if (peak <= before * 1.15) {
        // Buried in the music: where the bass rises is all there is
        return static_cast<double>(attack);
    }
    const double threshold = before + 0.06 * (peak - before);
    for (int i = quietEnd; i < std::min(size, attack + 12 * ms); ++i) {
        if (std::abs(body[i]) < threshold) {
            continue;
        }
        // Back to where it left the level before it (or crossed zero)
        int start = i;
        while (start > std::max(0, i - ms) && std::abs(body[start - 1]) > before &&
                body[start - 1] * body[i] > 0.0) {
            --start;
        }
        return static_cast<double>(start);
    }
    return static_cast<double>(attack);
}

/// The start of the whole attack of the drums (the click and the body)
/// nearest to the sample `expected`, like the beat grid measures it. The
/// bass of a kick can come 20 ms after its click, so find() alone puts a
/// cue after the hit that is heard. Nothing without a clear jump.
inline std::optional<double> findAttack(const std::vector<float>& audio,
        double expected,
        double maxDistance,
        double sampleRate) {
    const int size = static_cast<int>(audio.size());
    const int ms = std::max(1, static_cast<int>(std::lround(sampleRate / 1000.0)));
    // The peak of every millisecond
    const int bins = size / ms;
    std::vector<double> peak(bins, 0.0);
    for (int bin = 0; bin < bins; ++bin) {
        for (int i = bin * ms; i < (bin + 1) * ms; ++i) {
            peak[bin] = std::max(peak[bin], static_cast<double>(std::abs(audio[i])));
        }
    }
    const auto highest = [&](int from, int to) {
        return *std::max_element(peak.begin() + from, peak.begin() + to);
    };
    constexpr int kBefore = 12;
    constexpr int kAfter = 5;
    const int first = std::max(kBefore, static_cast<int>((expected - maxDistance) / ms));
    const int last = std::min(bins - kAfter, static_cast<int>((expected + maxDistance) / ms));
    int attack = -1;
    double bestJump = 0.0;
    for (int bin = first; bin <= last; ++bin) {
        const double jump = highest(bin, bin + kAfter) - highest(bin - kBefore, bin);
        if (jump > bestJump) {
            bestJump = jump;
            attack = bin;
        }
    }
    if (attack < 0) {
        return std::nullopt;
    }
    const double before = highest(attack - kBefore, attack);
    const double after = highest(attack, attack + kAfter);
    if (after < 0.02 || after < 1.6 * before) {
        return std::nullopt;
    }
    // The first sample that leaves the level before the hit
    const double threshold = before + 0.1 * (after - before);
    for (int i = attack * ms; i < (attack + kAfter) * ms; ++i) {
        if (std::abs(audio[i]) >= threshold) {
            return static_cast<double>(i);
        }
    }
    return std::nullopt;
}

} // namespace kickonset

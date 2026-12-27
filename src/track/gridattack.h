#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <functional>
#include <limits>
#include <vector>

/// Where the drums of a track hit, beat by beat, measured on the whole attack
/// (the click and the body of the kick, not only its bass: the bass of some
/// kicks comes 15 ms after the click). The hit of every beat is found by
/// comparing it with the average hit of the track, so it is exact to a tenth
/// of a millisecond on electronic music and holds on sampled breaks, where no
/// two beats sound the same. Pure math, without the rest of the app.
namespace gridattack {

/// Does `count` independent pieces of work, in any order or at the same time
using Run = std::function<void(int count, const std::function<void(int)>& piece)>;
inline void oneByOne(int count, const std::function<void(int)>& piece) {
    for (int i = 0; i < count; ++i) {
        piece(i);
    }
}

struct Result {
    /// Start of the hit at each line, in values of the bands (NaN: no drums)
    std::vector<double> starts;
    int measured = 0;
};

/// How much louder the band gets at each value (rises only), on a loudness scale
inline std::vector<double> rises(const std::vector<double>& band) {
    const int size = static_cast<int>(band.size());
    std::vector<double> sorted(band);
    const auto p95 = sorted.begin() + sorted.size() * 95 / 100;
    std::nth_element(sorted.begin(), p95, sorted.end());
    const double scale = 0.1 * *p95 + 1e-9;
    std::vector<double> loud(size);
    for (int i = 0; i < size; ++i) {
        loud[i] = std::log1p(band[i] / scale);
    }
    std::vector<double> out(size, 0.0);
    for (int i = 2; i + 2 < size; ++i) {
        out[i] = std::max(0.0, loud[i + 2] - loud[i - 2]);
    }
    return out;
}

/// The rises of both bands together, and their energy up to each value: the
/// same for every measure of a track, made once
struct Rises {
    std::vector<float> hits;
    std::vector<double> energy;
};
inline Rises risesOf(const std::vector<double>& bass, const std::vector<double>& click) {
    const std::size_t size = std::min(bass.size(), click.size());
    Rises out;
    out.hits.resize(size);
    out.energy.assign(size + 1, 0.0);
    for (std::size_t i = 0; i < size; ++i) {
        const double hit = click[i] + 0.5 * bass[i];
        out.hits[i] = static_cast<float>(hit);
        out.energy[i + 1] = out.energy[i] + hit * hit;
    }
    return out;
}

/// `low` is the envelope of the bass, `high` the loudness above it, both at
/// `rate` values per second; `lines` the beat lines, in values
inline Result measure(const std::vector<double>& low,
        const std::vector<double>& high,
        double rate,
        const std::vector<double>& lines,
        const Rises& rise,
        const Run& run = oneByOne) {
    Result result;
    const int lineCount = static_cast<int>(lines.size());
    result.starts.assign(lineCount, std::numeric_limits<double>::quiet_NaN());
    const int size = static_cast<int>(std::min(low.size(), high.size()));
    const double ms = rate / 1000.0;
    const int before = static_cast<int>(25 * ms);
    const int length = before + static_cast<int>(60 * ms);
    const int reach = static_cast<int>(35 * ms);
    const int lags = 2 * reach + 1;
    if (size < 1000 || reach < 8) {
        return result;
    }
    const std::vector<float>& hits = rise.hits;
    const std::vector<double>& energy = rise.energy;
    // The beats whose piece of audio is inside the track
    std::vector<int> beats;
    std::vector<int> pieces;
    for (int i = 0; i < lineCount; ++i) {
        const int from = static_cast<int>(std::lround(lines[i])) - before - reach;
        if (from >= 0 && from + length + 2 * reach < size) {
            beats.push_back(i);
            pieces.push_back(from);
        }
    }
    const int count = static_cast<int>(beats.size());
    if (count < 32) {
        return result;
    }
    constexpr int kClasses = 4; // the beats of a bar sound different
    constexpr int kSmooth = 5;  // the beats around say the same (Hann)
    std::vector<double> weights(2 * kSmooth + 1);
    for (int k = -kSmooth; k <= kSmooth; ++k) {
        weights[k + kSmooth] = 0.5 + 0.5 * std::cos(M_PI * k / (kSmooth + 1));
    }
    std::vector<double> lag(count, 0.0);
    std::vector<double> quality(count, 0.0);
    std::vector<float> match(static_cast<std::size_t>(count) * lags);
    std::vector<double> smooth(lags);
    std::array<std::vector<float>, kClasses> shapes;
    std::array<double, kClasses> powers{};
    constexpr int kPieces = 8;
    for (int pass = 0; pass < 5; ++pass) {
        double moved = 0.0;
        for (int cls = 0; cls < kClasses; ++cls) {
            // The average hit of this beat of the bar
            std::vector<double> pattern(length, 0.0);
            int used = 0;
            for (int b = cls; b < count; b += kClasses) {
                const int from = pieces[b] + reach + static_cast<int>(std::lround(lag[b]));
                const double norm = std::sqrt(
                        energy[from + length] - energy[from] + 1e-9);
                for (int n = 0; n < length; ++n) {
                    pattern[n] += hits[from + n] / norm;
                }
                ++used;
            }
            double mean = 0.0;
            for (double& value : pattern) {
                value /= std::max(1, used);
                mean += value / length;
            }
            double power = 0.0;
            for (double& value : pattern) {
                value -= mean;
                power += value * value;
            }
            power = std::sqrt(power) + 1e-9;
            shapes[cls].assign(pattern.begin(), pattern.end());
            powers[cls] = power;
        }
        run(kPieces, [&](int piece) {
            for (int b = count * piece / kPieces; b < count * (piece + 1) / kPieces; ++b) {
                const float* pShape = shapes[b % kClasses].data();
                const double power = powers[b % kClasses];
                for (int l = 0; l < lags; ++l) {
                    const int from = pieces[b] + l;
                    const float* pHits = &hits[from];
                    float sum = 0.0f;
                    for (int n = 0; n < length; ++n) {
                        sum += pShape[n] * pHits[n];
                    }
                    const double norm =
                            std::sqrt(energy[from + length] - energy[from]) + 1e-6;
                    match[static_cast<std::size_t>(b) * lags + l] =
                            static_cast<float>(sum / norm / power);
                }
            }
        });
        for (int b = 0; b < count; ++b) {
            std::fill(smooth.begin(), smooth.end(), 0.0);
            double sumW = 0.0;
            for (int k = -kSmooth; k <= kSmooth; ++k) {
                if (b + k < 0 || b + k >= count) {
                    continue;
                }
                const double w = weights[k + kSmooth];
                const float* pRow = &match[static_cast<std::size_t>(b + k) * lags];
                sumW += w;
                for (int l = 0; l < lags; ++l) {
                    smooth[l] += w * pRow[l];
                }
            }
            int best = 0;
            double bestScore = -1e9;
            for (int l = 0; l < lags; ++l) {
                // Of two places as good, the one next to the line
                const double score =
                        smooth[l] * (1.0 - 0.15 * std::abs(l - reach) / reach);
                if (score > bestScore) {
                    bestScore = score;
                    best = l;
                }
            }
            double fraction = 0.0;
            if (best > 0 && best + 1 < lags) {
                const double bend = smooth[best - 1] - 2.0 * smooth[best] + smooth[best + 1];
                if (bend < 0.0) {
                    fraction = 0.5 * (smooth[best - 1] - smooth[best + 1]) / bend;
                }
            }
            const double found = std::clamp(best + fraction - reach,
                    static_cast<double>(-reach),
                    static_cast<double>(reach));
            moved = std::max(moved, std::abs(found - lag[b]));
            lag[b] = found;
            quality[b] = smooth[best] / sumW;
        }
        // The hits stay where they are: nothing left to find
        if (moved < 0.02) {
            break;
        }
    }
    std::vector<double> sorted(quality);
    std::nth_element(sorted.begin(), sorted.begin() + count / 2, sorted.end());
    const double enough = std::max(0.08, 0.6 * sorted[count / 2]);
    // The hits put on top of each other: where their attack starts, 20 % of
    // the way up, on the band where it stands out
    const int back = static_cast<int>(35 * ms);
    const int width = back + static_cast<int>(35 * ms);
    std::vector<int> rows;
    for (int b = 0; b < count; ++b) {
        const int from = static_cast<int>(std::lround(lines[beats[b]] + lag[b])) - back;
        if (quality[b] >= enough && std::abs(lag[b]) < 0.95 * reach && from >= 0 &&
                from + width < size) {
            rows.push_back(from);
        }
    }
    if (rows.size() < 32) {
        return result;
    }
    const auto attackOf = [&](const std::vector<double>& band, double* pContrast) {
        std::vector<double> shape(width);
        std::vector<double> column(rows.size());
        for (int n = 0; n < width; ++n) {
            for (std::size_t r = 0; r < rows.size(); ++r) {
                column[r] = band[rows[r] + n];
            }
            std::nth_element(column.begin(), column.begin() + column.size() / 2, column.end());
            shape[n] = column[column.size() / 2];
        }
        int steepest = 2;
        for (int n = 2; n + 2 < width; ++n) {
            if (shape[n + 2] - shape[n - 2] > shape[steepest + 2] - shape[steepest - 2]) {
                steepest = n;
            }
        }
        int peak = steepest;
        for (int n = steepest; n < std::min(width, steepest + static_cast<int>(6 * ms)); ++n) {
            if (shape[n] > shape[peak]) {
                peak = n;
            }
        }
        double floorLevel = shape[peak];
        for (int n = std::max(0, peak - static_cast<int>(15 * ms)); n <= peak; ++n) {
            floorLevel = std::min(floorLevel, shape[n]);
        }
        *pContrast = shape[peak] / (floorLevel + 1e-9);
        const double threshold = floorLevel + 0.2 * (shape[peak] - floorLevel);
        int n = peak;
        while (n > 1 && shape[n - 1] > threshold) {
            --n;
        }
        const double step = shape[n] - shape[n - 1];
        // Each value of the loudness covers the audio up to the next one
        return n - 1 + (step > 0.0 ? (threshold - shape[n - 1]) / step : 1.0) + 0.5 - back;
    };
    double highContrast = 0.0;
    double lowContrast = 0.0;
    const double highAttack = attackOf(high, &highContrast);
    const double lowAttack = attackOf(low, &lowContrast) - 0.5;
    // A kick without any click (or a hi-hat in front of it): the bass tells
    const double attack =
            highContrast >= 1.8 || highContrast >= lowContrast ? highAttack : lowAttack;
    for (int b = 0; b < count; ++b) {
        if (quality[b] >= enough && std::abs(lag[b]) < 0.95 * reach) {
            result.starts[beats[b]] = lines[beats[b]] + lag[b] + attack;
            ++result.measured;
        }
    }
    return result;
}

inline Result measure(const std::vector<double>& low,
        const std::vector<double>& high,
        double rate,
        const std::vector<double>& lines) {
    return measure(low, high, rate, lines, risesOf(rises(low), rises(high)));
}

} // namespace gridattack

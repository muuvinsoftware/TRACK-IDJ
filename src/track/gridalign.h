#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <limits>
#include <vector>

#include "track/gridattack.h"

/// The ALIGN key of the beat grid: from the kick the DJ points at, the drums
/// are followed beat by beat to both ends of the track and every beat line is
/// put on them, also when the tempo moves (tape, vinyl, a drummer, edits).
/// The kick pointed at is the 1 of the bars. Pure math on two envelopes of
/// the audio, without the rest of the app: easy to test.
namespace gridalign {

/// The bass of the kicks (without lag) and the loudness above it, one value
/// every few frames, made from the audio piece by piece
class Bands {
  public:
    explicit Bands(double sampleRate)
            : m_sampleRate(sampleRate),
              m_hop(std::max(1, static_cast<int>(std::lround(sampleRate / 2756.25)))) {
        for (std::size_t i = 0; i < kQ.size(); ++i) {
            m_low[i].setLowPass(250.0, kQ[i], sampleRate);
        }
        m_high.setHighPass(400.0, sampleRate);
    }

    void process(double mono) {
        double low = mono;
        for (Section& section : m_low) {
            low = section.process(low);
        }
        if (m_count == 0) {
            m_band.push_back(static_cast<float>(low));
        }
        const double high = m_high.process(mono);
        m_energy += high * high;
        if (++m_count == m_hop) {
            m_attack.push_back(std::sqrt(m_energy / m_hop));
            m_energy = 0.0;
            m_count = 0;
        }
    }

    /// The same for a piece of the audio, `at(i)` is the mono value i
    template<typename At>
    void process(int count, const At& at) {
        Section first = m_low[0];
        Section second = m_low[1];
        Section high = m_high;
        double energy = m_energy;
        int phase = m_count;
        for (int i = 0; i < count; ++i) {
            const double mono = at(i);
            const double low = second.process(first.process(mono));
            if (phase == 0) {
                m_band.push_back(static_cast<float>(low));
            }
            const double top = high.process(mono);
            energy += top * top;
            if (++phase == m_hop) {
                m_attack.push_back(std::sqrt(energy / m_hop));
                energy = 0.0;
                phase = 0;
            }
        }
        m_low = {first, second};
        m_high = high;
        m_energy = energy;
        m_count = phase;
    }

    /// The values of the audio that follows, made apart: it was started some
    /// values earlier (`skip`), so its filters are settled where this one ends
    void append(const Bands& next, int skip) {
        m_band.insert(m_band.end(),
                next.m_band.begin() + std::min<std::size_t>(skip, next.m_band.size()),
                next.m_band.end());
        m_attack.insert(m_attack.end(),
                next.m_attack.begin() + std::min<std::size_t>(skip, next.m_attack.size()),
                next.m_attack.end());
    }

    int hop() const {
        return m_hop;
    }
    double rate() const {
        return m_sampleRate / m_hop;
    }
    const std::vector<double>& high() const {
        return m_attack;
    }
    /// The envelope of the bass; the second pass undoes the lag of the first
    std::vector<double> low() const {
        const int size = static_cast<int>(m_band.size());
        std::vector<double> band(m_band.begin(), m_band.end());
        for (const double q : kQ) {
            Section section;
            section.setLowPass(250.0, q, rate());
            for (int n = size - 1; n >= 0; --n) {
                band[n] = section.process(band[n]);
            }
        }
        const double omega = 2.0 * M_PI * 60.0;
        std::vector<double> envelope(size, 0.0);
        for (int n = 1; n + 1 < size; ++n) {
            const double slope = (band[n + 1] - band[n - 1]) * rate() / 2.0 / omega;
            envelope[n] = std::sqrt(band[n] * band[n] + slope * slope);
        }
        return envelope;
    }

  private:
    static constexpr std::array<double, 2> kQ{0.54119610, 1.30656296};
    struct Section {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0, z1 = 0.0, z2 = 0.0;
        void set(double cutoff, double q, double sampleRate, bool high) {
            const double w0 = 2.0 * M_PI * cutoff / sampleRate;
            const double alpha = std::sin(w0) / (2.0 * q);
            const double cosW0 = std::cos(w0);
            const double a0 = 1.0 + alpha;
            b0 = (high ? 1.0 + cosW0 : 1.0 - cosW0) / 2.0 / a0;
            b1 = (high ? -(1.0 + cosW0) : 1.0 - cosW0) / a0;
            b2 = b0;
            a1 = -2.0 * cosW0 / a0;
            a2 = (1.0 - alpha) / a0;
        }
        void setLowPass(double cutoff, double q, double sampleRate) {
            set(cutoff, q, sampleRate, false);
        }
        void setHighPass(double cutoff, double sampleRate) {
            set(cutoff, std::sqrt(0.5), sampleRate, true);
        }
        double process(double in) {
            const double out = b0 * in + z1;
            z1 = b1 * in - a1 * out + z2;
            z2 = b2 * in - a2 * out;
            return out;
        }
    };
    double m_sampleRate;
    int m_hop;
    int m_count = 0;
    double m_energy = 0.0;
    std::array<Section, 2> m_low;
    Section m_high;
    std::vector<float> m_band;
    std::vector<double> m_attack;
};

struct Result {
    /// The beat lines, in values of the bands; empty when it did not work
    std::vector<double> lines;
    /// The line that is the 1 of the bars
    int anchor = 0;
    /// One tempo from start to end: lines[0] + i * length
    bool constant = false;
    double length = 0.0;
    /// Beats with drums that were measured
    int measured = 0;
    /// Middle distance from the drums to the lines, in values
    double miss = 0.0;
    /// There is a kick where the DJ pointed
    bool kick = false;
    /// Parts of the track that were moved onto their own kicks
    int moved = 0;
};

namespace detail {

constexpr double kNaN = std::numeric_limits<double>::quiet_NaN();

/// A click this near to a beat of the track (in beats) means that beat, also
/// when a hi-hat next to it is louder
constexpr double kNextToBeat = 0.2;

inline double median(std::vector<double> list) {
    if (list.empty()) {
        return 0.0;
    }
    std::nth_element(list.begin(), list.begin() + list.size() / 2, list.end());
    return list[list.size() / 2];
}

/// Strength of the hits, `step` values of the bands per value. Loud and
/// quiet parts of the track count nearly the same; with `pTrust` the parts
/// without kicks count little (it says how much, 0 to 1).
inline std::vector<double> hits(
        const std::vector<double>& low,
        const std::vector<double>& high,
        const std::vector<double>& bass,
        const std::vector<double>& click,
        int step,
        double rate,
        std::vector<double>* pTrust) {
    const int size = static_cast<int>(std::min(low.size(), high.size())) / step;
    std::vector<double> out(size, 0.0);
    for (int i = 0; i < size; ++i) {
        for (int k = i * step; k < (i + 1) * step; ++k) {
            out[i] = std::max(out[i], bass[k] + 0.6 * click[k]);
        }
    }
    // The strongest hits of the 6 seconds around
    const int block = std::max(1, static_cast<int>(rate / step));
    const int blocks = size / block + 1;
    std::vector<double> top(blocks, 0.0);
    for (int i = 0; i < size; ++i) {
        top[i / block] = std::max(top[i / block], out[i]);
    }
    const double usual = median(top);
    std::vector<double> around(blocks, 0.0);
    for (int b = 0; b < blocks; ++b) {
        for (int k = std::max(0, b - 3); k <= std::min(blocks - 1, b + 3); ++k) {
            around[b] = std::max(around[b], top[k]);
        }
    }
    // Where the kicks are gone (a break) the bass line, often between the
    // beats, does not pull the lines away: they run on with the tempo
    std::vector<double> loud(blocks, 0.0);
    for (int i = 0; i < size * step; ++i) {
        double& value = loud[i / step / block];
        value = std::max(value, low[i]);
    }
    const double kick = median(loud);
    if (pTrust) {
        pTrust->assign(size, 1.0);
    }
    double power = 0.0;
    for (int i = 0; i < size; ++i) {
        const int b = i / block;
        double level = 0.0;
        for (int k = std::max(0, b - 1); k <= std::min(blocks - 1, b + 1); ++k) {
            level = std::max(level, loud[k]);
        }
        if (pTrust) {
            const double trust = std::min(1.0, level / (0.5 * kick + 1e-12));
            (*pTrust)[i] = trust * trust;
            out[i] *= trust * trust;
        }
        out[i] /= (std::max(around[b], 0.4 * usual) + 1e-9);
        power += out[i] * out[i];
    }
    const double scale = std::sqrt(power / std::max(1, size)) + 1e-9;
    for (double& value : out) {
        value /= scale;
    }
    return out;
}

/// Length of the beat along the track (one value every `step` values of
/// `on`), near `length`: how well the hits repeat after 1 to 8 beats
inline std::vector<double> tempoCurve(
        const std::vector<double>& on, double length, double rate, int step) {
    // Half the resolution: enough here, and four times as fast
    const int size = static_cast<int>(on.size()) / 2;
    std::vector<float> half(size);
    for (int i = 0; i < size; ++i) {
        half[i] = static_cast<float>(std::max(on[2 * i], on[2 * i + 1]));
    }
    // Hits a little wider, so a beat that moves still meets the next one
    std::vector<float> wide(size, 0.0f);
    for (int i = 2; i + 2 < size; ++i) {
        wide[i] = half[i] + 0.7f * (half[i - 1] + half[i + 1]) +
                0.3f * (half[i - 2] + half[i + 2]);
    }
    const double base = length / 2.0;
    constexpr int kSteps = 60; // up to 6 % slower or faster, by 0.1 %
    constexpr int kStates = 2 * kSteps + 1;
    constexpr int kBeats = 8;
    const int window = static_cast<int>(6.0 * rate / 2.0); // to each side
    const int count = static_cast<int>(on.size()) / step + 1;
    std::vector<std::vector<double>> score(count, std::vector<double>(kStates, 0.0));
    std::vector<double> repeat;
    for (int c = 0; c < count; ++c) {
        const int center = c * step / 2;
        const int from = std::max(0, center - window);
        const int to = std::min(size, center + window);
        double power = 1e-3;
        for (int i = from; i < to; ++i) {
            power += wide[i] * wide[i];
        }
        for (int k = 1; k <= kBeats; ++k) {
            const int first = static_cast<int>(k * base * 0.94) - 1;
            const int last = static_cast<int>(k * base * 1.06) + 2;
            repeat.assign(last - first + 1, 0.0);
            for (int lag = first; lag <= last; ++lag) {
                float sum = 0.0f;
                const int end = std::min(to, size - lag);
                for (int i = from; i < end; ++i) {
                    sum += wide[i] * wide[i + lag];
                }
                repeat[lag - first] = sum;
            }
            for (int s = 0; s < kStates; ++s) {
                const double at = k * base * (1.0 + 0.001 * (s - kSteps)) - first;
                const int n = static_cast<int>(at);
                score[c][s] += (repeat[n] + (at - n) * (repeat[n + 1] - repeat[n])) / power / kBeats;
            }
        }
    }
    // The best way through: the tempo does not jump without a reason
    std::vector<std::vector<int>> from(count, std::vector<int>(kStates, 0));
    std::vector<double> best(score[0]);
    for (int c = 1; c < count; ++c) {
        std::vector<double> next(kStates);
        for (int s = 0; s < kStates; ++s) {
            double top = -1e18;
            for (int p = 0; p < kStates; ++p) {
                const double value = best[p] - 0.004 * std::abs(s - p);
                if (value > top) {
                    top = value;
                    from[c][s] = p;
                }
            }
            next[s] = top + score[c][s];
        }
        best = std::move(next);
    }
    int state = static_cast<int>(std::max_element(best.begin(), best.end()) - best.begin());
    std::vector<double> curve(count);
    for (int c = count - 1; c >= 0; --c) {
        curve[c] = length * (1.0 + 0.001 * (state - kSteps));
        state = from[c][state];
    }
    return curve;
}

/// The beat detector sometimes counts 4 beats where there are 3 (162 BPM on a
/// track of 121): the length whose first 4 beats repeat the hits best. Only a
/// much better one replaces `length`; half and double stay, they are a choice.
/// `minute` is the length of a minute in the same steps.
inline double realLength(const std::vector<double>& on, double length, double minute) {
    const int size = static_cast<int>(on.size());
    // Each hit a little wide, and only what is above the usual level
    std::vector<float> wide(size, 0.0f);
    double mean = 0.0;
    for (int i = 1; i + 1 < size; ++i) {
        wide[i] = static_cast<float>(std::max({on[i - 1], on[i], on[i + 1]}));
        mean += wide[i] / size;
    }
    for (float& value : wide) {
        value -= static_cast<float>(mean);
    }
    // Every second value, against the even and the odd ones: in one go
    std::array<std::vector<float>, 2> second;
    for (int i = 0; i < size; ++i) {
        second[i % 2].push_back(wide[i]);
    }
    const auto repeats = [&](double ratio, double* pBest) {
        double top = 0.0;
        for (int s = -20; s <= 20; ++s) {
            const double beat = length * ratio * (1.0 + 0.002 * s);
            double score = 0.0;
            for (int k = 1; k <= 4; ++k) {
                const int lag = static_cast<int>(std::lround(k * beat));
                const float* pHere = second[0].data();
                const float* pThere = second[lag % 2].data() + lag / 2;
                const int count = std::max(0, (size - lag + 1) / 2);
                float sum = 0.0f;
                for (int i = 0; i < count; ++i) {
                    sum += pHere[i] * pThere[i];
                }
                score += sum / std::max(1, (size - lag) / 2);
            }
            if (score > top) {
                top = score;
                *pBest = beat;
            }
        }
        return top;
    };
    double best = length;
    double own = length;
    double top = 1.3 * repeats(1.0, &own);
    for (const double ratio : {3.0 / 4.0, 4.0 / 3.0, 2.0 / 3.0, 3.0 / 2.0}) {
        // Only to a tempo that music is counted in
        const double bpm = minute / (length * ratio);
        if (bpm < 80.0 || bpm > 190.0) {
            continue;
        }
        double beat = length;
        const double score = repeats(ratio, &beat);
        if (score > top) {
            top = score;
            best = beat;
        }
    }
    return best;
}

/// The beats after `start` (not in the result), each about one length of
/// `curve` after the one before, on the strongest hits all along the track.
/// With a start of -1 the best beats of the whole track, wherever they begin.
template<typename On, typename Length, typename Trust>
std::vector<int> follow(const On& on,
        const Length& lengthAt,
        const Trust& trustAt,
        int start,
        int size,
        double* pScore) {
    std::vector<double> best(size, -1e18);
    std::vector<int> from(size, -1);
    const int opening = start < 0 ? static_cast<int>(1.17 * lengthAt(0)) : -1;
    if (start >= 0) {
        best[start] = 0.0;
    }
    std::vector<double> logs(std::max(2, size), 0.0);
    for (std::size_t i = 1; i < std::min<std::size_t>(logs.size(), 4096); ++i) {
        logs[i] = std::log(static_cast<double>(i));
    }
    for (int t = start + 1; t < size; ++t) {
        const double length = lengthAt(t);
        const double logLength = std::log(length);
        // Without kicks the tempo decides, not every small sound
        const double tight = 2000.0 / std::max(0.05, trustAt(t));
        const int shortest = static_cast<int>(0.85 * length);
        const int longest = static_cast<int>(1.17 * length) + 1;
        for (int lag = shortest; lag <= longest && t - lag >= std::max(0, start); ++lag) {
            if (best[t - lag] < -1e17) {
                continue;
            }
            const double off = logs[lag] - logLength;
            const double value = best[t - lag] - tight * off * off;
            if (value > best[t]) {
                best[t] = value;
                from[t] = t - lag;
            }
        }
        if (from[t] < 0 && t <= opening) {
            best[t] = 0.0;
            from[t] = -2; // the first beat
        }
        if (from[t] != -1) {
            best[t] += on(t);
        }
    }
    int end = -1;
    for (int t = std::max(start + 1, size - static_cast<int>(lengthAt(size - 1)));
            t < size;
            ++t) {
        if (from[t] != -1 && (end < 0 || best[t] > best[end])) {
            end = t;
        }
    }
    // How well all of them fit together
    *pScore = end >= 0 ? best[end] : 0.0;
    std::vector<int> beats;
    for (int t = end; t >= 0 && t > start; t = from[t]) {
        beats.push_back(t);
    }
    std::reverse(beats.begin(), beats.end());
    return beats;
}

/// Where beat i is, by a curve through the hits of the `window` beats on
/// each side (nearer ones count more, odd ones do not count)
inline double smoothAt(const std::vector<double>& starts, int i, int window, bool skipSelf) {
    const int size = static_cast<int>(starts.size());
    const int first = std::max(0, i - window);
    const int last = std::min(size - 1, i + window);
    std::array<double, 64> trust;
    trust.fill(1.0);
    double value = kNaN;
    for (int pass = 0; pass < 3; ++pass) {
        // Normal equations of a + b k + c k^2
        double s0 = 0, s1 = 0, s2 = 0, s3 = 0, s4 = 0, p0 = 0, p1 = 0, p2 = 0;
        int before = 0;
        int after = 0;
        double origin = kNaN;
        for (int j = first; j <= last; ++j) {
            if (std::isnan(starts[j]) || (skipSelf && j == i)) {
                continue;
            }
            const double w0 = trust[j - first];
            if (w0 <= 0.0) {
                continue;
            }
            if (std::isnan(origin)) {
                origin = starts[j];
            }
            const double k = j - i;
            const double d = std::abs(k) / (window + 1);
            const double w = w0 * std::pow(1.0 - d * d * d, 3.0);
            const double p = starts[j] - origin;
            s0 += w;
            s1 += w * k;
            s2 += w * k * k;
            s3 += w * k * k * k;
            s4 += w * k * k * k * k;
            p0 += w * p;
            p1 += w * p * k;
            p2 += w * p * k * k;
            before += k <= 0 ? 1 : 0;
            after += k >= 0 ? 1 : 0;
        }
        const int needed = std::max(2, window / 2);
        // At the ends of the drums the curve still holds, with enough hits
        const bool isEnd = !std::isnan(starts[i]) && !skipSelf && before + after >= 8;
        if ((before < needed || after < needed) && !isEnd) {
            // Only from one side: a straight line, and only near its hits
            if (before + after < needed + 2 || (before == 0 && after == 0)) {
                return kNaN;
            }
            const bool here = !std::isnan(starts[i]) || (before > 0 && after > 0);
            if (!here) {
                return kNaN;
            }
            const double det = s0 * s2 - s1 * s1;
            if (std::abs(det) < 1e-9) {
                return kNaN;
            }
            const double b = (s0 * p1 - s1 * p0) / det;
            const double a = (p0 - b * s1) / s0;
            value = a;
            if (pass == 2) {
                return origin + value;
            }
            std::vector<double> errors;
            for (int j = first; j <= last; ++j) {
                if (!std::isnan(starts[j])) {
                    errors.push_back(std::abs(starts[j] - origin - a - b * (j - i)));
                }
            }
            const double limit = 6.0 * std::max(0.5, median(errors));
            for (int j = first; j <= last; ++j) {
                if (!std::isnan(starts[j])) {
                    const double e = (starts[j] - origin - a - b * (j - i)) / limit;
                    trust[j - first] = std::abs(e) < 1.0 ? (1 - e * e) * (1 - e * e) : 0.0;
                }
            }
            continue;
        }
        // Cramer's rule on the 3 x 3 system
        const double m00 = s2 * s4 - s3 * s3;
        const double m01 = s1 * s4 - s2 * s3;
        const double m02 = s1 * s3 - s2 * s2;
        const double det = s0 * m00 - s1 * m01 + s2 * m02;
        if (std::abs(det) < 1e-9) {
            return kNaN;
        }
        const double a = (p0 * m00 - s1 * (p1 * s4 - s3 * p2) + s2 * (p1 * s3 - s2 * p2)) / det;
        const double b = (s0 * (p1 * s4 - s3 * p2) - p0 * m01 + s2 * (s1 * p2 - p1 * s2)) / det;
        const double c = (s0 * (s2 * p2 - s3 * p1) - s1 * (s1 * p2 - p1 * s2) + p0 * m02) / det;
        value = a;
        if (pass == 2) {
            return origin + value;
        }
        std::vector<double> errors;
        for (int j = first; j <= last; ++j) {
            if (!std::isnan(starts[j])) {
                const double k = j - i;
                errors.push_back(std::abs(starts[j] - origin - a - b * k - c * k * k));
            }
        }
        const double limit = 6.0 * std::max(0.5, median(errors));
        for (int j = first; j <= last; ++j) {
            if (!std::isnan(starts[j])) {
                const double k = j - i;
                const double e = (starts[j] - origin - a - b * k - c * k * k) / limit;
                trust[j - first] = std::abs(e) < 1.0 ? (1 - e * e) * (1 - e * e) : 0.0;
            }
        }
    }
    return kNaN;
}

/// The lines through the measured hits: tight where the tempo moves, wide
/// where only the hits themselves are loose. The beats without drums run
/// evenly between the ones that have them.
template<typename Length>
std::vector<double> smooth(
        const std::vector<double>& starts, double length, const Length& lengthAt) {
    const int size = static_cast<int>(starts.size());
    constexpr std::array<int, 4> kWindows{16, 10, 6, 3};
    // How well the beats around predict each hit, for each window
    std::array<std::vector<double>, kWindows.size()> errors;
    for (std::size_t w = 0; w < kWindows.size(); ++w) {
        std::vector<double> sum(size + 1, 0.0);
        std::vector<int> count(size + 1, 0);
        for (int i = 0; i < size; ++i) {
            double error = kNaN;
            if (!std::isnan(starts[i])) {
                error = std::abs(smoothAt(starts, i, kWindows[w], true) - starts[i]);
            }
            const bool ok = !std::isnan(error);
            sum[i + 1] = sum[i] + (ok ? std::min(error, 0.05 * length) : 0.0);
            count[i + 1] = count[i] + (ok ? 1 : 0);
        }
        errors[w].assign(size, std::numeric_limits<double>::max());
        for (int i = 0; i < size; ++i) {
            const int a = std::max(0, i - 24);
            const int b = std::min(size, i + 25);
            if (count[b] - count[a] >= 6) {
                errors[w][i] = (sum[b] - sum[a]) / (count[b] - count[a]);
            }
        }
    }
    std::vector<double> lines(size, kNaN);
    for (int i = 0; i < size; ++i) {
        std::size_t best = 0;
        for (std::size_t w = 1; w < kWindows.size(); ++w) {
            if (errors[w][i] < 0.9 * errors[best][i]) {
                best = w;
            }
        }
        for (std::size_t w = best; w < kWindows.size() && std::isnan(lines[i]); ++w) {
            lines[i] = smoothAt(starts, i, kWindows[w], false);
        }
    }
    int first = -1;
    int last = -1;
    for (int i = 0; i < size; ++i) {
        if (!std::isnan(lines[i])) {
            first = first < 0 ? i : first;
            last = i;
        }
    }
    if (last - first < 16) {
        return {};
    }
    const auto lengthNear = [&](int from, int to) {
        std::vector<double> gaps;
        for (int i = std::max(first, from); i < std::min(last, to); ++i) {
            if (!std::isnan(lines[i]) && !std::isnan(lines[i + 1])) {
                gaps.push_back(lines[i + 1] - lines[i]);
            }
        }
        return gaps.size() >= 4 ? median(gaps) : kNaN;
    };
    for (int i = first; i < last; ++i) {
        if (!std::isnan(lines[i + 1])) {
            continue;
        }
        int next = i + 1;
        while (std::isnan(lines[next])) {
            ++next;
        }
        // The tempo heard around there, fitted to the beats at both ends
        const double span = lines[next] - lines[i];
        const int beats = next - i;
        double sum = 0.0;
        for (int k = 0; k < beats; ++k) {
            sum += lengthAt(lines[i] + (k + 0.5) * span / beats);
        }
        double at = 0.0;
        const double start = lines[i];
        for (int k = 1; k < beats; ++k) {
            at += lengthAt(start + (k - 0.5) * span / beats);
            lines[i + k] = start + span * at / sum;
        }
        i = next - 1;
    }
    double edge = lengthNear(first, first + 24);
    for (int i = first - 1; i >= 0; --i) {
        lines[i] = lines[i + 1] - (std::isnan(edge) ? length : edge);
    }
    edge = lengthNear(last - 24, last);
    for (int i = last + 1; i < size; ++i) {
        lines[i] = lines[i - 1] + (std::isnan(edge) ? length : edge);
    }
    return lines;
}

/// The clock of a machine: one straight line that most of the lines sit on to
/// 1.5 ms, at the start of the track and at its end too. Busy drums can pull
/// some bars off it in between; a tape or a drummer never comes back to the
/// same line so exactly, and after an edit it does not come back at all.
inline bool steadyClock(const std::vector<double>& lines, double ms, double* pPhase, double* pLength) {
    constexpr int kBlock = 16;
    const int size = static_cast<int>(lines.size());
    const int blocks = size / kBlock;
    if (blocks < 9) {
        return false;
    }
    std::vector<double> place(blocks, 0.0);
    for (int b = 0; b < blocks; ++b) {
        for (int i = b * kBlock; i < (b + 1) * kBlock; ++i) {
            place[b] += lines[i] / kBlock;
        }
    }
    int most = 0;
    int bestA = 0;
    int bestB = 0;
    const auto isOn = [&](int a, int b, int c) {
        const double line = place[a] + (place[b] - place[a]) * (c - a) / (b - a);
        return std::abs(place[c] - line) < 1.5 * ms;
    };
    for (int a = 0; a < blocks; ++a) {
        for (int b = a + std::max(1, blocks / 3); b < blocks; ++b) {
            int on = 0;
            for (int c = 0; c < blocks; ++c) {
                on += isOn(a, b, c) ? 1 : 0;
            }
            if (on > most) {
                most = on;
                bestA = a;
                bestB = b;
            }
        }
    }
    const int edge = std::max(2, blocks / 4);
    int head = 0;
    int tail = 0;
    double s0 = 0, s1 = 0, s2 = 0, p0 = 0, p1 = 0;
    for (int c = 0; c < blocks; ++c) {
        if (!isOn(bestA, bestB, c)) {
            continue;
        }
        head += c < edge ? 1 : 0;
        tail += c >= blocks - edge ? 1 : 0;
        s0 += 1;
        s1 += c;
        s2 += c * c;
        p0 += place[c];
        p1 += place[c] * c;
    }
    if (most * 100 < blocks * 40 || head * 3 < edge || tail * 3 < edge) {
        return false;
    }
    const double slope = (s0 * p1 - s1 * p0) / (s0 * s2 - s1 * s1);
    *pLength = slope / kBlock;
    // The middle of block c is at beat c * kBlock + (kBlock - 1) / 2
    *pPhase = (p0 - slope * s1) / s0 - *pLength * (kBlock - 1) / 2.0;
    return true;
}

/// One straight line through the hits of the whole track
inline bool straight(const std::vector<double>& starts, double* pPhase, double* pLength) {
    const int size = static_cast<int>(starts.size());
    std::vector<double> trust(size, 1.0);
    for (int pass = 0; pass < 12; ++pass) {
        double s0 = 0, s1 = 0, s2 = 0, p0 = 0, p1 = 0;
        for (int i = 0; i < size; ++i) {
            if (!std::isnan(starts[i]) && trust[i] > 0.0) {
                s0 += trust[i];
                s1 += trust[i] * i;
                s2 += trust[i] * i * i;
                p0 += trust[i] * starts[i];
                p1 += trust[i] * starts[i] * i;
            }
        }
        const double det = s0 * s2 - s1 * s1;
        if (det <= 0.0) {
            return false;
        }
        *pLength = (s0 * p1 - s1 * p0) / det;
        *pPhase = (p0 - *pLength * s1) / s0;
        std::vector<double> errors;
        for (int i = 0; i < size; ++i) {
            if (!std::isnan(starts[i])) {
                errors.push_back(std::abs(starts[i] - *pPhase - *pLength * i));
            }
        }
        const double limit = 6.0 * std::max(0.5, median(errors));
        for (int i = 0; i < size; ++i) {
            if (!std::isnan(starts[i])) {
                const double e = (starts[i] - *pPhase - *pLength * i) / limit;
                trust[i] = std::abs(e) < 1.0 ? (1 - e * e) * (1 - e * e) : 0.0;
            }
        }
    }
    return true;
}

/// Most music runs on one clock from start to end. The tempo near `length`
/// whose lines meet the most hits of the whole track, breaks and all; also
/// how many meet at each place in the beat (`pFold`, one value per step).
inline double findClock(const std::vector<double>& on,
        double length,
        std::vector<float>* pFold,
        const gridattack::Run& run = gridattack::oneByOne) {
    const int size = static_cast<int>(on.size());
    std::vector<std::pair<std::uint32_t, float>> points;
    for (int i = 1; i + 1 < size; ++i) {
        if (on[i] >= 1.0 && on[i] >= on[i - 1] && on[i] > on[i + 1]) {
            points.emplace_back(static_cast<std::uint32_t>(i), static_cast<float>(std::min(on[i], 6.0)));
        }
    }
    const int bins = static_cast<int>(std::lround(length));
    if (points.size() < 64 || bins < 16) {
        return 0.0;
    }
    std::vector<float> fold(bins);
    const auto scoreOf = [&](double beat, std::vector<float>& fold) {
        std::fill(fold.begin(), fold.end(), 0.0f);
        // A whole beat is 2^32: what is over a beat falls off by itself
        const auto perStep = static_cast<std::uint32_t>(std::llround(4294967296.0 / beat));
        for (const auto& [at, weight] : points) {
            const std::uint32_t inBeat = at * perStep;
            fold[(static_cast<std::uint64_t>(inBeat) * bins) >> 32] += weight;
        }
        float top = 0.0f;
        for (int b = 0; b < bins; ++b) {
            top = std::max(top,
                    fold[b] + 0.7f * (fold[(b + 1) % bins] + fold[(b + bins - 1) % bins]));
        }
        return top;
    };
    // Steps so fine that the last beat moves less than two values
    const double step = 1.5 * length / size;
    const int steps = static_cast<int>(0.025 * length / step);
    constexpr int kPieces = 8;
    std::array<std::pair<float, double>, kPieces> found{};
    run(kPieces, [&](int piece) {
        std::vector<float> own(bins);
        const int count = 2 * steps + 1;
        for (int s = count * piece / kPieces; s < count * (piece + 1) / kPieces; ++s) {
            const double beat = length + (s - steps) * step;
            const float score = scoreOf(beat, own);
            if (score > found[piece].first) {
                found[piece] = {score, beat};
            }
        }
    });
    double best = 0.0;
    float top = 0.0f;
    for (const auto& [score, beat] : found) {
        if (score > top) {
            top = score;
            best = beat;
        }
    }
    if (best > 0.0) {
        scoreOf(best, fold);
        pFold->assign(bins, 0.0f);
        for (int b = 0; b < bins; ++b) {
            (*pFold)[b] = fold[b] + 0.7f * (fold[(b + 1) % bins] + fold[(b + bins - 1) % bins]);
        }
    }
    return best;
}

/// One straight line through the hits measured from lines of one tempo: true
/// when most parts of the track with drums sit on it, the start and the end
/// too. Parts where something else pulls the hits off do not count.
inline bool onClock(const std::vector<double>& starts, double ms, double* pPhase, double* pLength) {
    constexpr int kBlock = 16;
    const int size = static_cast<int>(starts.size());
    struct Part {
        double beat;
        double place;
    };
    std::vector<Part> parts;
    for (int from = 0; from < size; from += kBlock) {
        std::vector<double> places;
        double beats = 0.0;
        for (int i = from; i < std::min(size, from + kBlock); ++i) {
            if (!std::isnan(starts[i])) {
                places.push_back(starts[i] - *pLength * i);
                beats += i;
            }
        }
        if (places.size() >= 6) {
            const double beat = beats / places.size();
            parts.push_back({beat, median(places) + *pLength * beat});
        }
    }
    const int count = static_cast<int>(parts.size());
    if (count < 8) {
        return false;
    }
    int most = 0;
    double phase = 0.0;
    double length = 0.0;
    for (int a = 0; a < count; ++a) {
        for (int b = a + std::max(1, count / 3); b < count; ++b) {
            const double slope = (parts[b].place - parts[a].place) / (parts[b].beat - parts[a].beat);
            const double start = parts[a].place - slope * parts[a].beat;
            int on = 0;
            for (const Part& part : parts) {
                on += std::abs(part.place - start - slope * part.beat) < 1.5 * ms ? 1 : 0;
            }
            if (on > most) {
                most = on;
                phase = start;
                length = slope;
            }
        }
    }
    const int edge = std::max(2, count / 4);
    int head = 0;
    int tail = 0;
    for (int c = 0; c < count; ++c) {
        if (std::abs(parts[c].place - phase - length * parts[c].beat) < 1.5 * ms) {
            head += c < edge ? 1 : 0;
            tail += c >= count - edge ? 1 : 0;
        }
    }
    if (most * 100 < count * 50 || head * 3 < edge || tail * 3 < edge) {
        return false;
    }
    // Exactly, through every hit near that line
    for (int pass = 0; pass < 4; ++pass) {
        const double reach = (pass == 0 ? 4.0 : 2.0) * ms;
        double s0 = 0, s1 = 0, s2 = 0, p0 = 0, p1 = 0;
        for (int i = 0; i < size; ++i) {
            const double away = starts[i] - phase - length * i;
            if (!std::isnan(starts[i]) && std::abs(away) < reach) {
                const double k = i - 0.5 * size;
                const double e = away / reach;
                const double w = (1.0 - e * e) * (1.0 - e * e);
                s0 += w;
                s1 += w * k;
                s2 += w * k * k;
                p0 += w * away;
                p1 += w * away * k;
            }
        }
        const double det = s0 * s2 - s1 * s1;
        if (s0 < 16.0 || det <= 0.0) {
            return false;
        }
        const double slope = (s0 * p1 - s1 * p0) / det;
        phase += (p0 - slope * s1) / s0 - slope * 0.5 * size;
        length += slope;
    }
    *pPhase = phase;
    *pLength = length;
    return true;
}

/// An edit can put the rest of the track on another place in the beat, with
/// the same tempo: then one line does not hold for both sides, though the
/// hi-hats between the kicks look like hits on it. True when the hits around
/// some place in the track change over to another place in the beat.
inline bool changesOver(const std::vector<double>& on, double phase, double length) {
    constexpr int kBins = 48;
    constexpr int kBeats = 16;
    const int size = static_cast<int>(on.size());
    const int parts = static_cast<int>(size / (length * kBeats)) + 1;
    std::vector<std::array<double, kBins>> fold(parts);
    for (auto& part : fold) {
        part.fill(0.0);
    }
    for (int t = 0; t < size; ++t) {
        if (on[t] < 0.5) {
            continue;
        }
        const double beats = std::max(0.0, (t - phase) / length + 1.0 + 0.5 / kBins);
        const int beat = static_cast<int>(beats);
        fold[std::min(parts - 1, beat / kBeats)][static_cast<int>((beats - beat) * kBins)] +=
                std::min(on[t], 6.0);
    }
    const auto at = [&](int part, int bin) {
        return fold[part][bin] +
                0.5 * (fold[part][(bin + 1) % kBins] + fold[part][(bin + kBins - 1) % kBins]);
    };
    double total = 0.0;
    for (int p = 0; p < parts; ++p) {
        total += at(p, 0);
    }
    double most = 0.0;
    for (int bin = 4; bin <= kBins - 4; ++bin) {
        // The best run of parts at the start or at the end of the track
        double head = 0.0;
        double sum = 0.0;
        for (int p = 0; p < parts; ++p) {
            sum += at(p, bin) - at(p, 0);
            head = std::max(head, sum);
        }
        double tail = 0.0;
        double back = 0.0;
        for (int p = parts - 1; p >= 0; --p) {
            back += at(p, bin) - at(p, 0);
            tail = std::max(tail, back);
        }
        most = std::max({most, head, tail});
    }
    return most > 0.1 * total;
}

/// Machines run on round tempos: 124.0003 BPM is 124, when the lines stay
/// where they are from the first beat to the last (less than half a
/// millisecond away)
inline void roundTempo(double rate, int beats, double* pPhase, double* pLength) {
    const double bpm = 60.0 * rate / *pLength;
    for (const double part : {1.0, 2.0, 10.0}) {
        const double length = 60.0 * rate / (std::round(bpm * part) / part);
        if (std::abs(length - *pLength) * 0.5 * beats < 0.0005 * rate) {
            *pPhase += (*pLength - length) * 0.5 * beats;
            *pLength = length;
            return;
        }
    }
}

/// Whether the DJ means a hit that is not on the kicks of the track: with the
/// music running a press lands anywhere, so only one right on top of a hit
/// that the track repeats about as strongly as its kicks. `beats` is how far
/// from the kicks it is, `part` how strong next to them, `away` in ms.
inline bool pointsAtOther(double beats, double part, double away) {
    const double off = std::abs(beats - std::round(beats));
    return std::abs(away) < 45.0 && part >= (off > 0.42 ? 0.75 : 0.95);
}

/// From the lines to where the kicks start, the same for the whole track:
/// only the beats with a kick, put on top of each other. The click of a kick
/// can come 20 ms before its bass: the kick starts with the click.
inline double kickStartNear(const std::vector<double>& low,
        const std::vector<double>& high,
        double rate,
        const std::vector<double>& lines) {
    const double ms = rate / 1000.0;
    const int back = static_cast<int>(55 * ms);
    const int width = static_cast<int>(115 * ms);
    const int size = static_cast<int>(std::min(low.size(), high.size()));
    std::vector<int> pieces;
    std::vector<double> peaks;
    for (const double line : lines) {
        const int from = static_cast<int>(std::lround(line)) - back;
        if (from < 0 || from + width >= size) {
            continue;
        }
        pieces.push_back(from);
        peaks.push_back(*std::max_element(low.begin() + from + back / 2, low.begin() + from + width));
    }
    if (pieces.size() < 32) {
        return 0.0;
    }
    std::vector<double> sorted(peaks);
    const auto p75 = sorted.begin() + sorted.size() * 3 / 4;
    std::nth_element(sorted.begin(), p75, sorted.end());
    std::vector<int> rows;
    for (std::size_t i = 0; i < pieces.size(); ++i) {
        if (peaks[i] >= 0.5 * *p75) {
            rows.push_back(pieces[i]);
        }
    }
    if (rows.size() < 32) {
        return 0.0;
    }
    const auto shapeOf = [&](const std::vector<double>& band) {
        std::vector<double> shape(width);
        std::vector<double> column(rows.size());
        for (int n = 0; n < width; ++n) {
            for (std::size_t r = 0; r < rows.size(); ++r) {
                column[r] = band[rows[r] + n];
            }
            // What two thirds of the kicks have: a hi-hat or a shaker that
            // sometimes comes just before them is not part of the kick
            const auto third = column.begin() + column.size() / 3;
            std::nth_element(column.begin(), third, column.end());
            shape[n] = *third;
        }
        return shape;
    };
    const std::vector<double> bass = shapeOf(low);
    std::vector<double> sum(width + 1, 0.0);
    for (int n = 0; n < width; ++n) {
        sum[n + 1] = sum[n] + bass[n];
    }
    const auto level = [&](int from, int to) {
        from = std::clamp(from, 0, width);
        to = std::clamp(to, 0, width);
        return to > from ? (sum[to] - sum[from]) / (to - from) : 0.0;
    };
    // The steepest rise with the bass coming in after it, near a place
    const auto steepestOf = [&](const std::vector<double>& shape, int from, int to, double middle, double wide, double* pScore) {
        const double loudest = *std::max_element(shape.begin(), shape.end());
        int best = 0;
        for (int n = std::max(2, from); n <= std::min(width - 3, to); ++n) {
            const double comes = std::log((level(n, n + static_cast<int>(35 * ms)) + 1e-9) /
                    (level(n - static_cast<int>(15 * ms), n) + 1e-9));
            const double rise = std::log((shape[n + 2] + 0.05 * loudest) /
                    (shape[n - 2] + 0.05 * loudest));
            const double away = (n - middle) / wide;
            const double score = std::max(0.0, rise) * std::clamp(comes, 0.0, 1.0) *
                    std::exp(-0.5 * away * away);
            if (score > *pScore) {
                *pScore = score;
                best = n;
            }
        }
        return best;
    };
    // Where a rise starts, a part of the way up: the first 20 % of the slow
    // rise of a bass; half of the way for a click, past the hiss some kicks
    // of old records have in front
    const auto startOf = [&](const std::vector<double>& shape, int steepest, double part) {
        int peak = steepest;
        for (int n = steepest; n < std::min(width, steepest + static_cast<int>(6 * ms)); ++n) {
            if (shape[n] > shape[peak]) {
                peak = n;
            }
        }
        double quiet = shape[peak];
        for (int n = std::max(0, peak - static_cast<int>(15 * ms)); n <= peak; ++n) {
            quiet = std::min(quiet, shape[n]);
        }
        const double threshold = quiet + part * (shape[peak] - quiet);
        // From the rise on, not back from the peak: a click can have two
        // crests, and the dip between them is not its start
        int n = std::max(1, steepest - 2);
        while (n < peak && shape[n] <= threshold) {
            ++n;
        }
        while (n > 1 && shape[n - 1] > threshold) {
            --n;
        }
        const double step = shape[n] - shape[n - 1];
        return n - 1 + (step > 0.0 ? (threshold - shape[n - 1]) / step : 1.0);
    };
    // First the bass, which only the kick has. Its click is the rise right
    // before it (the body of some kicks comes up to 20 ms later): anything
    // else in front, however loud, is another instrument.
    double score = 0.0;
    const int around = static_cast<int>(48 * ms);
    const int body = steepestOf(bass, back - around, back + around, back, 35 * ms, &score);
    if (score < 0.05) {
        return 0.0;
    }
    const double bassStart = startOf(bass, body, 0.2);
    // The click as the cleanest kicks of the track have it, those with the
    // least in front. A click that belongs to the kick is in all of them; an
    // instrument that comes along on many beats is not.
    std::vector<std::pair<double, int>> front;
    const int kick = static_cast<int>(bassStart);
    for (const int row : rows) {
        double before = 0.0;
        double after = 0.0;
        for (int n = std::max(0, kick - static_cast<int>(42 * ms)); n < kick - 8 * ms; ++n) {
            before += high[row + n];
        }
        for (int n = std::max(0, kick - static_cast<int>(8 * ms)); n < std::min(width, kick + static_cast<int>(20 * ms)); ++n) {
            after += high[row + n];
        }
        front.emplace_back(before / (after + 1e-9), row);
    }
    std::sort(front.begin(), front.end());
    // Some kicks have a faint tick a few milliseconds before the click, and
    // which of the two is steeper can depend on the handful of kicks looked
    // at: more and more of them decide, and the place most agree on wins
    std::vector<double> shifts;
    std::size_t before = 0;
    for (const double part : {1.0 / 6.0, 0.25, 1.0 / 3.0, 0.5, 0.75}) {
        const std::size_t count = std::min(front.size(),
                std::max<std::size_t>(24, static_cast<std::size_t>(front.size() * part)));
        if (count == before) {
            continue;
        }
        before = count;
        rows.clear();
        for (std::size_t i = 0; i < count; ++i) {
            rows.push_back(front[i].second);
        }
        const std::vector<double> click = shapeOf(high);
        double clickScore = 0.0;
        const int hit = steepestOf(click,
                static_cast<int>(bassStart - 26 * ms),
                static_cast<int>(bassStart + 8 * ms),
                bassStart - 4 * ms,
                10 * ms,
                &clickScore);
        if (clickScore >= 0.05) {
            // Each value of the loudness covers the audio up to the next one
            shifts.push_back(startOf(click, hit, 0.5) + 0.5 - back);
        }
    }
    // The start is where the sound of the kicks changes most: 10 ms of them
    // after the line against the 10 ms before it, nothing but the audio
    double loud = 0.0;
    for (const auto& [_, row] : front) {
        for (int n = 0; n < width; n += 4) {
            loud += (low[row + n] + high[row + n]) * 4 / (width * static_cast<double>(front.size()));
        }
    }
    const int span = static_cast<int>(10 * ms);
    std::vector<double> changes(front.size());
    const auto changeAt = [&](double place) {
        const int line = static_cast<int>(std::lround(place)) + back;
        if (line - 3 - span < 0 || line + span >= width) {
            return -1e9;
        }
        for (std::size_t i = 0; i < front.size(); ++i) {
            const int at = front[i].second + line;
            double after = 0.0;
            double earlier = 0.0;
            for (int n = 0; n < span; ++n) {
                after += low[at + n] + high[at + n];
                earlier += low[at - 3 - n] + high[at - 3 - n];
            }
            changes[i] = std::log((after / span + 0.1 * loud) / (earlier / span + 0.1 * loud));
        }
        std::sort(changes.begin(), changes.end());
        double sum = 0.0;
        for (std::size_t i = changes.size() / 3; i < changes.size(); ++i) {
            sum += changes[i];
        }
        return sum / (changes.size() - changes.size() / 3);
    };
    double shift = bassStart - back;
    double best = shifts.empty() ? 0.0 : -1e9;
    for (const double place : shifts) {
        // Two places as good as each other: the one most kicks agree on
        const double change = changeAt(place) +
                0.02 * std::count_if(shifts.begin(), shifts.end(), [&](double other) {
                    return std::abs(other - place) < 1.5 * ms;
                });
        if (change > best) {
            best = change;
            shift = place;
        }
    }
    // The lines are on a clearer start already
    if (!shifts.empty() && changeAt(0.0) > changeAt(shift) + 0.05) {
        return 0.0;
    }
    return std::abs(shift) <= 45 * ms ? shift : 0.0;
}

/// The same, looked at again from the place found until it stays there
inline double kickStart(const std::vector<double>& low,
        const std::vector<double>& high,
        double rate,
        const std::vector<double>& lines) {
    std::vector<double> moved(lines);
    double shift = 0.0;
    for (int look = 0; look < 4; ++look) {
        const double step = kickStartNear(low, high, rate, moved);
        if (std::abs(shift + step) > 0.045 * rate) {
            break;
        }
        shift += step;
        if (std::abs(step) < 0.0005 * rate) {
            break;
        }
        for (double& line : moved) {
            line += step;
        }
    }
    return shift;
}

/// The last look, bar by bar: where the kicks of a part of the track start a
/// little before or after their lines (an edit, a loop put in by hand, a part
/// played from another record), that part is moved onto them. The rest keeps
/// its lines exactly. Returns how many parts were moved.
inline int settle(const std::vector<double>& low,
        const std::vector<double>& high,
        double rate,
        const gridattack::Rises& rise,
        const gridattack::Run& run,
        std::vector<double>* pLines) {
    std::vector<double>& lines = *pLines;
    const double ms = rate / 1000.0;
    const int count = static_cast<int>(lines.size());
    const int size = static_cast<int>(std::min(low.size(), high.size()));
    std::vector<double> sound(size + 1, 0.0);
    std::vector<double> bass(size + 1, 0.0);
    for (int i = 0; i < size; ++i) {
        sound[i + 1] = sound[i] + low[i] + high[i];
        bass[i + 1] = bass[i] + low[i];
    }
    const double loud = 0.1 * sound[size] / std::max(1, size) + 1e-12;
    const int span = static_cast<int>(10 * ms);
    const int reach = static_cast<int>(30 * ms);
    const int states = 2 * reach + 1;
    // How much louder the 10 ms after a place are than the 10 ms before it
    const auto changeAt = [&](double place) {
        const int at = static_cast<int>(std::lround(place));
        if (at - 1 - span < 0 || at + span >= size) {
            return 0.0;
        }
        const double after = (sound[at + span] - sound[at]) / span;
        const double before = (sound[at - 1] - sound[at - 1 - span]) / span;
        return std::clamp(std::log((after + loud) / (before + loud)), -0.5, 6.0);
    };
    // Only the beats with a kick say something
    std::vector<double> level(count, 0.0);
    std::vector<double> sorted;
    for (int i = 0; i < count; ++i) {
        const int from = std::clamp(static_cast<int>(lines[i]), 0, size);
        const int to = std::clamp(from + static_cast<int>(50 * ms), 0, size);
        level[i] = to > from ? (bass[to] - bass[from]) / (to - from) : 0.0;
        sorted.push_back(level[i]);
    }
    std::sort(sorted.begin(), sorted.end());
    const double kick = 0.5 * sorted[count * 3 / 4];
    std::vector<int> kicks;
    for (int i = 0; i < count; ++i) {
        if (level[i] >= kick) {
            kicks.push_back(i);
        }
    }
    const int used = static_cast<int>(kicks.size());
    if (used < 32) {
        return 0;
    }
    std::vector<double> change(static_cast<std::size_t>(used) * states);
    for (int k = 0; k < used; ++k) {
        for (int s = 0; s < states; ++s) {
            change[static_cast<std::size_t>(k) * states + s] =
                    changeAt(lines[kicks[k]] + s - reach);
        }
    }
    // The best way through all of them that hardly ever changes its place
    constexpr double kChange = 7.0;
    std::vector<double> best(change.begin(), change.begin() + states);
    std::vector<int> from(static_cast<std::size_t>(used) * states, 0);
    for (int s = 0; s < states; ++s) {
        best[s] -= s == reach ? 0.0 : kChange;
    }
    for (int k = 1; k < used; ++k) {
        const int top = static_cast<int>(
                std::max_element(best.begin(), best.end()) - best.begin());
        const double other = best[top] - kChange;
        for (int s = 0; s < states; ++s) {
            const bool stays = best[s] >= other;
            from[static_cast<std::size_t>(k) * states + s] = stays ? s : top;
            best[s] = (stays ? best[s] : other) +
                    change[static_cast<std::size_t>(k) * states + s];
        }
    }
    std::vector<int> way(used);
    int state = static_cast<int>(std::max_element(best.begin(), best.end()) - best.begin());
    for (int k = used - 1; k >= 0; --k) {
        way[k] = state;
        state = from[static_cast<std::size_t>(k) * states + state];
    }
    struct Part {
        int first;
        int last;
        double shift;
    };
    std::vector<Part> parts;
    const auto placeOf = [&](int a, int b) {
        // The clearest start of these kicks put on top of each other
        double top = -1e9;
        int place = reach;
        for (int s = 0; s < states; ++s) {
            double sum = 0.0;
            for (int k = a; k < b; ++k) {
                sum += change[static_cast<std::size_t>(k) * states + s];
            }
            if (sum > top) {
                top = sum;
                place = s;
            }
        }
        return place;
    };
    // The parts that are on their lines say where a kick starts here
    std::vector<int> usual;
    for (int a = 0; a < used;) {
        int b = a + 1;
        while (b < used && way[b] == way[a]) {
            ++b;
        }
        parts.push_back({a, b, static_cast<double>(way[a] - reach)});
        usual.insert(usual.end(), b - a, way[a]);
        a = b;
    }
    std::nth_element(usual.begin(), usual.begin() + used / 2, usual.end());
    const int home = usual[used / 2];
    int moved = 0;
    std::vector<double> shifts(count, 0.0);
    // The whole sound of the drums has the second word: a kick with another
    // sound can seem to start elsewhere though it is on the beat
    std::vector<double> places;
    double middle = 0.0;
    const auto drums = [&](const Part& part) {
        if (places.empty()) {
            places = gridattack::measure(low, high, rate, lines, rise, run).starts;
            std::vector<double> all;
            for (int i = 0; i < count; ++i) {
                places[i] -= lines[i];
                if (!std::isnan(places[i])) {
                    all.push_back(places[i]);
                }
            }
            middle = median(all);
        }
        std::vector<double> own;
        for (int k = part.first; k < part.last; ++k) {
            if (!std::isnan(places[kicks[k]])) {
                own.push_back(places[kicks[k]] - middle);
            }
        }
        return own.size() >= 6 ? median(own) : kNaN;
    };
    for (const Part& part : parts) {
        const int place = placeOf(part.first, part.last);
        const double shift = place - home;
        if (std::abs(shift) < 2.5 * ms || part.last - part.first < 8) {
            continue;
        }
        // Clearly better, on most of its kicks
        double gain = 0.0;
        int agree = 0;
        for (int k = part.first; k < part.last; ++k) {
            const double* pRow = &change[static_cast<std::size_t>(k) * states];
            double here = -1e9;
            for (int s = std::max(0, home - 2); s <= std::min(states - 1, home + 2); ++s) {
                here = std::max(here, pRow[s]);
            }
            gain += pRow[place] - here;
            agree += pRow[place] > here ? 1 : 0;
        }
        const int length = part.last - part.first;
        if (gain < 0.2 * length || agree * 4 < length * 3) {
            continue;
        }
        const double heard = drums(part);
        if (!(std::abs(heard - shift) < std::min(1.5 * ms, 0.4 * std::abs(shift)))) {
            continue;
        }
        const int a = part.first == 0 ? 0 : kicks[part.first];
        const int b = part.last == used ? count : kicks[part.last - 1] + 1;
        for (int i = a; i < b; ++i) {
            shifts[i] = heard; // the finer one of the two
        }
        ++moved;
    }
    for (int i = 0; i < count; ++i) {
        lines[i] += shifts[i];
    }
    return moved;
}

} // namespace detail

/// `old` are the lines of the grid the track has (they say how long a beat
/// is), `pointed` the place where the DJ pressed the key, both in values of
/// the bands. Nobody points at the tracks that are only analyzed: with -1 the
/// kicks of the whole track decide. Without `bars` a track of one tempo stays
/// on one straight line.
inline Result align(const std::vector<double>& low,
        const std::vector<double>& high,
        double rate,
        const std::vector<double>& old,
        double pointed,
        const gridattack::Run& run = gridattack::oneByOne,
        bool bars = true) {
    Result result;
    const int values = static_cast<int>(std::min(low.size(), high.size()));
    if (old.size() < 33 || values < 20 * rate) {
        return result;
    }
    std::vector<double> gaps;
    for (std::size_t i = 0; i + 1 < old.size(); ++i) {
        gaps.push_back(old[i + 1] - old[i]);
    }
    constexpr int kStep = 8; // 3 ms
    std::vector<double> bass;
    std::vector<double> click;
    run(2, [&](int piece) {
        (piece == 0 ? bass : click) = gridattack::rises(piece == 0 ? low : high);
    });
    std::vector<double> trust;
    const std::vector<double> on = detail::hits(low, high, bass, click, kStep, rate, &trust);
    const int size = static_cast<int>(on.size());
    const double onRate = rate / kStep;
    double usual = detail::median(gaps) / kStep;
    if (usual < 0.2 * onRate || usual > 2.0 * onRate) {
        return result;
    }
    const std::vector<double> all =
            detail::hits(low, high, bass, click, kStep, rate, nullptr);
    usual = detail::realLength(all, usual, 60.0 * rate / kStep);
    const gridattack::Rises rise = gridattack::risesOf(bass, click);

    // The kick pointed at: the strongest hit up to half a beat away that the
    // beats around repeat, the nearer the better
    const double place = std::clamp(pointed / kStep, 0.0, size - 1.0);
    const auto hitNear = [&](double t, int reach) {
        double top = 0.0;
        const int center = static_cast<int>(std::lround(t));
        for (int k = std::max(0, center - reach); k <= std::min(size - 1, center + reach); ++k) {
            top = std::max(top, on[k]);
        }
        return top;
    };
    struct Candidate {
        int start = -1;
        double score = 0.0;
        double away = 0.0;
    };
    // The best places next to the click, not next to each other
    const auto placesFor = [&](double beat) {
        std::vector<Candidate> found;
        if (pointed < 0.0) {
            return found;
        }
        for (int t = std::max(0, static_cast<int>(place - 0.5 * beat));
                t <= std::min(size - 1, static_cast<int>(place + 0.5 * beat));
                ++t) {
            double repeated = 0.0;
            for (const int k : {-4, -3, -2, -1, 1, 2, 3, 4}) {
                repeated += hitNear(t + k * beat, 4) / 8.0;
            }
            // A finger is up to about 100 ms off
            const double away = (t - place) / (0.09 * onRate);
            const double score =
                    (std::min(on[t], 6.0) + repeated) * std::exp(-0.5 * away * away);
            if (score > 0.0) {
                found.push_back({t, score, away});
            }
        }
        std::sort(found.begin(), found.end(), [](const Candidate& a, const Candidate& b) {
            return a.score > b.score;
        });
        std::vector<Candidate> places;
        for (const Candidate& candidate : found) {
            const bool isNew =
                    std::none_of(places.begin(), places.end(), [&](const Candidate& other) {
                        return std::abs(other.start - candidate.start) < 0.055 * onRate;
                    });
            if (isNew && candidate.score >= 0.1 * found.front().score &&
                    on[candidate.start] >= 1.0) {
                places.push_back(candidate);
                if (places.size() == 4) {
                    break;
                }
            }
        }
        return places;
    };

    // First one clock for the whole track: found on all of its drums at once,
    // it is the same from wherever the DJ clicks, and the breaks cannot pull
    // the lines away
    std::vector<float> fold;
    const double beat = detail::findClock(on, usual, &fold, run);
    if (beat > 0.0) {
        const int bins = static_cast<int>(fold.size());
        const auto binOf = [&](double t) {
            const double beats = t / beat;
            return static_cast<int>((beats - std::floor(beats)) * bins) % bins;
        };
        const int top = static_cast<int>(std::max_element(fold.begin(), fold.end()) - fold.begin());
        const std::vector<Candidate> places = placesFor(beat);
        // The kicks of the track when they are next to the click, else what
        // the DJ points at, if the track repeats it
        int bin = top;
        const double beats = place / beat - (top + 0.5) / bins;
        const bool isNext =
                places.empty() || std::abs(beats - std::round(beats)) < detail::kNextToBeat;
        if (!isNext) {
            const int own = binOf(places.front().start);
            for (int k = own - 3; k <= own + 3; ++k) {
                const int b = (k + bins) % bins;
                bin = k == own - 3 || fold[b] > fold[bin] ? b : bin;
            }
            if (on[places.front().start] < 1.5 ||
                    !detail::pointsAtOther((bin - top) / static_cast<double>(bins),
                            fold[bin] / fold[top],
                            (places.front().start - place) / onRate * 1000.0)) {
                bin = top;
            }
        }
        double length = beat * kStep;
        double phase = ((bin + 0.5) / bins * beat + 0.5) * kStep;
        const auto linesOf = [&]() {
            std::vector<double> lines;
            phase -= std::floor(phase / length) * length;
            for (double line = phase; line < values - 1; line = phase + length * lines.size()) {
                lines.push_back(line);
            }
            return lines;
        };
        std::vector<double> lines = linesOf();
        bool isClock = false;
        for (int pass = 0; pass < 2; ++pass) {
            const auto attack = gridattack::measure(low, high, rate, lines, rise, run);
            if (attack.measured < std::max<int>(32, static_cast<int>(lines.size()) / 10)) {
                isClock = false;
                break;
            }
            std::vector<double> starts = attack.starts;
            for (std::size_t i = 0; i < lines.size(); ++i) {
                const int t = static_cast<int>(lines[i] / kStep);
                if (trust[std::clamp(t, 0, size - 1)] < 0.1) {
                    starts[i] = detail::kNaN;
                }
            }
            isClock = detail::onClock(starts, rate / 1000.0, &phase, &length) &&
                    (pass > 0 ||
                            !detail::changesOver(on,
                                    (top + 0.5) / bins * beat,
                                    length / kStep));
            if (!isClock) {
                break;
            }
            result.measured = attack.measured;
            for (std::size_t i = 0; i < lines.size(); ++i) {
                lines[i] = phase + length * i;
            }
            const double shift = detail::kickStart(low, high, rate, lines);
            phase += shift;
            std::vector<double> misses;
            for (std::size_t i = 0; i < lines.size(); ++i) {
                if (!std::isnan(starts[i])) {
                    misses.push_back(std::abs(starts[i] + shift - phase - length * i));
                }
            }
            result.miss = detail::median(misses);
            // Hits spread around the line: it is not the clock of this track
            isClock = result.miss < 1.5 * rate / 1000.0;
            lines = linesOf();
        }
        if (isClock) {
            detail::roundTempo(rate, static_cast<int>(lines.size()), &phase, &length);
            lines = linesOf();
            // The line of the kick pointed at is the 1 of the bars
            double one = pointed;
            for (const Candidate& candidate : places) {
                const double t = (candidate.start + 0.5) * kStep;
                const double off = std::abs(std::remainder(t - phase, length));
                if (off < 0.02 * rate) {
                    one = t;
                    result.kick = on[candidate.start] >= 1.5;
                    break;
                }
            }
            result.anchor = std::clamp(static_cast<int>(std::lround((one - phase) / length)),
                    0,
                    static_cast<int>(lines.size()) - 1);
            result.constant = true;
            result.length = length;
            result.moved = bars ? detail::settle(low, high, rate, rise, run, &lines) : 0;
            result.constant = result.moved == 0;
            result.lines = std::move(lines);
            return result;
        }
    }

    // The tempo moves: beat by beat
    const int curveStep = static_cast<int>(2.0 * onRate);
    const std::vector<double> curve = detail::tempoCurve(all, usual, onRate, curveStep);
    const auto lengthAt = [&](int t) {
        const double at = static_cast<double>(std::clamp(t, 0, size - 1)) / curveStep;
        const int n = static_cast<int>(at);
        const int m = std::min<int>(n + 1, curve.size() - 1);
        return curve[n] + (at - n) * (curve[m] - curve[n]);
    };
    const auto onAt = [&](int t) { return on[t]; };
    const auto trustAt = [&](int t) { return trust[t]; };
    std::vector<Candidate> places = placesFor(lengthAt(static_cast<int>(place)));
    result.kick = !places.empty() && on[places.front().start] >= 1.5;

    // The beats that fit the whole track best, the same from wherever the DJ
    // clicks, when one of them is the kick pointed at
    double bestFit = 0.0;
    std::vector<int> beats = detail::follow(onAt, lengthAt, trustAt, -1, size, &bestFit);
    if (beats.size() < 33) {
        return result;
    }
    const std::vector<int> track = beats;
    const auto nearestOf = [](const std::vector<int>& list, double t) {
        const auto next = std::lower_bound(list.begin(), list.end(), t);
        if (next == list.begin()) {
            return 0;
        }
        const int i = static_cast<int>(next - list.begin());
        return next == list.end() || t - list[i - 1] <= *next - t ? i - 1 : i;
    };
    result.anchor = nearestOf(track, place);
    if (result.kick) {
        // Two that fit about as well: the one nearer to the click
        const auto nearer = [](const Candidate& candidate) {
            return -6.0 * candidate.away * candidate.away;
        };
        const Candidate* pOwn = nullptr;
        for (const Candidate& candidate : places) {
            const int i = nearestOf(track, candidate.start);
            if (std::abs(track[i] - candidate.start) <= 5) {
                pOwn = &candidate;
                result.anchor = i;
                break;
            }
        }
        if (std::abs(track[nearestOf(track, place)] - place) <
                detail::kNextToBeat * lengthAt(static_cast<int>(place))) {
            result.anchor = nearestOf(track, place);
            pOwn = nullptr;
            places.clear();
        }
        std::erase_if(places, [&](const Candidate& candidate) {
            const int i = nearestOf(track, candidate.start);
            const int off = candidate.start - track[i];
            if (std::abs(off) <= 5) {
                return false;
            }
            // How strong the beats around are there, next to their kicks
            double own = 0.0;
            double kicks = 0.0;
            for (int k = std::max(0, i - 32); k <= std::min<int>(track.size() - 1, i + 32); ++k) {
                own += std::min(hitNear(track[k] + off, 4), 6.0);
                kicks += std::min(hitNear(track[k], 4), 6.0);
            }
            return !detail::pointsAtOther(off / lengthAt(candidate.start),
                    own / (kicks + 1e-9),
                    (candidate.start - place) / onRate * 1000.0);
        });
        // The place of the list moves when others leave it
        pOwn = nullptr;
        for (const Candidate& candidate : places) {
            const int i = nearestOf(track, candidate.start);
            if (std::abs(track[i] - candidate.start) <= 5) {
                pOwn = &candidate;
                result.anchor = i;
                break;
            }
        }
        bestFit = pOwn ? bestFit + nearer(*pOwn) : -1e18;
        std::vector<Candidate> others;
        for (const Candidate& candidate : places) {
            // Nothing fits better than the beats of the whole track
            if (!pOwn || (&candidate != pOwn && nearer(candidate) - nearer(*pOwn) >= 2.0)) {
                others.push_back(candidate);
            }
        }
        struct Way {
            std::vector<int> beats;
            double fit = 0.0;
        };
        std::vector<Way> ways(2 * others.size());
        run(static_cast<int>(ways.size()), [&](int piece) {
            const int from = others[piece / 2].start;
            Way& way = ways[piece];
            if (piece % 2 == 0) {
                way.beats = detail::follow(onAt, lengthAt, trustAt, from, size, &way.fit);
            } else {
                way.beats = detail::follow(
                        [&](int t) { return on[size - 1 - t]; },
                        [&](int t) { return lengthAt(size - 1 - t); },
                        [&](int t) { return trust[size - 1 - t]; },
                        size - 1 - from,
                        size,
                        &way.fit);
            }
        });
        for (std::size_t c = 0; c < others.size(); ++c) {
            const Candidate& candidate = others[c];
            const int from = candidate.start;
            const std::vector<int>& later = ways[2 * c].beats;
            const std::vector<int>& earlier = ways[2 * c + 1].beats;
            const double after = ways[2 * c].fit;
            const double before = ways[2 * c + 1].fit;
            const double fit = after + before + on[from] + nearer(candidate);
            if (fit <= bestFit) {
                continue;
            }
            std::vector<int> own;
            for (auto it = earlier.rbegin(); it != earlier.rend(); ++it) {
                own.push_back(size - 1 - *it);
            }
            const int anchor = static_cast<int>(own.size());
            own.push_back(from);
            own.insert(own.end(), later.begin(), later.end());
            // Back on the beats of the whole track some bars later: the click
            // would only bend the grid around it
            int same = 0;
            for (const int t : own) {
                same += std::abs(track[nearestOf(track, t)] - t) <= 5 ? 1 : 0;
            }
            if (same * 2 > static_cast<int>(own.size())) {
                continue;
            }
            bestFit = fit;
            beats = std::move(own);
            result.anchor = anchor;
        }
    }
    std::vector<double> lines;
    for (const int t : beats) {
        lines.push_back((t + 0.5) * kStep);
    }
    const int count = static_cast<int>(lines.size());
    if (count < 33) {
        return result;
    }

    // Onto the attack of the drums, to a fraction of a millisecond; again
    // from the new lines, which are closer
    std::vector<double> starts;
    for (int pass = 0; pass < 3; ++pass) {
        const auto attack = gridattack::measure(low, high, rate, lines, rise, run);
        if (attack.measured < std::max(32, count / 10)) {
            break;
        }
        std::vector<double> hits = attack.starts;
        if (pass == 0) {
            // First only where the kicks are; from there the lines are near
            // enough to tell the quiet beats of a break from the bass line
            for (int i = 0; i < count; ++i) {
                const int t = static_cast<int>(lines[i] / kStep);
                if (trust[std::clamp(t, 0, size - 1)] < 0.1) {
                    hits[i] = detail::kNaN;
                }
            }
        }
        const std::vector<double> next = detail::smooth(
                hits, usual * kStep, [&](double value) {
                    return lengthAt(static_cast<int>(value / kStep));
                });
        bool ordered = !next.empty();
        for (int i = 0; ordered && i + 1 < count; ++i) {
            const double gap = next[i + 1] - next[i];
            ordered = gap > 0.6 * usual * kStep && gap < 1.6 * usual * kStep;
        }
        if (!ordered) {
            break;
        }
        starts = std::move(hits);
        result.measured = attack.measured;
        lines = next;
        const double shift = detail::kickStart(low, high, rate, lines);
        for (int i = 0; i < count; ++i) {
            lines[i] += shift;
            starts[i] += shift;
        }
    }
    if (starts.empty()) {
        return result;
    }

    // The same tempo from start to end: one exact line instead of a curve
    double phase = 0.0;
    double length = 0.0;
    if (detail::straight(starts, &phase, &length)) {
        const double ms = rate / 1000.0;
        std::vector<double> away;
        for (int i = 0; i < count; ++i) {
            if (!std::isnan(starts[i])) {
                away.push_back(std::abs(lines[i] - phase - length * i));
            }
        }
        std::sort(away.begin(), away.end());
        result.constant = away[away.size() * 95 / 100] < 1.5 * ms;
        if (!result.constant) {
            result.constant = detail::steadyClock(lines, ms, &phase, &length);
        }
        if (result.constant) {
            // A cut or a drift the exact line does not follow: the curve does
            std::vector<double> off;
            for (int i = 0; i < count; ++i) {
                if (!std::isnan(starts[i])) {
                    off.push_back(std::abs(starts[i] - phase - length * i));
                }
            }
            result.constant = detail::median(off) < 1.5 * ms;
        }
        result.length = length;
        if (result.constant) {
            for (int i = 0; i < count; ++i) {
                lines[i] = phase + length * i;
            }
        }
    }
    std::vector<double> misses;
    for (int i = 0; i < count; ++i) {
        if (!std::isnan(starts[i])) {
            misses.push_back(std::abs(starts[i] - lines[i]));
        }
    }
    result.miss = detail::median(misses);
    if (bars) {
        result.moved = detail::settle(low, high, rate, rise, run, &lines);
        result.constant = result.constant && result.moved == 0;
    }
    result.lines = std::move(lines);
    return result;
}

/// How well lines sit on the drums of the whole track, the same measure for
/// any grid: to tell which one of two is better. A distance to the hits that
/// is the same for all the lines does not count.
class Fit {
  public:
    Fit(const std::vector<double>& low, const std::vector<double>& high, double rate)
            : m_reach(std::max(1, static_cast<int>(0.003 * rate))),
              m_span(std::max(1, static_cast<int>(0.010 * rate))) {
        const std::size_t both = std::min(low.size(), high.size());
        m_sound.resize(both);
        for (std::size_t i = 0; i < both; ++i) {
            m_sound[i] = low[i] + high[i];
            m_usual += m_sound[i] / both;
        }
        const std::vector<double> bass = gridattack::rises(low);
        m_hits = gridattack::rises(high);
        const std::size_t size = std::min(bass.size(), m_hits.size());
        m_hits.resize(size);
        for (std::size_t i = 0; i < size; ++i) {
            m_hits[i] = bass[i] + 0.6 * m_hits[i];
        }
    }
    double of(const std::vector<double>& lines) const {
        const int size = static_cast<int>(m_hits.size());
        double best = 0.0;
        for (int shift = -2 * m_reach; shift <= 2 * m_reach; ++shift) {
            double sum = 0.0;
            int count = 0;
            for (const double line : lines) {
                const int center = static_cast<int>(std::lround(line)) + shift;
                if (center - m_reach < 0 || center + m_reach >= size) {
                    continue;
                }
                sum += *std::max_element(m_hits.begin() + center - m_reach,
                        m_hits.begin() + center + m_reach + 1);
                ++count;
            }
            best = std::max(best, count > 0 ? sum / count : 0.0);
        }
        return best;
    }
    /// How much louder the audio is right after the lines than right before
    /// them: here the distance to the kicks does count
    double changeAt(const std::vector<double>& lines) const {
        std::vector<double> changes;
        for (const double line : lines) {
            const int at = static_cast<int>(std::lround(line));
            if (at - 3 - m_span < 0 || at + m_span >= static_cast<int>(m_sound.size())) {
                continue;
            }
            double after = 0.0;
            double before = 0.0;
            for (int n = 0; n < m_span; ++n) {
                after += m_sound[at + n];
                before += m_sound[at - 3 - n];
            }
            changes.push_back(std::log((after / m_span + 0.1 * m_usual + 1e-12) /
                    (before / m_span + 0.1 * m_usual + 1e-12)));
        }
        if (changes.empty()) {
            return 0.0;
        }
        // Without the third with the least: the breaks have no kick
        std::sort(changes.begin(), changes.end());
        double sum = 0.0;
        for (std::size_t i = changes.size() / 3; i < changes.size(); ++i) {
            sum += changes[i];
        }
        return sum / (changes.size() - changes.size() / 3);
    }

  private:
    int m_reach;
    int m_span;
    double m_usual = 0.0;
    std::vector<double> m_sound;
    std::vector<double> m_hits;
};

} // namespace gridalign

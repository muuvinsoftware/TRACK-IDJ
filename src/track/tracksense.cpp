#include "track/tracksense.h"

#include <algorithm>
#include <cmath>
#include <numeric>

#include "track/tracksensemodel.h"

namespace mixxx::tracksense {

namespace {

namespace m = mixxx::tracksense::model;

using Row = std::vector<double>;
using Matrix = std::vector<Row>;

/// numpy.percentile (linear interpolation), q in 0..100
double percentile(std::vector<double> values, double q) {
    if (values.empty()) {
        return 0.0;
    }
    std::sort(values.begin(), values.end());
    const double h = (values.size() - 1) * q / 100.0;
    const auto lo = static_cast<std::size_t>(std::floor(h));
    const std::size_t hi = std::min(lo + 1, values.size() - 1);
    return values[lo] + (h - lo) * (values[hi] - values[lo]);
}

double median(std::vector<double> values) {
    return percentile(std::move(values), 50.0);
}

/// Mean of values[from, to) clamped to the vector, 0 when empty
double meanOf(const std::vector<double>& values, int from, int to) {
    from = std::max(0, from);
    to = std::min(static_cast<int>(values.size()), to);
    if (to <= from) {
        return 0.0;
    }
    double sum = 0.0;
    for (int i = from; i < to; ++i) {
        sum += values[i];
    }
    return sum / (to - from);
}

struct Net {
    int inputs;
    int hidden;
    int outputs;
    const double* mu;
    const double* sd;
    const double* w1;
    const double* b1;
    const double* w2;
    const double* b2;

    Row run(const Row& x) const {
        std::vector<double> h(hidden);
        for (int j = 0; j < hidden; ++j) {
            double sum = b1[j];
            for (int i = 0; i < inputs; ++i) {
                sum += (x[i] - mu[i]) / sd[i] * w1[i * hidden + j];
            }
            h[j] = std::tanh(sum);
        }
        Row out(outputs);
        double top = -1e300;
        for (int k = 0; k < outputs; ++k) {
            double sum = b2[k];
            for (int j = 0; j < hidden; ++j) {
                sum += h[j] * w2[j * outputs + k];
            }
            out[k] = sum;
            top = std::max(top, sum);
        }
        double total = 0.0;
        for (double& value : out) {
            value = std::exp(value - top);
            total += value;
        }
        for (double& value : out) {
            value /= total;
        }
        return out;
    }
};

#define TS_NET(kind, i, in, hid, out)                                    \
    Net {                                                                \
        in, hid, out, m::k##kind##i##_mu, m::k##kind##i##_sd,            \
                m::k##kind##i##_W1, m::k##kind##i##_b1,                  \
                m::k##kind##i##_W2, m::k##kind##i##_b2                   \
    }

const std::array<Net, 3> kBoundaryNets{
        TS_NET(Boundary, 0, m::kBoundaryInputs, m::kBoundaryHidden, 2),
        TS_NET(Boundary, 1, m::kBoundaryInputs, m::kBoundaryHidden, 2),
        TS_NET(Boundary, 2, m::kBoundaryInputs, m::kBoundaryHidden, 2)};
const std::array<Net, 3> kSectionNets{
        TS_NET(Section, 0, m::kSectionInputs, m::kSectionHidden, m::kClasses),
        TS_NET(Section, 1, m::kSectionInputs, m::kSectionHidden, m::kClasses),
        TS_NET(Section, 2, m::kSectionInputs, m::kSectionHidden, m::kClasses)};
static_assert(m::kNets == 3);

/// Boundary features of each grid point (block i >= 1)
Matrix boundaryFeatures(const BarLevels& bar, const std::vector<int>& starts, int anchor, int last) {
    const int nb = last;
    // Relative to the loud bars of the music
    BarLevels rel;
    for (int k = 0; k < kBands; ++k) {
        std::vector<double> band(bar[k].begin(), bar[k].begin() + nb);
        const double top = percentile(band, 90.0) + 1e-6;
        rel[k].resize(nb);
        for (int b = 0; b < nb; ++b) {
            rel[k][b] = bar[k][b] / top;
        }
    }
    std::vector<double> energy(nb);
    for (int b = 0; b < nb; ++b) {
        energy[b] = (rel[kLow][b] + rel[kAll][b] + 0.5 * rel[kKick][b]) / 2.5;
    }
    const auto window = [&](int band, int s, int e) {
        s = std::max(0, s);
        e = std::min(nb, e);
        return e > s ? meanOf(rel[band], s, e) : 0.0;
    };
    const int blocks = static_cast<int>(starts.size());
    Matrix rows;
    for (int i = 1; i < blocks; ++i) {
        const int b = starts[i];
        Row f;
        for (int span : {1, 2, 4, 8}) {
            double total = 0.0;
            for (int k = 0; k < kBands; ++k) {
                const double d = window(k, b, b + span) - window(k, b - span, b);
                f.push_back(d);
                total += std::abs(d);
            }
            f.push_back(total);
        }
        for (int k = 0; k < kBands; ++k) {
            f.push_back(window(k, b - 1, b) - window(k, b - 3, b - 1));
        }
        for (int k = 0; k < kBands; ++k) {
            f.push_back(window(k, b, b + 8));
        }
        for (int k = 0; k < kBands; ++k) {
            f.push_back(window(k, b - 8, b));
        }
        f.push_back(b < nb ? meanOf(energy, b, b + 8) : 0.0);
        f.push_back(meanOf(energy, b - 8, b));
        f.push_back((b - anchor) % 8 == 0 ? 1.0 : 0.0);
        f.push_back((b - anchor) % 16 == 0 ? 1.0 : 0.0);
        f.push_back((b - anchor) % 32 == 0 ? 1.0 : 0.0);
        f.push_back(static_cast<double>(i) / blocks);
        f.push_back(std::min(1.0, i / 8.0));
        f.push_back(std::min(1.0, (blocks - i) / 8.0));
        rows.push_back(std::move(f));
    }
    // Is the change a local peak of the grid?
    const int n = static_cast<int>(rows.size());
    std::vector<double> novelty(n);
    for (int i = 0; i < n; ++i) {
        novelty[i] = rows[i][14];
    }
    const double med = median(novelty);
    for (int i = 0; i < n; ++i) {
        const double prev = novelty[std::max(0, i - 1)];
        const double next = novelty[std::min(n - 1, i + 1)];
        rows[i].push_back(novelty[i] - std::max(prev, next));
        rows[i].push_back(novelty[i] / (med + 1e-6));
    }
    return rows;
}

/// Context features of each block (4 bars)
Matrix sectionFeatures(const BarLevels& bar, const std::vector<int>& starts, int last) {
    const int n = static_cast<int>(starts.size());
    std::array<std::vector<double>, kBands> raw;
    std::array<std::vector<double>, kBands> spread;
    for (int k = 0; k < kBands; ++k) {
        raw[k].resize(n);
        spread[k].resize(n);
        for (int i = 0; i < n; ++i) {
            const int s = starts[i];
            const int e = std::max(s + 1, std::min(s + 4, last));
            const double mean = meanOf(bar[k], s, e);
            double var = 0.0;
            for (int b = s; b < e; ++b) {
                var += (bar[k][b] - mean) * (bar[k][b] - mean);
            }
            raw[k][i] = mean;
            spread[k][i] = std::sqrt(var / (e - s));
        }
    }
    std::array<std::vector<double>, kBands> rel;
    std::array<double, kBands> top{};
    for (int k = 0; k < kBands; ++k) {
        top[k] = percentile(raw[k], 90.0) + 1e-6;
        rel[k].resize(n);
        for (int i = 0; i < n; ++i) {
            rel[k][i] = raw[k][i] / top[k];
        }
    }
    std::vector<double> energy(n);
    for (int i = 0; i < n; ++i) {
        energy[i] = (rel[kLow][i] + rel[kAll][i] + 0.5 * rel[kKick][i]) / 2.5;
    }
    std::vector<int> order(n);
    std::iota(order.begin(), order.end(), 0);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        return energy[a] < energy[b];
    });
    std::vector<double> rank(n);
    for (int r = 0; r < n; ++r) {
        rank[order[r]] = static_cast<double>(r) / std::max(1, n - 1);
    }
    const auto at = [n](int i, int k) {
        return std::clamp(i + k, 0, n - 1);
    };
    bool anyFull = false;
    int firstFull = 0;
    int lastFull = n - 1;
    for (int i = 0; i < n; ++i) {
        if (rel[kKick][i] > 0.6 && rel[kLow][i] > 0.6) {
            if (!anyFull) {
                firstFull = i;
            }
            anyFull = true;
            lastFull = i;
        }
    }
    if (!anyFull) {
        firstFull = 0;
        lastFull = n - 1;
    }
    Matrix rows;
    for (int i = 0; i < n; ++i) {
        Row f;
        for (int k = 0; k < kBands; ++k) {
            f.push_back(rel[k][i]);
        }
        for (int k = 0; k < kBands; ++k) {
            f.push_back(spread[k][i] / top[k]);
        }
        f.push_back(rank[i]);
        f.push_back(energy[i]);
        for (int shift : {-4, -3, -2, -1, 1, 2, 3, 4}) {
            const int j = at(i, shift);
            for (int k = 0; k < kBands; ++k) {
                f.push_back(rel[k][j] - rel[k][i]);
            }
            f.push_back(energy[j]);
        }
        double before = energy[0];
        if (i > 0) {
            before = *std::max_element(energy.begin() + std::max(0, i - 4), energy.begin() + i);
        }
        double after = energy[n - 1];
        if (i < n - 1) {
            after = *std::max_element(energy.begin() + i + 1, energy.begin() + std::min(n, i + 5));
        }
        f.push_back(before);
        f.push_back(after);
        f.push_back(energy[i] - before);
        f.push_back(energy[i] - after);
        f.push_back(static_cast<double>(i) / std::max(1, n - 1));
        f.push_back(std::min(1.0, i / 8.0));
        f.push_back(std::min(1.0, (n - 1 - i) / 8.0));
        f.push_back(i < firstFull ? 1.0 : 0.0);
        f.push_back(i > lastFull ? 1.0 : 0.0);
        f.push_back(std::clamp((firstFull - i) / 8.0, -1.0, 1.0));
        f.push_back(std::clamp((i - lastFull) / 8.0, -1.0, 1.0));
        rows.push_back(std::move(f));
    }
    return rows;
}

} // namespace

std::optional<Result> analyse(const BarLevels& bar, int maxPads) {
    const int nb = static_cast<int>(bar[kAll].size());
    for (const auto& band : bar) {
        if (static_cast<int>(band.size()) != nb) {
            return std::nullopt;
        }
    }
    Result result;
    int anchor = 0;
    while (anchor < nb && !(bar[kAll][anchor] > 0.15 || bar[kKick][anchor] > 0.3)) {
        ++anchor;
    }
    if (anchor >= nb) {
        return std::nullopt;
    }
    int last = nb - 1;
    while (last > 0 && !(bar[kAll][last] > 0.1 || bar[kKick][last] > 0.3)) {
        --last;
    }
    ++last;
    std::vector<int> starts;
    for (int s = anchor; s < nb - 1 && s < last; s += 4) {
        starts.push_back(s);
    }
    const int blocks = static_cast<int>(starts.size());
    if (blocks < 6) {
        return std::nullopt;
    }
    result.anchor = anchor;
    result.last = last;

    const Matrix boundaryRows = boundaryFeatures(bar, starts, anchor, last);
    const Matrix sectionRows = sectionFeatures(bar, starts, last);
    result.boundary.assign(blocks - 1, 0.0);
    for (int i = 0; i < blocks - 1; ++i) {
        double sum = 0.0;
        for (const Net& net : kBoundaryNets) {
            sum += net.run(boundaryRows[i])[1];
        }
        result.boundary[i] = sum / kBoundaryNets.size();
    }
    Matrix sectionProb(blocks, Row(m::kClasses, 0.0));
    for (int i = 0; i < blocks; ++i) {
        for (const Net& net : kSectionNets) {
            const Row p = net.run(sectionRows[i]);
            for (int c = 0; c < m::kClasses; ++c) {
                sectionProb[i][c] += p[c] / kSectionNets.size();
            }
        }
        double total = 0.0;
        for (int c = 0; c < m::kClasses; ++c) {
            sectionProb[i][c] *= std::pow(m::kPrior[c], m::kPriorPow);
            total += sectionProb[i][c];
        }
        for (int c = 0; c < m::kClasses; ++c) {
            sectionProb[i][c] /= total;
        }
    }

    // Sections: from cut to cut, the kind the blocks agree on most
    std::vector<int> cuts{0};
    for (int i = 0; i < blocks - 1; ++i) {
        if (result.boundary[i] >= m::kThreshold) {
            cuts.push_back(i + 1);
        }
    }
    cuts.push_back(blocks);
    const int segments = static_cast<int>(cuts.size()) - 1;
    std::vector<int> labels(segments);
    for (int j = 0; j < segments; ++j) {
        std::array<double, m::kClasses> score{};
        for (int i = cuts[j]; i < cuts[j + 1]; ++i) {
            for (int c = 0; c < m::kClasses; ++c) {
                score[c] += std::log(sectionProb[i][c] + 1e-9);
            }
        }
        labels[j] = static_cast<int>(std::max_element(score.begin(), score.end()) - score.begin());
    }
    // The order of a track: the intro only at the start, the outro only at
    // the end
    for (int j = 1; j < segments; ++j) {
        if (labels[j] == 0 && labels[j - 1] != 0) {
            labels[j] = 1;
        }
    }
    bool body = false;
    for (int j = segments - 1; j >= 0; --j) {
        if (labels[j] != 4) {
            body = true;
        } else if (body) {
            labels[j] = 3;
        }
    }
    for (int j = 0; j < segments; ++j) {
        if (!result.parts.empty() && static_cast<int>(result.parts.back().second) == labels[j]) {
            continue;
        }
        result.parts.emplace_back(j > 0 ? starts[cuts[j]] : 0, static_cast<Section>(labels[j]));
        result.strength.push_back(j > 0 ? result.boundary[cuts[j] - 1] : 1.0);
    }

    // Pads: the start of the music, then the surest section starts
    result.pads.push_back(anchor);
    std::vector<int> order(result.parts.size() > 1 ? result.parts.size() - 1 : 0);
    std::iota(order.begin(), order.end(), 1);
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) {
        return result.strength[a] > result.strength[b];
    });
    for (int j : order) {
        if (static_cast<int>(result.pads.size()) >= maxPads) {
            break;
        }
        const int start = result.parts[j].first;
        if (std::all_of(result.pads.begin(), result.pads.end(), [start](int pad) {
                return std::abs(start - pad) >= 4;
            })) {
            result.pads.push_back(start);
        }
    }
    std::sort(result.pads.begin(), result.pads.end());
    return result;
}

} // namespace mixxx::tracksense

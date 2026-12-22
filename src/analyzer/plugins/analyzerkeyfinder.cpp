#include "analyzer/plugins/analyzerkeyfinder.h"

#include <QtDebug>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

#include "analyzer/constants.h"
#include "util/assert.h"

using mixxx::track::io::key::ChromaticKey;
using mixxx::track::io::key::ChromaticKey_IsValid;

namespace {
// 2 is for the library version, "vote" for the vote of the 3 detectors (see
// voteKey)
const QString pluginId = QStringLiteral("keyfinder:2:vote1");
const QString pluginAuthor = QStringLiteral(
        "Ibrahim Sha'ath, Queen Mary University London, Faraldo (EDM profile)");
const QString pluginName = QStringLiteral("KeyFinder + Queen Mary + EDM (voto)");

ChromaticKey chromaticKeyFromKeyFinderKeyT(KeyFinder::key_t key) {
    switch (key) {
    case (KeyFinder::A_MAJOR):
        return ChromaticKey::A_MAJOR;
    case (KeyFinder::A_MINOR):
        return ChromaticKey::A_MINOR;
    case (KeyFinder::B_FLAT_MAJOR):
        return ChromaticKey::B_FLAT_MAJOR;
    case (KeyFinder::B_FLAT_MINOR):
        return ChromaticKey::B_FLAT_MINOR;
    case (KeyFinder::B_MAJOR):
        return ChromaticKey::B_MAJOR;
    case (KeyFinder::B_MINOR):
        return ChromaticKey::B_MINOR;
    case (KeyFinder::C_MAJOR):
        return ChromaticKey::C_MAJOR;
    case (KeyFinder::C_MINOR):
        return ChromaticKey::C_MINOR;
    case (KeyFinder::D_FLAT_MAJOR):
        return ChromaticKey::D_FLAT_MAJOR;
    case (KeyFinder::D_FLAT_MINOR):
        return ChromaticKey::C_SHARP_MINOR;
    case (KeyFinder::D_MAJOR):
        return ChromaticKey::D_MAJOR;
    case (KeyFinder::D_MINOR):
        return ChromaticKey::D_MINOR;
    case (KeyFinder::E_FLAT_MAJOR):
        return ChromaticKey::E_FLAT_MAJOR;
    case (KeyFinder::E_FLAT_MINOR):
        return ChromaticKey::E_FLAT_MINOR;
    case (KeyFinder::E_MAJOR):
        return ChromaticKey::E_MAJOR;
    case (KeyFinder::E_MINOR):
        return ChromaticKey::E_MINOR;
    case (KeyFinder::F_MAJOR):
        return ChromaticKey::F_MAJOR;
    case (KeyFinder::F_MINOR):
        return ChromaticKey::F_MINOR;
    case (KeyFinder::G_FLAT_MAJOR):
        return ChromaticKey::F_SHARP_MAJOR;
    case (KeyFinder::G_FLAT_MINOR):
        return ChromaticKey::F_SHARP_MINOR;
    case (KeyFinder::G_MAJOR):
        return ChromaticKey::G_MAJOR;
    case (KeyFinder::G_MINOR):
        return ChromaticKey::G_MINOR;
    case (KeyFinder::A_FLAT_MAJOR):
        return ChromaticKey::A_FLAT_MAJOR;
    case (KeyFinder::A_FLAT_MINOR):
        return ChromaticKey::G_SHARP_MINOR;
    case (KeyFinder::SILENCE):
    default:
        return ChromaticKey::INVALID;
    }
}

QString keyName(ChromaticKey key) {
    if (key == ChromaticKey::INVALID) {
        return QStringLiteral("-");
    }
    static const char* kNames[] = {
            "C", "Db", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
    const int index = static_cast<int>(key) - 1;
    return QString::fromLatin1(kNames[index % 12]) +
            (index >= 12 ? QStringLiteral("m") : QString());
}
} // anonymous namespace

namespace mixxx {

AnalyzerKeyFinder::AnalyzerKeyFinder()
        : m_currentFrame(0) {
}

AnalyzerPluginInfo AnalyzerKeyFinder::pluginInfo() {
    return AnalyzerPluginInfo(pluginId, pluginAuthor, pluginName, false);
}

bool AnalyzerKeyFinder::initialize(mixxx::audio::SampleRate sampleRate) {
    m_audioData.setFrameRate(sampleRate);
    m_audioData.setChannels(kAnalysisChannels);
    // The Queen Mary detector votes too: it runs on the same samples
    m_pQueenMary = std::make_unique<AnalyzerQueenMaryKey>();
    if (!m_pQueenMary->initialize(sampleRate)) {
        m_pQueenMary.reset();
    }
    return true;
}

bool AnalyzerKeyFinder::processSamples(const CSAMPLE* pIn, SINT iLen) {
    DEBUG_ASSERT(iLen % kAnalysisChannels == 0);
    if (m_audioData.getSampleCount() == 0) {
        m_audioData.addToSampleCount(iLen);
    }

    const SINT numInputFrames = iLen / kAnalysisChannels;
    m_currentFrame += numInputFrames;

    for (SINT frame = 0; frame < numInputFrames; frame++) {
        for (SINT channel = 0; channel < kAnalysisChannels; channel++) {
            m_audioData.setSampleByFrame(
                    frame, channel, pIn[frame * kAnalysisChannels + channel]);
        }
    }
    m_keyFinder.progressiveChromagram(m_audioData, m_workspace);
    if (m_pQueenMary && !m_pQueenMary->processSamples(pIn, iLen)) {
        m_pQueenMary.reset();
    }
    return true;
}

bool AnalyzerKeyFinder::finalize() {
    m_keyFinder.finalChromagram(m_workspace);
    const ChromaticKey keyFinderKey = chromaticKeyFromKeyFinderKeyT(
            m_keyFinder.keyOfChromagram(m_workspace));
    // The key the Queen Mary detector found for the longest time
    ChromaticKey queenMaryKey = ChromaticKey::INVALID;
    if (m_pQueenMary && m_pQueenMary->finalize()) {
        const KeyChangeList changes = m_pQueenMary->getKeyChanges();
        std::array<double, 25> duration{};
        for (int i = 0; i < changes.size(); ++i) {
            const double end = i + 1 < changes.size()
                    ? changes[i + 1].second
                    : static_cast<double>(m_currentFrame);
            const int key = static_cast<int>(changes[i].first);
            if (key > 0 && key < 25) {
                duration[key] += std::max(0.0, end - changes[i].second);
            }
        }
        const auto longest = std::max_element(duration.begin() + 1, duration.end());
        if (*longest > 0.0) {
            queenMaryKey = static_cast<ChromaticKey>(longest - duration.begin());
        }
    }
    m_pQueenMary.reset();
    const ChromaticKey finalKey = voteKey(keyFinderKey, queenMaryKey, profileKey());
    m_resultKeys.push_back(qMakePair(finalKey, m_currentFrame));
    return true;
}

// The key of the chroma of the whole track (octaves 2 to 5 of the
// chromagram, without the sub bass and the cymbals) with the key profile
// made from Beatport electronic dance music ("braw", Faraldo, see Essentia)
ChromaticKey AnalyzerKeyFinder::profileKey() const {
    const KeyFinder::Chromagram* pChroma = m_workspace.chromagram;
    if (!pChroma || pChroma->getHops() < 8) {
        return ChromaticKey::INVALID;
    }
    std::array<double, 12> pcp{};
    for (unsigned int band = SEMITONES; band < 5 * SEMITONES; ++band) {
        // Pitch class (C = 0) of the band
        const double semitones =
                12.0 * std::log2(KeyFinder::getFrequencyOfBand(band) / 261.6255653);
        const int pitchClass = ((static_cast<int>(std::lround(semitones)) % 12) + 12) % 12;
        double sum = 0.0;
        for (unsigned int hop = 0; hop < pChroma->getHops(); ++hop) {
            sum += std::max(0.0, pChroma->getMagnitude(hop, band));
        }
        pcp[pitchClass] += sum;
    }
    static constexpr std::array<double, 12> kMajor{1.0000, 0.1573, 0.4200, 0.1570,
            0.5296, 0.3669, 0.1632, 0.7711, 0.1676, 0.3827, 0.2113, 0.2965};
    static constexpr std::array<double, 12> kMinor{1.0000, 0.2330, 0.3615, 0.3905,
            0.2925, 0.3777, 0.1961, 0.7425, 0.2701, 0.2161, 0.4228, 0.2272};
    // Pearson correlation of the chroma with a profile on the tonic
    const auto correlation = [&pcp](const std::array<double, 12>& profile, int tonic) {
        double meanX = 0.0;
        double meanY = 0.0;
        for (int i = 0; i < 12; ++i) {
            meanX += pcp[(tonic + i) % 12];
            meanY += profile[i];
        }
        meanX /= 12.0;
        meanY /= 12.0;
        double sxy = 0.0;
        double sxx = 0.0;
        double syy = 0.0;
        for (int i = 0; i < 12; ++i) {
            const double x = pcp[(tonic + i) % 12] - meanX;
            const double y = profile[i] - meanY;
            sxy += x * y;
            sxx += x * x;
            syy += y * y;
        }
        return sxx > 0.0 && syy > 0.0 ? sxy / std::sqrt(sxx * syy) : -1.0;
    };
    int best = 0;
    double bestScore = -2.0;
    for (int key = 0; key < 24; ++key) {
        const double score = correlation(key < 12 ? kMajor : kMinor, key % 12);
        if (score > bestScore) {
            bestScore = score;
            best = key;
        }
    }
    // 0-11 major on C..B, 12-23 minor on C..B: the order of ChromaticKey
    return bestScore > 0.0 ? static_cast<ChromaticKey>(best + 1) : ChromaticKey::INVALID;
}

// Three detectors vote, each of them wrong on other tracks: KeyFinder
// (often a fifth above), Queen Mary (often the relative major) and the EDM
// profile. Measured against the keys of Traktor this gets more tracks right
// than any of them alone. The key of 2 of them wins, KeyFinder when they
// all disagree.
ChromaticKey AnalyzerKeyFinder::voteKey(ChromaticKey keyFinderKey,
        ChromaticKey queenMaryKey,
        ChromaticKey profileKey) const {
    ChromaticKey result = keyFinderKey;
    if (queenMaryKey != ChromaticKey::INVALID && queenMaryKey == profileKey) {
        result = queenMaryKey;
    }
    if (result == ChromaticKey::INVALID) {
        result = queenMaryKey != ChromaticKey::INVALID ? queenMaryKey : profileKey;
    }
    qInfo().noquote() << QStringLiteral("Tom: %1 (KeyFinder %2, Queen Mary %3, perfil EDM %4)")
                                 .arg(keyName(result),
                                         keyName(keyFinderKey),
                                         keyName(queenMaryKey),
                                         keyName(profileKey));
    return ChromaticKey_IsValid(result) ? result : keyFinderKey;
}

} // namespace mixxx

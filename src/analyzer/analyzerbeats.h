#pragma once

#include <QHash>
#include <QList>
#include <array>
#include <memory>
#include <vector>

#include "analyzer/analyzer.h"
#include "analyzer/plugins/analyzerplugin.h"
#include "preferences/beatdetectionsettings.h"
#include "preferences/usersettings.h"
#include "track/beats.h"

class AnalyzerBeats : public Analyzer {
  public:
    explicit AnalyzerBeats(
            UserSettingsPointer pConfig,
            bool enforceBpmDetection = false);
    ~AnalyzerBeats() override = default;

    static QList<mixxx::AnalyzerPluginInfo> availablePlugins();
    static mixxx::AnalyzerPluginInfo defaultPlugin();

    bool initialize(const AnalyzerTrack& track,
            mixxx::audio::SampleRate sampleRate,
            mixxx::audio::ChannelCount channelCount,
            SINT frameLength) override;
    bool processSamples(const CSAMPLE* pIn, SINT count) override;
    void storeResults(TrackPointer tio) override;
    void cleanup() override;

  private:
    bool shouldAnalyze(TrackPointer pTrack) const;
    static QHash<QString, QString> getExtraVersionInfo(
            const QString& pluginId, bool bPreferencesFastAnalysis);
    // Moves the grid onto the start of the kicks, measured on the audio
    mixxx::BeatsPointer alignToKickOnsets(const mixxx::BeatsPointer& pBeats) const;
    // Envelope of the kick band (no phase lag), one value every hop
    std::vector<double> kickEnvelope() const;
    // The grid of the ALIGN key without pressing it, when it sits better on
    // the drums of the whole track than the grid of the analysis
    mixxx::BeatsPointer alignWholeTrack(const mixxx::BeatsPointer& pBeats) const;
    // Writes how sure the grid is bar by bar (kicks on the lines); the grid
    // itself is not changed
    void storeGridConfidence(const TrackPointer& pTrack, const mixxx::BeatsPointer& pBeats) const;

    // One section of a Butterworth low pass (direct form II transposed)
    struct Biquad {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;
        void setLowPass(double cutoff, double q, double sampleRate);
        void setHighPass(double cutoff, double sampleRate);
        double process(double in) {
            const double out = b0 * in + z1;
            z1 = b1 * in - a1 * out + z2;
            z2 = b2 * in - a2 * out;
            return out;
        }
    };

    UserSettingsPointer m_pConfig;
    BeatDetectionSettings m_bpmSettings;
    // The track keeps its grid: only how sure the grid is gets measured
    bool m_confidenceOnly = false;
    std::unique_ptr<mixxx::AnalyzerBeatsPlugin> m_pPlugin;
    const bool m_enforceBpmDetection;
    QString m_pluginId;
    bool m_bPreferencesReanalyzeOldBpm;
    bool m_bPreferencesReanalyzeImported;
    bool m_bPreferencesFixedTempo;
    bool m_bPreferencesFastAnalysis;

    mixxx::audio::SampleRate m_sampleRate;
    mixxx::audio::ChannelCount m_channelCount;
    SINT m_maxFramesToProcess;
    SINT m_currentFrame;
    // The BPM written in the file tags: the analysis never changes it
    mixxx::Bpm m_originalBpm;

    // Kick band of the audio (low pass, forward pass only), one value at the
    // start of every hop of m_onsetHop frames; the grid is put on the start
    // of the kicks from it after the analysis
    std::vector<float> m_kickBand;
    std::array<Biquad, 2> m_kickFilter;
    // Loudness of the audio above the bass, one value for every hop
    std::vector<float> m_attackBand;
    Biquad m_attackFilter;
    double m_attackEnergy = 0.0;
    SINT m_onsetHop = 16;
    SINT m_onsetFrame = 0;
};

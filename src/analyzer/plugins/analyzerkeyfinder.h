#pragma once
#include <keyfinder/keyfinder.h>

#include <memory>

#include "analyzer/plugins/analyzerplugin.h"
#include "analyzer/plugins/analyzerqueenmarykey.h"
#include "util/types.h"

namespace mixxx {

class AnalyzerKeyFinder : public AnalyzerKeyPlugin {
  public:
    static AnalyzerPluginInfo pluginInfo();

    AnalyzerKeyFinder();
    ~AnalyzerKeyFinder() override = default;

    AnalyzerPluginInfo info() const override {
        return pluginInfo();
    }

    bool initialize(mixxx::audio::SampleRate sampleRate) override;
    bool processSamples(const CSAMPLE* pIn, SINT iLen) override;
    bool finalize() override;

    KeyChangeList getKeyChanges() const override {
        return m_resultKeys;
    }

  private:
    mixxx::track::io::key::ChromaticKey profileKey() const;
    mixxx::track::io::key::ChromaticKey voteKey(
            mixxx::track::io::key::ChromaticKey keyFinderKey,
            mixxx::track::io::key::ChromaticKey queenMaryKey,
            mixxx::track::io::key::ChromaticKey profileKey) const;

    std::unique_ptr<AnalyzerQueenMaryKey> m_pQueenMary;
    KeyFinder::KeyFinder m_keyFinder;
    KeyFinder::Workspace m_workspace;
    KeyFinder::AudioData m_audioData;

    SINT m_currentFrame;
    KeyChangeList m_resultKeys;
};

} // namespace mixxx

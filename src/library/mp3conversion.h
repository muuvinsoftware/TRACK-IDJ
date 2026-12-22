#pragma once

#include <QString>
#include <atomic>
#include <optional>

#include "audio/types.h"
#include "track/trackmetadata.h"

namespace mixxx {
namespace mp3conversion {

/// The bit rate of the converted files (CBR)
constexpr int kBitrate = 320;

/// True for an MP3 file of 320 kbps (nothing to convert)
bool isMp3At320(const QString& location);

struct Job {
    QString source;
    /// The MP3 is written here first (in the folder of the source)
    QString temp;
    /// Tags of the track as edited in the library; without them the tags
    /// of the source file are copied
    std::optional<TrackMetadata> libraryMetadata;
};

struct Result {
    bool ok = false;
    QString error;
    audio::SampleRate sourceSampleRate;
    audio::SampleRate targetSampleRate;
    /// Cue and beat positions of the source (in frames) become
    /// position * targetSampleRate / sourceSampleRate + offsetFrames in
    /// the MP3: the encoder adds silence at the start
    double offsetFrames = 0;
};

/// Decodes the source with the decoders of Mixxx, encodes it as MP3
/// 320 kbps CBR into job.temp with the tags and the cover art, and measures
/// how much the audio moved. Runs in a worker thread; pProgress gets
/// 0..1000 for this file.
Result convert(const Job& job,
        const std::atomic<bool>& cancel,
        std::atomic<int>* pProgress);

} // namespace mp3conversion
} // namespace mixxx

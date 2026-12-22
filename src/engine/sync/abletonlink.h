#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>

namespace ableton {
class Link;
} // namespace ableton

/// Thin wrapper around ableton::Link that keeps the (heavy, asio based)
/// Link headers out of the engine headers.
///
/// enable()/numPeers() may be called from any thread, the session state
/// functions are realtime safe and must only be called from the audio thread.
class AbletonLink {
  public:
    explicit AbletonLink(double initialBpm);
    ~AbletonLink();

    void setEnabled(bool enabled);
    bool isEnabled() const;
    std::size_t numPeers() const;

    struct SessionState {
        double bpm;
        /// Beat position at the requested time (quantum of one bar)
        double beat;
    };

    /// Captures the session state at the time the first frame of the current
    /// buffer will be heard, i.e. now plus the given latency.
    SessionState captureAudioSessionState(std::int64_t latencyMicros) const;

    /// Proposes a new tempo to the session. Audio thread only.
    void commitTempo(double bpm, std::int64_t latencyMicros);

  private:
    std::unique_ptr<ableton::Link> m_pLink;
};

#include "engine/sync/abletonlink.h"

#include <ableton/Link.hpp>
#include <chrono>

namespace {
// Phase is aligned on bars of four beats, like most Link enabled apps do.
constexpr double kQuantum = 4.0;
} // namespace

AbletonLink::AbletonLink(double initialBpm)
        : m_pLink(std::make_unique<ableton::Link>(initialBpm)) {
}

AbletonLink::~AbletonLink() {
    m_pLink->enable(false);
}

void AbletonLink::setEnabled(bool enabled) {
    m_pLink->enable(enabled);
}

bool AbletonLink::isEnabled() const {
    return m_pLink->isEnabled();
}

std::size_t AbletonLink::numPeers() const {
    return m_pLink->numPeers();
}

AbletonLink::SessionState AbletonLink::captureAudioSessionState(
        std::int64_t latencyMicros) const {
    const auto state = m_pLink->captureAudioSessionState();
    const auto time = m_pLink->clock().micros() + std::chrono::microseconds(latencyMicros);
    return SessionState{state.tempo(), state.beatAtTime(time, kQuantum)};
}

void AbletonLink::commitTempo(double bpm, std::int64_t latencyMicros) {
    auto state = m_pLink->captureAudioSessionState();
    const auto time = m_pLink->clock().micros() + std::chrono::microseconds(latencyMicros);
    state.setTempo(bpm, time);
    m_pLink->commitAudioSessionState(state);
}

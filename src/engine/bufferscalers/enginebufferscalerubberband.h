#pragma once

#include <rubberband/RubberBandStretcher.h>

#include <array>
#include <atomic>
#include <memory>

#include "engine/bufferscalers/enginebufferscale.h"
#include "engine/bufferscalers/rubberbandwrapper.h"
#include "util/samplebuffer.h"

class ReadAheadManager;

// Uses librubberband to scale audio.  This class is not thread safe.
class EngineBufferScaleRubberBand final : public EngineBufferScale {
    Q_OBJECT
  public:
    // With deferSetup the Rubber Band instance (tens of MB) is only created
    // when prepare() is called, for players that rarely use keylock
    explicit EngineBufferScaleRubberBand(
            ReadAheadManager* pReadAheadManager,
            bool deferSetup = false);

    // Creates a deferred Rubber Band instance. Main thread only, while the
    // scaler is not used by the engine (isReady() is false).
    void prepare();
    bool isReady() const {
        return m_ready.load(std::memory_order_acquire);
    }

    EngineBufferScaleRubberBand(const EngineBufferScaleRubberBand&) = delete;
    EngineBufferScaleRubberBand& operator=(const EngineBufferScaleRubberBand&) = delete;

    EngineBufferScaleRubberBand(EngineBufferScaleRubberBand&&) = delete;
    EngineBufferScaleRubberBand& operator=(EngineBufferScaleRubberBand&&) = delete;

    // Let EngineBuffer know if engine v3 is available
    static bool isEngineFinerAvailable();

    // Enable engine v3 if available
    void useEngineFiner(bool enable);

    // Enable short window if available (only for R3)
    void useOptionWindowShort(bool enable);

    void setScaleParameters(double base_rate,
                            double* pTempoRatio,
                            double* pPitchRatio) override;

    double scaleBuffer(
            CSAMPLE* pOutputBuffer,
            SINT iOutputBufferSize) override;

    // Flush buffer.
    void clear() override;

  private:
    // Reset RubberBand library with new audio signal
    void onSignalChanged() override;

    /// Calls `m_pRubberBand->getPreferredStartPad()`, with backwards
    /// compatibility for older librubberband versions.
    size_t getPreferredStartPad() const;
    /// Calls `m_pRubberBand->getStartDelay()`, with backwards compatibility for
    /// older librubberband versions.
    size_t getStartDelay() const;
    int runningEngineVersion();
    /// Reset the rubberband instance and run the prerequisite amount of padding
    /// through it. This should be used instead of calling
    /// `m_pRubberBand->reset()` directly.
    void reset();

    void deinterleaveAndProcess(const CSAMPLE* pBuffer, SINT frames);
    SINT retrieveAndDeinterleave(CSAMPLE* pBuffer, SINT frames);

    // The read-ahead manager that we use to fetch samples
    ReadAheadManager* m_pReadAheadManager;

    RubberBandWrapper m_rubberBand;
    std::atomic<bool> m_deferSetup;
    std::atomic<bool> m_ready{false};

    /// The audio buffers samples used to send audio to Rubber Band and to
    /// receive processed audio from Rubber Band. This is needed because Mixxx
    /// uses interleaved buffers in most other places.
    std::vector<mixxx::SampleBuffer> m_buffers;
    /// These point to the buffers in `m_buffers`. They can be defined here
    /// since this object cannot be moved or copied.
    std::vector<float*> m_bufferPtrs;

    /// Contains interleaved samples read from `m_pReadAheadManager`. These need
    /// to be deinterleaved before they can be passed to Rubber Band.
    mixxx::SampleBuffer m_interleavedReadBuffer;

    // Holds the playback direction
    bool m_bBackwards;
    /// The amount of silence padding that still needs to be dropped from the
    /// retrieve samples in `retrieveAndDeinterleave()`. See the `reset()`
    /// function for an explanation.
    SINT m_remainingPaddingInOutput = 0;

    /// A new speed is heard only after the audio that is already inside
    /// Rubber Band (about 46 ms with the R3 engine). Counting the position
    /// with the new speed at once left the deck off by speed change x delay
    /// for good: 2.4 ms after a 5 % sync correction, heard as decks not quite
    /// in sync. So each new speed waits here until its audio comes out.
    struct RateChange {
        SINT framesUntilHeard;
        double rate;
    };
    static constexpr int kMaxRateChanges = 64;
    std::array<RateChange, kMaxRateChanges> m_rateChanges{};
    int m_rateChangeCount = 0;
    double m_lastQueuedRate = 0.0;
    void queueRate(double rate);
    /// Track frames heard in the next `frames` frames of output
    double consumeFrames(SINT frames);
    /// Set by `clear()`: `reset()` runs before the next buffer is scaled.
    bool m_resetPending = false;

    bool m_useEngineFiner;
    bool m_useOptionWindowShort;
};

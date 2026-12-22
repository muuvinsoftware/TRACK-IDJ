#pragma once

#include <vector>

#include "engine/bufferscalers/enginebufferscale.h"

class ReadAheadManager;

/// TRACK IDJ high quality resampler for normal playback (forward, without
/// keylock and without scratching).
///
/// A band limited interpolation with a Kaiser windowed sinc kernel, written
/// for TRACK IDJ. The linear interpolation it replaces folds the highs back
/// into the audio band (aliasing: harsh, "glassy" highs) and rolls off the top
/// octave; this one keeps the band clean up to about 21 kHz and, when the deck
/// plays faster than the source, lowers its cut-off with the speed so nothing
/// above the new Nyquist frequency folds back.
///
/// - 32 taps at normal speed (more when playing faster, up to 2.5x), kernel
///   read from a finely sampled table with linear interpolation between the
///   table points (no sin or Bessel function in the audio thread)
/// - the weights are normalized per output frame: no level ripple
/// - at exactly 1.0 (track rate = engine rate, pitch 0) the audio is copied
///   bit for bit
/// - any channel count (stems: 8 channels)
///
/// Scratching, reverse play and speeds near zero stay with the linear scaler,
/// which follows the hand with no latency; EngineBuffer switches between the
/// two with its usual crossfade.
class EngineBufferScaleSinc : public EngineBufferScale {
    Q_OBJECT
  public:
    explicit EngineBufferScaleSinc(ReadAheadManager* pReadAheadManager);
    ~EngineBufferScaleSinc() override;

    double scaleBuffer(
            CSAMPLE* pOutputBuffer,
            SINT iOutputBufferSize) override;
    void clear() override;

    void setScaleParameters(double base_rate,
            double* pTempoRatio,
            double* pPitchRatio) override;

    /// Highest speed this scaler is used for
    static constexpr double kMaxRate = 2.5;

  private:
    void onSignalChanged() override;

    /// Makes sure frames up to (and including) lastFrame are in m_input
    void fillInput(SINT lastFrame, double rate);
    /// Drops the frames no output frame needs any more
    void compact();

    ReadAheadManager* m_pReadAheadManager;

    // Source frames, interleaved, starting with the history the kernel needs
    std::vector<CSAMPLE> m_input;
    SINT m_inputFrames;
    // Position (in frames of m_input) of the next output frame
    double m_position;

    std::vector<float> m_weights;

    bool m_bClear;
    double m_dRate;
    double m_dOldRate;
};

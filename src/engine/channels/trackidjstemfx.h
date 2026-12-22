#pragma once

#include <Reverb.h>

#include "audio/types.h"
#include "util/samplebuffer.h"
#include "util/types.h"

/// Effects of one stem of a TRACK IDJ stem track (ECHO, ROLL, FILTER, REVERB),
/// processed in place on the stereo signal of that stem before it is mixed.
/// All memory is allocated in the constructor, never in the audio callback.
/// Turning an effect off never clicks: echo and reverb ring out, roll and
/// filter crossfade back to the stem.
class TrackIdjStemFx {
  public:
    enum class Type {
        None = 0,
        Echo = 1,
        Roll = 2,
        Filter = 3,
        Reverb = 4,
    };
    static constexpr int kTypeCount = 4;

    TrackIdjStemFx();

    /// Forgets all tails and loops (a new track was loaded)
    void reset();

    /// beatFrames: length of one beat in frames at the current tempo,
    /// 0 when the track has no BPM
    void process(CSAMPLE* pStereo,
            SINT numFrames,
            Type type,
            mixxx::audio::SampleRate sampleRate,
            double beatFrames);

  private:
    void processEcho(CSAMPLE* pStereo, SINT numFrames, bool on, double beatFrames, double rate);
    void processRoll(CSAMPLE* pStereo, SINT numFrames, bool on, double beatFrames, double rate);
    void processFilter(CSAMPLE* pStereo, SINT numFrames, bool on, double rate);
    void processReverb(CSAMPLE* pStereo, SINT numFrames, bool on, double rate);

    // ECHO: 3/4 beat, feedback 0.5
    mixxx::SampleBuffer m_echoBuffer;
    SINT m_echoWrite;
    CSAMPLE_GAIN m_echoSend;
    SINT m_echoTailFrames;

    // ROLL: repeats the first 1/4 beat played after it was turned on
    mixxx::SampleBuffer m_rollBuffer;
    bool m_rollActive;
    SINT m_rollLength;
    SINT m_rollRecorded;
    SINT m_rollPos;
    CSAMPLE_GAIN m_rollMix;

    // FILTER: resonant low pass (biquad, RBJ cookbook)
    double m_filterRate;
    double m_b0, m_b1, m_b2, m_a1, m_a2;
    double m_x1[2], m_x2[2], m_y1[2], m_y2[2];
    CSAMPLE_GAIN m_filterMix;

    // REVERB: the plate of the built-in Mixxx reverb
    MixxxPlateX2 m_reverb;
    float m_reverbRate;
    CSAMPLE_GAIN m_reverbSend;
    SINT m_reverbTailFrames;
    mixxx::SampleBuffer m_wet;
};

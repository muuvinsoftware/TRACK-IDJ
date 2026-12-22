#pragma once

#include <array>
#include <memory>

#include "control/controlvalue.h"
#include "engine/controls/enginecontrol.h"
#include "preferences/usersettings.h"
#include "track/beats.h"
#include "track/track_decl.h"

class ControlObject;
class ControlPushButton;

/// Performance pad modes known from Serato/rekordbox/Traktor.
///
/// Provides a unified set of 8 pads per deck, [ChannelN],pad_X_activate, whose
/// function depends on [ChannelN],pad_mode:
///   0 Hot Cue    - hotcue_X_activate
///   1 Roll       - beatlooproll of 1/16 ... 8 beats
///   2 Slicer     - slicer_X_activate
///   3 Sampler    - plays [SamplerX]
///   4 Pitch Play - pitchplay_X_activate
///
/// Slicer: divides the next `slicer_size` beats (the domain) into 8 equal
/// slices. Pressing a pad jumps to that slice while keeping the beat phase.
/// With `slicer_loop` the domain is looped, otherwise the domain moves along
/// with the playback.
///
/// Pitch Play: plays hot cue `pitchplay_cue` transposed by
/// pitchplay_offset + X - 1 semitones (default -3 ... +4).
class PadModeControl : public EngineControl {
    Q_OBJECT
  public:
    static constexpr int kNumPads = 8;

    enum class Mode {
        HotCue = 0,
        Roll = 1,
        Slicer = 2,
        Sampler = 3,
        PitchPlay = 4,
    };
    static constexpr int kNumModes = 5;

    PadModeControl(const QString& group, UserSettingsPointer pConfig);
    ~PadModeControl() override;

    void process(const double rate,
            mixxx::audio::FramePos currentPosition,
            const std::size_t bufferSize) override;
    void trackLoaded(TrackPointer pNewTrack) override;
    void trackBeatsUpdated(mixxx::BeatsPointer pBeats) override;

  private:
    struct SlicerDomain {
        mixxx::audio::FramePos start;
        mixxx::audio::FramePos end;
    };

    void slotPadActivate(int pad, double value);
    void slotSlicerEnabled(double value);
    void slotSlicerActivate(int pad, double value);
    void slotPitchPlayActivate(int pad, double value);

    bool startSlicer(mixxx::audio::FramePos position);
    void stopSlicer();
    double sliceBeats() const;
    mixxx::audio::FramePos sliceStart(const SlicerDomain& domain, int slice) const;
    int sliceAtPosition(const SlicerDomain& domain, mixxx::audio::FramePos position) const;
    void updateSliceIndicators(int activeSlice);
    void updatePitchIndicators();

    std::unique_ptr<ControlObject> m_pPadMode;
    /// Pad mode selected on a controller with its own mode keys (DDJ-FLX4):
    /// 0 hot cue, 1 pad FX1, 2 beat jump, 3 sampler, 4 keyboard, 5 pad FX2,
    /// 6 beat loop, 7 key shift. Set by the mapping, followed by the skins.
    std::unique_ptr<ControlObject> m_pControllerPadMode;
    /// Vinyl mode of the jog wheel of a controller (DDJ-FLX4): touching the
    /// top of the jog scratches. On by default; a skin may offer a key for
    /// it (FLX4 - DJ), the others leave it on.
    std::unique_ptr<ControlPushButton> m_pControllerVinylMode;
    std::array<std::unique_ptr<ControlPushButton>, kNumPads> m_padActivate;

    std::unique_ptr<ControlPushButton> m_pSlicerEnabled;
    std::unique_ptr<ControlObject> m_pSlicerSize;
    std::unique_ptr<ControlPushButton> m_pSlicerLoop;
    std::array<std::unique_ptr<ControlPushButton>, kNumPads> m_slicerActivate;
    std::array<std::unique_ptr<ControlObject>, kNumPads> m_slicerIndicator;

    std::unique_ptr<ControlObject> m_pPitchPlayCue;
    std::unique_ptr<ControlObject> m_pPitchPlayOffset;
    std::array<std::unique_ptr<ControlPushButton>, kNumPads> m_pitchPlayActivate;
    std::array<std::unique_ptr<ControlObject>, kNumPads> m_pitchPlayIndicator;
    std::unique_ptr<ControlPushButton> m_pPitchPlayReset;

    ControlObject* m_pPitch;

    // Written from the engine worker thread and the controller thread
    mixxx::BeatsPointer m_pBeats;
    ControlValueAtomic<SlicerDomain> m_slicerDomain;
    int m_activeSlice;
};

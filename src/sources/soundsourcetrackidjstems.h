#pragma once

#include <memory>
#include <vector>

#include "sources/soundsource.h"
#include "util/samplebuffer.h"

namespace mixxx {

/// Plays the stems separated in the background by the TRACK IDJ stems service
/// (stems_ai\pulse_stems.py) as one 8 channel source (4 x stereo:
/// drums, bass, other, vocals), so the deck can set the volume of each stem.
///
/// The stems are 4 FLAC files in <settings>\stems_cache\<key>\, where key is
/// sha1("<lowercase native path>|<size>|<mtime seconds>")[:20], the same key
/// the service uses. The original file still gives the track its metadata,
/// beatgrid and waveform; this source only replaces its audio in the deck.
///
/// The decoders of the service and of TRACK IDJ may start the file a few frames
/// apart (encoder delay), so the offset between both is measured once by
/// correlation and kept in pulse_align.json next to the stems.
class SoundSourceTrackIdjStems : public SoundSource {
  public:
    static constexpr int kStemCount = 4;

    /// The stems folder of the file, or an empty string if it was not
    /// separated yet.
    static QString findStemsDir(const QString& localFileName);

    /// The file has no stems yet: asks the TRACK IDJ stems service to separate
    /// it before the rest of the library (stems_ai/pedidos.txt) and starts
    /// the service if it is not running. Once per file per session.
    static void requestSeparation(const QString& localFileName, bool byUser = false);

    /// The separation of the file was asked in this session
    static bool isSeparationRequested(const QString& localFileName);

    /// The file the stems service is separating now and how far (0..100),
    /// from stems_ai/andamento.json; empty when none
    static QString separationInProgress(int* pPercent);

    SoundSourceTrackIdjStems(const QUrl& url,
            const QString& stemsDir,
            SoundSourcePointer pOriginal);
    ~SoundSourceTrackIdjStems() override;

    void close() override;

  protected:
    OpenResult tryOpen(
            OpenMode mode,
            const OpenParams& params) override;

    ReadableSampleFrames readSampleFramesClamped(
            const WritableSampleFrames& sampleFrames) override;

  private:
    bool measureOffset(SINT stemFrames);

    const QString m_stemsDir;
    SoundSourcePointer m_pOriginal;
    std::vector<SoundSourcePointer> m_stems;
    SampleBuffer m_buffer;
    CSAMPLE_GAIN m_gain;
    // original frame index = stem frame index + m_offset
    SINT m_offset;
};

} // namespace mixxx

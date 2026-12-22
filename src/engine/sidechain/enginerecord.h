#pragma once

#include <QDataStream>
#include <QFile>
#include <deque>
#include <utility>
#include <vector>

#include "audio/types.h"
#include "control/pollingcontrolproxy.h"
#include "encoder/encoder.h"
#include "encoder/encodercallback.h"
#include "encoder/encodersettings.h"
#include "engine/sidechain/sidechainworker.h"
#include "preferences/usersettings.h"
#include "track/track_decl.h"

class ControlProxy;

class EngineRecord : public QObject, public EncoderCallback, public SideChainWorker {
    Q_OBJECT
  public:
    EngineRecord(UserSettingsPointer pConfig);
    ~EngineRecord() override;

    void process(const CSAMPLE* pBuffer, const std::size_t bufferSize) override;
    void shutdown() override {}

    // writes compressed audio to file
    void write(const unsigned char *header, const unsigned char *body, int headerLen, int bodyLen) override;
    // gets stream position
    int tell() override;
    // sets stream position
    void seek(int pos) override;
    // gets stream length
    int filelen()  override;

    // creates or opens an audio file
    bool openFile();
    // closes the audio file
    void closeFile();
    int updateFromPreferences();
    bool fileOpen();
    bool openCueFile();
    void closeCueFile();
    // The track list of the set, a text file next to the recording, ready
    // to post: the time in the set and the artist and title of each track
    bool openTracklistFile();
    void closeTracklistFile();

  signals:
    // emitted to notify RecordingManager
    void bytesRecorded(int bytes);

    // Emitted when recording state changes. 'recording' represents whether
    // recording is active and 'error' is true if an error occurred. Currently
    // only one error can occur: the specified file was unable to be opened for
    // writing.
    void isRecording(bool recording, bool error);
    void durationRecorded(quint64 durationInt);

  private:
    int getActiveTracks();
    // Check if the metadata has changed since the previous check. We also check
    // when was the last check performed to avoid using too much CPU and as well
    // to avoid changing the metadata during scratches.
    bool metaDataHasChanged();

    void writeCueLine();
    void writeTracklistLine();

    // Level of the recorded set, like the record level of Traktor and Serato
    // DJ Pro set right: a slow leveler brings the set to a loudness ready to
    // publish (-11 LUFS by default) whatever the master knob and the
    // ReplayGain of the tracks, then a look-ahead limiter keeps the peaks
    // under the ceiling. Only the file gets it, never the speakers.
    // [Recording] AutoLevel 0 records the master as it is.
    void resetRecordingLevel();
    const CSAMPLE* levelForRecording(const CSAMPLE* pBuffer, std::size_t bufferSize);
    void logRecordingLevel() const;

    struct Biquad {
        double b0 = 1.0, b1 = 0.0, b2 = 0.0, a1 = 0.0, a2 = 0.0;
        double z1 = 0.0, z2 = 0.0;
        double process(double in) {
            const double out = b0 * in + z1;
            z1 = b1 * in - a1 * out + z2;
            z2 = b2 * in - a2 * out;
            return out;
        }
    };

    bool m_autoLevel = true;
    double m_targetLufs = -11.0;
    // K weighting (ITU-R BS.1770) per channel: shelf, then high pass
    Biquad m_kShelf[2];
    Biquad m_kHighPass[2];
    double m_shortPower = 0.0;   // ~0.4 s, for the gate (silence, pauses)
    double m_longPower = 0.0;    // ~15 s, the loudness the gain follows
    double m_gatedSeconds = 0.0;
    double m_gainDb = 0.0;
    double m_gainSumDb = 0.0;
    double m_maxReductionDb = 0.0;
    quint64 m_levelBlocks = 0;
    // Look-ahead limiter
    std::size_t m_lookahead = 1;
    double m_ceiling = 1.0;
    double m_releaseCoef = 0.0;
    double m_envelope = 1.0;
    double m_boxSum = 0.0;
    std::size_t m_boxPos = 0;
    std::vector<double> m_boxRing;
    std::vector<CSAMPLE> m_delayRing; // interleaved stereo frames
    std::size_t m_delayPos = 0;
    std::deque<std::pair<quint64, double>> m_minWindow;
    // Peaks between the frames (4x): the last frames and the interpolation
    static constexpr int kTruePeakTaps = 16;
    static constexpr int kTruePeakPhases = 3;
    static constexpr std::size_t kTruePeakDelay = kTruePeakTaps / 2;
    double m_truePeakHistory[2][kTruePeakTaps] = {};
    double m_truePeakCoefs[kTruePeakPhases][kTruePeakTaps] = {};
    int m_truePeakPos = 0;
    quint64 m_limiterFrame = 0;
    std::vector<CSAMPLE> m_levelBuffer;

    UserSettingsPointer m_pConfig;
    EncoderPointer m_pEncoder;
    QString m_encoding;
    QString m_fileName;
    QString m_baTitle;
    QString m_baAuthor;
    QString m_baAlbum;

    QFile m_file;
    QFile m_cueFile;
    QFile m_tracklistFile;
    int m_tracklistCount;
    QDataStream m_dataStream;

    PollingControlProxy m_sampleRateControl;
    ControlProxy* m_pRecReady;
    quint64 m_frames;
    mixxx::audio::SampleRate m_sampleRate;
    quint64 m_recordedDuration;
    QString getRecordedDurationStr();

    int m_iMetaDataLife;
    TrackPointer m_pCurrentTrack;

    QString m_cueFileName;
    quint64 m_cueTrack;
    bool m_bCueIsEnabled;
    bool m_bTracklistAsCommentEnabled;
    bool m_bCueUsesFileAnnotation;
};

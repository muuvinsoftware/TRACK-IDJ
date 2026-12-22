#include "engine/sidechain/enginerecord.h"

#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <algorithm>
#include <chrono>
#include <cmath>

#include "control/controlproxy.h"
#include "encoder/encoder.h"
#include "mixer/playerinfo.h"
#include "moc_enginerecord.cpp"
#include "preferences/usersettings.h"
#include "recording/defs_recording.h"
#include "track/track.h"
#include "util/event.h"
#include "util/math.h"
#include "util/sample.h" //Using MixMultiChanneltomono function to convert stereo to mono

constexpr int kMetaDataLifeTimeout = 16;

namespace {

// Loudness of the recorded set: about the level of DJ mixes published on
// SoundCloud and Mixcloud, recorded in Traktor or Serato DJ Pro
constexpr double kDefaultTargetLufs = -11.0;
// The leveler gives at most this much (a very quiet master) and takes at
// most this much off (a master in the red)
constexpr double kMaxGainDb = 18.0;
constexpr double kMinGainDb = -9.0;
// First gain before the set has been measured: the ReplayGain of the tracks
// takes about 9 dB off
constexpr double kStartGainDb = 9.0;
// The gain follows the loudness of the last ~30 s and moves slowly, so the
// breakdowns and the drops keep their difference
constexpr double kLongSeconds = 30.0;
constexpr double kShortSeconds = 0.4;
constexpr double kGainUpDbPerSecond = 0.25;
constexpr double kGainDownDbPerSecond = 1.5;
// Below this (silence, the start, a pause) the measure does not move
constexpr double kGateLufs = -45.0;
// Nor in the quiet parts (a breakdown, an intro): more than this below the
// loudness of the set, as the relative gate of ITU-R BS.1770
constexpr double kRelativeGateLu = 10.0;
// Limiter: the peaks (also the ones between the samples, seen at 4x the
// sample rate) are seen 5 ms ahead and stay under -1.2 dBTP, released in
// 150 ms
constexpr double kLookaheadSeconds = 0.005;
constexpr double kCeilingDb = -1.2;
constexpr double kReleaseSeconds = 0.15;

double dbToGain(double db) {
    return std::pow(10.0, db / 20.0);
}

double powerToLufs(double power) {
    return -0.691 + 10.0 * std::log10(std::max(power, 1e-12));
}

} // namespace

EngineRecord::EngineRecord(UserSettingsPointer pConfig)
        : m_pConfig(pConfig),
          m_sampleRateControl(
                  QStringLiteral("[App]"), QStringLiteral("samplerate")),
          m_frames(0),
          m_recordedDuration(0),
          m_iMetaDataLife(0),
          m_tracklistCount(0),
          m_cueTrack(0),
          m_bCueIsEnabled(false),
          m_bCueUsesFileAnnotation(
                  false) { // defaulting to stereo but not picking from config
                           // in case config is not yet loaded
    m_pRecReady = new ControlProxy(RECORDING_PREF_KEY, "status", this);
    m_pRecReady->connectValueChanged(this, [this](double value) {
        const auto recordingStatus = static_cast<int>(value);
        // If the recording is starting, we make sure the tracklist record setting is in sync.
        if (recordingStatus == RECORD_ON) {
            m_bTracklistAsCommentEnabled = m_pConfig->getValue(
                    ConfigKey(RECORDING_PREF_KEY, "tracklist_as_comment"), true);
        }
    });
}

EngineRecord::~EngineRecord() {
    closeCueFile();
    closeTracklistFile();
    closeFile();
    delete m_pRecReady;
}

int EngineRecord::updateFromPreferences() {
    m_fileName = m_pConfig->getValueString(ConfigKey(RECORDING_PREF_KEY, "Path"));
    m_baTitle = m_pConfig->getValueString(ConfigKey(RECORDING_PREF_KEY, "Title"));
    m_baAuthor = m_pConfig->getValueString(ConfigKey(RECORDING_PREF_KEY, "Author"));
    m_baAlbum = m_pConfig->getValueString(ConfigKey(RECORDING_PREF_KEY, "Album"));
    m_cueFileName = m_pConfig->getValueString(ConfigKey(RECORDING_PREF_KEY, "CuePath"));
    m_bTracklistAsCommentEnabled = m_pConfig->getValue(
            ConfigKey(RECORDING_PREF_KEY, "tracklist_as_comment"), true);

    m_bCueIsEnabled = m_pConfig->getValue<bool>(
            ConfigKey(RECORDING_PREF_KEY, QStringLiteral("CueEnabled")));
    m_bCueUsesFileAnnotation = m_pConfig->getValue<bool>(
            ConfigKey(RECORDING_PREF_KEY, QStringLiteral("cue_file_annotation_enabled")));
    m_sampleRate = mixxx::audio::SampleRate::fromDouble(m_sampleRateControl.get());

    // Delete m_pEncoder if it has been initialized (with maybe) different bitrate.
    if (m_pEncoder) {
        m_pEncoder.reset();
    }
    Encoder::Format format = EncoderFactory::getFactory().getSelectedFormat(m_pConfig);
    m_encoding = format.internalName;
    m_pEncoder = EncoderFactory::getFactory().createRecordingEncoder(
            format, m_pConfig, this);

    QString userErrorMsg;
    int ret = -1;
    if (m_pEncoder) {
        m_pEncoder->updateMetaData(m_baAuthor, m_baTitle, m_baAlbum);
        ret = m_pEncoder->initEncoder(m_sampleRate, &userErrorMsg);
    }

    if (ret < 0) {
        ErrorDialogProperties* props = ErrorDialogHandler::instance()->newDialogProperties();
        props->setType(DLG_WARNING);
        props->setTitle(format.label + QChar(' ') + QObject::tr(" encoder failure"));
        if (userErrorMsg.isEmpty()) {
            userErrorMsg = QObject::tr(
                    "Failed to apply the selected settings.");
        }
        props->setText(userErrorMsg);
        ErrorDialogHandler::instance()->requestErrorDialog(props);
        m_pEncoder.reset();
    }
    return ret;
}

bool EngineRecord::metaDataHasChanged()
{
    //Originally, m_iMetaDataLife was used so that getCurrentPlayingTrack was called
    //less often, because it was calculating it.
    //Nowadays (since Mixxx 1.11), it just accesses a map on a thread safe method.
    TrackPointer pTrack = PlayerInfo::instance().getCurrentPlayingTrack();
    if (!pTrack) {
        m_iMetaDataLife = kMetaDataLifeTimeout;
        return false;
    }

    //The counter is kept so that changes back and forth with the faders/crossfader
    //(like in scratching or other effects) are not counted as multiple track changes
    //in the cue file. A better solution could consist of a signal from PlayerInfo and
    //a slot that decides if the changes received are valid or are to be ignored once
    //the next process call comes. This could also help improve the time written in the CUE.
    if (m_iMetaDataLife < kMetaDataLifeTimeout) {
        m_iMetaDataLife++;
        return false;
    }
    m_iMetaDataLife = 0;

    if (m_pCurrentTrack) {
        if (!pTrack->getId().isValid() || !m_pCurrentTrack->getId().isValid()) {
            if ((pTrack->getArtist() == m_pCurrentTrack->getArtist()) &&
                (pTrack->getTitle() == m_pCurrentTrack->getArtist())) {
                return false;
            }
        }
        else if (pTrack->getId() == m_pCurrentTrack->getId()) {
            return false;
        }
    }

    m_pCurrentTrack = pTrack;
    return true;
}

void EngineRecord::process(const CSAMPLE* pBuffer, const std::size_t bufferSize) {
    const auto recordingStatus = static_cast<int>(m_pRecReady->get());
    static const QString tag("EngineRecord recording");

    if (recordingStatus == RECORD_OFF) {
        //qDebug("Setting record flag to: OFF");
        if (fileOpen()) {
            Event::end(tag);
            logRecordingLevel();
            closeFile();  // Close file and free encoder.
            if (m_bCueIsEnabled) {
                closeCueFile();
            }
            closeTracklistFile();
            emit isRecording(false, false);
        }
    } else if (recordingStatus == RECORD_READY) {
        // If we are ready for recording, i.e, the output file has been selected, we
        // open a new file.

        // Update file location from preferences.
        if (updateFromPreferences() < 0) {
            // Maybe the encoder could not be initialized
            qDebug() << "Setting record flag to: OFF";
            m_pRecReady->set(RECORD_OFF);
            // Just report that we don't record
            // There was already a message Box
            emit isRecording(false, false);
        } else if (openFile()) {
            Event::start(tag);
            qDebug("Setting record flag to: ON");
            m_pRecReady->set(RECORD_ON);
            emit isRecording(true, false);  // will notify the RecordingManager

            // Since we just started recording, timeout and clear the metadata.
            m_iMetaDataLife = kMetaDataLifeTimeout;
            m_pCurrentTrack.reset();

            // clean frames counting and get current sample rate.
            m_frames = 0;
            m_sampleRate = mixxx::audio::SampleRate::fromDouble(m_sampleRateControl.get());
            m_recordedDuration = 0;
            resetRecordingLevel();

            if (m_bCueIsEnabled) {
                openCueFile();
                m_cueTrack = 0;
            }
            openTracklistFile();
        } else {
            qDebug() << "Could not open" << m_fileName << "for writing.";
            qDebug("Setting record flag to: OFF");
            m_pRecReady->set(RECORD_OFF);
            // An error occurred.
            emit isRecording(false, true);
        }
    } else if (recordingStatus == RECORD_SPLIT_CONTINUE) {
        if (fileOpen()) {
            logRecordingLevel();
            closeFile();  // Close file and free encoder.
            if (m_bCueIsEnabled) {
                closeCueFile();
            }
            closeTracklistFile();
        }
        updateFromPreferences();  // Update file location from preferences.
        if (openFile()) {
            qDebug() << "Splitting to a new file: "<< m_fileName;
            m_pRecReady->set(RECORD_ON);
            emit isRecording(true, false);  // will notify the RecordingManager

            // Since we just started recording, timeout and clear the metadata.
            m_iMetaDataLife = kMetaDataLifeTimeout;
            m_pCurrentTrack.reset();

            // clean frames counting and get current sample rate.
            m_frames = 0;
            m_sampleRate = mixxx::audio::SampleRate::fromDouble(m_sampleRateControl.get());
            m_recordedDuration = 0;
            resetRecordingLevel();

            if (m_bCueIsEnabled) {
                openCueFile();
                m_cueTrack = 0;
            }
            openTracklistFile();
        } else {  // Maybe the encoder could not be initialized
            qDebug() << "Could not open" << m_fileName << "for writing.";
            Event::end(tag);
            qDebug("Setting record flag to: OFF");
            m_pRecReady->set(RECORD_OFF);
            // An error occurred.
            emit isRecording(false, true);
        }
    }

    // Checking again from m_pRecReady since its status might have changed
    // in the previous "if" blocks.
    if (m_pRecReady->get() == RECORD_ON) {
        int channelMode = m_pConfig->getValue<int>(
                ConfigKey(RECORDING_PREF_KEY, "channel_mode"), 0);
        bool recordMono = (channelMode == 1);
        /* Downmixing audio to mono if mono recording is enabled.
        We need to do it before encoding because some encoders don't support mono
        and we want to be able to record in mono even with these encoders.*/
        // The set at a level ready to publish (only the file, not the speakers)
        pBuffer = levelForRecording(pBuffer, bufferSize);
        const CSAMPLE* bufferToEncode = pBuffer;
        std::vector<CSAMPLE> monoBuffer;
        std::size_t encoderBufferSize = bufferSize;

        if (recordMono) {
            // Allocate mono buffer (half the size since we're going from 2 channels to 1)
            monoBuffer.resize(bufferSize / 2);
            SampleUtil::mixMultichannelToMono(monoBuffer.data(), pBuffer, bufferSize);
            bufferToEncode = monoBuffer.data();
            encoderBufferSize = bufferSize / 2;
        }

        // Compress audio. Encoder will call method 'write()' below to
        // write a file stream and emit bytesRecorded.
        m_pEncoder->encodeBuffer(bufferToEncode, encoderBufferSize);

        if (metaDataHasChanged()) {
            // Writing cueLine before updating the time counter since we prefer to be ahead
            // rather than late.
            if (m_bCueIsEnabled) {
                m_cueTrack++;
                writeCueLine();
                m_cueFile.flush();
            }
            writeTracklistLine();

            if (m_pCurrentTrack && m_bTracklistAsCommentEnabled) {
                m_pEncoder->updateMetaData(m_pCurrentTrack->getArtist(),
                        m_pCurrentTrack->getTitle(),
                        m_pCurrentTrack->getAlbum(),
                        std::chrono::seconds(m_recordedDuration));
            }
        }

        // update frames counting and recorded duration (seconds)
        m_frames += encoderBufferSize / 2;
        unsigned long lastDuration = m_recordedDuration;
        m_recordedDuration = m_frames / m_sampleRate;

        // gets recorded duration and emit signal that will be used
        // by RecordingManager to update the label besides start/stop button
        if (lastDuration != m_recordedDuration) {
            emit durationRecorded(m_recordedDuration);
        }
    }
}

void EngineRecord::resetRecordingLevel() {
    m_autoLevel = m_pConfig->getValue<bool>(
            ConfigKey(RECORDING_PREF_KEY, QStringLiteral("AutoLevel")), true);
    m_targetLufs = std::clamp(m_pConfig->getValue<double>(
                                      ConfigKey(RECORDING_PREF_KEY,
                                              QStringLiteral("TargetLUFS")),
                                      kDefaultTargetLufs),
            -23.0,
            -6.0);
    const double sampleRate = m_sampleRate.isValid() ? m_sampleRate.toDouble() : 44100.0;

    // K weighting of ITU-R BS.1770 for this sample rate
    {
        const double gainDb = 3.99984385397;
        const double q = 0.7071752369554193;
        const double k = std::tan(M_PI * 1681.9744509555319 / sampleRate);
        const double vh = std::pow(10.0, gainDb / 20.0);
        const double vb = std::pow(vh, 0.499666774155);
        const double a0 = 1.0 + k / q + k * k;
        for (auto& shelf : m_kShelf) {
            shelf = Biquad{};
            shelf.b0 = (vh + vb * k / q + k * k) / a0;
            shelf.b1 = 2.0 * (k * k - vh) / a0;
            shelf.b2 = (vh - vb * k / q + k * k) / a0;
            shelf.a1 = 2.0 * (k * k - 1.0) / a0;
            shelf.a2 = (1.0 - k / q + k * k) / a0;
        }
    }
    {
        const double q = 0.5003270373253953;
        const double k = std::tan(M_PI * 38.13547087613982 / sampleRate);
        const double a0 = 1.0 + k / q + k * k;
        for (auto& highPass : m_kHighPass) {
            highPass = Biquad{};
            highPass.b0 = 1.0;
            highPass.b1 = -2.0;
            highPass.b2 = 1.0;
            highPass.a1 = 2.0 * (k * k - 1.0) / a0;
            highPass.a2 = (1.0 - k / q + k * k) / a0;
        }
    }
    m_shortPower = 0.0;
    m_longPower = 0.0;
    m_gatedSeconds = 0.0;
    m_gainDb = kStartGainDb;
    m_gainSumDb = 0.0;
    m_maxReductionDb = 0.0;
    m_levelBlocks = 0;

    m_lookahead = std::max<std::size_t>(1, std::lround(kLookaheadSeconds * sampleRate));
    m_ceiling = dbToGain(kCeilingDb);
    m_releaseCoef = 1.0 - std::exp(-1.0 / (kReleaseSeconds * sampleRate));
    m_envelope = 1.0;
    m_boxRing.assign(m_lookahead, 1.0);
    m_boxSum = static_cast<double>(m_lookahead);
    m_boxPos = 0;
    m_delayRing.assign((m_lookahead + kTruePeakDelay) * 2, 0.0f);
    m_delayPos = 0;
    // 4x interpolation for the peaks between the frames: windowed sinc of
    // kTruePeakTaps frames around the gap after the middle frame
    for (int phase = 0; phase < kTruePeakPhases; ++phase) {
        const double fraction = (phase + 1) / static_cast<double>(kTruePeakPhases + 1);
        double sum = 0.0;
        for (int i = 0; i < kTruePeakTaps; ++i) {
            const double u = i - (kTruePeakTaps / 2 - 1) - fraction;
            const double sinc = std::abs(u) < 1e-9 ? 1.0 : std::sin(M_PI * u) / (M_PI * u);
            const double window = 0.5 * (1.0 + std::cos(M_PI * u / (kTruePeakTaps / 2)));
            m_truePeakCoefs[phase][i] = sinc * window;
            sum += m_truePeakCoefs[phase][i];
        }
        for (int i = 0; i < kTruePeakTaps; ++i) {
            m_truePeakCoefs[phase][i] /= sum;
        }
    }
    for (auto& history : m_truePeakHistory) {
        std::fill(std::begin(history), std::end(history), 0.0);
    }
    m_truePeakPos = 0;
    m_minWindow.clear();
    m_limiterFrame = 0;
    if (m_autoLevel) {
        qInfo().noquote() << QStringLiteral(
                "Gravacao: nivel automatico para %1 LUFS, picos abaixo de %2 dBTP")
                                     .arg(m_targetLufs)
                                     .arg(kCeilingDb);
    }
}

const CSAMPLE* EngineRecord::levelForRecording(const CSAMPLE* pBuffer, std::size_t bufferSize) {
    if (m_boxRing.empty()) {
        resetRecordingLevel();
    }
    if (!m_autoLevel || bufferSize < 2) {
        return pBuffer;
    }
    const std::size_t frames = bufferSize / 2;
    const double sampleRate = m_sampleRate.isValid() ? m_sampleRate.toDouble() : 44100.0;
    const double seconds = frames / sampleRate;

    // 1. Loudness of the master (before the gain, so the gain never chases
    // itself)
    double power = 0.0;
    for (std::size_t frame = 0; frame < frames; ++frame) {
        for (int channel = 0; channel < 2; ++channel) {
            const double weighted = m_kHighPass[channel].process(
                    m_kShelf[channel].process(pBuffer[frame * 2 + channel]));
            power += weighted * weighted;
        }
    }
    power /= static_cast<double>(frames);
    const double shortCoef = 1.0 - std::exp(-seconds / kShortSeconds);
    m_shortPower += (power - m_shortPower) * shortCoef;

    // 2. The gain toward the target, only while the music plays at the level
    // of the set (not in silence, nor in the breakdowns: they stay quieter)
    double targetGainDb = m_gainDb;
    const double shortLufs = powerToLufs(m_shortPower);
    const bool measured = m_gatedSeconds >= 3.0;
    if (shortLufs > kGateLufs &&
            (!measured || shortLufs > powerToLufs(m_longPower) - kRelativeGateLu)) {
        m_gatedSeconds += seconds;
        // Quick at the start, then the last ~30 s
        const double longSeconds = std::min(kLongSeconds, std::max(1.0, m_gatedSeconds));
        const double longCoef = 1.0 - std::exp(-seconds / longSeconds);
        m_longPower = m_gatedSeconds <= seconds
                ? m_shortPower
                : m_longPower + (m_shortPower - m_longPower) * longCoef;
    }
    if (m_gatedSeconds >= 3.0) {
        targetGainDb = std::clamp(
                m_targetLufs - powerToLufs(m_longPower), kMinGainDb, kMaxGainDb);
    }
    // The first gain is found in the first ~20 s of music, then it moves slowly
    const double upDbPerSecond = m_gatedSeconds < 20.0 ? 1.5 : kGainUpDbPerSecond;
    const double previousGainDb = m_gainDb;
    if (targetGainDb > m_gainDb) {
        m_gainDb = std::min(targetGainDb, m_gainDb + upDbPerSecond * seconds);
    } else {
        m_gainDb = std::max(targetGainDb, m_gainDb - kGainDownDbPerSecond * seconds);
    }
    m_gainSumDb += m_gainDb;
    ++m_levelBlocks;

    // 3. The gain (smooth across the buffer) and the look-ahead limiter: the
    // smallest gain the peaks need over the next 5 ms, released slowly and
    // averaged over 5 ms, so the gain is already down when a peak arrives
    if (m_levelBuffer.size() < bufferSize) {
        m_levelBuffer.resize(bufferSize);
    }
    const double gainFrom = dbToGain(previousGainDb);
    const double gainTo = dbToGain(m_gainDb);
    const std::size_t lookahead = m_lookahead;
    for (std::size_t frame = 0; frame < frames; ++frame) {
        const double gain = gainFrom + (gainTo - gainFrom) * (frame + 1) / frames;
        const double left = pBuffer[frame * 2] * gain;
        const double right = pBuffer[frame * 2 + 1] * gain;

        // Peak of the frame kTruePeakDelay frames ago, also between it and
        // the next frame (the wave at 4x the sample rate, as a converter or
        // an MP3 encoder rebuilds it)
        m_truePeakHistory[0][m_truePeakPos] = left;
        m_truePeakHistory[1][m_truePeakPos] = right;
        m_truePeakPos = (m_truePeakPos + 1) % kTruePeakTaps;
        double peak = 0.0;
        for (int channel = 0; channel < 2; ++channel) {
            const double* pHistory = m_truePeakHistory[channel];
            // Index 0 is the oldest frame after the write above
            const auto at = [&](int i) {
                return pHistory[(m_truePeakPos + i) % kTruePeakTaps];
            };
            peak = std::max(peak, std::abs(at(kTruePeakTaps / 2 - 1)));
            for (const auto& phase : m_truePeakCoefs) {
                double value = 0.0;
                for (int i = 0; i < kTruePeakTaps; ++i) {
                    value += at(i) * phase[i];
                }
                peak = std::max(peak, std::abs(value));
            }
        }
        const double needed = peak > m_ceiling ? m_ceiling / peak : 1.0;

        // Smallest needed gain of the last lookahead frames
        while (!m_minWindow.empty() && m_minWindow.back().second >= needed) {
            m_minWindow.pop_back();
        }
        m_minWindow.emplace_back(m_limiterFrame, needed);
        while (m_minWindow.front().first + lookahead <= m_limiterFrame) {
            m_minWindow.pop_front();
        }
        const double windowMin = m_minWindow.front().second;
        if (windowMin < m_envelope) {
            m_envelope = windowMin;
        } else {
            m_envelope += (windowMin - m_envelope) * m_releaseCoef;
        }
        m_boxSum += m_envelope - m_boxRing[m_boxPos];
        m_boxRing[m_boxPos] = m_envelope;
        m_boxPos = (m_boxPos + 1) % lookahead;
        const double limiterGain = std::min(1.0, m_boxSum / lookahead);

        // The frame of lookahead - 1 + kTruePeakDelay frames ago gets the
        // gain: its peak has gone through the whole window by now
        const std::size_t delayFrames = lookahead + kTruePeakDelay;
        m_delayRing[m_delayPos * 2] = static_cast<CSAMPLE>(left);
        m_delayRing[m_delayPos * 2 + 1] = static_cast<CSAMPLE>(right);
        const std::size_t oldest = (m_delayPos + 1) % delayFrames;
        m_delayPos = oldest;
        const auto ceiling = static_cast<CSAMPLE>(m_ceiling);
        m_levelBuffer[frame * 2] = std::clamp(
                static_cast<CSAMPLE>(m_delayRing[oldest * 2] * limiterGain),
                -ceiling,
                ceiling);
        m_levelBuffer[frame * 2 + 1] = std::clamp(
                static_cast<CSAMPLE>(m_delayRing[oldest * 2 + 1] * limiterGain),
                -ceiling,
                ceiling);
        if (limiterGain < 1.0) {
            m_maxReductionDb = std::max(m_maxReductionDb, -20.0 * std::log10(limiterGain));
        }
        ++m_limiterFrame;
    }
    return m_levelBuffer.data();
}

void EngineRecord::logRecordingLevel() const {
    if (!m_autoLevel || m_levelBlocks == 0) {
        return;
    }
    qInfo().noquote() << QStringLiteral(
            "Gravacao: ganho medio %1 dB, final %2 dB, limitador ate %3 dB")
                                 .arg(QString::number(m_gainSumDb / m_levelBlocks, 'f', 1),
                                         QString::number(m_gainDb, 'f', 1),
                                         QString::number(m_maxReductionDb, 'f', 1));
}

QString EngineRecord::getRecordedDurationStr() {
    return QStringLiteral("%1:%2")
            .arg(m_recordedDuration / 60, 2, 10, QChar('0'))  // minutes
            .arg(m_recordedDuration % 60, 2, 10, QChar('0')); // seconds
}

void EngineRecord::writeCueLine() {
    if (!m_pCurrentTrack) {
        return;
    }

    // CDDA is specified as having 75 frames a second
    unsigned long cueFrame = ((unsigned long)
                                ((m_frames / (m_sampleRate / 75)))
                                    % 75);

    m_cueFile.write(QStringLiteral("  TRACK %1 AUDIO\n")
                    .arg((double)m_cueTrack, 2, 'f', 0, '0')
                    .toUtf8());

    m_cueFile.write(QStringLiteral("    TITLE \"%1\"\n")
                    .arg(m_pCurrentTrack->getTitle())
                    .toUtf8());
    m_cueFile.write(QStringLiteral("    PERFORMER \"%1\"\n")
                    .arg(m_pCurrentTrack->getArtist())
                    .toUtf8());

    if (m_bCueUsesFileAnnotation) {
        m_cueFile.write(QStringLiteral("    FILE \"%1\"\n")
                        .arg(m_pCurrentTrack->getLocation())
                        .toUtf8());
    }

    // Woefully inaccurate (at the seconds level anyways).
    // We'd need a signal fired state tracker
    // for the track detection code.
    m_cueFile.write(QString("    INDEX 01 %1:%2\n")
                            .arg(getRecordedDurationStr())
                            .arg(static_cast<double>(cueFrame), 2, 'f', 0, '0')
                            .toUtf8());
}

// Encoder calls this method to write compressed audio
void EngineRecord::write(const unsigned char *header, const unsigned char *body,
                         int headerLen, int bodyLen) {
    if (!fileOpen()) {
        return;
    }
    // Relevant for OGG
    if (headerLen > 0) {
        m_dataStream.writeRawData((const char*) header, headerLen);
    }
    // Always write body
    m_dataStream.writeRawData((const char*) body, bodyLen);
    emit bytesRecorded((headerLen+bodyLen));

}
// Encoder calls this method to write compressed audio
int EngineRecord::tell() {
    if (!fileOpen()) {
        return -1;
    }
    return m_dataStream.device()->pos();
}
// Encoder calls this method to write compressed audio
void EngineRecord::seek(int pos) {
    if (!fileOpen()) {
        return;
    }
    m_dataStream.device()->seek(static_cast<qint64>(pos));
}
// These are not used for streaming, but the interface requires them
int EngineRecord::filelen() {
    if (!fileOpen()) {
        return 0;
    }
    return m_dataStream.device()->size();
}

bool EngineRecord::fileOpen() {
    return (m_file.handle() != -1);
}

bool EngineRecord::openFile() {
    // We can use a QFile to write compressed audio.
    if (m_pEncoder) {
        m_file.setFileName(m_fileName);
        if (!m_file.open(QIODevice::WriteOnly)) {
            qDebug() << "EngineRecord::openFile() failed for"
                     << m_fileName
                     << m_file.errorString();
            return false;
        }
        if (m_file.handle() != -1) {
            m_dataStream.setDevice(&m_file);
        }
    } else {
        return false;
    }

    // Return whether the file is really open.
    return fileOpen();
}

bool EngineRecord::openCueFile() {
    if (m_cueFileName.length() <= 0) {
        return false;
    }

    qDebug() << "Opening Cue File:" << m_cueFileName;
    m_cueFile.setFileName(m_cueFileName);

    // TODO(rryan): maybe we need to use the sandbox to get read/write rights on Mac OS ?!
    if (!m_cueFile.open(QIODevice::WriteOnly)) {
        qDebug() << "Could not write Cue File:"
                 << m_cueFileName
                 << m_cueFile.errorString();
        return false;
    }

    if (m_baAuthor.length() > 0) {
        m_cueFile.write(QString("PERFORMER \"%1\"\n")
                                .arg(QString(m_baAuthor).replace(QString("\""), QString("\\\"")))
                                .toUtf8());
    }

    if (m_baTitle.length() > 0) {
        m_cueFile.write(QString("TITLE \"%1\"\n")
                                .arg(QString(m_baTitle).replace(QString("\""), QString("\\\"")))
                                .toUtf8());
    }

    m_cueFile.write(
            QString("FILE \"%1\" %2\n")
                    .arg(QFileInfo(m_fileName)
                                    .fileName() //strip path
                                    .replace(QString("\""),
                                            QString("\\\"")), // escape doublequote
                            (m_encoding == ENCODING_MP3)
                                    ? ENCODING_MP3
                                    : (m_encoding == ENCODING_AIFF)
                                            ? ENCODING_AIFF
                                            : "WAVE" // MP3 and AIFF are recognized but other formats just use WAVE.
                            )
                    .toUtf8());
    return true;
}

void EngineRecord::closeFile() {
    if (m_file.handle() != -1) {
        // Close QFile and encoder, if open.
        if (m_pEncoder) {
            m_pEncoder->flush();
            m_pEncoder.reset();
        }
        m_file.close();
    }
}

void EngineRecord::closeCueFile() {
    if (m_cueFile.handle() != -1) {
        m_cueFile.close();
    }
}

bool EngineRecord::openTracklistFile() {
    closeTracklistFile();
    m_tracklistCount = 0;
    if (m_fileName.isEmpty()) {
        return false;
    }
    const QFileInfo recording(m_fileName);
    m_tracklistFile.setFileName(recording.dir().filePath(
            recording.completeBaseName() + QStringLiteral(" - lista de faixas.txt")));
    if (!m_tracklistFile.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        qWarning() << "Nao foi possivel criar a lista de faixas do set:"
                   << m_tracklistFile.fileName() << m_tracklistFile.errorString();
        return false;
    }
    const QDateTime now = QDateTime::currentDateTime();
    QString header = QStringLiteral("Set gravado em %1, %2\r\n")
                             .arg(now.toString(QStringLiteral("dd/MM/yyyy")),
                                     now.toString(QStringLiteral("HH:mm")));
    if (!m_baTitle.isEmpty() || !m_baAuthor.isEmpty()) {
        header += QStringLiteral("%1\r\n").arg(
                m_baAuthor.isEmpty() || m_baTitle.isEmpty()
                        ? QString(m_baAuthor + m_baTitle)
                        : QString(m_baAuthor + QStringLiteral(" - ") + m_baTitle));
    }
    header += QStringLiteral("Arquivo: %1\r\n\r\nTracklist:\r\n").arg(recording.fileName());
    m_tracklistFile.write(header.toUtf8());
    m_tracklistFile.flush();
    qInfo() << "Lista de faixas do set em" << m_tracklistFile.fileName();
    return true;
}

void EngineRecord::writeTracklistLine() {
    if (!m_pCurrentTrack || m_tracklistFile.handle() == -1) {
        return;
    }
    // Time in the set (h:mm:ss after the first hour) and the clock time
    // the track came in, then "Artist - Title"
    const quint64 seconds = m_recordedDuration;
    const QString setTime = seconds >= 3600
            ? QStringLiteral("%1:%2:%3")
                      .arg(seconds / 3600)
                      .arg((seconds / 60) % 60, 2, 10, QChar('0'))
                      .arg(seconds % 60, 2, 10, QChar('0'))
            : QStringLiteral("%1:%2")
                      .arg(seconds / 60, 2, 10, QChar('0'))
                      .arg(seconds % 60, 2, 10, QChar('0'));
    const QString artist = m_pCurrentTrack->getArtist().trimmed();
    QString title = m_pCurrentTrack->getTitle().trimmed();
    if (title.isEmpty()) {
        title = QFileInfo(m_pCurrentTrack->getLocation()).completeBaseName();
    }
    m_tracklistCount++;
    m_tracklistFile.write(QStringLiteral("%1. [%2] %3 (%4)\r\n")
                                  .arg(m_tracklistCount, 2, 10, QChar('0'))
                                  .arg(setTime,
                                          artist.isEmpty()
                                                  ? QString(title)
                                                  : QString(artist + QStringLiteral(" - ") + title),
                                          QTime::currentTime().toString(
                                                  QStringLiteral("HH:mm")))
                                  .toUtf8());
    m_tracklistFile.flush();
}

void EngineRecord::closeTracklistFile() {
    if (m_tracklistFile.handle() != -1) {
        m_tracklistFile.close();
    }
}

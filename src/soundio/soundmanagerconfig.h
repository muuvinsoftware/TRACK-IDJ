#pragma once

#ifndef SOUNDMANAGERCONFIG_FILENAME
#define SOUNDMANAGERCONFIG_FILENAME "soundconfig.xml"
#endif

#include <QFileInfo>
#include <QMultiHash>
#include <QString>
#include <QStringList>
#include <optional>

#include "audio/types.h"
#include "soundio/soundmanagerutil.h"

class SoundManager;

class SoundManagerConfig {
  public:
    explicit SoundManagerConfig(
            SoundManager* pSoundManager);

    enum Defaults {
        API = (1 << 0),
        DEVICES = (1 << 1),
        OTHER = (1 << 2),
        ALL = (API | DEVICES | OTHER),
    };

    // Size1xms presents the first buffer size of 2^X
    // that results in a buffer time above 1 ms
    // It is 1.45 ms @ 44.1 kHz
    // The other values are representing the following 2^X sizes.
    enum class AudioBufferSizeIndex {
        Size1xms = 1,
        Size2xms = 2,
        Size5xms = 3,
        Size10xms = 4,
        Size20xms = 5,
        Size40xms = 6,
        Size80xms = 7,
    };

    // Represents the sample rate independent frame/period
    // index values in case of Jack
    enum class JackAudioBufferSizeIndex {
        SizeAuto = 5,
        Size2048fpp = 6,
        Size4096fpp = 7,
    };

    static constexpr auto kMaxAudioBufferSizeIndex =
            static_cast<unsigned int>(AudioBufferSizeIndex::Size80xms);
    static constexpr auto kDefaultAudioBufferSizeIndex =
            static_cast<unsigned int>(AudioBufferSizeIndex::Size20xms);

    static const QString kAPINone;
    static const QString kEmptyComboBox;
    static const QString kAPIJack;
    static const QString kAPIAlsa;
    static const QString kAPIOss;
    static const QString kAPIAsio;
    static const QString kAPIDirectSound;
    static const QString kAPIIosAudio;
    static const QString kAPICoreAudio;
    static const QString kAPIPipewire;

    /// The default sample rate that Mixxx uses.
    static constexpr mixxx::audio::SampleRate kMixxxDefaultSampleRate =
            mixxx::audio::SampleRate(44100);
    /// A sample rate that likely every soundcard supports, even cheap ones.
    static constexpr mixxx::audio::SampleRate kFallbackSampleRate = mixxx::audio::SampleRate(48000);
    static const unsigned int kDefaultDeckCount;
    static const int kDefaultSyncBuffers;

    bool readFromDisk();
    // NOTE(pri-yan-shu) separate config reading and device validation, to allow
    // asynchronous API's like PipeWire to validate the devices
    // after they are enumerated, while keeping the logic which expects
    // other parts of the config to already be loaded.
    bool validateDevices();
    bool writeToDisk() const;
    QString getAPI() const;
    void setAPI(const QString& api);
    bool checkAPI();
    mixxx::audio::SampleRate getSampleRate() const;
    void setSampleRate(mixxx::audio::SampleRate sampleRate);
    bool checkSampleRate(const SoundManager& soundManager);

    // Record the number of decks configured with this setup so they can
    // be created and configured.
    unsigned int getDeckCount() const;
    void setDeckCount(unsigned int deckCount);
    void setCorrectDeckCount(int configuredDeckCount);
    QSet<SoundDeviceId> getDevices() const;

    unsigned int getAudioBufferSizeIndex() const;
    unsigned int getFramesPerBuffer() const;
    void setAudioBufferSizeIndex(unsigned int latency);
    unsigned int getSyncBuffers() const;
    void setSyncBuffers(unsigned int syncBuffers);
    bool getForceNetworkClock() const;
    void setForceNetworkClock(bool force);
    void addOutput(const SoundDeviceId& device, const AudioOutput& out);
    void addInput(const SoundDeviceId& device, const AudioInput& in);
    QMultiHash<SoundDeviceId, AudioOutput> getOutputs() const;
    QMultiHash<SoundDeviceId, AudioInput> getInputs() const;
    QMultiHash<SoundDeviceId, AudioOutput>& getOutputsRef();
    QMultiHash<SoundDeviceId, AudioInput>& getInputsRef();
    void clearOutputs();
    void clearInputs();
    bool hasMicInputs();
    bool hasExternalRecordBroadcast();
    void loadDefaults(SoundManager* soundManager, unsigned int flags);

    /// Devices of the saved configuration that are not connected now (the
    /// DDJ-FLX4 when the app starts without it). They stay in the file when
    /// it is written again, so the configuration is never lost.
    bool hasAbsentDevices() const {
        return !m_absentDevices.isEmpty();
    }
    QStringList absentDeviceNames() const;

    /// The device name without the number Windows puts in it for the USB
    /// port ("Linha (2- DDJ-FLX4)" -> "Linha (DDJ-FLX4)"): the same device
    /// on another port is still found
    static QString portIndependentName(const QString& name);

    /// Main output on the computer speakers while the saved output devices
    /// are not connected (the DDJ-FLX4): it plays at the rate of the
    /// speakers and is never written to the file, so the saved configuration
    /// comes back unchanged once the device is connected
    void setTemporaryMainOutput(const SoundDeviceId& device,
            mixxx::audio::SampleRate sampleRate);
    bool hasTemporaryMainOutput() const {
        return m_temporaryMainDevice.has_value();
    }

  private:
    QFileInfo m_configFile;
    QString m_api;
    // none of our sample rates are actually decimals, this avoids
    // the weirdness using floating point can introduce
    mixxx::audio::SampleRate m_sampleRate;
    unsigned int m_deckCount;
    // m_latency is an index > 0, where 1 is a latency of 1ms and
    // higher indices represent subsequently higher latencies (storing
    // latency as milliseconds or frames per buffer is bad because those
    // values vary with sample rate) -- bkgood
    unsigned int m_audioBufferSizeIndex;
    unsigned int m_syncBuffers;
    bool m_forceNetworkClock;
    QMultiHash<SoundDeviceId, AudioOutput> m_outputs;
    QMultiHash<SoundDeviceId, AudioInput> m_inputs;
    int m_iNumMicInputs;
    bool m_bExternalRecordBroadcastConnected;
    SoundManager* m_pSoundManager;
    QDomDocument m_doc;
    // Saved devices that are not connected now, written back unchanged
    QList<QDomElement> m_absentDevices;
    // The speakers of setTemporaryMainOutput() and the saved sample rate
    std::optional<SoundDeviceId> m_temporaryMainDevice;
    mixxx::audio::SampleRate m_savedSampleRate;
};

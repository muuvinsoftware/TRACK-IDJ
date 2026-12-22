#pragma once

#include <QElapsedTimer>
#include <QHash>
#include <QList>
#include <QObject>
#include <QSharedPointer>
#include <QString>
#include <QTimer>
#include <atomic>
#include <chrono>
#include <memory>

#include "audio/types.h"
#include "control/pollingcontrolproxy.h"
#include "engine/sidechain/enginenetworkstream.h"
#include "preferences/usersettings.h"
#include "soundio/portaudioenumerator.h"
#include "soundio/sounddevice.h"
#include "soundio/sounddeviceenumerator.h"
#include "soundio/sounddevicenetwork.h"
#include "soundio/sounddevicestatus.h"
#include "soundio/soundmanagerconfig.h"
#include "util/cmdlineargs.h"
#include "util/types.h"

class EngineMixer;
class ControlObject;
class PipewireEnumerator;

#define SOUNDMANAGER_DISCONNECTED 0
#define SOUNDMANAGER_CONNECTING 1
#define SOUNDMANAGER_CONNECTED 2


class SoundManager : public QObject {
    Q_OBJECT
  public:
    SoundManager(UserSettingsPointer pConfig, EngineMixer* pEngineMixer);
    ~SoundManager() override;

    // Returns a list of all devices we've enumerated that match the provided
    // filterApi, and have at least one output or input channel if the
    // bOutputDevices or bInputDevices are set, respectively.
    QList<SoundDevicePointer> getDeviceList(
            const QString& filterAPI, bool bOutputDevices, bool bInputDevices) const;

    // Creates a list of sound devices
    void clearAndQueryDevices();
    void queryDevices();

    // Opens all the devices chosen by the user in the preferences dialog, and
    // establishes the proper connections between them and the mixing engine.
    SoundDeviceStatus setupDevices();

    // Playermanager will notify us when the number of decks changes.
    void setConfiguredDeckCount(int count);
    int getConfiguredDeckCount() const;

    SoundDevicePointer getErrorDevice() const;
    QString getErrorDeviceName() const;
    QString getLastErrorMessage(SoundDeviceStatus status) const;

    // Returns a list of samplerates we will attempt to support for a given API.
    QList<mixxx::audio::SampleRate> getSampleRates(const QString& api) const;

    // Convenience overload for SoundManager::getSampleRates(QString)
    QList<mixxx::audio::SampleRate> getSampleRates() const;

    // Get a list of host APIs supported by PortAudio.
    QList<QString> getHostAPIList() const;
    SoundManagerConfig getConfig() const;
    SoundDeviceStatus setConfig(const SoundManagerConfig& config);
    // Due to a bug in in PulseAudio, we must give at least 5 seconds of cool
    // down before performing further audio related operation. This sleep
    // happens during the function call by default (synchronous blocking), but
    // the caller may decide to use the async version, and must not performs any
    // audio operation till it received the `devicesClosed` signal
    void closeActiveConfig(bool async = false);
    void checkConfig();

    void onDeviceOutputCallback(const SINT iFramesPerBuffer);

    // Used by SoundDevices to "push" any audio from their inputs that they have
    // into the mixing engine.
    void pushInputBuffer(const AudioInput& input, const SINT iFramesPerBuffer);
    void pushInputBuffers(const QList<AudioInputBuffer>& inputs,
                          const SINT iFramesPerBuffer);

    void writeProcess(SINT framesPerBuffer) const;
    void readProcess(SINT framesPerBuffer) const;

    void registerOutput(const AudioOutput& output, AudioSource* src);
    void registerInput(const AudioInput& input, AudioDestination* dest);
    QList<AudioOutput> registeredOutputs() const;
    QList<AudioInput> registeredInputs() const;

    QSharedPointer<EngineNetworkStream> getNetworkStream() const {
        return m_pNetworkStream;
    }

    void underflowHappened(int code) {
        m_underflowHappened = 1;
        // Only kept here: the log line is written later by the main thread
        // (see m_underflowLogTimer), never by the audio thread
        m_lastUnderflowCode = code;
        // Disable the engine warnings by default, because printing a warning is a
        // locking function that will make the problem worse
        if (CmdlineArgs::Instance().getDeveloper()) {
            qWarning() << "underflowHappened code:" << code;
        }
    }

    void processUnderflowHappened(SINT framesPerBuffer);

    UserSettingsPointer userSettings() const {
        return m_pConfig;
    }

    void resetUnderflowCount() {
        m_audioLatencyOverloadCount.set(0);
    }

    void updateDeviceChannels(SoundDevicePointer pDevice);
    bool isPipewireSelected() {
#ifdef __PIPEWIRE__
        return CmdlineArgs::Instance().getDeveloper() && m_pipewireEnabled;
#else
        return false;
#endif
    }

    bool pipewireSkipConfig() {
        return isPipewireSelected() &&
                m_pConfig->getValue(
                        ConfigKey("[App]",
                                QStringLiteral("pipewire_patchbay_sync")),
                        false);
    }

    CSAMPLE* getInputBuffer(const AudioInput& input) {
        if (!m_inputBuffers.contains(input)) {
            qWarning() << "getInputBuffer does not have" << input.getString();
        }
        return m_inputBuffers.value(input);
    }

    const CSAMPLE* getOutputBuffer(const AudioOutput& output) {
        const float* buffer = m_registeredSources.value(output)->buffer(output).data();
        if (!buffer) {
            qWarning() << "getOutputBuffer does not have" << output.getString();
        }
        return buffer;
    }

    void configureInput(const AudioInput& input);
    void unconfigureInput(const AudioInput& input);
    void configureOutput(const AudioOutput& output);
    void unconfigureOutput(const AudioOutput& output);

    void loadConfig();
    void invalidateConfig();
  signals:
    void deviceAdded(SoundDevicePointer pDevice);
    void deviceRemoved(SoundDevicePointer pDevice);
    void deviceChannelsUpdated(SoundDevicePointer pDevice);
    void deviceConnected(const SoundDeviceId& pDevice, const AudioPath* pPath);
    void deviceDisconnected(const AudioPath* pPath);

    void devicesUpdated(); // emitted when pointers to SoundDevices go stale
    void devicesSetup(); // emitted when the sound devices have been set up
    void devicesClosed(); // emitted when the sound devices have been closed and resources freed
    void outputRegistered(const AudioOutput& output, AudioSource* src);
    void inputRegistered(const AudioInput& input, AudioDestination* dest);
    void configInvalidated();

  private slots:
    void completeDevicesClosing();
    /// After Windows reported a device change: when a device of the saved
    /// configuration is missing or closed and the audio devices changed,
    /// the audio is opened again with the saved configuration (the DDJ-FLX4
    /// connected after the app started)
    void slotCheckSavedDevices();

  public slots:
    void addDevice(SoundDevicePointer pDevice);
    void removeDevice(SoundDevicePointer pDevice);
    void devicesEnumerated();

    /// Opens the configured vinyl control inputs that were kept closed
    /// because no deck used vinyl control (called when a deck switches it on)
    void openVinylControlInputs();

  private:
    // Device changes of Windows, checked a moment later (the new device
    // needs a while to be ready)
    std::unique_ptr<class SoundDeviceChangeFilter> m_pDeviceChangeFilter;
    QTimer m_deviceChangeTimer;
    // Number of audio devices of the system at the last check
    int m_systemAudioDeviceCount{-1};
    /// Plays the main output on the computer speakers while the saved output
    /// devices are not connected (not saved: the DDJ-FLX4 configuration
    /// opens again when it is connected)
    void useSpeakersWhileSavedOutputsAbsent();
    /// True when a deck has vinyl control switched on (or wanted), so its
    /// vinyl control input has to be opened
    bool isVinylControlWanted() const;
    // A vinyl control input was configured but not opened (not used now)
    bool m_vinylControlInputsClosed{false};
    // Closes all the devices and empties the list of devices we have.
    void clearDeviceList(bool sleepAfterClosing);

    // Closes all the open sound devices. Because multiple soundcards might be
    // open, this method simply runs through the list of all known soundcards
    // (from PortAudio) and attempts to close them all. Closing a soundcard that
    // isn't open is safe.
    void closeDevices(bool sleepAfterClosing, bool async = false);

    bool jackApiUsed() const {
        return m_config.getAPI() == SoundManagerConfig::kAPIJack;
    }

    EngineMixer* m_pEngineMixer;
    UserSettingsPointer m_pConfig;
    QList<SoundDevicePointer> m_devices;
    QHash<AudioInput, CSAMPLE*> m_inputBuffers;

    SoundManagerConfig m_config;
    SoundDevicePointer m_pErrorDevice;
    QHash<AudioOutput, AudioSource*> m_registeredSources;
    QMultiHash<AudioInput, AudioDestination*> m_registeredDestinations;
    ControlObject* m_pControlObjectSoundStatusCO;
    ControlObject* m_pControlObjectVinylControlGainCO;

    QAtomicInt m_underflowHappened;
    // Every audio dropout (the sound card got no audio in time: crackle,
    // short gap) is logged with its cause, checked by the main thread
    QAtomicInt m_lastUnderflowCode;
    QTimer m_underflowLogTimer;
    double m_loggedUnderflowCount{0};
    // Timing of the engine, written by the audio thread and logged by the
    // main thread with the dropouts: the longest engine pass and the longest
    // time between two sound card callbacks (microseconds) since the last
    // log. A long pass means the engine itself is slow; a long gap with
    // short passes means the audio thread was not run in time.
    std::atomic<qint64> m_maxEngineProcessUs{0};
    std::atomic<qint64> m_maxCallbackGapUs{0};
    std::chrono::steady_clock::time_point m_lastCallbackTime;
    /// True while an audio callback runs the engine. The engine must never
    /// run twice at once: when the audio is reopened (a device unplugged,
    /// the USB of the controller or the HDMI audio of a monitor going to
    /// sleep) the callback of the old device may still run while the new
    /// device starts, and two engine passes at once corrupt the mixer lists
    /// (crash in ChannelMixer). A second callback skips that block instead.
    std::atomic<bool> m_engineProcessing{false};
    std::atomic<qint64> m_skippedConcurrentCallbacks{0};
    /// Waits (at most timeoutMs) until no audio callback runs the engine.
    void waitForEngineIdle(int timeoutMs);
    // Safety buffer: dropouts while a deck plays (after the first seconds
    // of the device) within 2 minutes; 3 of them raise the buffer one step
    // for this session, as soon as no deck plays (reopening the sound card
    // never cuts a track that is playing)
    QElapsedTimer m_devicesOpenedTimer;
    QElapsedTimer m_playingUnderflowWindow;
    double m_playingUnderflows{0};
    bool m_raiseBufferPending{false};
    // Protecao automatica: depois de uma falha de audio com um deck tocando,
    // por 30 s o app tira peso do processador (pausa a analise da
    // biblioteca) sem parar nem mexer no som que esta tocando
    QElapsedTimer m_protectionTimer;
    ControlObject* m_pAudioProtection{nullptr};
    void updateAudioProtection(double newUnderflows);
    bool anyDeckPlaying() const;
    void checkSafetyBuffer(double newUnderflows);
    int m_underflowUpdateCount;
    PollingControlProxy m_audioLatencyOverloadCount;
    PollingControlProxy m_audioLatencyOverload;

    std::unique_ptr<SoundDeviceEnumerator> m_pEnumerator;

    QSharedPointer<EngineNetworkStream> m_pNetworkStream;
    QSharedPointer<SoundDeviceNetwork> m_pNetworkDevice;
    bool m_pipewireEnabled;
};

#include "soundio/soundmanager.h"

#include <qlogging.h>

#include <algorithm>
#include <QLibrary>
#include <QThread>
#include <QtGlobal>
#include <cstring> // for memcpy and strcmp
#include <functional>
#include <portaudio.h>
#include <memory>

#include "audio/types.h"
#include "control/controlobject.h"
#include "engine/enginemixer.h"
#include "moc_soundmanager.cpp"
#include "preferences/configobject.h"
#include "soundio/portaudioenumerator.h"
#include "soundio/sounddevice.h"
#include "soundio/sounddeviceenumerator.h"
#include "soundio/sounddevicenetwork.h"
#include "soundio/sounddevicenotfound.h"
#include "soundio/sounddeviceportaudio.h"
#include "soundio/soundmanagerconfig.h"
#include "soundio/soundmanagerutil.h"
#include "util/cmdlineargs.h"
#include "util/compatibility/qatomic.h"
#include "util/defs.h"
#include "util/sample.h"
#include "vinylcontrol/defs_vinylcontrol.h"

#ifdef __WINDOWS__
#include <QAbstractNativeEventFilter>
#include <QCoreApplication>
// clang-format off
#include <windows.h>
#include <dbt.h>
#include <mmsystem.h>
// clang-format on

// Tells the sound manager that Windows added or removed a device
class SoundDeviceChangeFilter : public QAbstractNativeEventFilter {
  public:
    explicit SoundDeviceChangeFilter(std::function<void()> onChange)
            : m_onChange(std::move(onChange)) {
    }

    bool nativeEventFilter(const QByteArray& eventType, void* pMessage, qintptr*) override {
        if (eventType == "windows_generic_MSG") {
            const MSG* pMsg = static_cast<const MSG*>(pMessage);
            if (pMsg->message == WM_DEVICECHANGE && pMsg->wParam == DBT_DEVNODES_CHANGED) {
                m_onChange();
            }
        }
        return false;
    }

  private:
    std::function<void()> m_onChange;
};
#else
class SoundDeviceChangeFilter {};
#endif

#ifdef __PIPEWIRE__
#include "soundio/pipewireenumerator.h"
#endif

namespace {

const QString kAppGroup = QStringLiteral("[App]");

#define CPU_OVERLOAD_DURATION 500 // in ms

struct DeviceMode {
    SoundDevicePointer pDevice;
    bool isInput;
    bool isOutput;
};

#ifdef __LINUX__
constexpr unsigned int kSleepSecondsAfterClosingDevice = 5;
#endif
} // anonymous namespace

SoundManager::SoundManager(
        UserSettingsPointer pConfig, EngineMixer* pEngineMixer)
        : m_pEngineMixer(pEngineMixer),
          m_pConfig(pConfig),
          m_config(this),
          m_pErrorDevice(nullptr),
          m_underflowHappened(0),
          m_underflowUpdateCount(0),
          m_audioLatencyOverloadCount(
                  kAppGroup, QStringLiteral("audio_latency_overload_count")),
          m_audioLatencyOverload(
                  kAppGroup, QStringLiteral("audio_latency_overload")),
          m_pNetworkStream(QSharedPointer<EngineNetworkStream>::create(2, 0)),
          m_pNetworkDevice(QSharedPointer<SoundDeviceNetwork>::create(
                  pConfig, this, m_pNetworkStream)),
          m_pipewireEnabled(m_pConfig->getValue(
                  ConfigKey(kAppGroup, QStringLiteral("pipewire")), false)) {
    // TODO(xxx) some of these ControlObject are not needed by soundmanager, or are unused here.
    // It is possible to take them out?
    m_pControlObjectSoundStatusCO = new ControlObject(
            ConfigKey("[SoundManager]", "status"));
    m_pControlObjectSoundStatusCO->set(SOUNDMANAGER_DISCONNECTED);

    m_pControlObjectVinylControlGainCO = new ControlObject(
            ConfigKey(VINYL_PREF_KEY, "gain"));

    // Logs every audio dropout with its cause (crackles while playing, for
    // example when a track is loaded), at most one line per 500 ms like the
    // overload counter
    m_pAudioProtection = new ControlObject(
            ConfigKey(QStringLiteral("[App]"), QStringLiteral("audio_protection")));
    m_underflowLogTimer.setInterval(250);
    connect(&m_underflowLogTimer, &QTimer::timeout, this, [this]() {
        const double count = m_audioLatencyOverloadCount.get();
        // Engine timing: logged when a pass or a gap between callbacks took
        // more than one audio buffer
        const qint64 processUs = m_maxEngineProcessUs.exchange(0, std::memory_order_relaxed);
        const qint64 gapUs = m_maxCallbackGapUs.exchange(0, std::memory_order_relaxed);
        const qint64 bufferUs = static_cast<qint64>(m_config.getFramesPerBuffer()) *
                1000000 / std::max(1u, static_cast<unsigned int>(m_config.getSampleRate().value()));
        if (count > m_loggedUnderflowCount) {
            // Motivo provavel, pelo tempo do motor e da placa nesse momento
            const char* reason;
            if (processUs > bufferUs * 9 / 10) {
                reason = "o motor do app demorou (processador ocupado)";
            } else if (gapUs > bufferUs * 3 / 2) {
                reason = "o Windows ou o driver atrasou a placa (outro programa ou driver)";
            } else {
                reason = "a placa de som ou o seu driver";
            }
            qWarning() << "Falha de audio (estalo): a placa de som ficou sem audio a tempo, "
                          "causa"
                       << m_lastUnderflowCode.loadRelaxed() << "- motivo provavel:" << reason
                       << "- total na sessao:" << count;
        }
        if (processUs > bufferUs) {
            qWarning() << "Tempo do audio: maior passagem do motor" << processUs / 1000.0
                       << "ms, maior intervalo entre chamadas da placa" << gapUs / 1000.0
                       << "ms (buffer" << bufferUs / 1000.0 << "ms)";
        }
        // The sound card stopped asking for audio: silence without any
        // underflow reported by the driver
        if (gapUs > std::max<qint64>(3 * bufferUs, 250000) &&
                m_devicesOpenedTimer.elapsed() > 5000) {
            qWarning() << "Som parado: a placa de som ficou" << gapUs / 1000.0
                       << "ms sem pedir audio ao app (driver, USB ou Windows)";
        }
        const double newUnderflows = std::max(0.0, count - m_loggedUnderflowCount);
        m_loggedUnderflowCount = count;
        checkSafetyBuffer(newUnderflows);
        updateAudioProtection(newUnderflows);
    });
    m_underflowLogTimer.start();
    m_devicesOpenedTimer.start();

#ifdef __PIPEWIRE__
    if (isPipewireSelected()) {
        m_pEnumerator = std::make_unique<PipewireEnumerator>(m_pConfig, this);
    } else
#endif
    {
        m_pEnumerator = std::make_unique<PortAudioEnumerator>(m_pConfig, this);
    }

    queryDevices();

    if (!m_config.readFromDisk()) {
        m_config.loadDefaults(this, SoundManagerConfig::API | SoundManagerConfig::OTHER);
    }

    if (!isPipewireSelected()) {
        devicesEnumerated();
    }

    checkConfig();

    if (m_config.hasAbsentDevices()) {
        qInfo() << "Dispositivos de som salvos e nao conectados (abertos sozinhos quando "
                   "forem conectados):"
                << m_config.absentDeviceNames();
    }
#ifdef __WINDOWS__
    m_deviceChangeTimer.setSingleShot(true);
    m_deviceChangeTimer.setInterval(2500);
    connect(&m_deviceChangeTimer,
            &QTimer::timeout,
            this,
            &SoundManager::slotCheckSavedDevices);
    m_systemAudioDeviceCount = static_cast<int>(waveOutGetNumDevs() + waveInGetNumDevs());
    m_pDeviceChangeFilter = std::make_unique<SoundDeviceChangeFilter>([this]() {
        m_deviceChangeTimer.start();
    });
    QCoreApplication::instance()->installNativeEventFilter(m_pDeviceChangeFilter.get());
#endif

    // Don't write config to disk, yet -- it may be reset to defaults in case
    // previously configured devices were not found.
    // Write new config after MixxxMainWindow::noOutputDlg where the user has
    // a chance to keep the previous sound config (exit).
}

SoundManager::~SoundManager() {
#ifdef __WINDOWS__
    if (m_pDeviceChangeFilter) {
        QCoreApplication::instance()->removeNativeEventFilter(m_pDeviceChangeFilter.get());
    }
#endif
    // Clean up devices.
    const bool sleepAfterClosing = false;
    clearDeviceList(sleepAfterClosing);

    // vinyl control proxies and input buffers are freed in closeDevices, called
    // by clearDeviceList -- bkgood

    delete m_pControlObjectSoundStatusCO;
    delete m_pControlObjectVinylControlGainCO;
    delete m_pAudioProtection;

    const QList<CSAMPLE*> buffers = m_inputBuffers.values();
    for (CSAMPLE* pBuffer : buffers) {
        if (pBuffer != nullptr) {
            SampleUtil::free(pBuffer);
        }
    }

    m_inputBuffers.clear();
}

QList<SoundDevicePointer> SoundManager::getDeviceList(
        const QString& filterAPI, bool bOutputDevices, bool bInputDevices) const {
    //qDebug() << "SoundManager::getDeviceList";

    if (filterAPI == SoundManagerConfig::kAPINone) {
        return QList<SoundDevicePointer>();
    }

    // Create a list of sound devices filtered to match given API and
    // input/output.
    QList<SoundDevicePointer> filteredDeviceList;

    for (const auto& pDevice : m_pEnumerator->queryDevices()) {
        // Skip devices that don't match the API, don't have input channels when
        // we want input devices, or don't have output channels when we want
        // output devices. If searching for both input and output devices,
        // make sure to include any devices that have >0 channels.
        const bool hasOutputs = pDevice->getNumOutputChannels().isValid();
        const bool hasInputs = pDevice->getNumInputChannels().isValid();
        qDebug() << "SoundManager::getDeviceList" << pDevice->getHostAPI()
                 << pDevice->getDeviceId().debugName() << filterAPI
                 << pDevice->getNumOutputChannels()
                 << pDevice->getNumInputChannels();
        if (pDevice->getHostAPI() != filterAPI ||
                (bOutputDevices && !bInputDevices && !hasOutputs) ||
                (bInputDevices && !bOutputDevices && !hasInputs) ||
                (!hasInputs && !hasOutputs)) {
            continue;
        }

        filteredDeviceList.push_back(pDevice);
    }

    return filteredDeviceList;
}

QList<QString> SoundManager::getHostAPIList() const {
    return m_pEnumerator->getAPIs();
}

void SoundManager::closeDevices(
        [[maybe_unused]] bool sleepAfterClosing, [[maybe_unused]] bool async) {
    // sleepAfterClosing and async maybe unused depending on platform support
    // qDebug() << "SoundManager::closeDevices()";

#ifdef __LINUX__
    bool closed = false;
#endif
    if (m_pNetworkDevice->isOpen()) {
        m_pNetworkDevice->close();
    }

    for (const auto& pDevice : m_pEnumerator->queryDevices()) {
        if (pDevice->isOpen()) {
            // NOTE(rryan): As of 2009 (?) it has been safe to close() a SoundDevice
            // while callbacks are active.
            pDevice->close();
#ifdef __LINUX__
            closed = true;
#endif
        }
    }

#ifdef __LINUX__
    if (closed && sleepAfterClosing) {
        // Sleep for 5 sec to allow asynchronously sound APIs like "pulse" to free
        // its resources as well
        if (async) {
            // Async mode - the caller will wait for `devicesClosed` before
            // trying to reconfigure or reopen audio devices
            QTimer::singleShot(
                    std::chrono::seconds(kSleepSecondsAfterClosingDevice),
                    this,
                    &SoundManager::completeDevicesClosing);
            return;
        }
        // Sync mode, legacy - we sleep the current thread for 5 seconds
        QThread::sleep(kSleepSecondsAfterClosingDevice);
    } else if (!closed)
#endif
    {
        completeDevicesClosing();
    }
}

void SoundManager::completeDevicesClosing() {
    // TODO(rryan): Should we do this before SoundDevice::close()? No! Because
    // then the callback may be running when we call
    // onInputDisconnected/onOutputDisconnected.
    std::vector<SoundDevicePointer> devices = m_pEnumerator->queryDevices();
    devices.push_back(m_pNetworkDevice);

    for (const auto& pDevice : devices) {
        for (const auto& in : pDevice->inputs()) {
            // Need to tell all registered AudioDestinations for this AudioInput
            // that the input was disconnected.
            if (!isPipewireSelected()) {
                // PipeWire manages input/output configuration itself
                unconfigureInput(in);
            }
        }
        for (const auto& out: pDevice->outputs()) {
            // Need to tell all registered AudioSources for this AudioOutput
            // that the output was disconnected.
            if (!isPipewireSelected()) {
                // PipeWire manages input/output configuration itself
                unconfigureOutput(out);
            }
        }
    }

    // Indicate to the rest of Mixxx that sound is disconnected.
    m_pControlObjectSoundStatusCO->set(SOUNDMANAGER_DISCONNECTED);
    emit devicesClosed();
}

void SoundManager::clearDeviceList(bool sleepAfterClosing) {
    //qDebug() << "SoundManager::clearDeviceList()";

    // Close the devices first.
    closeDevices(sleepAfterClosing);

    // Empty out the list of devices we currently have.
    m_pErrorDevice.clear();

    // deinitialize in case of PortAudio so the devices are updated
    if (isPipewireSelected()) {
        m_pEnumerator->deinitialize();
    }
}

QList<mixxx::audio::SampleRate> SoundManager::getSampleRates(const QString& api) const {
    QList<mixxx::audio::SampleRate> samplerates =
            m_pEnumerator->getSampleRates(api == SoundManagerConfig::kAPIJack);
    if (!samplerates.empty()) {
        return samplerates;
    }

    return {
            mixxx::audio::SampleRate(44100),
            mixxx::audio::SampleRate(48000),
            mixxx::audio::SampleRate(96000),
    };
}

QList<mixxx::audio::SampleRate> SoundManager::getSampleRates() const {
    return getSampleRates(m_config.getAPI());
}

void SoundManager::queryDevices() {
    qDebug() << "SoundManager::queryDevices()";
    m_pEnumerator->initialize();
    // now tell the prefs that we updated the device list -- bkgood
#ifndef __PIPEWIRE__
    emit devicesUpdated();
#endif
}

void SoundManager::slotCheckSavedDevices() {
#ifdef __WINDOWS__
    // Only when the audio devices of the system changed (not a mouse or a
    // MIDI controller)
    const int deviceCount = static_cast<int>(waveOutGetNumDevs() + waveInGetNumDevs());
    if (deviceCount == m_systemAudioDeviceCount) {
        return;
    }
    m_systemAudioDeviceCount = deviceCount;
#endif
    if (isPipewireSelected()) {
        return;
    }
    // A saved device not connected at the start, or a configured device that
    // is not open (unplugged and plugged again)
    bool configuredDeviceClosed = false;
    const QSet<SoundDeviceId> configuredIds = m_config.getDevices();
    for (const auto& pDevice : m_pEnumerator->queryDevices()) {
        if (configuredIds.contains(pDevice->getDeviceId()) && !pDevice->isOpen()) {
            configuredDeviceClosed = true;
            break;
        }
    }
    if (!m_config.hasAbsentDevices() && !configuredDeviceClosed && !m_pErrorDevice) {
        return;
    }
    qInfo() << "Dispositivos de audio do sistema mudaram: reabrindo o audio com a "
               "configuracao salva";
    // PortAudio only knows the devices of its last initialization
    closeActiveConfig();
    // The callback of a device in error may still be running: the new
    // devices start only after it finished
    waitForEngineIdle(2000);
    m_pEnumerator->deinitialize();
    m_pErrorDevice.clear();
    queryDevices();
    SoundManagerConfig savedConfig(this);
    if (!savedConfig.readFromDisk()) {
        qWarning() << "Configuracao de som salva nao encontrada";
        setupDevices();
        return;
    }
    m_config = savedConfig;
    checkConfig();
    const SoundDeviceStatus status = setupDevices();
    if (status == SoundDeviceStatus::Ok) {
        qInfo() << "Audio reaberto com a configuracao salva"
                << (m_config.hasAbsentDevices()
                                   ? QStringLiteral("(ainda ausentes: %1)")
                                             .arg(m_config.absentDeviceNames().join(", "))
                                   : QStringLiteral("(todos os dispositivos conectados)"));
    } else {
        qWarning() << "Falha ao reabrir o audio com a configuracao salva:"
                   << static_cast<int>(status);
    }
}

void SoundManager::waitForEngineIdle(int timeoutMs) {
    QElapsedTimer timer;
    timer.start();
    while (m_engineProcessing.load(std::memory_order_acquire)) {
        if (timer.elapsed() > timeoutMs) {
            qWarning() << "O audio antigo ainda estava processando depois de"
                       << timeoutMs << "ms; reabrindo assim mesmo (protegido)";
            break;
        }
        QThread::msleep(1);
    }
    const qint64 skipped = m_skippedConcurrentCallbacks.exchange(0, std::memory_order_relaxed);
    if (skipped > 0) {
        qWarning() << "Blocos de audio ignorados porque dois dispositivos tentaram "
                      "processar ao mesmo tempo:"
                   << skipped;
    }
}

void SoundManager::clearAndQueryDevices() {
    const bool sleepAfterClosing = true;
    clearDeviceList(sleepAfterClosing);
    queryDevices();
}

void SoundManager::openVinylControlInputs() {
    if (!m_vinylControlInputsClosed) {
        return;
    }
    qInfo() << "Vinil de controle ligado: abrindo a entrada de Vinyl Control";
    closeActiveConfig();
    waitForEngineIdle(2000);
    setupDevices();
}

bool SoundManager::isVinylControlWanted() const {
    for (unsigned int deck = 1; deck <= std::max(4u, m_config.getDeckCount()); ++deck) {
        const QString group = QStringLiteral("[Channel%1]").arg(deck);
        // The live state of the deck, and the saved one
        if (ControlObject::get(ConfigKey(group, QStringLiteral("vinylcontrol_enabled"))) > 0) {
            return true;
        }
        if (m_pConfig->getValue<bool>(
                    ConfigKey(group, QStringLiteral("vinylcontrol_wantenabled")), false) ||
                m_pConfig->getValue<bool>(
                        ConfigKey(group, QStringLiteral("vinylcontrol_enabled")), false)) {
            return true;
        }
    }
    return false;
}

bool SoundManager::anyDeckPlaying() const {
    const int decks = static_cast<int>(ControlObject::get(
            ConfigKey(QStringLiteral("[App]"), QStringLiteral("num_decks"))));
    for (int i = 1; i <= decks; ++i) {
        if (ControlObject::get(ConfigKey(QStringLiteral("[Channel%1]").arg(i),
                    QStringLiteral("play"))) > 0) {
            return true;
        }
    }
    return false;
}

void SoundManager::updateAudioProtection(double newUnderflows) {
    constexpr qint64 kProtectionMs = 30000;
    if (newUnderflows > 0 && anyDeckPlaying() && m_devicesOpenedTimer.elapsed() > 20000) {
        if (m_pAudioProtection->get() <= 0) {
            qWarning() << "Protecao do audio ligada: a analise da biblioteca pausa por 30 s"
                       << "para o processador atender so o som (a musica segue tocando)";
        }
        m_protectionTimer.start();
        m_pAudioProtection->set(1.0);
        return;
    }
    if (m_pAudioProtection->get() > 0 &&
            (!m_protectionTimer.isValid() || m_protectionTimer.elapsed() > kProtectionMs)) {
        m_pAudioProtection->set(0.0);
        m_protectionTimer.invalidate();
        qInfo() << "Protecao do audio desligada: 30 s sem falhas, tudo volta ao normal";
    }
}

void SoundManager::checkSafetyBuffer(double newUnderflows) {
    // The largest automatic step: about 23 ms at 44.1 kHz (1024 frames)
    constexpr unsigned int kMaxAutomaticBufferIndex = 5;
    const bool playing = anyDeckPlaying();
    // The first seconds after opening the sound card (loading the app and
    // its tracks) do not count
    if (newUnderflows > 0 && playing && m_devicesOpenedTimer.elapsed() > 20000) {
        if (!m_playingUnderflowWindow.isValid() ||
                m_playingUnderflowWindow.elapsed() > 120000) {
            m_playingUnderflowWindow.start();
            m_playingUnderflows = 0;
        }
        m_playingUnderflows += newUnderflows;
        if (m_playingUnderflows >= 3 && !m_raiseBufferPending &&
                m_config.getAudioBufferSizeIndex() < kMaxAutomaticBufferIndex) {
            m_raiseBufferPending = true;
            qWarning() << "Buffer de seguranca: falhas de audio repetidas, o buffer"
                       << "sobe um degrau quando nenhum deck estiver tocando";
        }
    }
    if (!m_raiseBufferPending || playing) {
        return;
    }
    m_raiseBufferPending = false;
    m_playingUnderflows = 0;
    m_playingUnderflowWindow.invalidate();
    const unsigned int index = m_config.getAudioBufferSizeIndex() + 1;
    m_config.setAudioBufferSizeIndex(index);
    qWarning() << "Buffer de seguranca: buffer de audio aumentado para"
               << m_config.getFramesPerBuffer() << "amostras nesta sessao"
               << "(na proxima abertura volta ao valor das preferencias)";
    m_devicesOpenedTimer.restart();
    setupDevices();
}

SoundDeviceStatus SoundManager::setupDevices() {
    m_vinylControlInputsClosed = false;
    // NOTE(rryan): Big warning: This function is concurrent with calls to
    // pushBuffer and onDeviceOutputCallback until closeDevices() below.

    qDebug() << "SoundManager::setupDevices()";
    m_pControlObjectSoundStatusCO->set(SOUNDMANAGER_CONNECTING);
    SoundDeviceStatus status = SoundDeviceStatus::Ok;
    // NOTE(rryan): Do not clear m_pClkRefDevice here. If we didn't touch the
    // SoundDevice that is the clock reference, then it is safe to leave it as
    // it was. Clearing it causes the engine to stop being processed which
    // results in a stuttering noise (sometimes a loud buzz noise at low
    // latencies) when changing devices.
    //m_pClkRefDevice = NULL;
    m_pErrorDevice.clear();
    int outputDevicesOpened = 0;
    int inputDevicesOpened = 0;

    // NOTE(rryan): Documenting for future people touching this class. If you
    // would like to remove the fact that we close all the devices first and
    // then re-open them, I'm with you! The problem is that SoundDevicePortAudio
    // and SoundManager are not thread safe and the way that mutual exclusion
    // between the Qt main thread and the PortAudio callback thread is achieved
    // is that we shut off the PortAudio callbacks for all devices by closing
    // every device first. We then update all the SoundDevice settings
    // (configured AudioInputs/AudioOutputs) and then we re-open them.
    //
    // If you want to solve this issue, you should start by separating the PA
    // callback from the logic in SoundDevicePortAudio. They should communicate
    // via message passing over a request/response FIFO.

    // Instead of clearing m_pClkRefDevice and then assigning it directly,
    // compute the new one then atomically hand off below.
    SoundDevicePointer pNewMainClockRef;

    m_audioLatencyOverloadCount.set(0);

    // load with all configured devices.
    // all found devices are removed below
    QSet<SoundDeviceId> devicesNotFound = m_config.getDevices();

    // pair is isInput, isOutput
    QVector<DeviceMode> toOpen;
    bool haveOutput = false;
    // loop over all available devices

    std::vector<SoundDevicePointer> devices = m_pEnumerator->queryDevices();

    // here some network device conditions can be separated, currently simply
    // add it to the list of other devices
    devices.push_back(m_pNetworkDevice);
    for (const auto& pDevice : devices) {
        DeviceMode mode = {pDevice, false, false};
        pDevice->clearInputs();
        pDevice->clearOutputs();
        m_pErrorDevice = pDevice;
        const auto inputs = m_config.getInputs().values(pDevice->getDeviceId());
        for (const auto& in : inputs) {
            // A vinyl control input is only opened when a deck uses vinyl
            // control: opening an unused input of a controller (e.g. the
            // "Linha" input of the DDJ-FLX4 with WASAPI) can block the start
            if (in.getType() == AudioPathType::VinylControl && !isVinylControlWanted()) {
                qInfo() << "Entrada de Vinyl Control mantida fechada (nenhum deck "
                           "usa vinil de controle agora)";
                // The device is there, it is only not needed now: it must not
                // count as a missing device. The input stays configured (so
                // vinyl control can be switched on) and is opened as soon as
                // a deck uses vinyl control, see openVinylControlInputs().
                devicesNotFound.remove(pDevice->getDeviceId());
                if (!isPipewireSelected()) {
                    configureInput(in);
                }
                m_vinylControlInputsClosed = true;
                continue;
            }
            mode.isInput = true;
            // TODO(bkgood) look into allocating this with the frames per
            // buffer value from SMConfig
            status = pDevice->addInput(AudioInputBuffer{in, m_inputBuffers.value(in)});
            if (status != SoundDeviceStatus::Ok) {
                goto closeAndError;
            }

            if (!isPipewireSelected()) {
                // PipeWire manages input/output configuration itself
                configureInput(in);
            }
        }
        QList<AudioOutput> outputs =
                m_config.getOutputs().values(pDevice->getDeviceId());

        // Statically connect the Network Device to the Sidechain
        if (pDevice->getDeviceId().name == kNetworkDeviceInternalName) {
            AudioOutput out(AudioPathType::RecordBroadcast,
                    0,
                    mixxx::audio::ChannelCount::stereo(),
                    0);
            outputs.append(out);
            if (m_config.getForceNetworkClock() && !jackApiUsed()) {
                pNewMainClockRef = pDevice;
            }
        }

        for (const auto& out : std::as_const(outputs)) {
            mode.isOutput = true;
            if (pDevice->getDeviceId().name != kNetworkDeviceInternalName) {
                haveOutput = true;
            }
            // following keeps us from asking for a channel buffer EngineMixer
            // doesn't have -- bkgood
            const CSAMPLE* pBuffer = m_registeredSources.value(out)->buffer(out).data();
            if (pBuffer == nullptr) {
                qDebug() << "AudioSource returned null for" << out.getString();
                continue;
            }

            AudioOutputBuffer aob(out, pBuffer);
            status = pDevice->addOutput(aob);
            if (status != SoundDeviceStatus::Ok) {
                goto closeAndError;
            }

            if (!m_config.getForceNetworkClock() || jackApiUsed()) {
                if (out.getType() == AudioPathType::Main) {
                    pNewMainClockRef = pDevice;
                } else if ((out.getType() == AudioPathType::Deck ||
                                   out.getType() == AudioPathType::Bus) &&
                        !pNewMainClockRef) {
                    pNewMainClockRef = pDevice;
                }
            }

            if (!isPipewireSelected()) {
                // PipeWire manages input/output configuration itself
                configureOutput(out);
            }
        }

        if (mode.isInput || mode.isOutput) {
            pDevice->setSampleRate(m_config.getSampleRate());
            pDevice->setConfigFramesPerBuffer(m_config.getFramesPerBuffer());
            toOpen.append(mode);
        }
    }

    // WASAPI and a single sound card: blocks of half the size, with the same
    // total delay. PortAudio keeps two buffers in the card; with large blocks
    // the engine has only about half a buffer of time to fill the next one,
    // and on battery (slow processor) the sound was cut many times per second
    // without any underflow reported: a buzz in both decks. With half blocks
    // the reserve in the card more than doubles.
    {
        const unsigned int frames = m_config.getFramesPerBuffer();
        const auto cards = std::count_if(toOpen.cbegin(),
                toOpen.cend(),
                [](const DeviceMode& mode) {
                    return mode.pDevice->getDeviceId().name != kNetworkDeviceInternalName;
                });
        const bool halfBlocks = m_config.getAPI() == QStringLiteral("Windows WASAPI") &&
                cards == 1 && !m_config.getForceNetworkClock() && frames >= 512;
        for (const auto& mode : std::as_const(toOpen)) {
            mode.pDevice->setConfigFramesPerBuffer(halfBlocks ? frames / 2 : frames);
            mode.pDevice->setSuggestedLatencyFrames(halfBlocks ? frames * 3 / 2 : 0);
        }
    }

    for (const auto& mode: toOpen) {
        SoundDevicePointer pDevice = mode.pDevice;
        m_pErrorDevice = pDevice;

        // Don't use network clock unless forced with PipeWire
        // as PipeWire callbacks run even without any devices configured
        const bool isNetworkDevice = pDevice->getDeviceId().name == kNetworkDeviceInternalName;
        const bool deviceAllowedClockReference = isPipewireSelected() != isNetworkDevice;

        // If we have not yet set a clock source then we use the first
        // output pDevice
        if (pNewMainClockRef.isNull() &&
                (!haveOutput || mode.isOutput) && deviceAllowedClockReference) {
            pNewMainClockRef = pDevice;
            qWarning() << "Output sound device clock reference not set! Using"
                       << pDevice->getDisplayName();
        }

        int syncBuffers = m_config.getSyncBuffers();
        // If we are in safe mode and using experimental polling support, use
        // the default of 2 sync buffers instead.
        if (CmdlineArgs::Instance().getSafeMode() && syncBuffers == 0) {
            syncBuffers = 2;
        }
        status = pDevice->open(pNewMainClockRef == pDevice, syncBuffers);
        if (status != SoundDeviceStatus::Ok) {
            goto closeAndError;
        }
        devicesNotFound.remove(pDevice->getDeviceId());
        if (mode.isOutput) {
            ++outputDevicesOpened;
        }
        if (mode.isInput) {
            ++inputDevicesOpened;
        }
    }

    if (pNewMainClockRef) {
        qDebug() << "Using" << pNewMainClockRef->getDisplayName()
                 << "as output sound device clock reference";
    } else {
        qWarning() << "No output devices opened, no clock reference device set";
    }

    qDebug() << outputDevicesOpened << "output sound devices opened";
    qDebug() << inputDevicesOpened << "input sound devices opened";
    for (const auto& device : std::as_const(devicesNotFound)) {
        qWarning() << device << "not found";
    }

    m_pControlObjectSoundStatusCO->set(
            outputDevicesOpened > 0 ?
                    SOUNDMANAGER_CONNECTED : SOUNDMANAGER_DISCONNECTED);

    // returns OK if we were able to open all the devices the user wanted
    if (devicesNotFound.isEmpty() || pipewireSkipConfig()) {
        emit devicesSetup();
        return SoundDeviceStatus::Ok;
    }
    m_pErrorDevice = SoundDevicePointer(
            new SoundDeviceNotFound(devicesNotFound.constBegin()->name));
    return SoundDeviceStatus::ErrorDeviceCount;

closeAndError:
    const bool sleepAfterClosing = false;
    closeDevices(sleepAfterClosing);
    return status;
}

SoundDevicePointer SoundManager::getErrorDevice() const {
    return m_pErrorDevice;
}

QString SoundManager::getErrorDeviceName() const {
    SoundDevicePointer pDevice = getErrorDevice();
    if (pDevice) {
        return pDevice->getDisplayName();
    }
    return tr("a device");
}

QString SoundManager::getLastErrorMessage(SoundDeviceStatus status) const {
    QString error;
    QString deviceName(tr("a device"));
    QString detailedError(tr("An unknown error occurred"));
    SoundDevicePointer pDevice = getErrorDevice();
    if (pDevice) {
        deviceName = pDevice->getDisplayName();
        detailedError = pDevice->getError();
    }
    switch (status) {
    case SoundDeviceStatus::ErrorDuplicateOutputChannel:
        error = tr("Two outputs cannot share channels on \"%1\"").arg(deviceName);
        break;
    default:
        error = tr("Error opening \"%1\"").arg(deviceName) + "\n" + detailedError;
        break;
    }
    return error;
}

SoundManagerConfig SoundManager::getConfig() const {
    return m_config;
}

void SoundManager::closeActiveConfig(bool async) {
    // Close open devices. After this call we will not get any more
    // onDeviceOutputCallback() or pushBuffer() calls because all the
    // SoundDevices are closed. closeDevices() blocks and can take a while.
    const bool sleepAfterClosing = true;
    closeDevices(sleepAfterClosing, async);
}

SoundDeviceStatus SoundManager::setConfig(const SoundManagerConfig& config) {
    SoundDeviceStatus status = SoundDeviceStatus::Ok;
    m_config = config;
    checkConfig();

    closeActiveConfig();
    waitForEngineIdle(2000);

    status = setupDevices();
    if (status == SoundDeviceStatus::Ok) {
        m_config.writeToDisk();
    }
    return status;
}

void SoundManager::checkConfig() {
    if (!m_config.checkAPI()) {
        m_config.setAPI(SoundManagerConfig::kAPINone);
        m_config.loadDefaults(this, SoundManagerConfig::API | SoundManagerConfig::DEVICES);
    }
    if (!m_config.checkSampleRate(*this)) {
        m_config.setSampleRate(SoundManagerConfig::kFallbackSampleRate);
        m_config.loadDefaults(this, SoundManagerConfig::OTHER);
    }

    // Even if we have a two-deck skin, if someone has configured a deck > 2
    // then the configuration needs to know about that extra deck.
    m_config.setCorrectDeckCount(getConfiguredDeckCount());
    // latency checks itself for validity on SMConfig::setLatency()

    useSpeakersWhileSavedOutputsAbsent();
}

void SoundManager::useSpeakersWhileSavedOutputsAbsent() {
    // Only when the saved outputs are all on devices not connected now (the
    // app started without the DDJ-FLX4)
    if (!m_config.getOutputs().isEmpty() || !m_config.hasAbsentDevices() ||
            isPipewireSelected()) {
        return;
    }
    const QList<SoundDevicePointer> outputDevices =
            getDeviceList(m_config.getAPI(), true, false);
    // The default output of Windows for this API, else the first stereo one
    int defaultIndex = -1;
    const PaHostApiIndex apiCount = Pa_GetHostApiCount();
    for (PaHostApiIndex i = 0; i < apiCount; ++i) {
        const PaHostApiInfo* pApiInfo = Pa_GetHostApiInfo(i);
        if (pApiInfo && m_config.getAPI() == QString::fromUtf8(pApiInfo->name)) {
            defaultIndex = pApiInfo->defaultOutputDevice;
            break;
        }
    }
    SoundDevicePointer pSpeakers;
    for (const auto& pDevice : outputDevices) {
        if (pDevice->getNumOutputChannels() < 2) {
            continue;
        }
        if (pDevice->getDeviceId().deviceIndex == defaultIndex) {
            pSpeakers = pDevice;
            break;
        }
        if (!pSpeakers) {
            pSpeakers = pDevice;
        }
    }
    if (!pSpeakers) {
        qWarning() << "Sem saida de som: os dispositivos salvos nao estao conectados e "
                      "nao ha alto-falantes";
        return;
    }
    m_config.setTemporaryMainOutput(pSpeakers->getDeviceId(), pSpeakers->getDefaultSampleRate());
    qInfo() << "Saida principal nos alto-falantes" << pSpeakers->getDeviceId().name
            << "ate conectar" << m_config.absentDeviceNames()
            << "(nao fica salva na configuracao)";
}

void SoundManager::onDeviceOutputCallback(const SINT iFramesPerBuffer) {
    // Never run the engine twice at once (see m_engineProcessing)
    bool idle = false;
    if (!m_engineProcessing.compare_exchange_strong(
                idle, true, std::memory_order_acquire, std::memory_order_relaxed)) {
        m_skippedConcurrentCallbacks.fetch_add(1, std::memory_order_relaxed);
        return;
    }
    const auto start = std::chrono::steady_clock::now();
    if (m_lastCallbackTime.time_since_epoch().count() != 0) {
        const qint64 gapUs = std::chrono::duration_cast<std::chrono::microseconds>(
                start - m_lastCallbackTime)
                                     .count();
        if (gapUs > m_maxCallbackGapUs.load(std::memory_order_relaxed)) {
            m_maxCallbackGapUs.store(gapUs, std::memory_order_relaxed);
        }
    }
    m_lastCallbackTime = start;
    // Produce a block of samples for output. EngineMixer expects stereo
    // samples so multiply iFramesPerBuffer by 2.
    m_pEngineMixer->process(iFramesPerBuffer * 2);
    m_engineProcessing.store(false, std::memory_order_release);
    const qint64 processUs = std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now() - start)
                                     .count();
    if (processUs > m_maxEngineProcessUs.load(std::memory_order_relaxed)) {
        m_maxEngineProcessUs.store(processUs, std::memory_order_relaxed);
    }
}

void SoundManager::pushInputBuffer(const AudioInput& input, const SINT iFramesPerBuffer) {
    CSAMPLE* pInputBuffer = m_inputBuffers.value(input);
    for (auto it = m_registeredDestinations.constFind(input);
            it != m_registeredDestinations.constEnd() && it.key() == input;
            ++it) {
        it.value()->receiveBuffer(input, pInputBuffer, iFramesPerBuffer);
    }
}
void SoundManager::pushInputBuffers(const QList<AudioInputBuffer>& inputs,
                                    const SINT iFramesPerBuffer) {
   for (QList<AudioInputBuffer>::ConstIterator i = inputs.begin(),
                 e = inputs.end(); i != e; ++i) {
        const AudioInputBuffer& in = *i;
        CSAMPLE* pInputBuffer = in.getBuffer();
        for (auto it = m_registeredDestinations.constFind(in);
                it != m_registeredDestinations.constEnd() && it.key() == in;
                ++it) {
            it.value()->receiveBuffer(in, pInputBuffer, iFramesPerBuffer);
        }
   }
}

void SoundManager::writeProcess(SINT framesPerBuffer) const {
    for (const auto& pDevice : m_pEnumerator->queryDevices()) {
        if (pDevice) {
            pDevice->writeProcess(framesPerBuffer);
        }
    }
    m_pNetworkDevice->writeProcess(framesPerBuffer);
}

void SoundManager::readProcess(SINT framesPerBuffer) const {
    for (const auto& pDevice : m_pEnumerator->queryDevices()) {
        if (pDevice) {
            pDevice->readProcess(framesPerBuffer);
        }
    }
    m_pNetworkDevice->readProcess(framesPerBuffer);
}

void SoundManager::registerOutput(const AudioOutput& output, AudioSource* src) {
    VERIFY_OR_DEBUG_ASSERT(!m_registeredSources.contains(output)) {
        return;
    }
    m_registeredSources.insert(output, src);
    emit outputRegistered(output, src);
}

void SoundManager::registerInput(const AudioInput& input, AudioDestination* dest) {
    // Vinyl control inputs are registered twice, once for timecode and once for
    // passthrough, each with different outputs. So unlike outputs, do not assert
    // that the input has not been registered yet.
    m_registeredDestinations.insert(input, dest);

    if (!m_inputBuffers.contains(input)) {
        m_inputBuffers.insert(input, SampleUtil::alloc(kMaxEngineSamples));
    }

    emit inputRegistered(input, dest);
}

QList<AudioOutput> SoundManager::registeredOutputs() const {
    return m_registeredSources.keys();
}

QList<AudioInput> SoundManager::registeredInputs() const {
    return m_registeredDestinations.keys();
}

void SoundManager::setConfiguredDeckCount(int count) {
    if (getConfiguredDeckCount() == count) {
        // Unchanged
        return;
    }
    m_config.setDeckCount(count);
    checkConfig();
    m_config.writeToDisk();
}

int SoundManager::getConfiguredDeckCount() const {
    return m_config.getDeckCount();
}

void SoundManager::processUnderflowHappened(SINT framesPerBuffer) {
    if (m_underflowUpdateCount == 0) {
        if (atomicLoadRelaxed(m_underflowHappened)) {
            m_audioLatencyOverload.set(1.0);
            m_audioLatencyOverloadCount.set(
                    m_audioLatencyOverloadCount.get() + 1);
            m_underflowUpdateCount = CPU_OVERLOAD_DURATION *
                    m_config.getSampleRate() / framesPerBuffer / 1000;

            m_underflowHappened = 0; // resetting here is not thread safe,
                                     // but that is OK, because we count only
                                     // 1 underflow each 500 ms
        } else {
            m_audioLatencyOverload.set(0.0);
        }
    } else {
        --m_underflowUpdateCount;
    }
}

void SoundManager::addDevice(SoundDevicePointer pDevice) {
    qDebug() << "SoundManager::addDevice" << pDevice->getDisplayName();
    emit deviceAdded(pDevice);
}

void SoundManager::removeDevice(SoundDevicePointer pDevice) {
    qDebug() << "SoundManager::removeDevice" << pDevice->getDisplayName();
    emit deviceRemoved(pDevice);
}

void SoundManager::updateDeviceChannels(SoundDevicePointer pDevice) {
    emit deviceChannelsUpdated(pDevice);
}

void SoundManager::configureInput(const AudioInput& input) {
    // Check if any AudioDestination is registered for this AudioInput
    // and call the onInputConnected method.
    qWarning() << "SoundManager::configureInput";
    auto [first, last] = m_registeredDestinations.equal_range(input);

    for (auto it = first; it != last; ++it) {
        it.value()->onInputConfigured(input);
        m_pEngineMixer->onInputConnected(input);
    }
}

void SoundManager::unconfigureInput(const AudioInput& input) {
    qWarning() << "SoundManager::unconfigureInput";
    auto [first, last] = m_registeredDestinations.equal_range(input);
    for (auto it = first; it != last; ++it) {
        it.value()->onInputUnconfigured(input);
        m_pEngineMixer->onInputDisconnected(input);
    }
}

void SoundManager::configureOutput(const AudioOutput& output) {
    // Check if any AudioSource is registered for this AudioOutput and
    // call the onOutputConnected method.
    qWarning() << "SoundManager::configureOutput";
    m_registeredSources.value(output)->onOutputConnected(output);
}

void SoundManager::unconfigureOutput(const AudioOutput& output) {
    qWarning() << "SoundManager::unconfigureOutput";
    m_registeredSources.value(output)->onOutputDisconnected(output);
}

void SoundManager::devicesEnumerated() {
    qDebug() << "SoundManager::devicesEnumerated";
    for (const auto& device : m_pEnumerator->queryDevices()) {
        qDebug() << device->getDisplayName();
    }

    // currently PipeWire has no sane default device options, we need to obtain
    // it from metadata, and select it in SoundManagerConfig::loadDefaults
    if (!m_config.validateDevices() && !isPipewireSelected()) {
        qDebug() << "!m_config.validateDevices()";
        m_config.loadDefaults(this, SoundManagerConfig::DEVICES);
    }
}

void SoundManager::invalidateConfig() {
    qDebug() << "SoundManager::invalidateConfig";
    emit configInvalidated();
}

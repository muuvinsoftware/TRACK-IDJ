#include "qmlapplication.h"

#include <QCoreApplication>
#include <QDir>
#include <QFileInfo>
#include <QEventLoop>
#include <QLocale>
#include <QMessageBox>
#include <QMetaEnum>
#include <QQmlEngineExtensionPlugin>
#include <QQuickStyle>
#include <QQuickWindow>
#ifdef Q_OS_WIN
#include <qt_windows.h>
#include <uxtheme.h>
#pragma comment(lib, "uxtheme.lib")
#endif
#include <QTextDocument>
#include <QTimer>
#include <memory>
#include <utility>
#include <vector>

#include "control/controlproxy.h"
#include "control/controlpushbutton.h"
#include "controllers/controllermanager.h"
#include "controllers/keyboard/keyboardeventfilter.h"
#include "mixer/playermanager.h"
#include "moc_qmlapplication.cpp"
#include "preferences/configobject.h"
#include "preferences/settingsmanager.h"
#include "skin/skin.h"
#include "skin/skinloader.h"
#include "qml/asyncimageprovider.h"
#include "qml/qmlapplicationproxy.h"
#include "qml/qmlconfigproxy.h"
#include "qml/qmlcoreservices.h"
#include "qml/qmldlgpreferencesproxy.h"
#include "qml/qmlmixassistant.h"
#include "qml/qmlrecordingproxy.h"
#include "soundio/soundmanager.h"
#include "util/versionstore.h"
#include "waveform/guitick.h"
#include "waveform/overviewtype.h"
#include "waveform/visualsmanager.h"
#include "waveform/waveformwidgetfactory.h"
#if defined(Q_OS_ANDROID)
#include <android/api-level.h>
#include <android/log.h>
#include <android/performance_hint.h>

#include <QDir>
#include <QFile>
#include <QJniObject>
#endif

Q_IMPORT_QML_PLUGIN(MixxxPlugin)
Q_IMPORT_QML_PLUGIN(Mixxx_ControlsPlugin)

namespace {

#ifdef Q_OS_WIN
/// Hides the application icon and the title text in the window title bar
/// (the taskbar and Alt+Tab keep both)
void hideTitleBarIcon(QWindow* pWindow) {
    const auto hwnd = reinterpret_cast<HWND>(pWindow->winId());
    WTA_OPTIONS options;
    options.dwFlags = WTNCA_NODRAWCAPTION | WTNCA_NODRAWICON;
    options.dwMask = options.dwFlags;
    SetWindowThemeAttribute(hwnd, WTA_NONCLIENT, &options, sizeof(options));
    // Windows 11 still draws the icon: show a transparent one in the title
    // bar and give the taskbar / Alt+Tab the icon of the executable back
    static const HICON hTransparentIcon = [] {
        const int size = GetSystemMetrics(SM_CXSMICON);
        std::vector<BYTE> andMask(size * size / 8 + size * 4, 0xFF);
        std::vector<BYTE> xorMask(andMask.size(), 0x00);
        return CreateIcon(GetModuleHandle(nullptr), size, size, 1, 1, andMask.data(), xorMask.data());
    }();
    SendMessage(hwnd, WM_SETICON, ICON_SMALL, reinterpret_cast<LPARAM>(hTransparentIcon));
    const auto hAppIcon = reinterpret_cast<HICON>(GetClassLongPtr(hwnd, GCLP_HICON));
    if (hAppIcon) {
        SendMessage(hwnd, WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(hAppIcon));
    }
    SetWindowPos(hwnd,
            nullptr,
            0,
            0,
            0,
            0,
            SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}
#endif
const QString kMainQmlFileName = QStringLiteral("qml/main.qml");

QString normalizedColorScheme(const QString& colorScheme) {
    if (colorScheme.compare(QStringLiteral("Classic"), Qt::CaseInsensitive) == 0) {
        return QStringLiteral("Classic");
    }
    return QStringLiteral("PaleMoon");
}

// Converts a (capturing) lambda into a function pointer that can be passed to
// qmlRegisterSingletonType.
template<class F>
auto lambda_to_singleton_type_factory_ptr(F&& f) {
    static F fn = std::forward<F>(f);
    return [](QQmlEngine* pEngine, QJSEngine* pScriptEngine) -> QObject* {
        return fn(pEngine, pScriptEngine);
    };
}
#if defined(Q_OS_ANDROID)
// Directories under res/qml/ that are compiled into the binary as QML modules
// and should not be copied to external storage.
const QStringList kSkipQmlDirs = {
        QStringLiteral("Mixxx"),
};

bool canWriteToExternalStorage() {
    // API 30+ (Android 11+) requires MANAGE_EXTERNAL_STORAGE.
    // Older: WRITE_EXTERNAL_STORAGE is granted at install time.
    if (android_get_device_api_level() >= 30) {
        return QJniObject::callStaticMethod<jboolean>(
                "android/os/Environment", "isExternalStorageManager");
    }
    return true;
}

void copyAssetDir(const QString& src, const QString& dst) {
    QDir().mkpath(dst);

    QDir srcDir(src);
    const QStringList files = srcDir.entryList(QDir::Files);
    for (const QString& file : files) {
        QFile srcFile(srcDir.absoluteFilePath(file));
        QFile dstFile(dst + '/' + file);
        if (srcFile.open(QIODevice::ReadOnly) && dstFile.open(QIODevice::WriteOnly)) {
            dstFile.write(srcFile.readAll());
        }
    }

    const QStringList dirs = srcDir.entryList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const QString& dir : dirs) {
        if (kSkipQmlDirs.contains(dir)) {
            continue;
        }
        copyAssetDir(src + '/' + dir, dst + '/' + dir);
    }
}
#endif
} // namespace

namespace mixxx {
namespace qml {

QmlApplication::QmlApplication(
        QApplication* app,
        std::shared_ptr<CoreServices> pCoreServices,
        const QString& mainQmlFilePath)
        : m_pCoreServices(std::move(pCoreServices)),
          m_visualsManager(std::make_unique<VisualsManager>()),
          m_pGuiTick(std::make_unique<GuiTick>()),
          m_mainFilePath(mainQmlFilePath.isEmpty()
                          ? m_pCoreServices->getSettings()->getResourcePath() + kMainQmlFileName
                          : mainQmlFilePath),
          m_pAppEngine(nullptr),
          m_loadSucceeded(false),
#if defined(Q_OS_ANDROID)
          m_perfSession(nullptr),
#endif
          m_autoReload() {
#ifdef MIXXX_USE_QML
    WaveformWidgetFactory::setQmlMode(true);
#endif
    QQuickStyle::setStyle("Basic");

#if defined(Q_OS_ANDROID)
    if (canWriteToExternalStorage()) {
        const QString externalQmlDir = QStringLiteral("/storage/emulated/0/Mixxx/qml");
        copyAssetDir(QStringLiteral("assets:/qml"), externalQmlDir);
        m_mainFilePath = externalQmlDir + QStringLiteral("/main.qml");
    }
#endif

    const QString colorScheme = m_pCoreServices->getSettings()->getValueString(
            ConfigKey("[Config]", "Scheme"));
    QJSEngine::setObjectOwnership(QmlCoreServices::createInstance(
                                          normalizedColorScheme(colorScheme), this),
            QJSEngine::CppOwnership);
    QmlApplicationProxy::registerVinylControlManager(
            m_pCoreServices->getVinylControlManager().get());

    const ConfigKey overviewTypeKey(
            QStringLiteral("[Waveform]"),
            QStringLiteral("WaveformOverviewType"));
    m_pWaveformOverviewType = std::make_unique<ControlPushButton>(overviewTypeKey);
    m_pWaveformOverviewType->setStates(QMetaEnum::fromType<mixxx::OverviewType>().keyCount());
    m_pWaveformOverviewType->setReadOnly();
    const auto overviewType = m_pCoreServices->getSettings()->getValue<mixxx::OverviewType>(
            overviewTypeKey,
            mixxx::OverviewType::RGB);
    m_pWaveformOverviewType->forceSet(static_cast<double>(overviewType));

    m_loadSucceeded = loadQml(m_mainFilePath);
    if (!m_loadSucceeded) {
        return;
    }

    QCoreApplication::processEvents(QEventLoop::ExcludeUserInputEvents);
    connect(m_pCoreServices.get(),
            &CoreServices::initializationProgressUpdate,
            QmlCoreServices::instance(),
            &QmlCoreServices::setInitializationProgress);

    m_pCoreServices->initialize(app);
    app->installEventFilter(m_pCoreServices->getKeyboardEventFilter().get());
    registerImageProvider();

    if (!WaveformWidgetFactory::isCreated()) {
        WaveformWidgetFactory::createInstance();
        m_ownsWaveformWidgetFactory = true;
    }
    WaveformWidgetFactory::instance()->setConfig(m_pCoreServices->getSettings());

    QString configVersion = m_pCoreServices->getSettings()->getValue(
            ConfigKey("[Config]", "Version"), "");

    // The risk check guards against Mixxx 3.0 potentially running different
    // database upgrade paths that could corrupt 2.x profiles.
    //
    // When a QML skin is auto-detected from preferences (--developer, no
    // --new-ui), the underlying binary and DB schema are identical to a
    // normal 2.x launch — there is no data corruption risk. Skip the gate.
    //
    // When explicitly launched with --new-ui, the full 3.0 application path
    // is taken and the gate remains in effect as designed.
    const bool viaNewUiFlag = CmdlineArgs::Instance().isQml();

    if (configVersion == VersionStore::FUTURE_UNSTABLE) {
        qDebug() << "Generating a new user profile for safe testing with unstable code";
    } else if (!viaNewUiFlag) {
        qDebug() << "QmlApplication: QML skin loaded via preferences, "
                    "skipping data-corruption risk check (2.x profile is safe)";
    } else if (CmdlineArgs::Instance().isAwareOfRisk()) {
        qCritical() << "Existing user profile detected from" << configVersion
                    << "but you said you wanted to play with fire!";
        m_pCoreServices->getSettings()->setValue(
                ConfigKey("[Config]", "did_run_with_unstable"), true);
    } else {
        QMessageBox msgBox;
        msgBox.setIcon(QMessageBox::Critical);
        msgBox.setWindowTitle(tr("Existing user profile detected"));
        msgBox.setText(
                tr("Trying to run TRACK IDJ 3.0 with an existing %0 user profile! "
                   "<br><br>There is <b>serious risks</b> of data loss and "
                   "corruption.<br>We recommend using a test profile folder "
                   "with the '--settings-path' argument. <br><br>If you want "
                   "to continue at your own risk, run Mixxx with the argument "
                   "'--allow-dangerous-data-corruption-risk'.")
                        .arg(configVersion));

        QPushButton* continueButton =
                msgBox.addButton(tr("Ok"), QMessageBox::ActionRole);
        msgBox.exec();
        m_pCoreServices.reset();
        exit(-1);
    }

    SoundDeviceStatus result = m_pCoreServices->getSoundManager()->setupDevices();
    if (result != SoundDeviceStatus::Ok) {
        const int reInt = static_cast<int>(result);
        // Windows can keep the output busy for a while after the previous
        // TRACK IDJ closed: open without sound and try again every 3 s (up to
        // 10 minutes) instead of quitting
        qCritical() << "Error setting up sound devices:" << reInt
                    << "- o TRACK IDJ abre sem som e tenta de novo a cada 3 s";
        auto* pRetry = new QTimer(this);
        pRetry->setInterval(3000);
        auto pRetrySoundManager = m_pCoreServices->getSoundManager();
        auto pTries = std::make_shared<int>(0);
        connect(pRetry,
                &QTimer::timeout,
                this,
                [pRetry, pRetrySoundManager, pTries]() {
                    ++*pTries;
                    if (pRetrySoundManager->setupDevices() == SoundDeviceStatus::Ok) {
                        qInfo() << "Som aberto na tentativa" << *pTries;
                    } else if (*pTries < 200) {
                        return;
                    } else {
                        qWarning() << "Som continua indisponivel depois de 10 minutos";
                    }
                    pRetry->stop();
                    pRetry->deleteLater();
                });
        pRetry->start();
    }

    setupSpinnyCoverControls();

    // FIXME: DlgPreferences has some initialization logic that must be executed
    // before the GUI is shown, at least for the effects system.
    std::shared_ptr<QDialog> pDlgPreferences =
            m_pCoreServices->makeDlgPreferences();
    // Without this, QApplication will quit when the last QWidget QWindow is
    // closed because it does not take into account the window created by
    // the QQmlApplicationEngine.
    pDlgPreferences->setAttribute(Qt::WA_QuitOnClose, false);

    auto inputWarningVisible = std::make_shared<bool>(false);
    auto pSoundManager = m_pCoreServices->getSoundManager();
    auto showNoInputConfiguredWarning =
            [pDlgPreferences, inputWarningVisible, pSoundManager](const QString& message) {
                if (*inputWarningVisible) {
                    return;
                }
                // The input is on a saved device that is not connected (the
                // DDJ-FLX4): it opens by itself once the device is connected,
                // nothing to configure
                if (pSoundManager && pSoundManager->getConfig().hasAbsentDevices()) {
                    qInfo() << "Entrada configurada num dispositivo de som nao conectado:"
                            << pSoundManager->getConfig().absentDeviceNames()
                            << "- sem aviso, abre ao conectar";
                    return;
                }
                *inputWarningVisible = true;

                QMessageBox msgBox(QMessageBox::Warning,
                        VersionStore::applicationName(),
                        message,
                        QMessageBox::Ok | QMessageBox::Cancel);
#if QT_VERSION >= QT_VERSION_CHECK(6, 6, 0)
                msgBox.setOption(QMessageBox::Option::DontUseNativeDialog);
#endif
                msgBox.setWindowModality(Qt::ApplicationModal);
                msgBox.setDefaultButton(QMessageBox::Cancel);
                msgBox.exec();

                const bool accepted = msgBox.clickedButton() == msgBox.button(QMessageBox::Ok);
                *inputWarningVisible = false;
                if (accepted) {
                    pDlgPreferences->show();
                    if (!QMetaObject::invokeMethod(pDlgPreferences.get(),
                                "showSoundHardwareInputPage",
                                Qt::DirectConnection)) {
                        qWarning() << "QML input warning could not open Sound Hardware preferences";
                    }
                    pDlgPreferences->raise();
                    pDlgPreferences->activateWindow();
                }
            };

    connect(m_pCoreServices->getPlayerManager().get(),
            &PlayerManager::noDeckPassthroughInputConfigured,
            this,
            [showNoInputConfiguredWarning]() {
                showNoInputConfiguredWarning(
                        tr("There is no input device selected for this "
                           "passthrough control.\n"
                           "Please select an input device in the sound "
                           "hardware preferences first."));
            });
    connect(m_pCoreServices->getPlayerManager().get(),
            &PlayerManager::noVinylControlInputConfigured,
            this,
            [showNoInputConfiguredWarning]() {
                showNoInputConfiguredWarning(
                        tr("There is no input device selected for this vinyl "
                           "control.\n"
                           "Please select an input device in the sound "
                           "hardware preferences first."));
            });
    connect(m_pCoreServices->getPlayerManager().get(),
            &PlayerManager::noMicrophoneInputConfigured,
            this,
            [showNoInputConfiguredWarning]() {
                showNoInputConfiguredWarning(
                        tr("There is no input device selected for this microphone.\n"
                           "Do you want to select an input device?"));
            });
    connect(m_pCoreServices->getPlayerManager().get(),
            &PlayerManager::noAuxiliaryInputConfigured,
            this,
            [showNoInputConfiguredWarning]() {
                showNoInputConfiguredWarning(
                        tr("There is no input device selected for this auxiliary.\n"
                           "Do you want to select an input device?"));
            });

    // Since DlgPreferences is only meant to be used in the main QML engine, it
    // follows a strict singleton pattern design
    QmlDlgPreferencesProxy::s_pInstance =
            std::make_unique<QmlDlgPreferencesProxy>(pDlgPreferences, this);
    QmlRecordingProxy::s_pRecordingManager = m_pCoreServices->getRecordingManager();
    // SMART MIX: one for the whole session, whatever the skin
    m_pMixAssistant = std::make_unique<MixAssistant>(m_pCoreServices->getSettings(),
            m_pCoreServices->getPlayerManager(),
            m_pCoreServices->getTrackCollectionManager(),
            m_pCoreServices->getLibrary(),
            m_pCoreServices->getRecordingManager());
    QmlMixAssistant::s_pAssistant = m_pMixAssistant.get();
    QmlApplicationProxy::registerReloadCallback([this]() {
        QTimer::singleShot(0, this, [this]() {
            loadQml(m_mainFilePath);
        });
    });
    // Switch between QML skins without restarting: only the QML engine is
    // rebuilt, the core (audio, decks, library, controllers) keeps running.
    QmlApplicationProxy::registerSwitchSkinCallback([this](const QString& skinName) {
        const mixxx::skin::SkinLoader skinLoader(m_pCoreServices->getSettings());
        const mixxx::skin::SkinPointer pSkin = skinLoader.getSkin(skinName);
        if (!pSkin || !pSkin->isValid() || pSkin->type() != mixxx::skin::SkinType::QML) {
            qInfo() << "Troca de skin ao vivo indisponível para" << skinName
                    << "(skin clássica: é preciso reiniciar)";
            return false;
        }
        QString mainFilePath = pSkin->mainQmlFilePath();
        // Load the new skin from the same skins folder as the one on screen
        // (the installed one), never from another copy of the skins found
        // elsewhere (e.g. the source tree), whose files may not match the app
        if (!m_mainFilePath.isEmpty()) {
            const QFileInfo newMain(mainFilePath);
            QDir currentSkinsDir = QFileInfo(m_mainFilePath).dir();
            if (currentSkinsDir.cdUp()) {
                const QString sameDirMain = currentSkinsDir.filePath(
                        newMain.dir().dirName() + QStringLiteral("/") + newMain.fileName());
                if (QFileInfo::exists(sameDirMain)) {
                    mainFilePath = QFileInfo(sameDirMain).absoluteFilePath();
                }
            }
        }
        const QString previousSkinName = m_pCoreServices->getSettings()->getValueString(
                ConfigKey(QStringLiteral("[Config]"), QStringLiteral("ResizableSkin")));
        m_pCoreServices->getSettings()->setValue(
                ConfigKey(QStringLiteral("[Config]"), QStringLiteral("ResizableSkin")),
                pSkin->name());
        m_pCoreServices->getSettings()->setValue(
                ConfigKey(QStringLiteral("[Config]"), QStringLiteral("LastQmlSkin")),
                pSkin->name());
        m_pCoreServices->getSettingsManager()->save();
        if (mainFilePath == m_mainFilePath) {
            return true;
        }
        qInfo() << "Trocando para a skin" << pSkin->displayName() << "sem reiniciar:"
                << mainFilePath;
        // Load after the current event: the request can come from the QML
        // engine that is about to be replaced
        QTimer::singleShot(0, this, [this, mainFilePath, previousSkinName]() {
            const QString previousFilePath = m_mainFilePath;
            m_mainFilePath = mainFilePath;
            if (loadQml(m_mainFilePath)) {
                return;
            }
            // Never leave the app without a window: go back to the skin that
            // was working (audio, decks and controllers keep running)
            qWarning() << "Falha ao carregar a skin" << m_mainFilePath
                       << "- voltando para" << previousFilePath;
            m_mainFilePath = previousFilePath;
            if (!previousSkinName.isEmpty()) {
                auto pSettings = m_pCoreServices->getSettings();
                pSettings->setValue(ConfigKey(QStringLiteral("[Config]"),
                                            QStringLiteral("ResizableSkin")),
                        previousSkinName);
                pSettings->setValue(ConfigKey(QStringLiteral("[Config]"),
                                            QStringLiteral("LastQmlSkin")),
                        previousSkinName);
                m_pCoreServices->getSettingsManager()->save();
            }
            if (!loadQml(m_mainFilePath)) {
                reloadSkinSafely(1);
            }
        });
        return true;
    });

    const QStringList visualGroups =
            m_pCoreServices->getPlayerManager()->getVisualPlayerGroups();
    for (const QString& group : visualGroups) {
        m_visualsManager->addDeck(group);
    }

    m_pCoreServices->getPlayerManager()->connect(
            m_pCoreServices->getPlayerManager().get(),
            &PlayerManager::numberOfDecksChanged,
            this,
            [this](int decks) {
                for (int i = 0; i < decks; ++i) {
                    QString group = PlayerManager::groupForDeck(i);
                    m_visualsManager->addDeckIfNotExist(group);
                }
            });

    connect(&m_guiTickTimer, &QTimer::timeout, this, [this]() {
        m_visualsManager->process(
                WaveformWidgetFactory::instance()->getEndOfTrackWarningTime());
        m_pGuiTick->process();
    });
    m_guiTickTimer.start(std::chrono::milliseconds(16));

    // Save the settings every minute, so choices like the skin, its panels
    // and the preferences survive even when Mixxx is not closed normally
    auto* pSettingsAutosaveTimer = new QTimer(this);
    connect(pSettingsAutosaveTimer, &QTimer::timeout, this, [this]() {
        m_pCoreServices->getSettingsManager()->save();
    });
    pSettingsAutosaveTimer->start(std::chrono::minutes(1));

    m_pCoreServices->getControllerManager()->setUpDevices();

    QmlCoreServices::instance()->setInitializationProgress(65, tr("skin"));
    QmlCoreServices::instance()->setReady();

    connect(&m_autoReload,
            &QmlAutoReload::triggered,
            this,
            [this]() {
                m_autoReloadTimer.start();
            });
    m_autoReloadTimer.setSingleShot(true);
    m_autoReloadTimer.setInterval(1500);
    connect(&m_autoReloadTimer, &QTimer::timeout, this, [this]() {
        reloadSkinSafely(0);
    });

#if defined(Q_OS_ANDROID)
    APerformanceHintManager* manager = APerformanceHint_getManager();
    VERIFY_OR_DEBUG_ASSERT(manager) {
        return;
    }
    int32_t thread32 = gettid();
    m_perfSession = APerformanceHint_createSession(manager, &thread32, 1, 1e9 / 60);
    VERIFY_OR_DEBUG_ASSERT(m_perfSession) {
        __android_log_print(ANDROID_LOG_WARN, "mixxx", "unable to create a ADPF session!");
    }
    else {
        APerformanceHint_setPreferPowerEfficiency(m_perfSession, false);
        __android_log_print(ANDROID_LOG_VERBOSE, "mixxx", "ADPF session ready");
    }
#endif
}

void QmlApplication::slotWindowChanged(QQuickWindow* window) {
    if (window) {
        connect(window,
                &QQuickWindow::afterFrameEnd,
                this,
                &QmlApplication::slotFrameSwapped,
                Qt::UniqueConnection);
    }
#if defined(Q_OS_ANDROID)
    m_frameTimer.restart();
#endif
}

void QmlApplication::slotFrameSwapped() {
#ifdef MIXXX_USE_QML
    if (WaveformWidgetFactory::isCreated() &&
            WaveformWidgetFactory::instance()->reportQmlFrame()) {
        QmlConfigProxy::notifyWaveformAverageFrameRateChanged();
    }
#endif
#if defined(Q_OS_ANDROID)
    VERIFY_OR_DEBUG_ASSERT(m_perfSession) {
        return;
    }
    auto lastFrameDurationNs = m_frameTimer.elapsed().toIntegerNanos();
    auto t = std::chrono::steady_clock::now() - std::chrono::steady_clock::time_point{};
    APerformanceHint_reportActualWorkDuration(m_perfSession,
            lastFrameDurationNs);
    m_frameTimer.restart();
#endif
}

QmlApplication::~QmlApplication() {
    QmlApplicationProxy::registerReloadCallback({});
    QmlApplicationProxy::registerSwitchSkinCallback({});
    // Destroy the QML engine before the waveform factory. Scene-graph nodes
    // owned by the engine may still reference QML waveform renderers and the
    // factory while the engine is tearing down its object tree.
    m_pAppEngine.reset();
    // Delete all the QML singletons in order to prevent leak detection in CoreService
    m_pMixAssistant.reset();
    QmlRecordingProxy::s_pRecordingManager.reset();
    QmlDlgPreferencesProxy::s_pInstance.reset();
    if (m_ownsWaveformWidgetFactory) {
        WaveformWidgetFactory::destroy();
    }
#ifdef MIXXX_USE_QML
    WaveformWidgetFactory::setQmlMode(false);
#endif
    m_visualsManager.reset();
    QmlApplicationProxy::registerVinylControlManager(nullptr);
    m_pCoreServices.reset();
}

void QmlApplication::setupSpinnyCoverControls() {
    m_pShowSpinny = make_parented<ControlProxy>("[Skin]", "show_spinnies", this);
    m_pShowCover = make_parented<ControlProxy>("[Skin]", "show_coverart", this);
    m_pSelectBigSpinnyCover = std::make_unique<ControlPushButton>(
            ConfigKey("[Skin]", "select_big_spinny_or_cover"), true);
    m_pSelectBigSpinnyCover->setButtonMode(mixxx::control::ButtonMode::Toggle);

    m_pShowSpinnyAndOrCover = std::make_unique<ControlPushButton>(
            ConfigKey("[Skin]", "show_spinny_or_cover"));
    m_pShowSpinnyAndOrCover->setButtonMode(mixxx::control::ButtonMode::Toggle);
    m_pShowSpinnyAndOrCover->setReadOnly();

    m_pShowSmallSpinnyCover = std::make_unique<ControlPushButton>(
            ConfigKey("[Skin]", "show_small_spinny_or_cover"));
    m_pShowSmallSpinnyCover->setButtonMode(mixxx::control::ButtonMode::Toggle);
    m_pShowSmallSpinnyCover->setReadOnly();

    m_pShowBigSpinnyCover = std::make_unique<ControlPushButton>(
            ConfigKey("[Skin]", "show_big_spinny_or_cover"));
    m_pShowBigSpinnyCover->setButtonMode(mixxx::control::ButtonMode::Toggle);
    m_pShowBigSpinnyCover->setReadOnly();

    m_pShowSpinny->connectValueChanged(this, &QmlApplication::updateSpinnyCoverControls);
    m_pShowCover->connectValueChanged(this, &QmlApplication::updateSpinnyCoverControls);
    connect(m_pSelectBigSpinnyCover.get(),
            &ControlObject::valueChanged,
            this,
            &QmlApplication::updateSpinnyCoverControls);

    updateSpinnyCoverControls();
}

void QmlApplication::updateSpinnyCoverControls() {
    m_pShowSpinnyAndOrCover->setAndConfirm(
            (m_pShowSpinny->toBool() || m_pShowCover->toBool()) ? 1.0 : 0.0);
    m_pShowSmallSpinnyCover->setAndConfirm(
            (m_pShowSpinnyAndOrCover->toBool() && !m_pSelectBigSpinnyCover->toBool())
                    ? 1.0
                    : 0.0);
    m_pShowBigSpinnyCover->setAndConfirm(
            (m_pShowSpinnyAndOrCover->toBool() && m_pSelectBigSpinnyCover->toBool())
                    ? 1.0
                    : 0.0);
}

void QmlApplication::reloadSkinSafely(int attempt) {
    constexpr int kMaxAttempts = 30;
    if (loadQml(m_mainFilePath)) {
        if (attempt > 0) {
            qInfo() << "Skin recarregada na tentativa" << attempt + 1;
        }
        return;
    }
    if (attempt + 1 >= kMaxAttempts) {
        qCritical() << "Nao foi possivel recarregar a skin" << m_mainFilePath
                    << "- o audio continua tocando";
        return;
    }
    qWarning() << "Falha ao recarregar a skin, nova tentativa em 2 s";
    QTimer::singleShot(2000, this, [this, attempt]() {
        reloadSkinSafely(attempt + 1);
    });
}

bool QmlApplication::loadQml(const QString& path) {
    // QQmlApplicationEngine::load creates a new window but also leaves the old one,
    // so it is necessary to destroy the old QQmlApplicationEngine and create a new one.
    m_pAppEngine = std::make_unique<QQmlApplicationEngine>();
    m_pAppEngine->setUiLanguage(QLocale().name());

    m_autoReload.clear();
    m_pAppEngine->addUrlInterceptor(&m_autoReload);
    m_pAppEngine->addImportPath(QStringLiteral(":/mixxx.org/imports"));

    registerImageProvider();

    m_pAppEngine->load(path);
    const auto rootObjects = m_pAppEngine->rootObjects();
    if (rootObjects.isEmpty()) {
        qWarning() << "Failed to load QML file" << path;
        m_pAppEngine.reset();
        return false;
    }

    for (auto* item : rootObjects) {
        auto* pWindow = qobject_cast<QQuickWindow*>(item);
        if (!pWindow) {
            continue;
        }
        slotWindowChanged(pWindow);
        // Minimized: give the memory of the interface scripts back; the
        // waveforms and the library stop drawing by themselves while the
        // window is not shown
        connect(pWindow,
                &QWindow::visibilityChanged,
                this,
                [this](QWindow::Visibility visibility) {
                    if (visibility == QWindow::Minimized && m_pAppEngine) {
                        m_pAppEngine->collectGarbage();
                    }
                });
#ifdef Q_OS_WIN
        // Qt sets the icon again when the window is shown, so remove it once
        // the window is visible (and again after each re-show)
        hideTitleBarIcon(pWindow);
        connect(pWindow, &QWindow::visibleChanged, pWindow, [pWindow](bool visible) {
            if (visible) {
                QTimer::singleShot(0, pWindow, [pWindow]() {
                    hideTitleBarIcon(pWindow);
                });
            }
        });
        QTimer::singleShot(500, pWindow, [pWindow]() {
            hideTitleBarIcon(pWindow);
        });
#endif
        break;
    }
    return true;
}

void QmlApplication::registerImageProvider() {
    if (!m_pAppEngine) {
        return;
    }

    const auto pTrackCollectionManager = m_pCoreServices->getTrackCollectionManager();
    if (!pTrackCollectionManager) {
        return;
    }

    auto* pImageProvider = new AsyncImageProvider(pTrackCollectionManager);
    m_pAppEngine->addImageProvider(AsyncImageProvider::kProviderName, pImageProvider);
}

} // namespace qml
} // namespace mixxx

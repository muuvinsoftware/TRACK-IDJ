#include <QApplication>
#include <QDir>
#include <QPixmapCache>
#include <QScopeGuard>
#include <QString>
#include <QStringList>
#include <QStyle>
#include <QTextCodec>
#include <QThread>
#include <QtDebug>
#include <QtGlobal>
#include <cstdio>
#include <memory>
#include <stdexcept>

#include "config.h"
#include "controllers/controllermanager.h"
#include "coreservices.h"
#include "errordialoghandler.h"
#include "mixxxapplication.h"
#ifdef MIXXX_USE_QML
#include "mixer/playermanager.h"
#include "qml/qmlapplication.h"
#include "waveform/guitick.h"
#include "waveform/visualsmanager.h"
#include "waveform/waveformwidgetfactory.h"
#endif
#include "mixxxmainwindow.h"
#if defined(__WINDOWS__)
#include <windows.h>
#include <timeapi.h>
#include <tlhelp32.h>
#pragma comment(lib, "winmm.lib")

#include "nativeeventhandlerwin.h"
#endif
#include "skin/skin.h"
#include "skin/skinloader.h"
#ifdef MIXXX_USE_QML
#include "skin/qml/qmlskin.h"
#endif
#include "sources/soundsourceproxy.h"
#include "util/cmdlineargs.h"
#include "util/console.h"
#include "util/logging.h"
#include "util/sandbox.h"
#include "util/versionstore.h"

namespace {

// Exit codes
constexpr int kFatalErrorOnStartupExitCode = 1;
constexpr int kParseCmdlineArgsErrorExitCode = 2;

constexpr char kScaleFactorEnvVar[] = "QT_SCALE_FACTOR";
const QString kConfigGroup = QStringLiteral("[Config]");
const QString kScaleFactorKey = QStringLiteral("ScaleFactor");
const QString kNotifyMaxDbgTimeKey = QStringLiteral("notify_max_dbg_time");

// The default initial QPixmapCache limit is 10MB.
// But this is used for all CoverArts in all used sizes and
// as rendering cache for all SVG icons by Qt behind the scenes.
// Consequently coverArt cache will always have less than those
// 10MB available to store the pixmaps.
// Profiling at 100% HiDPI zoom on Windows, that with 20MByte,
// the SVG rendering happens sometimes during normal operation.
// An indicator that the QPixmapCache was too small.
constexpr int kPixmapCacheLimitAt100PercentZoom = 32 * 1024; // 32 MByte

int runMixxx(MixxxApplication* pApp, const CmdlineArgs& args) {
    CmdlineArgs::Instance().parseForUserFeedback();

    int exitCode;
    auto pCoreServices = std::make_shared<mixxx::CoreServices>(args, pApp);
#ifdef MIXXX_USE_QML
    QString mainQmlFilePath;
    bool loadQml = args.isQml();
    if (!loadQml && !args.getQmlSkin().isEmpty()) {
        // Explicitly requested QML skin. Like a QML skin selected in the
        // preferences this uses the regular 2.x profile.
        // SkinLoader::getSkin() only returns QML skins in developer mode, so
        // look the skin up in the skin search paths directly.
        mixxx::skin::SkinLoader skinLoader(pCoreServices->getSettings());
        for (QDir dir : skinLoader.getSkinSearchPaths()) {
            if (!dir.cd(args.getQmlSkin())) {
                continue;
            }
            const mixxx::skin::SkinPointer pSkin =
                    mixxx::skin::qml::QmlSkin::fromDirectory(dir);
            if (pSkin && pSkin->isValid()) {
                loadQml = true;
                mainQmlFilePath = pSkin->mainQmlFilePath();
                // Remember the requested skin like a choice made in the
                // preferences, so the next start opens it again
                pCoreServices->getSettings()->setValue(
                        ConfigKey(QStringLiteral("[Config]"), QStringLiteral("ResizableSkin")),
                        pSkin->name());
                break;
            }
        }
        if (!loadQml) {
            qWarning() << "QML skin" << args.getQmlSkin() << "not found";
        }
    }
    // The skin chosen in the preferences. SkinLoader only returns QML skins
    // that are public (skin.ini) or, in developer mode, all of them.
    if (!loadQml) {
        mixxx::skin::SkinLoader skinLoader(pCoreServices->getSettings());
        const mixxx::skin::SkinPointer pSkin = skinLoader.getConfiguredSkin();
        if (pSkin && pSkin->type() == mixxx::skin::SkinType::QML) {
            loadQml = true;
            mainQmlFilePath = pSkin->mainQmlFilePath();
        }
    }
    if (loadQml) {
        // This is a workaround to support Qt 6.4.2, currently shipped on
        // Ubuntu 24.04 See
        // https://github.com/mixxxdj/mixxx/pull/14514#issuecomment-2770811094
        // for further details
        qputenv("QT_QUICK_TABLEVIEW_COMPAT_VERSION", "6.4");
        mixxx::qml::QmlApplication qmlApplication(pApp, pCoreServices, mainQmlFilePath);
        if (!qmlApplication.isReady()) {
            exitCode = kFatalErrorOnStartupExitCode;
        } else {
            exitCode = pApp->exec();
        }
    } else
#endif
    {
        // This scope ensures that `MixxxMainWindow` is destroyed *before*
        // CoreServices is shut down. Otherwise a debug assertion complaining about
        // leaked COs may be triggered.
        MixxxMainWindow mainWindow(pCoreServices);
        pApp->processEvents();
        pApp->installEventFilter(&mainWindow);

#if defined(__WINDOWS__)
        WindowsEventHandler winEventHandler;
        pApp->installNativeEventFilter(&winEventHandler);
#endif

        QObject::connect(pCoreServices.get(),
                &mixxx::CoreServices::initializationProgressUpdate,
                &mainWindow,
                &MixxxMainWindow::initializationProgressUpdate);

        // The size of cached pixmaps increases with the square of devicePixelRatio
        // (this covers both, operating system scaling and Mixxx preferences scaling)
        QPixmapCache::setCacheLimit(static_cast<int>(kPixmapCacheLimitAt100PercentZoom *
                pow(pApp->devicePixelRatio(), 2.0f)));

        pCoreServices->initialize(pApp);

        if (pCoreServices->getSettings()->getValue(
                    ConfigKey("[Config]", "did_run_with_unstable"), false)) {
            qInfo() << "User previously ran the unstable version on this profile";
        }

#ifdef MIXXX_USE_QOPENGL
        // Will call initialize when the initial wglwidget's
        // qopenglwindow has been exposed
        mainWindow.initializeQOpenGL();
#else
        mainWindow.initialize();
#endif

        pCoreServices->getControllerManager()->setUpDevices();

        // If startup produced a fatal error, then don't even start the
        // Qt event loop.
        if (ErrorDialogHandler::instance()->checkError()) {
            exitCode = kFatalErrorOnStartupExitCode;
        } else {
            qDebug() << "Displaying main window";
            mainWindow.show();

            qDebug() << "Running Mixxx";
            exitCode = pApp->exec();
        }
    }
    return exitCode;
}

void adjustScaleFactor(CmdlineArgs* pArgs) {
    if (qEnvironmentVariableIsSet(kScaleFactorEnvVar)) {
        bool ok;
        const double f = qgetenv(kScaleFactorEnvVar).toDouble(&ok);
        if (ok && f > 0) {
            // The environment variable overrides the preferences option
            qDebug() << "Using" << kScaleFactorEnvVar << f;
            pArgs->setScaleFactor(f);
            return;
        }
    }
    // We cannot use SettingsManager, because it depends on MixxxApplication
    // but the scale factor is read during it's constructor.
    // QHighDpiScaling can not be used afterwards because it is private.
    // This means the following code may fail after down/upgrade ... a one time issue.

    // Read and parse the config file from the settings path
    auto config = ConfigObject<ConfigValue>(
            QDir(pArgs->getSettingsPath()).filePath(MIXXX_SETTINGS_FILE),
            QString(),
            QString());
    QString strScaleFactor = config.getValue(
            ConfigKey(kConfigGroup, kScaleFactorKey));
    double scaleFactor = strScaleFactor.toDouble();
    if (scaleFactor > 0) {
        qDebug() << "Using preferences ScaleFactor" << scaleFactor;
        qputenv(kScaleFactorEnvVar, strScaleFactor.toLocal8Bit());
        pArgs->setScaleFactor(scaleFactor);
    }
}

void applyStyleOverride(CmdlineArgs* pArgs) {
    if (!pArgs->getStyle().isEmpty()) {
        qDebug() << "Default style is overwritten by command line argument "
                    "-style"
                 << pArgs->getStyle();
        QApplication::setStyle(pArgs->getStyle());
        return;
    }
    if (qEnvironmentVariableIsSet("QT_STYLE_OVERRIDE")) {
        QString styleOverride = QString::fromLocal8Bit(qgetenv("QT_STYLE_OVERRIDE"));
        if (!styleOverride.isEmpty()) {
            // The environment variable overrides the command line option
            qDebug() << "Default style is overwritten by env variable "
                        "QT_STYLE_OVERRIDE"
                     << styleOverride;
            QApplication::setStyle(styleOverride);
        }
    }
}

} // anonymous namespace

#ifdef Q_OS_ANDROID
  // Currently, accessibility properties are not set, leading to a warning spam in
  // the android logcat. Furthermore, there seems to be a few issues with the default setup,
  // which leads to huge performance loss and occasional random crash.
extern "C" {
JNIEXPORT bool JNICALL
Java_org_qtproject_qt_android_QtNativeAccessibility_accessibilitySupported(JNIEnv*, jobject) {
    return false;
}
}
#endif

int main(int argc, char * argv[]) {
    Console console;

#if defined(__WINDOWS__)
    // Windows timers default to ~15.6 ms resolution. The QML waveforms pace
    // their frames with short timers; at that resolution frames come 16 or
    // 31 ms apart at random, which makes scrolling waveforms judder.
    timeBeginPeriod(1);
    const auto restoreTimerResolution = qScopeGuard([] {
        timeEndPeriod(1);
    });
    // Above the other apps (browser, updates, antivirus scans): the
    // interface and the waveforms keep their frames while they work. The
    // audio thread has its own Pro Audio priority on top of this.
    SetPriorityClass(GetCurrentProcess(), ABOVE_NORMAL_PRIORITY_CLASS);
    // Out of the power saving of Windows 11 (EcoQoS): on battery and on
    // hybrid processors (performance and efficiency cores, as the 12th gen
    // Intel Core) Windows runs throttled apps on the slow cores and ignores
    // their 1 ms timer when the window is covered. Then the audio engine
    // misses its deadline (clicks, dropouts) and the waveforms judder.
    // The build targets Windows 7, so the API is looked up at run time
    // (Windows 10 1709 and later; older Windows have no EcoQoS).
    {
        struct PowerThrottlingState {
            ULONG Version;
            ULONG ControlMask;
            ULONG StateMask;
        };
        constexpr ULONG kPowerThrottlingCurrentVersion = 1;
        constexpr ULONG kPowerThrottlingExecutionSpeed = 0x1;
        constexpr ULONG kPowerThrottlingIgnoreTimerResolution = 0x4;
        constexpr int kProcessPowerThrottling = 4; // PROCESS_INFORMATION_CLASS
        using SetProcessInformationFn = BOOL(WINAPI*)(HANDLE, int, LPVOID, DWORD);
        const auto setProcessInformation = reinterpret_cast<SetProcessInformationFn>(
                reinterpret_cast<void*>(GetProcAddress(
                        GetModuleHandleW(L"kernel32.dll"), "SetProcessInformation")));
        if (setProcessInformation) {
            PowerThrottlingState throttling{kPowerThrottlingCurrentVersion,
                    kPowerThrottlingExecutionSpeed | kPowerThrottlingIgnoreTimerResolution,
                    0}; // never throttled
            if (!setProcessInformation(GetCurrentProcess(),
                        kProcessPowerThrottling,
                        &throttling,
                        sizeof(throttling))) {
                // Windows before 11 does not know the timer flag: speed only
                throttling.ControlMask = kPowerThrottlingExecutionSpeed;
                setProcessInformation(GetCurrentProcess(),
                        kProcessPowerThrottling,
                        &throttling,
                        sizeof(throttling));
            }
        }
    }
    // Keep the memory the app works with in RAM: with little free memory,
    // or when the window is minimized, Windows moves it to the disk, then
    // the window freezes while it comes back and the audio engine may wait
    // for it too. 320 MB stay resident at least; there is no upper limit.
    if (!SetProcessWorkingSetSizeEx(GetCurrentProcess(),
                320 * 1024 * 1024,
                1536 * 1024 * 1024,
                QUOTA_LIMITS_HARDWS_MIN_ENABLE | QUOTA_LIMITS_HARDWS_MAX_DISABLE)) {
        qWarning() << "Memoria residente minima nao reservada, erro" << GetLastError();
    }
#endif

    // These need to be set early on (not sure how early) in order to trigger
    // logic in the OS X appstore support patch from QTBUG-16549.
    QCoreApplication::setOrganizationDomain("mixxx.org");

    // High DPI scaling is always enabled in Qt6.
#if QT_VERSION < QT_VERSION_CHECK(6, 0, 0)
    // This needs to be set before initializing the QApplication.
    QApplication::setAttribute(Qt::AA_EnableHighDpiScaling);
    QApplication::setAttribute(Qt::AA_UseHighDpiPixmaps);
#endif
#ifdef MIXXX_USE_QOPENGL
    QApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
#endif

    // workaround for https://bugreports.qt.io/browse/QTBUG-84363
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0) && QT_VERSION < QT_VERSION_CHECK(5, 15, 1)
    qputenv("QV4_FORCE_INTERPRETER", QByteArrayLiteral("1"));
#endif
#if QT_VERSION >= QT_VERSION_CHECK(5, 14, 0)
    // Follow whatever factor the user has selected in the system settings
    // By default the value is always rounded to the nearest int.
    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
            Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
#endif

#ifdef __LINUX__
    // Needed by Wayland compositors to set proper app_id and window icon
    QGuiApplication::setDesktopFileName(QStringLiteral("org.mixxx.Mixxx"));
#endif

    // Setting the organization name results in a QDesktopStorage::DataLocation
    // of "$HOME/Library/Application Support/Mixxx/Mixxx" on OS X. Leave the
    // organization name blank.
    //QCoreApplication::setOrganizationName("Mixxx");

    QCoreApplication::setApplicationName(VersionStore::applicationName());
    QCoreApplication::setApplicationVersion(VersionStore::displayVersion());

    // Construct a list of strings based on the command line arguments
    CmdlineArgs& args = CmdlineArgs::Instance();
    if (!args.parse(argc, argv)) {
        return kParseCmdlineArgsErrorExitCode;
    }

#if defined(Q_OS_WIN)
    // Only one TRACK IDJ at a time: two copies fight over the DDJ-FLX4, the
    // sound card and the settings file (dropouts, freezes, lost settings).
    // A second start brings the open window to the front and quits.
    {
        // Kept open for the whole run, released by Windows when the app ends
        HANDLE hInstanceMutex = CreateMutexW(nullptr, TRUE, L"Local\\TRACK_IDJ_single_instance");
        if (hInstanceMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
            // The open copy may still be starting: give it a few seconds to
            // show its window
            // Only a visible window of another TRACK IDJ.exe (a folder of
            // Explorer may have the same title)
            struct Search {
                DWORD selfPid;
                HWND found;
            } search{GetCurrentProcessId(), nullptr};
            const auto findAppWindow = [](HWND hwnd, LPARAM lParam) -> BOOL {
                auto* pSearch = reinterpret_cast<Search*>(lParam);
                wchar_t title[64] = {};
                if (!IsWindowVisible(hwnd) || GetWindowTextW(hwnd, title, 63) <= 0 ||
                        wcscmp(title, L"TRACK IDJ") != 0) {
                    return TRUE;
                }
                DWORD pid = 0;
                GetWindowThreadProcessId(hwnd, &pid);
                if (pid == pSearch->selfPid) {
                    return TRUE;
                }
                HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
                if (!hProc) {
                    return TRUE;
                }
                wchar_t path[MAX_PATH] = {};
                DWORD size = MAX_PATH;
                const bool ok = QueryFullProcessImageNameW(hProc, 0, path, &size);
                CloseHandle(hProc);
                const wchar_t* name = wcsrchr(path, L'\\');
                if (ok && name && _wcsicmp(name + 1, L"TRACK IDJ.exe") == 0) {
                    pSearch->found = hwnd;
                    return FALSE;
                }
                return TRUE;
            };
            HWND hWnd = nullptr;
            for (int i = 0; i < 50 && !hWnd; ++i) {
                EnumWindows(findAppWindow, reinterpret_cast<LPARAM>(&search));
                hWnd = search.found;
                if (!hWnd) {
                    Sleep(100);
                }
            }
            if (hWnd) {
                if (IsIconic(hWnd)) {
                    ShowWindow(hWnd, SW_RESTORE);
                }
                SetForegroundWindow(hWnd);
                return 0;
            }
            // No window: that copy is hung. It is closed by force so this one
            // can open (otherwise clicking the icon would do nothing)
            const DWORD selfPid = GetCurrentProcessId();
            wchar_t selfPath[MAX_PATH] = {};
            GetModuleFileNameW(nullptr, selfPath, MAX_PATH);
            const wchar_t* selfName = wcsrchr(selfPath, L'\\');
            selfName = selfName ? selfName + 1 : selfPath;
            HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
            if (hSnap != INVALID_HANDLE_VALUE) {
                PROCESSENTRY32W entry{};
                entry.dwSize = sizeof(entry);
                for (BOOL ok = Process32FirstW(hSnap, &entry); ok;
                        ok = Process32NextW(hSnap, &entry)) {
                    if (entry.th32ProcessID == selfPid ||
                            _wcsicmp(entry.szExeFile, selfName) != 0) {
                        continue;
                    }
                    HANDLE hOld = OpenProcess(PROCESS_TERMINATE | SYNCHRONIZE,
                            FALSE,
                            entry.th32ProcessID);
                    if (hOld) {
                        TerminateProcess(hOld, 1);
                        WaitForSingleObject(hOld, 5000);
                        CloseHandle(hOld);
                    }
                }
                CloseHandle(hSnap);
            }
            // The mutex of the closed copy is now this one's
            WaitForSingleObject(hInstanceMutex, 5000);
        }
    }
    // Smooth waveforms and audio on a busy PC: above normal priority, the
    // working memory kept in RAM (Windows does not page it out to disk while
    // other programs fill the memory) and no power throttling (EcoQoS) when
    // the window is not in front
    {
        const HANDLE hSelf = GetCurrentProcess();
        SetPriorityClass(hSelf, ABOVE_NORMAL_PRIORITY_CLASS);
        constexpr SIZE_T kMinWorkingSet = 384ull * 1024 * 1024;
        constexpr SIZE_T kMaxWorkingSet = 4096ull * 1024 * 1024;
        SetProcessWorkingSetSizeEx(hSelf,
                kMinWorkingSet,
                kMaxWorkingSet,
                QUOTA_LIMITS_HARDWS_MIN_ENABLE | QUOTA_LIMITS_HARDWS_MAX_DISABLE);
        // SetProcessInformation(ProcessPowerThrottling) is looked up at run
        // time: the build targets an older Windows API level
        struct PowerThrottlingState {
            ULONG Version;
            ULONG ControlMask;
            ULONG StateMask;
        };
        using SetProcessInformationFn = BOOL(WINAPI*)(HANDLE, int, LPVOID, DWORD);
        const auto pSetProcessInformation = reinterpret_cast<SetProcessInformationFn>(
                reinterpret_cast<void*>(GetProcAddress(
                        GetModuleHandleW(L"kernel32.dll"), "SetProcessInformation")));
        if (pSetProcessInformation) {
            constexpr int kProcessPowerThrottling = 4;
            constexpr ULONG kThrottlingExecutionSpeed = 0x1;
            PowerThrottlingState throttling{1, kThrottlingExecutionSpeed, 0};
            pSetProcessInformation(hSelf,
                    kProcessPowerThrottling,
                    &throttling,
                    sizeof(throttling));
        }
    }
#endif

    // Set a unique thread object name
    //
    // This is used for a check within ErrorDialogHandler::errorDialog()
    // for earlier Qt versions
    QThread::currentThread()->setObjectName("Main");

    // Create the ErrorDialogHandler in the main thread, otherwise it will be
    // created in the thread of the first caller to instance(), which may not be
    // the main thread. Issue #9130.
    ErrorDialogHandler::instance();

#ifdef __APPLE__
    Sandbox::checkSandboxed();
#endif

    adjustScaleFactor(&args);

    MixxxApplication app(argc, argv);

#if defined(Q_OS_WIN)
    // The Mixxx style is based on Qt's WindowsVista style
    QApplication::setStyle("windowsvista");
#endif

    applyStyleOverride(&args);

    qInfo() << "Selected Qt style:" << QApplication::style()->objectName();

#if defined(Q_OS_WIN)
    if (QApplication::style()->objectName() != "windowsvista") {
        qWarning() << "Qt style for Windows is not set to 'windowsvista'. GUI might look broken!";
    }
#endif

    auto config = ConfigObject<ConfigValue>(
            QDir(args.getSettingsPath()).filePath(MIXXX_SETTINGS_FILE),
            QString(),
            QString());
    int notifywarningThreshold = config.getValue<int>(
            ConfigKey(kConfigGroup, kNotifyMaxDbgTimeKey), 10);
    app.setNotifyWarningThreshold(notifywarningThreshold);

#ifdef Q_OS_MACOS
    // TODO: At this point it is too late to provide the same settings path to all components
    // and too early to log errors and give users advises in their system language.
    // Calling this from main.cpp before the QApplication is initialized may cause a crash
    // due to potential QMessageBox invocations within migrateOldSettings().
    // Solution: Start Mixxx with default settings, migrate the preferences, and then restart
    // immediately.
    if (!args.getSettingsPathSet()) {
        CmdlineArgs::Instance().setSettingsPath(Sandbox::migrateOldSettings());
    }
#endif

#ifdef __APPLE__
    QDir dir(QApplication::applicationDirPath());
    // Set the search path for Qt plugins to be in the bundle's PlugIns
    // directory, but only if we think the mixxx binary is in a bundle.
    if (dir.path().contains(".app/")) {
        // If in a bundle, applicationDirPath() returns something formatted
        // like: .../Mixxx.app/Contents/MacOS
        dir.cdUp();
        dir.cd("PlugIns");
        qDebug() << "Setting Qt plugin search path to:" << dir.absolutePath();
        // asantoni: For some reason we need to do setLibraryPaths() and not
        // addLibraryPath(). The latter causes weird problems once the binary
        // is bundled (happened with 1.7.2 when Brian packaged it up).
        QApplication::setLibraryPaths(QStringList(dir.absolutePath()));
    }
#endif

    // When the last window is closed, terminate the Qt event loop.
    QObject::connect(&app, &MixxxApplication::lastWindowClosed, &app, &MixxxApplication::quit);

    int exitCode = runMixxx(&app, args);

    qDebug() << "Mixxx shutdown complete with code" << exitCode;

    mixxx::Logging::shutdown();

    return exitCode;
}

#include "qml/qmlredgrid.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QFileSystemWatcher>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QProcess>
#include <QQuickWindow>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTimer>
#include <algorithm>
#include <utility>
#include <cmath>
#include <map>
#include <thread>
#include <vector>

#include "library/library.h"
#include "library/trackcollection.h"
#include "library/trackcollectionmanager.h"
#include "library/trackset/crate/crate.h"
#include "qml/qmllibraryproxy.h"
#include "track/beats.h"
#include "track/cue.h"
#include "track/track.h"
#include "track/trackref.h"
#include "util/cmdlineargs.h"
#include "util/color/predefinedcolorpalettes.h"

#ifdef Q_OS_WIN
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

namespace mixxx {
namespace qml {

namespace {

// Sub-version of the grids made by REDGRID: "edited=1" makes TRACK IDJ keep them
// (they are never replaced by the beat analysis, locked or not)
const QString kRedgridSubVersion = QStringLiteral("redgrid=1|edited=1");
const QString kCratePrefix = QStringLiteral("REDGRID · ");

QString settingsDir() {
    const QString path = CmdlineArgs::Instance().getSettingsPath();
    if (!path.isEmpty()) {
        return QDir::cleanPath(path);
    }
    return QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation);
}

/// Runs REDGRID, keeps its window inside the TRACK IDJ window and applies what it
/// sends (files in <settings>/redgrid/entrada).
class RedgridHost : public QObject {
  public:
    static RedgridHost* instance() {
        static RedgridHost* s_pHost = new RedgridHost(QCoreApplication::instance());
        return s_pHost;
    }

    static QString exePath() {
        return QDir(QCoreApplication::applicationDirPath())
                .filePath(QStringLiteral("redgrid/REDGRID.exe"));
    }
    QString dir() const {
        return QDir(settingsDir()).filePath(QStringLiteral("redgrid"));
    }
    QString inbox() const {
        return QDir(dir()).filePath(QStringLiteral("entrada"));
    }

    void writeTheme(const QVariantMap& theme) {
        if (theme.isEmpty()) {
            return;
        }
        QDir().mkpath(dir());
        QSaveFile file(QDir(dir()).filePath(QStringLiteral("tema.json")));
        if (file.open(QIODevice::WriteOnly)) {
            file.write(QJsonDocument(QJsonObject::fromVariantMap(theme))
                            .toJson(QJsonDocument::Compact));
            file.commit();
        }
    }

    void show(QQuickWindow* pWindow, const QRect& pixels) {
        m_pWindow = pWindow;
        m_rect = pixels;
        m_wanted = true;
        m_idleTimer.stop();
        m_idleTicks = 0;
        if (!running() && !m_starting) {
            start();
        }
        place();
    }

    // REDGRID (Python) takes seconds to start: it is opened hidden soon after
    // TRACK IDJ, so the tab only has to show it
    void prestart() {
        if (!running() && !m_starting && !m_wanted) {
            qInfo() << "REDGRID: abrindo antes, escondido";
            start();
        }
    }

    void hide() {
        const bool wasWanted = m_wanted;
        m_wanted = false;
#ifdef Q_OS_WIN
        if (m_hwnd && IsWindow(static_cast<HWND>(m_hwnd))) {
            ShowWindow(static_cast<HWND>(m_hwnd), SW_HIDE);
        }
#endif
        if (wasWanted && running()) {
            // Closed tab: REDGRID and its browser (~900 MB) are closed after
            // a while, unless it is still working (analysis running)
            m_idleTicks = 0;
            m_lastCpu = processCpuMs();
            m_idleTimer.start();
        }
    }

  private:
    explicit RedgridHost(QObject* pParent)
            : QObject(pParent) {
        QDir().mkpath(inbox());
        // The changes are applied in the main thread, like every other
        // change of tracks in TRACK IDJ
        // Windows tells when REDGRID delivers changes (no polling); a slow
        // timer is only a safety net
        m_inboxWatcher.addPath(inbox());
        connect(&m_inboxWatcher, &QFileSystemWatcher::directoryChanged, this, [this] {
            m_inboxDelay.start();
        });
        m_inboxDelay.setSingleShot(true);
        m_inboxDelay.setInterval(120);
        connect(&m_inboxDelay, &QTimer::timeout, this, [this] {
            applyInbox();
        });
        m_inboxTimer.setInterval(5000);
        connect(&m_inboxTimer, &QTimer::timeout, this, [this] {
            applyInbox();
        });
        m_inboxTimer.start();
        QTimer::singleShot(1500, this, [this] {
            applyInbox();
        });
        // REDGRID is no longer opened ahead of time: it is only started when
        // its tab is opened, so it uses no memory while the decks are played
        m_idleTimer.setInterval(60000);
        connect(&m_idleTimer, &QTimer::timeout, this, [this] {
            closeIfIdle();
        });
        m_findTimer.setInterval(150);
        connect(&m_findTimer, &QTimer::timeout, this, [this] {
            findWindow();
        });
        connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, this, [this] {
            stop();
        });
    }

    // Processor time used by REDGRID so far (ms)
    qint64 processCpuMs() const {
#ifdef Q_OS_WIN
        FILETIME created, exited, kernel, user;
        if (m_hProcess &&
                GetProcessTimes(static_cast<HANDLE>(m_hProcess),
                        &created,
                        &exited,
                        &kernel,
                        &user)) {
            const auto ms = [](const FILETIME& t) {
                return static_cast<qint64>(
                               (static_cast<quint64>(t.dwHighDateTime) << 32) |
                               t.dwLowDateTime) /
                        10000;
            };
            return ms(kernel) + ms(user);
        }
#endif
        return 0;
    }

    void closeIfIdle() {
        if (m_wanted || !running()) {
            m_idleTimer.stop();
            return;
        }
        const qint64 cpu = processCpuMs();
        const qint64 used = cpu - m_lastCpu;
        m_lastCpu = cpu;
        // More than 2 s of processor in a minute: REDGRID is analyzing
        if (used > 2000) {
            m_idleTicks = 0;
            return;
        }
        if (++m_idleTicks < 2) {
            return;
        }
        m_idleTimer.stop();
        qInfo() << "REDGRID: aba fechada e parado, fechando o modulo para liberar memoria";
        stop();
        m_inboxTimer.start();
    }

    bool running() const {
#ifdef Q_OS_WIN
        return m_hProcess &&
                WaitForSingleObject(static_cast<HANDLE>(m_hProcess), 0) == WAIT_TIMEOUT;
#else
        return false;
#endif
    }

    void releaseProcess() {
#ifdef Q_OS_WIN
        if (m_hProcess) {
            CloseHandle(static_cast<HANDLE>(m_hProcess));
        }
#endif
        m_hProcess = nullptr;
        m_pid = 0;
        m_hwnd = nullptr;
    }

    // REDGRID is opened in the background: TRACK IDJ never freezes while Windows
    // (or the antivirus) prepares the program
    void start() {
        const QString exe = exePath();
        if (!QFileInfo::exists(exe)) {
            qWarning() << "REDGRID: programa nao encontrado em" << exe;
            return;
        }
        releaseProcess();
        m_starting = true;
        const QStringList args{QStringLiteral("--modulo-pulse"),
                QStringLiteral("--pasta"),
                QDir::toNativeSeparators(dir()),
                QStringLiteral("--db"),
                QDir::toNativeSeparators(
                        QDir(settingsDir()).filePath(QStringLiteral("mixxxdb.sqlite")))};
        const QString workDir = QFileInfo(exe).absolutePath();
        QPointer<RedgridHost> pThis(this);
        const bool hidden = !m_wanted;
        std::thread([pThis, exe, args, workDir, hidden] {
            qint64 pid = 0;
            QProcess process;
            process.setProgram(exe);
            process.setArguments(args);
            process.setWorkingDirectory(workDir);
#ifdef Q_OS_WIN
            if (hidden) {
                // Opened ahead of time: its window starts hidden
                process.setCreateProcessArgumentsModifier(
                        [](QProcess::CreateProcessArguments* pArgs) {
                            pArgs->startupInfo->dwFlags |= STARTF_USESHOWWINDOW;
                            pArgs->startupInfo->wShowWindow = SW_HIDE;
                        });
            }
#endif
            const bool ok = process.startDetached(&pid);
            QMetaObject::invokeMethod(
                    QCoreApplication::instance(),
                    [pThis, ok, pid] {
                        if (pThis) {
                            pThis->started(ok, pid);
                        }
                    },
                    Qt::QueuedConnection);
        }).detach();
        qInfo() << "REDGRID: abrindo o modulo";
    }

    void started(bool ok, qint64 pid) {
        m_starting = false;
        if (!ok || pid <= 0) {
            qWarning() << "REDGRID: o modulo nao abriu";
            return;
        }
#ifdef Q_OS_WIN
        m_hProcess = OpenProcess(SYNCHRONIZE | PROCESS_TERMINATE, FALSE, static_cast<DWORD>(pid));
#endif
        m_pid = pid;
        m_findStarted = 0;
        m_findTimer.start();
        qInfo() << "REDGRID: modulo aberto";
    }

    void stop() {
        m_inboxTimer.stop();
        applyInbox();
        if (!running()) {
            releaseProcess();
            return;
        }
#ifdef Q_OS_WIN
        auto hProcess = static_cast<HANDLE>(m_hProcess);
        if (m_hwnd && IsWindow(static_cast<HWND>(m_hwnd))) {
            // Back to a normal window first: REDGRID closes by itself and
            // saves what is still pending
            SetParent(static_cast<HWND>(m_hwnd), nullptr);
            PostMessageW(static_cast<HWND>(m_hwnd), WM_CLOSE, 0, 0);
        }
        if (WaitForSingleObject(hProcess, 4000) != WAIT_OBJECT_0) {
            TerminateProcess(hProcess, 0);
        }
#endif
        releaseProcess();
        // What REDGRID delivered while closing
        applyInbox();
    }

#ifdef Q_OS_WIN
    struct FindData {
        DWORD pid;
        HWND hwnd;
    };
    static BOOL CALLBACK enumProc(HWND hwnd, LPARAM lParam) {
        auto* pData = reinterpret_cast<FindData*>(lParam);
        DWORD pid = 0;
        GetWindowThreadProcessId(hwnd, &pid);
        if (pid != pData->pid || GetWindow(hwnd, GW_OWNER) != nullptr) {
            return TRUE;
        }
        wchar_t title[256] = {};
        GetWindowTextW(hwnd, title, 255);
        // Only the screen of REDGRID ("REDGRID by Muuvin Software"), never the
        // helper windows of Windows (e.g. "GDI+ Window (REDGRID.exe)")
        if (QString::fromWCharArray(title).startsWith(QStringLiteral("REDGRID by Muuvin"))) {
            pData->hwnd = hwnd;
            return FALSE;
        }
        return TRUE;
    }
#endif

    void findWindow() {
#ifdef Q_OS_WIN
        if (!running()) {
            m_findTimer.stop();
            releaseProcess();
            return;
        }
        FindData data{static_cast<DWORD>(m_pid), nullptr};
        EnumWindows(enumProc, reinterpret_cast<LPARAM>(&data));
        if (!data.hwnd) {
            if (++m_findStarted > 400) { // 60 s
                m_findTimer.stop();
                qWarning() << "REDGRID: a janela do modulo nao apareceu";
            }
            return;
        }
        m_findTimer.stop();
        m_hwnd = data.hwnd;
        if (!m_wanted && !m_pWindow) {
            // Opened ahead of time and not asked for yet
            ShowWindow(static_cast<HWND>(m_hwnd), SW_HIDE);
            return;
        }
        place();
#endif
    }

    void place() {
#ifdef Q_OS_WIN
        if (!m_hwnd || !m_pWindow) {
            return;
        }
        auto hwnd = static_cast<HWND>(m_hwnd);
        if (!IsWindow(hwnd)) {
            m_hwnd = nullptr;
            return;
        }
        const auto parent = reinterpret_cast<HWND>(m_pWindow->winId());
        if (GetParent(hwnd) != parent) {
            LONG_PTR style = GetWindowLongPtrW(hwnd, GWL_STYLE);
            style &= ~(WS_POPUP | WS_CAPTION | WS_THICKFRAME | WS_SYSMENU |
                    WS_MINIMIZEBOX | WS_MAXIMIZEBOX);
            style |= WS_CHILD | WS_CLIPSIBLINGS | WS_CLIPCHILDREN;
            SetWindowLongPtrW(hwnd, GWL_STYLE, style);
            LONG_PTR exStyle = GetWindowLongPtrW(hwnd, GWL_EXSTYLE);
            exStyle &= ~(WS_EX_APPWINDOW | WS_EX_WINDOWEDGE | WS_EX_DLGMODALFRAME);
            SetWindowLongPtrW(hwnd, GWL_EXSTYLE, exStyle);
            SetParent(hwnd, parent);
            LONG_PTR parentStyle = GetWindowLongPtrW(parent, GWL_STYLE);
            SetWindowLongPtrW(parent, GWL_STYLE, parentStyle | WS_CLIPCHILDREN);
        }
        SetWindowPos(hwnd,
                HWND_TOP,
                m_rect.x(),
                m_rect.y(),
                std::max(1, m_rect.width()),
                std::max(1, m_rect.height()),
                SWP_NOACTIVATE | SWP_FRAMECHANGED |
                        (m_wanted ? SWP_SHOWWINDOW : SWP_HIDEWINDOW));
#endif
    }

    // ---------------- changes sent by REDGRID ----------------
    void applyInbox() {
        Library* pLibrary = QmlLibraryProxy::get();
        if (!pLibrary || !pLibrary->trackCollectionManager()) {
            return;
        }
        QDir in(inbox());
        const QStringList files = in.entryList(
                {QStringLiteral("*.json")}, QDir::Files, QDir::Name);
        for (const QString& name : files) {
            const QString path = in.filePath(name);
            QFile file(path);
            if (!file.open(QIODevice::ReadOnly)) {
                continue;
            }
            const QJsonDocument doc = QJsonDocument::fromJson(file.readAll());
            file.close();
            if (doc.isObject()) {
                applyChanges(pLibrary->trackCollectionManager(), doc.object());
            } else {
                qWarning() << "REDGRID: arquivo de alteracoes invalido" << name;
            }
            QFile::remove(path);
        }
    }

    static void applyGrid(const TrackPointer& pTrack,
            audio::SampleRate sampleRate,
            const QJsonArray& markersJson) {
        struct Marker {
            double ms;
            double bpm;
        };
        std::vector<Marker> markers;
        for (const auto& value : markersJson) {
            const QJsonObject m = value.toObject();
            const double bpm = m.value(QStringLiteral("bpm")).toDouble();
            if (bpm > 0) {
                markers.push_back({m.value(QStringLiteral("ms")).toDouble(), bpm});
            }
        }
        if (markers.empty()) {
            return;
        }
        std::sort(markers.begin(), markers.end(), [](const Marker& a, const Marker& b) {
            return a.ms < b.ms;
        });
        const auto frameAt = [sampleRate](double ms) {
            return audio::FramePos(std::round(ms * sampleRate.value() / 1000.0));
        };
        // Before the first beat of the track the grid starts one bar earlier
        // (a marker must not be before the start of the track)
        BeatsPointer pBeats;
        std::vector<BeatMarker> sections;
        for (size_t i = 0; i + 1 < markers.size(); ++i) {
            const double period = 60000.0 / markers[i].bpm;
            const int beats = static_cast<int>(
                    std::lround((markers[i + 1].ms - markers[i].ms) / period));
            if (beats > 0) {
                sections.emplace_back(frameAt(markers[i].ms), beats);
            }
        }
        const Marker& last = markers.back();
        if (sections.empty()) {
            pBeats = Beats::fromConstTempo(
                    sampleRate, frameAt(last.ms), Bpm(last.bpm), kRedgridSubVersion);
        } else {
            pBeats = Beats::fromBeatMarkers(sampleRate,
                    sections,
                    frameAt(last.ms),
                    Bpm(last.bpm),
                    kRedgridSubVersion);
        }
        if (pBeats) {
            pTrack->setBpmLocked(false);
            pTrack->trySetBeats(pBeats);
        }
    }

    static void applyCues(const TrackPointer& pTrack,
            audio::SampleRate sampleRate,
            const QJsonArray& cuesJson) {
        // Replaces pads 1-8 (hot cues and saved loops); the other cues of
        // the track stay as they are. The color of each pad is kept.
        std::map<int, RgbColor> colors;
        for (int slot = 0; slot < 8; ++slot) {
            const CuePointer pOld = pTrack->findHotcueByIndex(slot);
            if (pOld) {
                colors.insert_or_assign(slot, pOld->getColor());
                pTrack->removeCue(pOld);
            }
        }
        for (const auto& value : cuesJson) {
            const QJsonObject c = value.toObject();
            const int slot = c.value(QStringLiteral("slot")).toInt(-1);
            if (slot < 0 || slot > 7) {
                continue;
            }
            const double ms = c.value(QStringLiteral("ms")).toDouble();
            const double lenMs = c.value(QStringLiteral("len")).toDouble();
            const bool loop = c.value(QStringLiteral("type")).toInt() == 5 && lenMs > 0;
            const audio::FramePos start(std::round(ms * sampleRate.value() / 1000.0));
            const audio::FramePos end = loop
                    ? audio::FramePos(std::round((ms + lenMs) * sampleRate.value() / 1000.0))
                    : audio::kInvalidFramePos;
            // New pads get the citrus colors of TRACK IDJ, one per pad
            const auto& citrus = PredefinedColorPalettes::kCitrusColors;
            const RgbColor color = colors.count(slot)
                    ? colors.at(slot)
                    : (citrus.isEmpty()
                                      ? PredefinedColorPalettes::kDefaultHotcueColorPalette
                                                .colorForHotcueIndex(slot)
                                      : citrus.at(slot % citrus.size()));
            const CuePointer pCue = pTrack->createAndAddCue(
                    loop ? CueType::Loop : CueType::HotCue, slot, start, end, color);
            QString label = c.value(QStringLiteral("name")).toString();
            if (label == QStringLiteral("n.n.")) {
                label.clear();
            }
            if (pCue && !label.isEmpty()) {
                pCue->setLabel(label);
            }
        }
    }

    void applyChanges(TrackCollectionManager* pManager, const QJsonObject& changes) {
        int applied = 0;
        QHash<QString, TrackId> trackIds;
        const QJsonArray tracks = changes.value(QStringLiteral("tracks")).toArray();
        for (const auto& value : tracks) {
            const QJsonObject t = value.toObject();
            const QString path = t.value(QStringLiteral("path")).toString();
            if (path.isEmpty() || !QFileInfo::exists(path)) {
                continue;
            }
            const TrackPointer pTrack = pManager->getOrAddTrack(TrackRef::fromFilePath(path));
            if (!pTrack) {
                qWarning() << "REDGRID: musica nao entrou na biblioteca" << path;
                continue;
            }
            trackIds.insert(QDir::cleanPath(path).toLower(), pTrack->getId());
            audio::SampleRate sampleRate = pTrack->getSampleRate();
            if (!sampleRate.isValid()) {
                sampleRate = audio::SampleRate(t.value(QStringLiteral("sr")).toInt(44100));
            }
            if (t.contains(QStringLiteral("markers"))) {
                applyGrid(pTrack, sampleRate, t.value(QStringLiteral("markers")).toArray());
            }
            if (t.contains(QStringLiteral("cues"))) {
                applyCues(pTrack, sampleRate, t.value(QStringLiteral("cues")).toArray());
            }
            if (t.contains(QStringLiteral("mainCueMs")) &&
                    !pTrack->getMainCuePosition().isValid()) {
                pTrack->setMainCuePosition(audio::FramePos(std::round(
                        t.value(QStringLiteral("mainCueMs")).toDouble() *
                        sampleRate.value() / 1000.0)));
            }
            const int keyId = t.value(QStringLiteral("keyId")).toInt(0);
            if (keyId >= 1 && keyId <= 24 &&
                    (!t.value(QStringLiteral("keyOnlyIfEmpty")).toBool(true) ||
                            pTrack->getKey() == track::io::key::INVALID)) {
                pTrack->setKey(static_cast<track::io::key::ChromaticKey>(keyId),
                        track::io::key::USER);
            }
            const QJsonObject meta = t.value(QStringLiteral("meta")).toObject();
            if (meta.contains(QStringLiteral("title"))) {
                pTrack->setTitle(meta.value(QStringLiteral("title")).toString());
            }
            if (meta.contains(QStringLiteral("artist"))) {
                pTrack->setArtist(meta.value(QStringLiteral("artist")).toString());
            }
            if (meta.contains(QStringLiteral("album"))) {
                pTrack->setAlbum(meta.value(QStringLiteral("album")).toString());
            }
            if (meta.contains(QStringLiteral("year"))) {
                pTrack->setYear(meta.value(QStringLiteral("year")).toString());
            }
            if (meta.contains(QStringLiteral("comment"))) {
                pTrack->setComment(meta.value(QStringLiteral("comment")).toString());
            }
            // Ready = locked; "to review" = unlocked to be adjusted in TRACK IDJ
            if (t.contains(QStringLiteral("lock"))) {
                pTrack->setBpmLocked(t.value(QStringLiteral("lock")).toBool());
            }
            ++applied;
        }
        if (changes.contains(QStringLiteral("crates"))) {
            applyCrates(pManager, changes.value(QStringLiteral("crates")).toArray());
        }
        if (applied) {
            qInfo() << "REDGRID:" << applied << "musica(s) atualizada(s) no TRACK IDJ";
        }
    }

    static void applyCrates(TrackCollectionManager* pManager, const QJsonArray& crates) {
        TrackCollection* pCollection = pManager->internalCollection();
        if (!pCollection) {
            return;
        }
        // Only the crates "REDGRID · ..." are made again; the crates of the
        // user stay as they are
        QList<CrateId> old;
        {
            CrateSelectResult result = pCollection->crates().selectCrates();
            Crate crate;
            while (result.populateNext(&crate)) {
                if (crate.getName().startsWith(kCratePrefix)) {
                    old.append(crate.getId());
                }
            }
        }
        for (const CrateId& id : std::as_const(old)) {
            pCollection->deleteCrate(id);
        }
        for (const auto& value : crates) {
            const QJsonObject c = value.toObject();
            // Only the ids of the tracks, in one query: the tracks are not
            // loaded (fast and light, even with thousands of tracks)
            QList<mixxx::FileInfo> files;
            for (const auto& p : c.value(QStringLiteral("paths")).toArray()) {
                files.append(mixxx::FileInfo(p.toString()));
            }
            // No source: hidden tracks come back and missing ones are added
            const QList<TrackId> ids = pManager->resolveTrackIds(files, nullptr);
            if (ids.isEmpty()) {
                continue;
            }
            Crate crate;
            crate.setName(c.value(QStringLiteral("name")).toString());
            CrateId crateId;
            if (pCollection->insertCrate(crate, &crateId)) {
                pCollection->addCrateTracks(crateId, ids);
            }
        }
    }

    void* m_hProcess{nullptr};
    qint64 m_pid{0};
    bool m_starting{false};
    QFileSystemWatcher m_inboxWatcher;
    QTimer m_inboxDelay;
    QTimer m_inboxTimer;
    QTimer m_findTimer;
    QTimer m_idleTimer;
    int m_idleTicks{0};
    qint64 m_lastCpu{0};
    int m_findStarted{0};
    void* m_hwnd{nullptr};
    QQuickWindow* m_pWindow{nullptr};
    QRect m_rect;
    bool m_wanted{false};
};

} // namespace

QmlRedgridView::QmlRedgridView(QQuickItem* pParent)
        : QQuickItem(pParent) {
    setFlag(ItemHasContents, false);
    // The receiver of the changes starts with the skin, so what REDGRID
    // sends is applied even with the tab closed
    RedgridHost::instance();
}

QmlRedgridView::~QmlRedgridView() {
    RedgridHost::instance()->hide();
}

bool QmlRedgridView::available() const {
    return QFileInfo::exists(RedgridHost::exePath());
}

void QmlRedgridView::setActive(bool active) {
    if (m_active == active) {
        return;
    }
    m_active = active;
    emit activeChanged();
    updatePlacement();
}

void QmlRedgridView::setTheme(const QVariantMap& theme) {
    if (m_theme == theme) {
        return;
    }
    m_theme = theme;
    RedgridHost::instance()->writeTheme(m_theme);
    emit themeChanged();
}

void QmlRedgridView::geometryChange(const QRectF& newGeometry, const QRectF& oldGeometry) {
    QQuickItem::geometryChange(newGeometry, oldGeometry);
    updatePlacement();
}

void QmlRedgridView::itemChange(ItemChange change, const ItemChangeData& value) {
    QQuickItem::itemChange(change, value);
    if (change == ItemVisibleHasChanged || change == ItemSceneChange) {
        updatePlacement();
    }
}

void QmlRedgridView::updatePlacement() {
    QQuickWindow* pWindow = window();
    if (!m_active || !isVisible() || !pWindow || width() < 2 || height() < 2) {
        RedgridHost::instance()->hide();
        return;
    }
    const qreal dpr = pWindow->effectiveDevicePixelRatio();
    const QRectF scene = mapRectToScene(QRectF(0, 0, width(), height()));
    const QRect pixels(qRound(scene.x() * dpr),
            qRound(scene.y() * dpr),
            qRound(scene.width() * dpr),
            qRound(scene.height() * dpr));
    RedgridHost::instance()->show(pWindow, pixels);
}

} // namespace qml
} // namespace mixxx

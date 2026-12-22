#include "sources/soundsourcetrackidjstems.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMutex>
#include <QMutexLocker>
#include <QProcess>
#include <QSaveFile>
#include <QSet>
#include <algorithm>
#include <cmath>

#include "sources/soundsourceflac.h"
#include "util/cmdlineargs.h"
#include "util/logger.h"
#include "util/sample.h"

namespace mixxx {

namespace {

const Logger kLogger("TrackIdjStems");

const QString kStemNames[SoundSourceTrackIdjStems::kStemCount] = {
        QStringLiteral("drums"),
        QStringLiteral("bass"),
        QStringLiteral("other"),
        QStringLiteral("vocals"),
};

// Same version as VERSION in pulse_stems.py
constexpr int kCacheVersion = 2;
constexpr SINT kStemSampleRate = 44100;

// Offset search: +/- 4096 frames (93 ms) around a 16384 frames window
constexpr SINT kMaxOffset = 4096;
constexpr SINT kWindow = 16384;
// Below this normalized correlation the stems are not the same music
constexpr double kMinCorrelation = 0.9;

const QString kAlignFile = QStringLiteral("pulse_align.json");

QString stemsCacheRoot() {
    QString settingsPath = CmdlineArgs::Instance().getSettingsPath();
    if (settingsPath.isEmpty()) {
        return QString();
    }
    return QDir(settingsPath).filePath(QStringLiteral("stems_cache"));
}

QJsonObject readJson(const QString& path) {
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        return QJsonObject();
    }
    return QJsonDocument::fromJson(file.readAll()).object();
}

// Reads frames [start, start + count) of a stereo source as mono (L + R),
// zero outside of the source.
void readMono(SoundSource* pSource,
        SINT start,
        SINT count,
        SampleBuffer* pStereo,
        std::vector<double>* pMono,
        CSAMPLE_GAIN gain) {
    if (pStereo->size() < count * 2) {
        *pStereo = SampleBuffer(count * 2);
    }
    SampleUtil::clear(pStereo->data(), count * 2);
    const auto readable = pSource->readSampleFrames(WritableSampleFrames(
            IndexRange::forward(start, count),
            SampleBuffer::WritableSlice(pStereo->data(), count * 2)));
    const SINT first = readable.frameIndexRange().start() - start;
    const SINT frames = readable.frameIndexRange().length();
    for (SINT i = 0; i < frames; ++i) {
        (*pMono)[first + i] += gain *
                (static_cast<double>(readable.readableData()[2 * i]) +
                        readable.readableData()[2 * i + 1]);
    }
}

} // anonymous namespace

namespace {
QMutex s_requestMutex;
QSet<QString> s_requested;

QString requestKey(const QString& localFileName) {
    return QDir::toNativeSeparators(QFileInfo(localFileName).absoluteFilePath()).toLower();
}
} // namespace

// static
bool SoundSourceTrackIdjStems::isSeparationRequested(const QString& localFileName) {
    const QMutexLocker locker(&s_requestMutex);
    return s_requested.contains(requestKey(localFileName));
}

// static
QString SoundSourceTrackIdjStems::separationInProgress(int* pPercent) {
    QFile progress(QDir(CmdlineArgs::Instance().getSettingsPath())
                    .filePath(QStringLiteral("stems_ai/andamento.json")));
    if (!progress.open(QIODevice::ReadOnly)) {
        return QString();
    }
    const QJsonObject obj = QJsonDocument::fromJson(progress.readAll()).object();
    if (pPercent) {
        *pPercent = obj.value(QStringLiteral("pct")).toInt();
    }
    return obj.value(QStringLiteral("arquivo")).toString();
}

// static
void SoundSourceTrackIdjStems::requestSeparation(const QString& localFileName, bool byUser) {
    if (localFileName.isEmpty() || !findStemsDir(localFileName).isEmpty()) {
        return;
    }
    const QString serviceDir = QDir(CmdlineArgs::Instance().getSettingsPath())
                                       .filePath(QStringLiteral("stems_ai"));
    const QString script = QDir(serviceDir).filePath(QStringLiteral("separar_fila.ps1"));
    if (!QFileInfo::exists(script)) {
        return;
    }
    {
        const QMutexLocker locker(&s_requestMutex);
        const QString key = requestKey(localFileName);
        // Loading the track asks once; the menu of the library always asks
        if (s_requested.contains(key) && !byUser) {
            return;
        }
        s_requested.insert(key);
        QFile requests(QDir(serviceDir).filePath(QStringLiteral("pedidos.txt")));
        if (!requests.open(QIODevice::Append | QIODevice::Text)) {
            kLogger.warning() << "Could not write the stems request" << requests.fileName();
            return;
        }
        requests.write(QDir::fromNativeSeparators(localFileName).toUtf8() + '\n');
    }
    // A second queue exits at once when one is already running (lock file)
    QProcess::startDetached(QStringLiteral("powershell.exe"),
            {QStringLiteral("-NoProfile"),
                    QStringLiteral("-WindowStyle"),
                    QStringLiteral("Hidden"),
                    QStringLiteral("-ExecutionPolicy"),
                    QStringLiteral("Bypass"),
                    QStringLiteral("-File"),
                    script});
    kLogger.info() << "Stems pedidos ao separador:" << localFileName;
}

// static
QString SoundSourceTrackIdjStems::findStemsDir(const QString& localFileName) {
    const QString root = stemsCacheRoot();
    if (root.isEmpty() || localFileName.isEmpty()) {
        return QString();
    }
    const QFileInfo fileInfo(localFileName);
    if (!fileInfo.exists()) {
        return QString();
    }
    // Same as os.path.normcase(os.path.abspath(path)) of the service
    const QString path =
            QDir::toNativeSeparators(fileInfo.absoluteFilePath()).toLower();
    const QString raw = QStringLiteral("%1|%2|%3")
                                .arg(path)
                                .arg(fileInfo.size())
                                .arg(fileInfo.lastModified().toSecsSinceEpoch());
    const QString key = QString::fromLatin1(
            QCryptographicHash::hash(raw.toUtf8(), QCryptographicHash::Sha1)
                    .toHex()
                    .left(20));
    const QDir dir(QDir(root).filePath(key));
    if (!dir.exists()) {
        return QString();
    }
    const QJsonObject info = readJson(dir.filePath(QStringLiteral("info.json")));
    if (info.value(QStringLiteral("version")).toInt() != kCacheVersion) {
        return QString();
    }
    for (const auto& name : kStemNames) {
        if (!QFileInfo::exists(dir.filePath(name + QStringLiteral(".flac")))) {
            return QString();
        }
    }
    return dir.absolutePath();
}

SoundSourceTrackIdjStems::SoundSourceTrackIdjStems(const QUrl& url,
        const QString& stemsDir,
        SoundSourcePointer pOriginal)
        : SoundSource(url),
          m_stemsDir(stemsDir),
          m_pOriginal(std::move(pOriginal)),
          m_gain(1.0f),
          m_offset(0) {
}

SoundSourceTrackIdjStems::~SoundSourceTrackIdjStems() {
    close();
}

void SoundSourceTrackIdjStems::close() {
    for (auto& pStem : m_stems) {
        pStem->close();
    }
    m_stems.clear();
}

SoundSource::OpenResult SoundSourceTrackIdjStems::tryOpen(
        OpenMode /*mode*/,
        const OpenParams& /*params*/) {
    VERIFY_OR_DEBUG_ASSERT(m_pOriginal) {
        return OpenResult::Failed;
    }
    const auto& originalSignal = m_pOriginal->getSignalInfo();
    if (originalSignal.getSampleRate() != audio::SampleRate(kStemSampleRate)) {
        // The beatgrid and the cues are in frames of the original file
        kLogger.info() << "Stems ignored, the file is not 44.1 kHz:"
                       << getLocalFileName();
        return OpenResult::Failed;
    }

    const QDir dir(m_stemsDir);
    const QJsonObject info = readJson(dir.filePath(QStringLiteral("info.json")));
    m_gain = static_cast<CSAMPLE_GAIN>(
            info.value(QStringLiteral("gain")).toDouble(1.0));

    OpenParams stereoParams;
    stereoParams.setChannelCount(audio::ChannelCount::stereo());
    SINT stemFrames = -1;
    for (const auto& name : kStemNames) {
        auto pStem = std::make_shared<SoundSourceFLAC>(QUrl::fromLocalFile(
                dir.filePath(name + QStringLiteral(".flac"))));
        if (pStem->open(OpenMode::Strict, stereoParams) != OpenResult::Succeeded ||
                pStem->getSignalInfo().getChannelCount() !=
                        audio::ChannelCount::stereo() ||
                pStem->getSignalInfo().getSampleRate() !=
                        audio::SampleRate(kStemSampleRate)) {
            kLogger.warning() << "Failed to open the stem" << name << "in" << m_stemsDir;
            close();
            return OpenResult::Failed;
        }
        if (stemFrames < 0) {
            stemFrames = pStem->frameLength();
        } else {
            stemFrames = std::min(stemFrames, pStem->frameLength());
        }
        m_stems.push_back(std::move(pStem));
    }

    if (!measureOffset(stemFrames)) {
        close();
        return OpenResult::Failed;
    }

    initChannelCountOnce(audio::ChannelCount::stem());
    initSampleRateOnce(originalSignal.getSampleRate());
    initBitrateOnce(m_pOriginal->getBitrate());
    initFrameIndexRangeOnce(m_pOriginal->frameIndexRange());

    kLogger.info() << "Stems loaded" << m_stemsDir << "offset" << m_offset
                   << "frames, gain" << m_gain;
    // The original file is no longer needed
    m_pOriginal.reset();
    return OpenResult::Succeeded;
}

bool SoundSourceTrackIdjStems::measureOffset(SINT stemFrames) {
    const IndexRange range = m_pOriginal->frameIndexRange();
    const QString alignPath = QDir(m_stemsDir).filePath(kAlignFile);
    const QJsonObject align = readJson(alignPath);
    if (align.value(QStringLiteral("frames")).toInteger(-1) == range.length() &&
            align.value(QStringLiteral("start")).toInteger(-1) == range.start() &&
            align.contains(QStringLiteral("offset"))) {
        m_offset = static_cast<SINT>(align.value(QStringLiteral("offset")).toInteger());
        return true;
    }

    // Window a third into the track (or 30 s), where there is music
    const SINT length = std::min(range.length(), stemFrames);
    if (length < kWindow + 4 * kMaxOffset) {
        kLogger.warning() << "Track too short to align the stems";
        return false;
    }
    const SINT pos = std::clamp<SINT>(
            std::min<SINT>(30 * kStemSampleRate, length / 3),
            2 * kMaxOffset,
            length - kWindow - 2 * kMaxOffset);

    SampleBuffer stereo;
    std::vector<double> original(kWindow, 0.0);
    readMono(m_pOriginal.get(), range.start() + pos, kWindow, &stereo, &original, 1.0f);
    std::vector<double> mix(kWindow + 2 * kMaxOffset, 0.0);
    for (const auto& pStem : m_stems) {
        readMono(pStem.get(),
                pos - kMaxOffset,
                kWindow + 2 * kMaxOffset,
                &stereo,
                &mix,
                m_gain);
    }

    // original[i] (frame start + pos + i) == mix of stem frame pos + i - d,
    // which is mix[i + kMaxOffset - d]
    double originalEnergy = 0.0;
    for (double s : original) {
        originalEnergy += s * s;
    }
    double best = -1.0;
    SINT bestD = 0;
    for (SINT d = -kMaxOffset; d <= kMaxOffset; ++d) {
        const double* pMix = mix.data() + kMaxOffset - d;
        double corr = 0.0;
        for (SINT i = 0; i < kWindow; ++i) {
            corr += original[i] * pMix[i];
        }
        if (corr > best) {
            best = corr;
            bestD = d;
        }
    }
    double mixEnergy = 0.0;
    {
        const double* pMix = mix.data() + kMaxOffset - bestD;
        for (SINT i = 0; i < kWindow; ++i) {
            mixEnergy += pMix[i] * pMix[i];
        }
    }
    const double norm = std::sqrt(originalEnergy * mixEnergy);
    const double correlation = norm > 0.0 ? best / norm : 0.0;
    if (correlation < kMinCorrelation) {
        kLogger.warning() << "Stems do not match the file (correlation"
                          << correlation << "), playing the original:"
                          << getLocalFileName();
        return false;
    }
    // stem frame s plays at original frame start + s + d
    m_offset = range.start() + bestD;
    kLogger.info() << "Stems aligned: offset" << bestD << "frames, correlation"
                   << correlation;

    QJsonObject result;
    result.insert(QStringLiteral("frames"), static_cast<qint64>(range.length()));
    result.insert(QStringLiteral("start"), static_cast<qint64>(range.start()));
    result.insert(QStringLiteral("offset"), static_cast<qint64>(m_offset));
    result.insert(QStringLiteral("correlation"), correlation);
    QSaveFile file(alignPath);
    if (file.open(QIODevice::WriteOnly)) {
        file.write(QJsonDocument(result).toJson());
        file.commit();
    }
    return true;
}

ReadableSampleFrames SoundSourceTrackIdjStems::readSampleFramesClamped(
        const WritableSampleFrames& sampleFrames) {
    const IndexRange range = sampleFrames.frameIndexRange();
    const SINT frames = range.length();
    CSAMPLE* pOut = sampleFrames.writableData();
    constexpr SINT kChannels = 2 * kStemCount;
    SampleUtil::clear(pOut, frames * kChannels);

    if (m_buffer.size() < frames * 2) {
        m_buffer = SampleBuffer(frames * 2);
    }
    const SINT stemStart = range.start() - m_offset;
    for (int stemIdx = 0; stemIdx < kStemCount; ++stemIdx) {
        const auto readable = m_stems[stemIdx]->readSampleFrames(
                WritableSampleFrames(IndexRange::forward(stemStart, frames),
                        SampleBuffer::WritableSlice(m_buffer.data(), frames * 2)));
        const SINT first = readable.frameIndexRange().start() - stemStart;
        const SINT count = readable.frameIndexRange().length();
        const CSAMPLE* pIn = readable.readableData();
        CSAMPLE* pDest = pOut + first * kChannels + 2 * stemIdx;
        for (SINT i = 0; i < count; ++i) {
            pDest[i * kChannels] = m_gain * pIn[2 * i];
            pDest[i * kChannels + 1] = m_gain * pIn[2 * i + 1];
        }
    }
    return ReadableSampleFrames(range,
            SampleBuffer::ReadableSlice(pOut, frames * kChannels));
}

} // namespace mixxx

#include "library/mp3conversion.h"

#include <attachedpictureframe.h>
#include <id3v2tag.h>
#include <lame/lame.h>
#include <mpegfile.h>

#include <QBuffer>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <cmath>
#include <vector>

#include "sources/audiosourcestereoproxy.h"
#include "sources/metadatasourcetaglib.h"
#include "sources/soundsourceproxy.h"
#include "track/taglib/trackmetadata_file.h"
#include "track/track.h"
#include "util/logger.h"
#include "util/samplebuffer.h"

namespace mixxx {
namespace mp3conversion {

namespace {

const Logger kLogger("Mp3Conversion");

constexpr SINT kFramesPerChunk = 4096;

// The decoder of Mixxx adds this delay to the encoder delay of LAME (MP3
// synthesis filter); used when the offset can not be measured
constexpr int kMp3DecoderDelayFrames = 529;

// Window compared between the source and the MP3 and the farthest shift
// searched (the MP3 starts later, AAC sources may start later too)
constexpr SINT kCompareFrames = 16384;
constexpr SINT kMaxEarlierFrames = 3072;
constexpr SINT kMaxLaterFrames = 8192;

AudioSourcePointer openStereo(const QString& location) {
    // A temporary track only for reading: it is not in the library
    TrackPointer pTrack = Track::newTemporary(location);
    AudioSource::OpenParams params;
    params.setChannelCount(audio::ChannelCount::stereo());
    AudioSourcePointer pAudioSource = SoundSourceProxy(pTrack).openAudioSource(params);
    if (pAudioSource && pAudioSource->getSignalInfo().getChannelCount() != 2) {
        pAudioSource = AudioSourceStereoProxy::create(pAudioSource, kFramesPerChunk);
    }
    return pAudioSource;
}

// Mono samples (left + right) of the frames [start, start + count)
std::vector<float> readMono(const AudioSourcePointer& pAudioSource, SINT start, SINT count) {
    std::vector<float> mono;
    const IndexRange wanted = intersect(IndexRange::forward(start, count),
            pAudioSource->frameIndexRange());
    if (wanted.empty() || wanted.start() != start) {
        return mono;
    }
    SampleBuffer buffer(kFramesPerChunk * 2);
    IndexRange remaining = wanted;
    mono.reserve(static_cast<std::size_t>(wanted.length()));
    while (!remaining.empty()) {
        const IndexRange chunk = remaining.splitAndShrinkFront(
                std::min(kFramesPerChunk, remaining.length()));
        const auto frames = pAudioSource->readSampleFrames(
                WritableSampleFrames(chunk, SampleBuffer::WritableSlice(buffer)));
        const SINT read = frames.frameIndexRange().length();
        for (SINT i = 0; i < read; ++i) {
            mono.push_back(frames.readableData()[2 * i] + frames.readableData()[2 * i + 1]);
        }
        if (read < chunk.length()) {
            break;
        }
    }
    return mono;
}

// Frames the MP3 is behind the source: the shift with the best match of
// a window of audio. Empty if no window has enough sound or the match is
// not clear.
std::optional<double> measureOffset(const QString& source, const QString& mp3) {
    AudioSourcePointer pSource = openStereo(source);
    AudioSourcePointer pMp3 = openStereo(mp3);
    if (!pSource || !pMp3) {
        return std::nullopt;
    }
    const SINT length = pSource->frameLength();
    for (const double part : {0.25, 0.4, 0.55}) {
        const SINT start = kMaxEarlierFrames +
                static_cast<SINT>(static_cast<double>(length) * part);
        const std::vector<float> a = readMono(pSource, start, kCompareFrames);
        const std::vector<float> b = readMono(pMp3,
                start - kMaxEarlierFrames,
                kMaxEarlierFrames + kCompareFrames + kMaxLaterFrames);
        if (static_cast<SINT>(a.size()) < kCompareFrames ||
                static_cast<SINT>(b.size()) < kMaxEarlierFrames + kCompareFrames + kMaxLaterFrames) {
            continue;
        }
        double energyA = 0;
        for (const float x : a) {
            energyA += static_cast<double>(x) * x;
        }
        if (energyA < 1.0) {
            continue; // silence
        }
        // Energy of the window of b at each shift, updated as it slides
        double energyB = 0;
        for (SINT i = 0; i < kCompareFrames; ++i) {
            energyB += static_cast<double>(b[i]) * b[i];
        }
        double bestScore = -2;
        SINT bestShift = 0;
        for (SINT shift = 0; shift <= kMaxEarlierFrames + kMaxLaterFrames; ++shift) {
            if (shift > 0) {
                const double out = b[shift - 1];
                const double in = b[shift + kCompareFrames - 1];
                energyB += in * in - out * out;
            }
            float sum = 0;
            const float* pB = b.data() + shift;
            for (SINT i = 0; i < kCompareFrames; ++i) {
                sum += a[i] * pB[i];
            }
            const double score = sum / std::sqrt(energyA * std::max(energyB, 1e-9));
            if (score > bestScore) {
                bestScore = score;
                bestShift = shift;
            }
        }
        if (bestScore >= 0.8) {
            return static_cast<double>(bestShift - kMaxEarlierFrames);
        }
        kLogger.info() << "Weak match" << bestScore << "at" << part << "for" << source;
    }
    return std::nullopt;
}

audio::SampleRate mp3SampleRate(audio::SampleRate sourceRate) {
    // 320 kbps exists only for 32, 44.1 and 48 kHz (MPEG-1)
    const auto rate = sourceRate.value();
    if (rate == 32000 || rate == 44100 || rate == 48000) {
        return sourceRate;
    }
    return audio::SampleRate(rate > 48000 && rate % 48000 == 0 ? 48000 : 44100);
}

void writeTags(const Job& job) {
    TrackMetadata metadata;
    QImage cover;
    const QString sourceType = QFileInfo(job.source).suffix().toLower();
    if (taglib::stringToEnumFileType(sourceType) != taglib::FileType::Unknown) {
        MetadataSourceTagLib(job.source, sourceType)
                .importTrackMetadataAndCoverImage(&metadata, &cover, false);
    }
    if (job.libraryMetadata) {
        metadata = *job.libraryMetadata;
    }
    const auto exported = MetadataSourceTagLib(job.temp, QStringLiteral("mp3"))
                                  .exportTrackMetadata(metadata);
    if (exported.first != MetadataSource::ExportResult::Succeeded) {
        kLogger.warning() << "Tags not written to" << job.temp;
    }
    if (cover.isNull()) {
        return;
    }
    QByteArray jpeg;
    QBuffer buffer(&jpeg);
    buffer.open(QIODevice::WriteOnly);
    cover.save(&buffer, "JPG", 92);
    TagLib::MPEG::File file(TAGLIB_FILENAME_FROM_QSTRING(job.temp));
    TagLib::ID3v2::Tag* pTag = file.ID3v2Tag(true);
    if (!file.isValid() || !pTag) {
        return;
    }
    pTag->removeFrames("APIC");
    auto* pPicture = new TagLib::ID3v2::AttachedPictureFrame();
    pPicture->setMimeType("image/jpeg");
    pPicture->setType(TagLib::ID3v2::AttachedPictureFrame::FrontCover);
    pPicture->setPicture(TagLib::ByteVector(jpeg.constData(),
            static_cast<unsigned int>(jpeg.size())));
    pTag->addFrame(pPicture);
    file.save(TagLib::MPEG::File::ID3v2, TagLib::File::StripNone);
}

} // namespace

bool isMp3At320(const QString& location) {
    if (QFileInfo(location).suffix().compare(QStringLiteral("mp3"), Qt::CaseInsensitive) != 0) {
        return false;
    }
    TagLib::MPEG::File file(TAGLIB_FILENAME_FROM_QSTRING(location),
            true,
            TagLib::AudioProperties::Average);
    return file.isValid() && file.audioProperties() &&
            file.audioProperties()->bitrate() >= kBitrate - 5;
}

Result convert(const Job& job,
        const std::atomic<bool>& cancel,
        std::atomic<int>* pProgress) {
    Result result;
    AudioSourcePointer pAudioSource = openStereo(job.source);
    if (!pAudioSource) {
        result.error = QObject::tr("the file could not be read");
        return result;
    }
    result.sourceSampleRate = pAudioSource->getSignalInfo().getSampleRate();
    result.targetSampleRate = mp3SampleRate(result.sourceSampleRate);

    lame_t lame = lame_init();
    if (!lame) {
        result.error = QObject::tr("the MP3 encoder (LAME) did not start");
        return result;
    }
    lame_set_in_samplerate(lame, static_cast<int>(result.sourceSampleRate.value()));
    lame_set_out_samplerate(lame, static_cast<int>(result.targetSampleRate.value()));
    lame_set_num_channels(lame, 2);
    lame_set_mode(lame, JOINT_STEREO);
    lame_set_VBR(lame, vbr_off);
    lame_set_brate(lame, kBitrate);
    lame_set_quality(lame, 2);
    lame_set_bWriteVbrTag(lame, 1);
    if (lame_init_params(lame) < 0) {
        lame_close(lame);
        result.error = QObject::tr("the MP3 encoder (LAME) did not accept the audio");
        return result;
    }

    QFile out(job.temp);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        lame_close(lame);
        result.error = QObject::tr("could not create %1").arg(job.temp);
        return result;
    }
    SampleBuffer buffer(kFramesPerChunk * 2);
    std::vector<unsigned char> mp3(static_cast<std::size_t>(1.25 * kFramesPerChunk + 7200));
    IndexRange remaining = pAudioSource->frameIndexRange();
    const SINT total = std::max<SINT>(1, remaining.length());
    bool failed = false;
    while (!remaining.empty()) {
        if (cancel.load()) {
            failed = true;
            result.error = QObject::tr("cancelled");
            break;
        }
        const IndexRange chunk = remaining.splitAndShrinkFront(
                std::min(kFramesPerChunk, remaining.length()));
        const auto frames = pAudioSource->readSampleFrames(
                WritableSampleFrames(chunk, SampleBuffer::WritableSlice(buffer)));
        remaining = intersect(remaining, pAudioSource->frameIndexRange());
        const SINT read = frames.frameIndexRange().length();
        if (read > 0) {
            const int bytes = lame_encode_buffer_interleaved_ieee_float(lame,
                    frames.readableData(),
                    static_cast<int>(read),
                    mp3.data(),
                    static_cast<int>(mp3.size()));
            if (bytes < 0 || out.write(reinterpret_cast<const char*>(mp3.data()), bytes) != bytes) {
                failed = true;
                result.error = QObject::tr("failed to write the MP3");
                break;
            }
        }
        if (read < chunk.length() && remaining.empty()) {
            break;
        }
        if (pProgress) {
            pProgress->store(static_cast<int>(
                    1000 * (total - remaining.length()) / total));
        }
    }
    if (!failed) {
        const int bytes = lame_encode_flush(lame, mp3.data(), static_cast<int>(mp3.size()));
        if (bytes > 0) {
            out.write(reinterpret_cast<const char*>(mp3.data()), bytes);
        }
        // The first frame holds the LAME tag (length and gapless info)
        std::vector<unsigned char> tag(4096);
        const std::size_t tagBytes = lame_get_lametag_frame(lame, tag.data(), tag.size());
        if (tagBytes > 0 && tagBytes <= tag.size() && out.seek(0)) {
            out.write(reinterpret_cast<const char*>(tag.data()),
                    static_cast<qint64>(tagBytes));
        }
    }
    const int encoderDelay = lame_get_encoder_delay(lame);
    lame_close(lame);
    out.close();
    pAudioSource.reset();
    if (failed) {
        QFile::remove(job.temp);
        return result;
    }

    writeTags(job);

    const double ratio = static_cast<double>(result.targetSampleRate.value()) /
            result.sourceSampleRate.value();
    const std::optional<double> measured = ratio == 1.0
            ? measureOffset(job.source, job.temp)
            : std::nullopt;
    result.offsetFrames = measured.value_or(encoderDelay + kMp3DecoderDelayFrames);
    kLogger.info() << "Converted" << job.source << "offset" << result.offsetFrames
                   << (measured ? "measured" : "estimated");
    result.ok = true;
    return result;
}

} // namespace mp3conversion
} // namespace mixxx

#include "waveform/renderers/tracksections.h"

#include <QFont>
#include <QFontMetricsF>
#include <QPainterPath>
#include <algorithm>
#include <cmath>

#include "track/cue.h"
#include "track/tracksense.h"
#include "track/trackstructure.h"
#include "util/color/rgbcolor.h"

namespace mixxx {

namespace {

constexpr double kGap = 2.0;     // between the boxes
constexpr double kRadius = 3.0;  // of the boxes
constexpr double kMinStrip = 11.0;
constexpr double kMaxStrip = 20.0;

// Beats from the first marker of the grid to a frame (with the fraction)
double beatNumberAt(const BeatsPointer& pBeats, double frame) {
    auto next = pBeats->iteratorFrom(audio::FramePos(frame));
    auto previous = next - 1;
    const double whole = static_cast<double>(previous - pBeats->cfirstmarker());
    const double length = next->value() - previous->value();
    return length > 0 ? whole + (frame - previous->value()) / length : whole;
}

// Dark colors get lighter text so it reads on the dark boxes
QColor readableOnDark(const QColor& color) {
    QColor text = color;
    if (text.lightnessF() < 0.55) {
        text = QColor::fromHslF(std::max<float>(0.0f, text.hslHueF()),
                text.hslSaturationF(),
                0.62f);
    }
    return text;
}

// Black text on light colors, white on dark ones
QColor textColorOn(const QColor& color) {
    const double luminance = 0.299 * color.redF() + 0.587 * color.greenF() + 0.114 * color.blueF();
    return luminance > 0.6 ? QColor(10, 10, 10) : QColor(255, 255, 255);
}

// Width of the phrase meter on the left of the strip
double meterWidth(double strip) {
    return std::round(strip * 1.25);
}

} // namespace

std::vector<TrackSection> trackSections(const TrackPointer& pTrack) {
    std::vector<TrackSection> sections;
    if (!pTrack) {
        return sections;
    }
    // The structure analysis (the whole track, part by part; only with
    // TrackSense on) and the hot cues: a hot cue gives its button color to
    // the section it starts (on or within a second of a section start, the
    // section keeps its name), or starts a section of its own. With
    // TrackSense off the strip has only the hot cues: each part of the
    // waveform has the color of the cue that starts it
    // The phrase map of the analysis (Intro, Verse, Build, Drop, Break,
    // Outro) when the track has one; then the hot cues only color the parts
    // they start, they do not split them
    const std::vector<StructurePart> structure = TrackStructure::instance()->get(pTrack->getId());
    for (const StructurePart& part : structure) {
        TrackSection section;
        section.startFrame = part.startFrame;
        section.endFrame = 0.0;
        section.label = part.label;
        section.color = RgbColor::toQColor(RgbColor(part.color));
        sections.push_back(section);
    }
    const std::size_t partCount = sections.size();
    const double tolerance = pTrack->getSampleRate().isValid()
            ? static_cast<double>(pTrack->getSampleRate().value())
            : 44100.0;
    for (const CuePointer& pCue : pTrack->getCuePoints()) {
        if (!pCue || pCue->getType() != CueType::HotCue) {
            continue;
        }
        const audio::FramePos position = pCue->getPosition();
        if (!position.isValid()) {
            continue;
        }
        const QColor color = RgbColor::toQColor(pCue->getColor());
        bool onPart = false;
        for (std::size_t i = 0; i < partCount; ++i) {
            if (std::abs(sections[i].startFrame - position.value()) <= tolerance) {
                sections[i].color = color;
                onPart = true;
            }
        }
        if (onPart || partCount > 0) {
            continue;
        }
        QString label = pCue->getDisplayLabel().trimmed();
        if (label.isEmpty()) {
            label = QString::number(pCue->getHotCue() + 1);
        }
        TrackSection section;
        section.startFrame = position.value();
        section.endFrame = 0.0;
        section.label = label;
        section.color = color;
        sections.push_back(section);
    }    std::sort(sections.begin(), sections.end(), [](const TrackSection& a, const TrackSection& b) {
        return a.startFrame < b.startFrame;
    });
    // Two cues on the same spot make one section (the first one)
    sections.erase(std::unique(sections.begin(),
                           sections.end(),
                           [](const TrackSection& a, const TrackSection& b) {
                               return std::abs(a.startFrame - b.startFrame) < 1.0;
                           }),
            sections.end());
    const double end = pTrack->getDuration() * pTrack->getSampleRate();
    const BeatsPointer pBeats = pTrack->getBeats();
    for (std::size_t i = 0; i < sections.size(); ++i) {
        TrackSection& section = sections[i];
        section.endFrame = i + 1 < sections.size() ? sections[i + 1].startFrame : end;
        if (pBeats && section.endFrame > section.startFrame) {
            const double beats = beatNumberAt(pBeats, section.endFrame) -
                    beatNumberAt(pBeats, section.startFrame);
            section.bars = std::max(1, static_cast<int>(std::lround(beats / 4.0)));
        }
    }
    return sections;
}

TrackSectionPosition trackSectionPosition(const std::vector<TrackSection>& sections,
        const BeatsPointer& pBeats,
        double frame,
        int phraseBar) {
    TrackSectionPosition position;
    position.phraseBar = phraseBar;
    for (int i = 0; i < static_cast<int>(sections.size()); ++i) {
        // Half a millisecond of margin: a seek onto a cue is in its section
        if (sections[i].startFrame <= frame + 24) {
            position.index = i;
        }
    }
    const int next = position.index + 1;
    if (pBeats && next < static_cast<int>(sections.size())) {
        const double beats = beatNumberAt(pBeats, sections[next].startFrame) -
                beatNumberAt(pBeats, frame);
        position.barsToNext = std::max(0, static_cast<int>(std::ceil(beats / 4.0 - 1e-3)));
    }
    return position;
}

QRectF trackSectionStrip(const QRectF& area) {
    const double height = std::clamp(std::round(area.height() * 0.26), kMinStrip, kMaxStrip);
    return QRectF(area.left(), area.bottom() - height, area.width(), height);
}

void drawTrackSections(QPainter* pPainter,
        const QRectF& area,
        const std::vector<TrackSection>& sections,
        double trackFrames,
        const TrackSectionPosition& position) {
    if (sections.empty() || trackFrames <= 0 || area.width() < 60 ||
            area.height() < 2 * kMinStrip) {
        return;
    }
    const QRectF strip = trackSectionStrip(area);
    pPainter->save();
    pPainter->setRenderHint(QPainter::Antialiasing, true);
    pPainter->setRenderHint(QPainter::TextAntialiasing, true);

    // Dark band behind the boxes so they read on any waveform
    pPainter->fillRect(strip.adjusted(0, -1, 0, 0), QColor(0, 0, 0, 200));

    QFont font = pPainter->font();
    font.setPixelSize(static_cast<int>(std::max(8.0, std::round(strip.height() * 0.62))));
    font.setBold(false);
    font.setWeight(QFont::DemiBold);
    pPainter->setFont(font);
    const QFontMetricsF metrics(font);

    // The phrase meter at the right end: the left end has the marker of the
    // first cue (the intro) over it
    const QRectF meter(strip.right() - 1 - meterWidth(strip.height()),
            strip.top() + 1,
            meterWidth(strip.height()),
            strip.height() - 2);
    const double sectionsRight = meter.left() - kGap;
    const auto xOf = [&](double frame) {
        return strip.left() + strip.width() * std::clamp(frame / trackFrames, 0.0, 1.0);
    };

    for (int i = 0; i < static_cast<int>(sections.size()); ++i) {
        const TrackSection& section = sections[i];
        const double left = xOf(section.startFrame) + kGap / 2;
        const double right = std::min(sectionsRight, xOf(section.endFrame) - kGap / 2);
        if (right - left < 3) {
            continue;
        }
        const QRectF box(left, strip.top() + 1, right - left, strip.height() - 2);
        const bool current = i == position.index;
        QPainterPath path;
        path.addRoundedRect(box, kRadius, kRadius);
        QColor fill = section.color;
        if (!current) {
            fill = QColor::fromHslF(std::max<float>(0.0f, fill.hslHueF()),
                    fill.hslSaturationF(),
                    0.16f);
        }
        pPainter->fillPath(path, fill);
        // The name, or the bars when the name does not fit
        const double room = box.width() - 6;
        QString text = section.label;
        if (metrics.horizontalAdvance(text) > room) {
            text = section.bars > 0 ? QString::number(section.bars) : QString();
            if (metrics.horizontalAdvance(text) > room) {
                text.clear();
            }
        }
        if (!text.isEmpty()) {
            pPainter->setPen(current ? textColorOn(section.color) : readableOnDark(section.color));
            pPainter->drawText(box, Qt::AlignCenter, text);
        }
    }

    // Phrase meter: bars to the next section (the bar of the phrase when
    // there is no next section), in the color of the section playing
    QPainterPath meterPath;
    meterPath.addRoundedRect(meter, kRadius, kRadius);
    pPainter->fillPath(meterPath, QColor(48, 48, 48));
    QString count;
    if (position.barsToNext >= 0) {
        count = QString::number(position.barsToNext);
    } else if (position.phraseBar > 0) {
        count = QString::number(position.phraseBar);
    }
    if (!count.isEmpty()) {
        pPainter->setPen(QColor(200, 200, 200));
        pPainter->drawText(meter, Qt::AlignCenter, count);
    }
    // The 8 bars of the phrase as a thin progress line under the count
    if (position.phraseBar > 0 && position.index >= 0) {
        const double progress = std::clamp(position.phraseBar / 8.0, 0.0, 1.0);
        pPainter->fillRect(QRectF(meter.left() + 2,
                                   meter.bottom() - 2,
                                   (meter.width() - 4) * progress,
                                   1.5),
                sections[position.index].color);
    }
    pPainter->restore();
}

double trackSectionStartAt(const QRectF& area,
        const std::vector<TrackSection>& sections,
        double trackFrames,
        const QPointF& point) {
    if (sections.empty() || trackFrames <= 0 || area.width() <= 0 ||
            area.height() < 2 * kMinStrip) {
        return -1.0;
    }
    const QRectF strip = trackSectionStrip(area);
    if (point.y() < strip.top() || point.y() > strip.bottom() ||
            point.x() > strip.right() - meterWidth(strip.height()) - kGap) {
        return -1.0;
    }
    const double frame = (point.x() - strip.left()) / strip.width() * trackFrames;
    for (const TrackSection& section : sections) {
        if (frame >= section.startFrame && frame < section.endFrame) {
            return section.startFrame;
        }
    }
    return -1.0;
}

} // namespace mixxx

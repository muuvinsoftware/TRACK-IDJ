#pragma once

#include <QHash>
#include <QMutex>
#include <QObject>
#include <QString>
#include <vector>

#include "track/trackid.h"
#include "util/color/rgbcolor.h"

namespace mixxx {

/// One part of a track found by the structure analysis (TrackSense): where
/// it starts (on the 1 of its bar, on the grid), its name and its color
struct StructurePart {
    double startFrame;
    QString label;
    RgbColor::code_t color;
    /// The kind of part of the phrase map (PhraseKind), 0 when unknown
    int kind = 0;
};

/// The parts of the phrase map, like the phrases of rekordbox. The values
/// are those of the [ChannelN],pulse_section control.
enum PhraseKind {
    kPhraseNone = 0,
    kPhraseIntro = 1,
    kPhraseVerse = 2,
    kPhraseBuild = 3,
    kPhraseDrop = 4,
    kPhraseBreak = 5,
    kPhraseOutro = 6,
};

/// The structure of the analysed tracks (Intro, Vocal, Instrumental, Build,
/// Drop, Breakdown, Bridge, Outro), per track, for the overviews. Filled by
/// the smart cue analysis (in a deck or in the analyzer), read by the
/// overviews of all skins. Thread safe.
class TrackStructure : public QObject {
    Q_OBJECT
  public:
    static TrackStructure* instance();

    void set(TrackId trackId, std::vector<StructurePart> parts);
    std::vector<StructurePart> get(TrackId trackId) const;

  signals:
    void changed(TrackId trackId);

  private:
    TrackStructure() = default;

    mutable QMutex m_mutex;
    QHash<TrackId, std::vector<StructurePart>> m_parts;
};

} // namespace mixxx

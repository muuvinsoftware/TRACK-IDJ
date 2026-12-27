#include "mixer/mixassistant.h"

#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QSqlError>
#include <QSqlQuery>
#include <QUrl>
#include <QtConcurrentRun>
#include <QtDebug>
#include <algorithm>
#include <cmath>

#include "control/controlobject.h"
#include "control/controlpushbutton.h"
#include "controllers/midi/flx4mirror.h"
#include "engine/sync/autosync.h"
#include "engine/sync/syncable.h"
#include "library/library.h"
#include "library/trackcollection.h"
#include "library/trackcollectionmanager.h"
#include "mixer/basetrackplayer.h"
#include "mixer/mixpreviewrenderer.h"
#include "mixer/playerinfo.h"
#include "mixer/playermanager.h"
#include "moc_mixassistant.cpp"
#include "recording/recordingmanager.h"
#include "sources/soundsourcetrackidjstems.h"
#include "track/beats.h"
#include "track/beatutils.h"
#include "track/cue.h"
#include "track/keyutils.h"
#include "track/track.h"
#include "waveform/waveform.h"

namespace mixxx {

namespace {

constexpr int kTickMs = 50;
constexpr int kMaxDecks = 4;
const QString kGroup = QStringLiteral("[MixAssistant]");
const QString kPreviewDeck = QStringLiteral("[PreviewDeck1]");
// A deck is heard from this level on
constexpr double kAudibleLevel = 0.08;
// A track counts as played after this time
constexpr double kPlayedSeconds = 20.0;
// The loop of Save My Mix, in beats
constexpr double kSaveLoopBeats = 16.0;
constexpr double kSaveArmBeats = 12.0;
// The voice left under the other one by Vocal Guard
constexpr double kDuckLevel = 0.12;
// Beats further apart than this are heard as two kicks
constexpr double kSlipMs = 20.0;

double get(const QString& group, const QString& item) {
    return ControlObject::get(ConfigKey(group, item));
}

void set(const QString& group, const QString& item, double value) {
    ControlObject::set(ConfigKey(group, item), value);
}

void press(const QString& group, const QString& item) {
    set(group, item, 1.0);
    set(group, item, 0.0);
}

double crossfaderLevel(const QString& group, double crossfader) {
    const int side = static_cast<int>(get(group, QStringLiteral("orientation")));
    if (side == 0) {
        return crossfader <= 0 ? 1.0 : 1.0 - crossfader;
    }
    if (side == 2) {
        return crossfader >= 0 ? 1.0 : 1.0 + crossfader;
    }
    return 1.0;
}

double frameAtBeat(const BeatsPointer& pBeats, double beat) {
    const double whole = std::floor(beat);
    auto it = pBeats->cfirstmarker();
    it += static_cast<int>(whole);
    auto next = it;
    ++next;
    return it->value() + (beat - whole) * (next->value() - it->value());
}

/// Where the drums of a track end, in frames: the last loud bass of its
/// waveform. -1 while the waveform is not ready.
double drumsEnd(const TrackPointer& pTrack) {
    const ConstWaveformPointer pWaveform = pTrack->getWaveform();
    if (!pWaveform || pWaveform->getDataSize() < 1000 ||
            pWaveform->getCompletion() < pWaveform->getDataSize()) {
        return -1.0;
    }
    const int points = pWaveform->getDataSize() / 2;
    std::vector<unsigned char> low(points);
    for (int i = 0; i < points; ++i) {
        low[i] = std::max(pWaveform->getLow(2 * i), pWaveform->getLow(2 * i + 1));
    }
    std::vector<unsigned char> sorted = low;
    std::nth_element(sorted.begin(), sorted.begin() + points * 9 / 10, sorted.end());
    const int loud = std::max(8, sorted[points * 9 / 10] / 2);
    for (int i = points - 1; i >= 0; --i) {
        if (low[i] >= loud) {
            return (i + 1) * pWaveform->getAudioVisualRatio();
        }
    }
    return -1.0;
}

double cueStart(const TrackPointer& pTrack, CueType type) {
    const CuePointer pCue = pTrack->findCueByType(type);
    return pCue && pCue->getPosition().isValid() ? pCue->getPosition().value() : -1.0;
}

QString titleOf(const TrackPointer& pTrack) {
    const QString title = pTrack->getTitle().isEmpty() ? pTrack->getFileInfo().fileName()
                                                       : pTrack->getTitle();
    return pTrack->getArtist().isEmpty()
            ? title
            : pTrack->getArtist() + QStringLiteral(" - ") + title;
}

bool keysFit(track::io::key::ChromaticKey a, track::io::key::ChromaticKey b) {
    return a != track::io::key::INVALID && b != track::io::key::INVALID &&
            (a == b || KeyUtils::getCompatibleKeys(a).contains(b));
}

} // namespace

MixAssistant::MixAssistant(UserSettingsPointer pConfig,
        std::shared_ptr<PlayerManager> pPlayerManager,
        std::shared_ptr<TrackCollectionManager> pTracks,
        std::shared_ptr<Library> pLibrary,
        std::shared_ptr<RecordingManager> pRecording,
        QObject* parent)
        : QObject(parent),
          m_pConfig(std::move(pConfig)),
          m_pPlayerManager(std::move(pPlayerManager)),
          m_pTracks(std::move(pTracks)),
          m_pRecording(std::move(pRecording)),
          m_setStart(QDateTime::currentDateTime()) {
    using control::ButtonMode;
    // What the DDJ-FLX4 script tells the skin (SHIFT, loop adjusting, ...) and
    // the buttons of the FLX4 that act on the window (VIEW, full screen, AUTO
    // and TAP of the BEAT FX). Created here so that they exist in every skin.
    for (const char* key : {"shift_1", "shift_2", "loop_adjust_1", "loop_adjust_2",
                 "master_cue", "browse", "view", "expand", "waves", "fx_auto", "fx_tap"}) {
        m_flx4Controls.push_back(std::make_unique<ControlObject>(
                ConfigKey(QStringLiteral("[Flx4]"), QString::fromLatin1(key))));
    }
    // The knobs, faders, jogs and buttons of the FLX4 as they are moved
    for (const QString& key : flx4mirror::pressKeys()) {
        m_flx4Controls.push_back(std::make_unique<ControlObject>(
                ConfigKey(QStringLiteral("[Flx4]"), key)));
    }
    for (const QString& key : flx4mirror::positionKeys()) {
        m_flx4Controls.push_back(std::make_unique<ControlObject>(
                ConfigKey(QStringLiteral("[Flx4]"), key)));
        m_flx4Controls.back()->set(-1.0);
    }
    // Position of the HEADPHONES LEVEL knob (0 .. 1), -1 until it moves. The
    // hardware sets the level; the skin only shows it.
    m_flx4Controls.push_back(std::make_unique<ControlObject>(
            ConfigKey(QStringLiteral("[Flx4]"), QStringLiteral("head_level"))));
    m_flx4Controls.back()->set(-1.0);
    // Effect of the CFX knobs while SMART CFX is on
    m_flx4Controls.push_back(std::make_unique<ControlObject>(
            ConfigKey(QStringLiteral("[Flx4]"), QStringLiteral("smart_cfx_preset"))));
    m_flx4Controls.back()->set(1.0);

    m_pOpen = std::make_unique<ControlPushButton>(ConfigKey(kGroup, QStringLiteral("open")));
    m_pOpen->setButtonMode(ButtonMode::Toggle);
    // The loop at the end of a track is the choice of the DJ: off until it is
    // turned on. It used to be on, and written as on in the settings of
    // everybody, so it is turned off once.
    const ConfigKey saveMyMixKey(kGroup, QStringLiteral("save_my_mix"));
    const ConfigKey offByDefaultKey(kGroup, QStringLiteral("save_my_mix_off_by_default"));
    if (!m_pConfig->getValue(offByDefaultKey, false)) {
        m_pConfig->setValue(saveMyMixKey, 0);
        m_pConfig->setValue(offByDefaultKey, true);
    }
    m_pSaveMyMix = std::make_unique<ControlPushButton>(saveMyMixKey, true, 0.0);
    m_pSaveMyMix->setButtonMode(ButtonMode::Toggle);
    // 0 off, 1 only warns, 2 lowers the voice of the track coming in
    m_pVocalGuard = std::make_unique<ControlPushButton>(
            ConfigKey(kGroup, QStringLiteral("vocal_guard")), true, 1.0);
    m_pVocalGuard->setBehavior(ButtonMode::Toggle, 3);
    // 0 no, 1 in the next 8 beats, 2 now
    m_pVocalClash = std::make_unique<ControlObject>(
            ConfigKey(kGroup, QStringLiteral("vocal_clash")));
    m_pVocalClash->setReadOnly();
    m_pPreview = std::make_unique<ControlPushButton>(
            ConfigKey(kGroup, QStringLiteral("preview")));
    connect(m_pPreview.get(), &ControlObject::valueChanged, this, [this](double value) {
        if (value > 0) {
            if (get(kPreviewDeck, QStringLiteral("play")) > 0 && !m_previewTitle.isEmpty()) {
                stopPreview();
            } else {
                preview(0);
            }
        }
    });
    m_pLike = std::make_unique<ControlPushButton>(
            ConfigKey(kGroup, QStringLiteral("like_mix")));
    connect(m_pLike.get(), &ControlObject::valueChanged, this, [this](double value) {
        if (value > 0) {
            likeLastMix();
        }
    });
    if (pLibrary) {
        connect(pLibrary.get(), &Library::trackSelected, this, [this](TrackPointer pTrack) {
            m_pSelected = pTrack;
        });
    }
    // One file at a time, behind everything else
    m_worker.setMaxThreadCount(1);
    m_worker.setThreadPriority(QThread::LowestPriority);
    loadMemory();
    connect(&m_timer, &QTimer::timeout, this, &MixAssistant::tick);
    m_timer.start(kTickMs);
}

MixAssistant::~MixAssistant() {
    m_timer.stop();
    for (Deck& deck : m_decks) {
        restoreVocal(&deck);
    }
    if (m_mixFrom >= 0) {
        finishTransition();
    }
    if (m_played.size() >= 2) {
        saveReport(false);
    }
    m_worker.clear();
    m_worker.waitForDone();
    for (int i = 0; i < 2; ++i) {
        QFile::remove(QDir::temp().filePath(QStringLiteral("trackidj_preview_%1.wav").arg(i)));
    }
}

void MixAssistant::setMessage(const QString& text) {
    m_message = text;
    m_messageTicks = 8000 / kTickMs;
    publishState();
}

void MixAssistant::tick() {
    const double seconds = kTickMs / 1000.0;
    updateDecks(seconds);
    updateSaveMyMix();
    updateVocalGuard(seconds);
    updateTransition(seconds);
    updateLoad();
    if (m_messageTicks > 0 && --m_messageTicks == 0) {
        m_message.clear();
    }
    ++m_ticks;
    const Deck* pLeader = leader();
    const TrackId leaderId = pLeader ? pLeader->pTrack->getId() : TrackId();
    if (leaderId != m_leaderId) {
        m_leaderId = leaderId;
        if (m_pOpen->toBool()) {
            refreshSuggestions();
        }
    }
    if (m_ticks % 4 == 0) {
        publishState();
    }
}

void MixAssistant::updateDecks(double seconds) {
    const int count = std::min(kMaxDecks,
            static_cast<int>(get(QStringLiteral("[App]"), QStringLiteral("num_decks"))));
    while (static_cast<int>(m_decks.size()) < count) {
        Deck deck;
        deck.group = QStringLiteral("[Channel%1]").arg(m_decks.size() + 1);
        m_decks.push_back(deck);
    }
    const double crossfader = get(QStringLiteral("[Master]"), QStringLiteral("crossfader"));
    for (Deck& deck : m_decks) {
        const TrackPointer pTrack = PlayerInfo::instance().getTrackInfo(deck.group);
        if (pTrack != deck.pTrack) {
            const QString group = deck.group;
            deck = Deck();
            deck.group = group;
            deck.pTrack = pTrack;
        }
        deck.playing = deck.pTrack && get(deck.group, QStringLiteral("play")) > 0;
        deck.frame = get(deck.group, QStringLiteral("playposition")) *
                get(deck.group, QStringLiteral("track_samples")) / 2.0;
        const bool audible = deck.playing &&
                get(deck.group, QStringLiteral("volume")) *
                                crossfaderLevel(deck.group, crossfader) >
                        kAudibleLevel;
        if (audible && !deck.audible) {
            deck.audibleSince = QDateTime::currentDateTime();
            deck.audibleFromFrame = deck.frame;
        }
        deck.audible = audible;
        if (!audible) {
            continue;
        }
        deck.audibleSeconds += seconds;
        if (!deck.logged && deck.audibleSeconds >= kPlayedSeconds) {
            deck.logged = true;
            Played played;
            played.id = deck.pTrack->getId();
            played.artist = deck.pTrack->getArtist();
            played.title = deck.pTrack->getTitle().isEmpty()
                    ? deck.pTrack->getFileInfo().fileName()
                    : deck.pTrack->getTitle();
            played.bpm = deck.pTrack->getBpm();
            played.key = deck.pTrack->getKeyText();
            played.energy = deck.pTrack->getEnergy();
            played.start = QDateTime::currentDateTime().addMSecs(
                    static_cast<qint64>(-1000.0 * deck.audibleSeconds));
            m_played.push_back(played);
            emit setChanged();
        }
    }
}

const MixAssistant::Deck* MixAssistant::leader() const {
    // The track the next one has to follow: the one heard for less time is
    // coming in, so with two decks up it is the newest one
    const Deck* pLeader = nullptr;
    for (const Deck& deck : m_decks) {
        if (deck.audible && deck.pTrack &&
                (!pLeader || deck.audibleSince > pLeader->audibleSince)) {
            pLeader = &deck;
        }
    }
    return pLeader;
}

// ---------------------------------------------------------------- Save My Mix

void MixAssistant::updateSaveMyMix() {
    const bool on = m_pSaveMyMix->toBool() &&
            get(QStringLiteral("[AutoDJ]"), QStringLiteral("enabled")) == 0;
    for (Deck& deck : m_decks) {
        if (!deck.pTrack) {
            continue;
        }
        const bool looping = get(deck.group, QStringLiteral("loop_enabled")) > 0;
        const bool alone = std::none_of(m_decks.begin(), m_decks.end(), [&](const Deck& other) {
            return &other != &deck && other.audible;
        });
        const BeatsPointer pBeats = deck.pTrack->getBeats();
        if (deck.loopArmed) {
            if (!looping) {
                // The DJ left the loop: the track goes on, once and for all
                deck.loopArmed = deck.loopRunning = false;
                deck.loopDone = true;
                continue;
            }
            const double end = get(deck.group, QStringLiteral("loop_end_position")) / 2.0;
            const double start = get(deck.group, QStringLiteral("loop_start_position")) / 2.0;
            if (!deck.loopRunning) {
                if (deck.frame < start + 0.2 * (end - start)) {
                    // It went around: the mix is saved
                    deck.loopRunning = true;
                    qInfo() << "Save My Mix: loop limpo de 4 compassos em" << deck.group;
                } else if (!alone || !on || !deck.playing) {
                    // The next track came in on time: no loop needed
                    press(deck.group, QStringLiteral("reloop_toggle"));
                    deck.loopArmed = false;
                }
            }
            continue;
        }
        if (!on || !alone || !deck.audible || looping || deck.loopDone || !pBeats) {
            continue;
        }
        if (deck.musicEnd < 0) {
            if (m_ticks % 20 != 0) {
                continue;
            }
            deck.musicEnd = drumsEnd(deck.pTrack);
            if (deck.musicEnd < 0) {
                continue;
            }
        }
        // The last bar line before the drums end, on the count of the phrases
        const double anchor = get(deck.group, QStringLiteral("phrase_anchor"));
        const double one = anchor >= 0 ? std::round(BeatUtils::beatNumberAt(pBeats, anchor)) : 0.0;
        const double last = BeatUtils::beatNumberAt(pBeats, deck.musicEnd) + 0.5;
        const double endBeat = one + 4.0 * std::floor((last - one) / 4.0);
        const double beat = BeatUtils::beatNumberAt(pBeats, deck.frame);
        if (beat < endBeat - kSaveArmBeats || beat > endBeat - 0.5) {
            continue;
        }
        const double start = frameAtBeat(pBeats, endBeat - kSaveLoopBeats);
        const double end = frameAtBeat(pBeats, endBeat);
        if (start < 0 || end <= start) {
            continue;
        }
        set(deck.group, QStringLiteral("loop_start_position"), start * 2.0);
        set(deck.group, QStringLiteral("loop_end_position"), end * 2.0);
        press(deck.group, QStringLiteral("reloop_toggle"));
        deck.loopArmed = true;
        qInfo() << "Save My Mix: pronto para segurar" << deck.group;
    }
}

// ---------------------------------------------------------------- Vocal Guard

void MixAssistant::askVocals(Deck* pDeck) {
    // The voice of the track, from its separated vocals
    if (pDeck->pVocals || pDeck->vocalsAsked || !pDeck->pTrack || m_ticks % 40 != 0) {
        return;
    }
    const QString dir = SoundSourceTrackIdjStems::findStemsDir(pDeck->pTrack->getLocation());
    if (dir.isEmpty()) {
        return;
    }
    pDeck->vocalsAsked = true;
    const QString file = QDir(dir).filePath(QStringLiteral("vocals.flac"));
    const TrackId id = pDeck->pTrack->getId();
    const QString group = pDeck->group;
    QtConcurrent::run(&m_worker, [file]() {
        return mixpreview::vocalMap(file);
    }).then(this, [this, id, group](std::vector<bool> active) {
        for (Deck& deck : m_decks) {
            if (deck.group == group && deck.pTrack && deck.pTrack->getId() == id) {
                auto pMap = std::make_shared<VocalMap>();
                pMap->active = std::move(active);
                deck.pVocals = std::move(pMap);
                return;
            }
        }
    });
}

bool MixAssistant::vocalAt(const Deck& deck, double fromSeconds, double toSeconds) const {
    if (!deck.pVocals || !deck.pTrack) {
        return false;
    }
    const double rate = deck.pTrack->getSampleRate().toDouble();
    if (rate <= 0) {
        return false;
    }
    const double speed = std::max(0.1, get(deck.group, QStringLiteral("rate_ratio")));
    const double now = deck.frame / rate;
    const auto& active = deck.pVocals->active;
    const int from = std::max(0,
            static_cast<int>((now + fromSeconds * speed) / deck.pVocals->secondsPerStep));
    const int to = std::min(static_cast<int>(active.size()) - 1,
            static_cast<int>((now + toSeconds * speed) / deck.pVocals->secondsPerStep));
    for (int i = from; i <= to; ++i) {
        if (active[i]) {
            return true;
        }
    }
    return false;
}

void MixAssistant::restoreVocal(Deck* pDeck) {
    if (pDeck->duckedFrom < 0) {
        return;
    }
    const QString stem = pDeck->group.chopped(1) + QStringLiteral("_Stem4]");
    // Only when the DJ did not move it since
    if (std::abs(get(stem, QStringLiteral("volume")) - pDeck->duckedTo) < 0.02) {
        set(stem, QStringLiteral("volume"), pDeck->duckedFrom);
    }
    pDeck->duckedFrom = -1.0;
}

void MixAssistant::updateVocalGuard(double seconds) {
    const int mode = static_cast<int>(m_pVocalGuard->get());
    int clash = 0;
    Deck* pIn = nullptr;
    if (mode > 0) {
        for (Deck& deck : m_decks) {
            askVocals(&deck);
        }
        // The two decks heard
        Deck* pOut = nullptr;
        for (Deck& deck : m_decks) {
            if (!deck.audible) {
                continue;
            }
            if (!pIn || deck.audibleSince > pIn->audibleSince) {
                pOut = pIn;
                pIn = &deck;
            } else if (!pOut) {
                pOut = &deck;
            }
        }
        if (pIn && pOut) {
            const auto muted = [](const Deck& deck) {
                const QString stem = deck.group.chopped(1) + QStringLiteral("_Stem4]");
                return get(deck.group, QStringLiteral("stem_count")) >= 4 &&
                        deck.duckedFrom < 0 &&
                        (get(stem, QStringLiteral("mute")) > 0 ||
                                get(stem, QStringLiteral("volume")) < 0.2);
            };
            if (!muted(*pIn) && !muted(*pOut)) {
                if (vocalAt(*pIn, -0.1, 0.2) && vocalAt(*pOut, -0.1, 0.2)) {
                    clash = 2;
                } else {
                    const double bpm = std::max(60.0, get(pIn->group, QStringLiteral("bpm")));
                    for (double at = 0.2; at < 8 * 60.0 / bpm; at += 0.2) {
                        if (vocalAt(*pIn, at, at + 0.2) && vocalAt(*pOut, at, at + 0.2)) {
                            clash = 1;
                            break;
                        }
                    }
                }
            }
        }
        if (clash == 2 && m_mixFrom >= 0) {
            m_mix.vocalSeconds += seconds;
        }
    }
    // Held for a moment: the warning does not flicker between words
    if (clash >= m_clash) {
        m_clash = clash;
        m_clashHold = 0.8;
    } else if ((m_clashHold -= seconds) <= 0) {
        m_clash = clash;
        m_clashHold = 0.8;
    }
    if (m_pVocalClash->get() != m_clash) {
        m_pVocalClash->forceSet(m_clash);
    }

    // AUTO: the voice of the track coming in goes down, and back up when
    // the other one is done singing
    for (Deck& deck : m_decks) {
        const bool duck = mode == 2 && m_clash == 2 && &deck == pIn;
        const QString stem = deck.group.chopped(1) + QStringLiteral("_Stem4]");
        if (duck && deck.duckedFrom < 0 && get(deck.group, QStringLiteral("stem_count")) >= 4) {
            deck.duckedFrom = deck.duckedTo = get(stem, QStringLiteral("volume"));
            deck.duckQuiet = 0.0;
            qInfo() << "Vocal Guard: baixando o vocal de" << deck.group;
        }
        if (deck.duckedFrom < 0) {
            continue;
        }
        const double volume = get(stem, QStringLiteral("volume"));
        if (std::abs(volume - deck.duckedTo) > 0.02) {
            // The DJ took over
            deck.duckedFrom = -1.0;
            continue;
        }
        deck.duckQuiet = duck ? 0.0 : deck.duckQuiet + seconds;
        const double target = deck.duckQuiet < 0.5 && mode == 2
                ? std::min(kDuckLevel, deck.duckedFrom)
                : deck.duckedFrom;
        const double step = seconds / 0.3;
        const double next = target < volume ? std::max(target, volume - step)
                                            : std::min(target, volume + step);
        if (next != volume) {
            set(stem, QStringLiteral("volume"), next);
            deck.duckedTo = get(stem, QStringLiteral("volume"));
        } else if (target == deck.duckedFrom && deck.duckQuiet >= 0.5) {
            deck.duckedFrom = -1.0;
        }
    }
}

// ----------------------------------------------------------- Transitions

void MixAssistant::updateTransition(double seconds) {
    if (m_mixFrom < 0) {
        int from = -1;
        int to = -1;
        for (int i = 0; i < static_cast<int>(m_decks.size()); ++i) {
            if (!m_decks[i].audible) {
                continue;
            }
            if (from < 0) {
                from = i;
            } else if (to < 0) {
                to = i;
            }
        }
        if (to < 0) {
            return;
        }
        if (m_decks[from].audibleSince > m_decks[to].audibleSince) {
            std::swap(from, to);
        }
        const Deck& a = m_decks[from];
        const Deck& b = m_decks[to];
        if (a.pTrack == b.pTrack) {
            return;
        }
        m_mixFrom = from;
        m_mixTo = to;
        m_mix = Mix();
        m_mix.from = a.pTrack->getId();
        m_mix.to = b.pTrack->getId();
        m_mix.fromTitle = titleOf(a.pTrack);
        m_mix.toTitle = titleOf(b.pTrack);
        m_mix.fromFrame = a.frame;
        m_mix.toFrame = b.frame;
        m_mix.start = QDateTime::currentDateTime();
        m_mix.keyFits = keysFit(a.pTrack->getKey(), b.pTrack->getKey());
        m_mixOver = m_slipTime = m_slipWorst = 0.0;
        return;
    }
    const Deck& a = m_decks[m_mixFrom];
    const Deck& b = m_decks[m_mixTo];
    const bool sameTracks = a.pTrack && b.pTrack && a.pTrack->getId() == m_mix.from &&
            b.pTrack->getId() == m_mix.to;
    if (!sameTracks || !a.audible || !b.audible) {
        m_mixOver += seconds;
        if (!sameTracks || m_mixOver > 1.5) {
            finishTransition();
        }
        return;
    }
    m_mixOver = 0.0;
    const double bpmA = get(a.group, QStringLiteral("bpm"));
    const double bpmB = get(b.group, QStringLiteral("bpm"));
    if (bpmA > 0) {
        m_mix.beats += seconds * bpmA / 60.0;
    }
    // Where the beat slipped: both at the same tempo, but the beats apart
    // for half a second or more
    double apart = 0.0;
    if (bpmA > 0 && bpmB > 0 && std::abs(bpmA / bpmB - 1.0) < 0.03) {
        double phase = get(a.group, QStringLiteral("beat_distance")) -
                get(b.group, QStringLiteral("beat_distance"));
        phase -= std::round(phase);
        apart = std::abs(phase) * 60000.0 / bpmA;
        m_mix.driftSum += apart;
        ++m_mix.driftCount;
    }
    if (apart > kSlipMs) {
        m_slipTime += seconds;
        m_slipWorst = std::max(m_slipWorst, apart);
    } else if (m_slipTime > 0) {
        if (m_slipTime >= 0.5) {
            m_slips.push_back({QDateTime::currentDateTime().addMSecs(
                                       static_cast<qint64>(-1000.0 * m_slipTime)),
                    m_slipWorst,
                    m_mix.fromTitle + QStringLiteral("  >  ") + m_mix.toTitle});
        }
        m_slipTime = m_slipWorst = 0.0;
    }
}

void MixAssistant::finishTransition() {
    const Deck& a = m_decks[m_mixFrom];
    const Deck& b = m_decks[m_mixTo];
    // The new track has to stay: a quick touch of a fader is no transition
    const bool stayed = b.audible && b.pTrack && b.pTrack->getId() == m_mix.to &&
            !(a.audible && a.pTrack && a.pTrack->getId() == m_mix.from);
    if (m_slipTime >= 0.5) {
        m_slips.push_back({m_mix.start, m_slipWorst,
                m_mix.fromTitle + QStringLiteral("  >  ") + m_mix.toTitle});
    }
    m_mixFrom = m_mixTo = -1;
    if (!stayed || m_mix.beats < 4.0) {
        return;
    }
    const double drift = m_mix.driftCount > 0 ? m_mix.driftSum / m_mix.driftCount : 0.0;
    double score = 100.0 - std::min(45.0, 1.5 * std::max(0.0, drift - 4.0)) -
            std::min(25.0, 2.5 * m_mix.vocalSeconds);
    score -= m_mix.keyFits ? 0.0 : 12.0;
    score -= m_mix.beats < 16 ? 6.0 : 0.0;
    m_mix.score = static_cast<int>(std::lround(std::clamp(score, 0.0, 100.0)));
    m_mix.liked = memoryIndex(m_mix.from, m_mix.to) >= 0;
    m_mixes.push_back(m_mix);
    emit setChanged();
}

// ---------------------------------------------------------------- Mix Memory

int MixAssistant::memoryIndex(TrackId from, TrackId to) const {
    for (int i = 0; i < static_cast<int>(m_memory.size()); ++i) {
        if (m_memory[i].from == from && m_memory[i].to == to) {
            return i;
        }
    }
    return -1;
}

void MixAssistant::likeLastMix() {
    // The transition going on counts as well
    Mix* pMix = m_mixFrom >= 0 ? &m_mix : (m_mixes.empty() ? nullptr : &m_mixes.back());
    if (!pMix) {
        setMessage(tr("No mix yet: mix two tracks first"));
        return;
    }
    pMix->liked = true;
    const int known = memoryIndex(pMix->from, pMix->to);
    if (known >= 0) {
        m_memory[known] = *pMix;
    } else {
        m_memory.push_back(*pMix);
    }
    saveMemory();
    setMessage(tr("Mix saved in your memory"));
    emit setChanged();
    refreshSuggestions();
}

void MixAssistant::forgetMix(int fromId, int toId) {
    const int known = memoryIndex(TrackId(QVariant(fromId)), TrackId(QVariant(toId)));
    if (known < 0) {
        return;
    }
    m_memory.erase(m_memory.begin() + known);
    saveMemory();
    refreshSuggestions();
}

void MixAssistant::loadMemory() {
    QFile file(QDir(m_pConfig->getSettingsPath()).filePath(QStringLiteral("mix_memory.json")));
    if (!file.open(QIODevice::ReadOnly)) {
        return;
    }
    const QJsonArray mixes = QJsonDocument::fromJson(file.readAll())
                                     .object()
                                     .value(QStringLiteral("mixes"))
                                     .toArray();
    for (const auto& value : mixes) {
        const QJsonObject obj = value.toObject();
        Mix mix;
        mix.from = TrackId(QVariant(obj.value(QStringLiteral("from")).toInt(-1)));
        mix.to = TrackId(QVariant(obj.value(QStringLiteral("to")).toInt(-1)));
        mix.fromTitle = obj.value(QStringLiteral("fromTitle")).toString();
        mix.toTitle = obj.value(QStringLiteral("toTitle")).toString();
        mix.fromFrame = obj.value(QStringLiteral("fromFrame")).toDouble();
        mix.toFrame = obj.value(QStringLiteral("toFrame")).toDouble();
        mix.beats = obj.value(QStringLiteral("beats")).toDouble();
        mix.score = obj.value(QStringLiteral("score")).toInt();
        mix.start = QDateTime::fromString(
                obj.value(QStringLiteral("date")).toString(), Qt::ISODate);
        mix.liked = true;
        if (mix.from.isValid() && mix.to.isValid()) {
            m_memory.push_back(mix);
        }
    }
}

void MixAssistant::saveMemory() const {
    QJsonArray mixes;
    for (const Mix& mix : m_memory) {
        mixes.append(QJsonObject{
                {QStringLiteral("from"), mix.from.toVariant().toInt()},
                {QStringLiteral("to"), mix.to.toVariant().toInt()},
                {QStringLiteral("fromTitle"), mix.fromTitle},
                {QStringLiteral("toTitle"), mix.toTitle},
                {QStringLiteral("fromFrame"), mix.fromFrame},
                {QStringLiteral("toFrame"), mix.toFrame},
                {QStringLiteral("beats"), mix.beats},
                {QStringLiteral("score"), mix.score},
                {QStringLiteral("date"), mix.start.toString(Qt::ISODate)}});
    }
    // Written aside and swapped: never half a file
    QSaveFile file(QDir(m_pConfig->getSettingsPath()).filePath(QStringLiteral("mix_memory.json")));
    if (!file.open(QIODevice::WriteOnly) ||
            file.write(QJsonDocument(QJsonObject{{QStringLiteral("mixes"), mixes}}).toJson()) < 0 ||
            !file.commit()) {
        qWarning() << "Mix Memory: nao foi possivel gravar" << file.fileName();
    }
}

// ----------------------------------------------- Energy Path and suggestions

void MixAssistant::refreshSuggestions() {
    m_suggestions.clear();
    const Deck* pLeader = leader();
    TrackPointer pReference = pLeader ? pLeader->pTrack : TrackPointer();
    if (!pReference) {
        for (const Deck& deck : m_decks) {
            if (deck.pTrack) {
                pReference = deck.pTrack;
                break;
            }
        }
    }
    if (!pReference || !m_pTracks) {
        emit suggestionsChanged();
        return;
    }
    const double referenceBpm = pReference->getBpm();
    const int referenceEnergy = pReference->getEnergy();
    const auto referenceKey = pReference->getKey();
    QSet<TrackId> used;
    for (const Deck& deck : m_decks) {
        if (deck.pTrack) {
            used.insert(deck.pTrack->getId());
        }
    }
    const auto waiting = [this](TrackId id) {
        return std::any_of(m_decks.begin(), m_decks.end(), [&](const Deck& deck) {
            return deck.pTrack && !deck.playing && deck.pTrack->getId() == id;
        });
    };
    for (const Played& played : m_played) {
        used.insert(played.id);
    }
    struct Row {
        TrackId id;
        QString title;
        double bpm;
        int energy;
        QString key;
        bool keyFits;
        double change;
        double cost;
    };
    std::vector<Row> rows;
    QHash<TrackId, std::size_t> rowOf;
    QSqlQuery query(m_pTracks->internalCollection()->database());
    if (!query.exec(QStringLiteral(
                "SELECT library.id, library.artist, library.title, library.bpm, "
                "library.key_id, library.energy "
                "FROM library JOIN track_locations ON library.location = track_locations.id "
                "WHERE library.mixxx_deleted != 1 AND track_locations.fs_deleted != 1 "
                "AND library.bpm > 0"))) {
        qWarning() << "Energy Path: falha ao ler a biblioteca" << query.lastError();
        emit suggestionsChanged();
        return;
    }
    while (query.next()) {
        Row row;
        row.id = TrackId(query.value(0));
        const QString artist = query.value(1).toString();
        const QString title = query.value(2).toString();
        row.title = artist.isEmpty() ? title : artist + QStringLiteral(" - ") + title;
        row.bpm = query.value(3).toDouble();
        const auto key = KeyUtils::keyFromNumericValue(query.value(4).toInt());
        row.key = key == track::io::key::INVALID ? QString() : KeyUtils::keyToString(key);
        row.keyFits = keysFit(referenceKey, key);
        row.energy = query.value(5).toInt();
        const double factor = autosync::followFactor(row.bpm, referenceBpm);
        row.change = referenceBpm > 0 ? (referenceBpm * factor / row.bpm - 1.0) * 100.0 : 0.0;
        row.cost = std::abs(row.change) + (row.keyFits ? 0.0 : 4.0) + (factor == 1.0 ? 0.0 : 5.0);
        rowOf.insert(row.id, rows.size());
        rows.push_back(row);
    }
    const auto add = [this](const Row& row, const QString& kind, double bars) {
        m_suggestions.append(QVariantMap{
                {QStringLiteral("id"), row.id.toVariant().toInt()},
                {QStringLiteral("kind"), kind},
                {QStringLiteral("title"), row.title},
                {QStringLiteral("bpm"), row.bpm},
                {QStringLiteral("energy"), row.energy},
                {QStringLiteral("key"), row.key},
                {QStringLiteral("keyFits"), row.keyFits},
                {QStringLiteral("change"), row.change},
                {QStringLiteral("bars"), bars}});
    };
    for (const Mix& mix : m_memory) {
        const auto it = rowOf.constFind(mix.to);
        if (mix.from != pReference->getId() || it == rowOf.constEnd() ||
                (used.contains(mix.to) && !waiting(mix.to))) {
            continue;
        }
        add(rows[*it], QStringLiteral("memory"), mix.beats / 4.0);
    }
    // The best few of each way to go. Far tempos are left out here: they
    // can be mixed, but are not a suggestion
    const auto best = [&](const QString& kind, int from, int to) {
        std::vector<const Row*> fits;
        for (const Row& row : rows) {
            const int step = row.energy - referenceEnergy;
            if (row.energy > 0 && step >= from && step <= to && !used.contains(row.id) &&
                    std::abs(row.change) <= 8.0) {
                fits.push_back(&row);
            }
        }
        const std::size_t count = std::min<std::size_t>(3, fits.size());
        std::partial_sort(fits.begin(), fits.begin() + count, fits.end(),
                [](const Row* pA, const Row* pB) { return pA->cost < pB->cost; });
        for (std::size_t i = 0; i < count; ++i) {
            add(*fits[i], kind, 0.0);
        }
    };
    if (referenceEnergy > 0) {
        best(QStringLiteral("up"), 1, 3);
        best(QStringLiteral("hold"), 0, 0);
        best(QStringLiteral("breathe"), -3, -1);
    }
    emit suggestionsChanged();
}

QVariantList MixAssistant::path() const {
    QVariantList list;
    for (const Played& played : m_played) {
        list.append(QVariantMap{{QStringLiteral("title"), played.title},
                {QStringLiteral("artist"), played.artist},
                {QStringLiteral("energy"), played.energy},
                {QStringLiteral("bpm"), played.bpm},
                {QStringLiteral("key"), played.key},
                {QStringLiteral("time"), played.start.toString(QStringLiteral("HH:mm"))}});
    }
    return list;
}

// --------------------------------------------------------------- Mix Preview

TrackPointer MixAssistant::nextTrack() const {
    const auto inUse = [this](const TrackPointer& pTrack) {
        return std::any_of(m_decks.begin(), m_decks.end(), [&](const Deck& deck) {
            return deck.audible && deck.pTrack == pTrack;
        });
    };
    if (m_pSelected && !inUse(m_pSelected)) {
        return m_pSelected;
    }
    for (const Deck& deck : m_decks) {
        if (deck.pTrack && !deck.playing) {
            return deck.pTrack;
        }
    }
    return nullptr;
}

void MixAssistant::preview(int trackId) {
    if (m_rendering) {
        return;
    }
    const Deck* pLeader = leader();
    if (!pLeader) {
        setMessage(tr("Play a track first"));
        return;
    }
    const TrackPointer pNext = trackId > 0
            ? m_pTracks->getTrackById(TrackId(QVariant(trackId)))
            : nextTrack();
    if (!pNext || pNext == pLeader->pTrack) {
        setMessage(tr("Choose the next track in the library"));
        return;
    }
    const BeatsPointer pOutBeats = pLeader->pTrack->getBeats();
    const BeatsPointer pInBeats = pNext->getBeats();
    if (!pOutBeats || !pInBeats) {
        setMessage(tr("This track was not analyzed yet: load it into a deck first"));
        return;
    }
    // Where they meet: the point of the mix the DJ liked, else the mix out
    // of the track playing and the mix in of the next one
    double outFrame = cueStart(pLeader->pTrack, CueType::Outro);
    double inFrame = cueStart(pNext, CueType::Intro);
    const int known = memoryIndex(pLeader->pTrack->getId(), pNext->getId());
    if (known >= 0) {
        outFrame = m_memory[known].fromFrame;
        inFrame = m_memory[known].toFrame;
    }
    const auto bar = [](const BeatsPointer& pBeats, double frame) {
        return std::round(BeatUtils::beatNumberAt(pBeats, frame));
    };
    double outBeat = outFrame >= 0
            ? bar(pOutBeats, outFrame)
            : 4.0 * std::floor(bar(pOutBeats,
                                       pLeader->pTrack->getDuration() *
                                               pLeader->pTrack->getSampleRate().toDouble()) /
                               4.0) -
                    64.0;
    const double nowBeat = BeatUtils::beatNumberAt(pOutBeats, pLeader->frame);
    if (outBeat < nowBeat) {
        // Already past it: how it would sound from the next phrase on
        outBeat += 32.0 * std::ceil((nowBeat - outBeat) / 32.0);
    }
    const double inBeat = bar(pInBeats, std::max(0.0, inFrame));
    const double ratio = autosync::followFactor(
            pNext->getBpm(), pLeader->pTrack->getBpm());
    mixpreview::Side out;
    out.pTrack = pLeader->pTrack;
    out.startFrame = frameAtBeat(pOutBeats, outBeat - 16.0);
    out.lengthFrames = frameAtBeat(pOutBeats, outBeat + 48.0) - out.startFrame;
    mixpreview::Side in;
    in.pTrack = pNext;
    in.startFrame = frameAtBeat(pInBeats, inBeat);
    in.lengthFrames = frameAtBeat(pInBeats, inBeat + 48.0 * ratio) - in.startFrame;

    stopPreview();
    m_rendering = true;
    m_previewTitle = titleOf(pNext);
    publishState();
    const QString path = QDir::temp().filePath(
            QStringLiteral("trackidj_preview_%1.wav").arg(++m_previewSerial % 2));
    // The tracks come back with the result: their last reference is never
    // dropped in the worker thread
    struct Job {
        mixpreview::Side out;
        mixpreview::Side in;
        QString error;
    };
    auto pJob = std::make_shared<Job>(Job{out, in, QString()});
    QtConcurrent::run(&m_worker, [pJob, path]() mutable {
        pJob->error = mixpreview::render(pJob->out, pJob->in, path);
        return std::exchange(pJob, nullptr);
    }).then(this, [this, path](std::shared_ptr<Job> pDone) {
        m_rendering = false;
        if (!pDone->error.isEmpty()) {
            m_previewTitle.clear();
            qWarning() << "Mix Preview:" << pDone->error;
            setMessage(tr("The preview could not be made"));
            return;
        }
        // Not a track of the library: a temporary one, only to be heard
        const TrackPointer pPreview = Track::newTemporary(path);
        pPreview->setTitle(QStringLiteral("MIX PREVIEW"));
        pPreview->setArtist(m_previewTitle);
        m_pPlayerManager->slotLoadTrackToPlayer(pPreview, kPreviewDeck, true);
        qInfo() << "Mix Preview: tocando no fone," << m_previewTitle;
        publishState();
    });
}

void MixAssistant::stopPreview() {
    if (m_previewTitle.isEmpty() || m_rendering) {
        return;
    }
    m_previewTitle.clear();
    set(kPreviewDeck, QStringLiteral("play"), 0.0);
    press(kPreviewDeck, QStringLiteral("eject"));
    publishState();
}

void MixAssistant::load(int trackId) {
    const TrackPointer pTrack = m_pTracks->getTrackById(TrackId(QVariant(trackId)));
    if (!pTrack) {
        return;
    }
    // A stopped deck, the one with this track already or 1 and 2 first
    const Deck* pTarget = nullptr;
    for (const Deck& deck : m_decks) {
        if (!deck.playing && deck.pTrack == pTrack) {
            pTarget = &deck;
        }
    }
    for (int i = 0; !pTarget && i < std::min<int>(2, m_decks.size()); ++i) {
        if (!m_decks[i].playing) {
            pTarget = &m_decks[i];
        }
    }
    if (!pTarget) {
        setMessage(tr("Both decks are playing"));
        return;
    }
    const Deck* pLeader = leader();
    const int known = pLeader ? memoryIndex(pLeader->pTrack->getId(), pTrack->getId()) : -1;
    m_pendingId = pTrack->getId();
    m_pendingGroup = pTarget->group;
    m_pendingFrame = known >= 0 ? m_memory[known].toFrame : -1.0;
    m_pendingTicks = 0;
    if (pTarget->pTrack != pTrack) {
        m_pPlayerManager->slotLoadTrackToPlayer(pTrack, pTarget->group, false);
    }
}

void MixAssistant::updateLoad() {
    if (m_pendingGroup.isEmpty()) {
        return;
    }
    // The track is ready a moment after it was loaded (the deck goes to its
    // cue first): then to the point where the liked mix started
    ++m_pendingTicks;
    for (const Deck& deck : m_decks) {
        if (deck.group != m_pendingGroup) {
            continue;
        }
        const double samples = get(deck.group, QStringLiteral("track_samples"));
        const bool ready = deck.pTrack && deck.pTrack->getId() == m_pendingId && samples > 0 &&
                m_pendingTicks > 10;
        if (ready && !deck.playing && m_pendingFrame >= 0) {
            set(deck.group, QStringLiteral("playposition"), 2.0 * m_pendingFrame / samples);
        }
        if (ready || deck.playing || m_pendingTicks > 10000 / kTickMs) {
            m_pendingGroup.clear();
        }
        return;
    }
    m_pendingGroup.clear();
}

// ---------------------------------------------------------------- Set Report

void MixAssistant::newSet() {
    if (m_played.size() >= 2) {
        saveReport(false);
    }
    m_played.clear();
    m_mixes.clear();
    m_slips.clear();
    m_setStart = QDateTime::currentDateTime();
    for (Deck& deck : m_decks) {
        deck.logged = false;
        deck.audibleSeconds = 0.0;
    }
    emit setChanged();
}

QVariantMap MixAssistant::report() const {
    std::vector<const Mix*> best;
    for (const Mix& mix : m_mixes) {
        best.push_back(&mix);
    }
    std::stable_sort(best.begin(), best.end(), [](const Mix* pA, const Mix* pB) {
        return pA->score > pB->score;
    });
    const auto clock = QStringLiteral("HH:mm:ss");
    QVariantList mixes;
    for (std::size_t i = 0; i < std::min<std::size_t>(5, best.size()); ++i) {
        mixes.append(QVariantMap{
                {QStringLiteral("time"), best[i]->start.toString(clock)},
                {QStringLiteral("from"), best[i]->fromTitle},
                {QStringLiteral("to"), best[i]->toTitle},
                {QStringLiteral("bars"), qRound(best[i]->beats / 4.0)},
                {QStringLiteral("score"), best[i]->score},
                {QStringLiteral("liked"), best[i]->liked}});
    }
    QVariantList slips;
    for (const Slip& slip : m_slips) {
        slips.append(QVariantMap{{QStringLiteral("time"), slip.when.toString(clock)},
                {QStringLiteral("ms"), qRound(slip.ms)},
                {QStringLiteral("tracks"), slip.tracks}});
    }
    const qint64 seconds = m_played.empty()
            ? 0
            : m_played.front().start.secsTo(QDateTime::currentDateTime());
    return QVariantMap{{QStringLiteral("tracks"), static_cast<int>(m_played.size())},
            {QStringLiteral("minutes"), static_cast<int>(seconds / 60)},
            {QStringLiteral("mixCount"), static_cast<int>(m_mixes.size())},
            {QStringLiteral("mixes"), mixes},
            {QStringLiteral("slips"), slips}};
}

QString MixAssistant::saveReport(bool open) {
    if (m_played.empty()) {
        setMessage(tr("No tracks played yet"));
        return QString();
    }
    QString base = m_pRecording ? m_pRecording->getRecordingDir() : QString();
    if (base.isEmpty() || !QDir(base).exists()) {
        base = m_pConfig->getSettingsPath();
    }
    const QDir dir(QDir(base).filePath(QStringLiteral("Set Reports")));
    if (!dir.mkpath(QStringLiteral("."))) {
        setMessage(tr("The report could not be saved"));
        return QString();
    }
    const QDateTime start = m_played.front().start;
    const QString path = dir.filePath(QStringLiteral("Set %1.html")
                    .arg(start.toString(QStringLiteral("yyyy-MM-dd HH-mm"))));
    const auto text = [](const QString& value) { return value.toHtmlEscaped(); };
    const QVariantMap data = report();
    QString html = QStringLiteral(
            "<!DOCTYPE html><html><head><meta charset=\"utf-8\">"
            "<meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">"
            "<title>TRACK IDJ - %1</title><style>"
            "body{background:#161616;color:#eee;font:15px/1.5 'Segoe UI',sans-serif;"
            "max-width:860px;margin:32px auto;padding:0 16px}"
            "h1{font-size:24px;margin:0}h2{font-size:15px;color:#9a9a9a;margin:28px 0 8px;"
            "border-bottom:1px solid #333;padding-bottom:4px}"
            "table{width:100%;border-collapse:collapse}"
            "td{padding:5px 8px 5px 0;vertical-align:top;border-bottom:1px solid #262626}"
            "td.t{color:#9a9a9a;white-space:nowrap;font-variant-numeric:tabular-nums}"
            "p{color:#9a9a9a}</style></head><body><h1>TRACK IDJ</h1><p>%1 &middot; %2</p>")
                           .arg(text(start.toString(QStringLiteral("dd/MM/yyyy HH:mm"))),
                                   text(tr("%1 tracks, %2 minutes, %3 mixes")
                                                .arg(data.value(QStringLiteral("tracks")).toInt())
                                                .arg(data.value(QStringLiteral("minutes")).toInt())
                                                .arg(data.value(QStringLiteral("mixCount"))
                                                                .toInt())));
    const auto row = [&html, &text](const QStringList& cells) {
        html += QStringLiteral("<tr>");
        for (int i = 0; i < cells.size(); ++i) {
            html += (i == 1 ? QStringLiteral("<td>") : QStringLiteral("<td class=\"t\">")) +
                    text(cells[i]) + QStringLiteral("</td>");
        }
        html += QStringLiteral("</tr>");
    };
    html += QStringLiteral("<h2>%1</h2><table>").arg(text(tr("Tracks")));
    for (const Played& played : m_played) {
        row({played.start.toString(QStringLiteral("HH:mm")),
                played.artist.isEmpty() ? played.title
                                        : played.artist + QStringLiteral(" - ") + played.title,
                QStringLiteral("%1 BPM").arg(played.bpm, 0, 'f', 1),
                played.key,
                played.energy > 0 ? tr("Energy %1").arg(played.energy) : QString()});
    }
    html += QStringLiteral("</table><h2>%1</h2><table>").arg(text(tr("Best mixes")));
    for (const QVariant& value : data.value(QStringLiteral("mixes")).toList()) {
        const QVariantMap mix = value.toMap();
        row({mix.value(QStringLiteral("time")).toString(),
                mix.value(QStringLiteral("from")).toString() + QStringLiteral("  >  ") +
                        mix.value(QStringLiteral("to")).toString(),
                tr("%1 bars").arg(mix.value(QStringLiteral("bars")).toInt()),
                QStringLiteral("%1/100").arg(mix.value(QStringLiteral("score")).toInt())});
    }
    html += QStringLiteral("</table><h2>%1</h2>").arg(text(tr("Where the beat slipped")));
    if (m_slips.empty()) {
        html += QStringLiteral("<p>%1</p>").arg(text(tr("Nowhere: all mixes on the beat")));
    } else {
        html += QStringLiteral("<table>");
        for (const QVariant& value : data.value(QStringLiteral("slips")).toList()) {
            const QVariantMap slip = value.toMap();
            row({slip.value(QStringLiteral("time")).toString(),
                    slip.value(QStringLiteral("tracks")).toString(),
                    QStringLiteral("%1 ms").arg(slip.value(QStringLiteral("ms")).toInt())});
        }
        html += QStringLiteral("</table>");
    }
    html += QStringLiteral("</body></html>");
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly) || file.write(html.toUtf8()) < 0 || !file.commit()) {
        setMessage(tr("The report could not be saved"));
        return QString();
    }
    qInfo() << "Set Report:" << path;
    if (open) {
        QDesktopServices::openUrl(QUrl::fromLocalFile(path));
    }
    return path;
}

// ---------------------------------------------------------------------- state

void MixAssistant::publishState() {
    QVariantMap state;
    QString saving;
    for (const Deck& deck : m_decks) {
        if (deck.loopRunning) {
            saving = deck.group;
        }
    }
    state.insert(QStringLiteral("saving"), saving);
    state.insert(QStringLiteral("clash"), m_clash);
    state.insert(QStringLiteral("ducking"),
            std::any_of(m_decks.begin(), m_decks.end(), [](const Deck& deck) {
                return deck.duckedFrom >= 0;
            }));
    // The guard needs the vocals of both tracks
    int voices = 0;
    int loaded = 0;
    for (const Deck& deck : m_decks) {
        loaded += deck.pTrack ? 1 : 0;
        voices += deck.pTrack && deck.pVocals ? 1 : 0;
    }
    state.insert(QStringLiteral("loaded"), loaded);
    state.insert(QStringLiteral("voices"), voices);
    const bool previewing = !m_rendering && !m_previewTitle.isEmpty() &&
            get(kPreviewDeck, QStringLiteral("play")) > 0;
    state.insert(QStringLiteral("rendering"), m_rendering);
    state.insert(QStringLiteral("previewing"), previewing);
    state.insert(QStringLiteral("previewTitle"), m_previewTitle);
    state.insert(QStringLiteral("message"), m_message);
    const Deck* pLeader = leader();
    state.insert(QStringLiteral("playing"), pLeader ? titleOf(pLeader->pTrack) : QString());
    state.insert(QStringLiteral("energy"), pLeader ? pLeader->pTrack->getEnergy() : 0);
    // The liked mix of the track waiting: bars until its point
    int barsToMix = -1;
    if (pLeader) {
        const BeatsPointer pBeats = pLeader->pTrack->getBeats();
        for (const Deck& deck : m_decks) {
            if (!pBeats || !deck.pTrack || deck.playing) {
                continue;
            }
            const int known = memoryIndex(pLeader->pTrack->getId(), deck.pTrack->getId());
            if (known < 0) {
                continue;
            }
            const double beats = BeatUtils::beatNumberAt(pBeats, m_memory[known].fromFrame) -
                    BeatUtils::beatNumberAt(pBeats, pLeader->frame);
            if (beats > 0) {
                barsToMix = static_cast<int>(std::ceil(beats / 4.0));
            }
        }
    }
    state.insert(QStringLiteral("barsToMix"), barsToMix);
    state.insert(QStringLiteral("canLike"), m_mixFrom >= 0 || !m_mixes.empty());
    state.insert(QStringLiteral("liked"),
            m_mixFrom >= 0 ? m_mix.liked : (!m_mixes.empty() && m_mixes.back().liked));
    if (state != m_state) {
        m_state = state;
        emit stateChanged();
    }
}

} // namespace mixxx

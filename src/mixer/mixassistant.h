#pragma once

#include <QDateTime>
#include <QObject>
#include <QSet>
#include <QString>
#include <QThreadPool>
#include <QTimer>
#include <QVariant>
#include <memory>
#include <optional>
#include <vector>

#include "engine/controls/bpmcontrol.h"
#include "preferences/usersettings.h"
#include "track/track_decl.h"
#include "track/trackid.h"

class ControlObject;
class ControlPushButton;
class Library;
class PlayerManager;
class RecordingManager;
class TrackCollectionManager;

namespace mixxx {

/// SMART MIX of TRACK IDJ, shared by all skins:
/// - Mix Preview: renders how the next track would come in and plays it in
///   the headphones (preview deck), without touching the decks
/// - Mix Memory: keeps the transitions the DJ liked and brings them back
///   when one of those tracks plays
/// - Vocal Guard: warns when two voices sing over each other and, if the DJ
///   wants, lowers the voice of the track coming in (stems)
/// - Energy Path: the energy of the set and tracks to go up, hold or breathe
/// - Save My Mix: a clean loop on the last bars when nothing else plays
/// - Set Report: the tracks, the transitions and where the beat slipped
///
/// Lives in the main thread and only reads and sets controls like a
/// controller does: nothing of it runs in the audio callback. Files are
/// decoded and rendered in one low priority thread.
class MixAssistant : public QObject {
    Q_OBJECT
  public:
    MixAssistant(UserSettingsPointer pConfig,
            std::shared_ptr<PlayerManager> pPlayerManager,
            std::shared_ptr<TrackCollectionManager> pTracks,
            std::shared_ptr<Library> pLibrary,
            std::shared_ptr<RecordingManager> pRecording,
            QObject* parent = nullptr);
    ~MixAssistant() override;

    /// Alerts and what the panel shows now
    QVariantMap state() const {
        return m_state;
    }
    /// Tracks to play next: memory, up, hold, breathe
    QVariantList suggestions() const {
        return m_suggestions;
    }
    /// The tracks played in this set, with their energy
    QVariantList path() const;
    QVariantMap report() const;

    void refreshSuggestions();
    /// Renders and plays the transition to a track, 0: the track selected
    /// in the library, else the one waiting in a stopped deck
    void preview(int trackId);
    void stopPreview();
    /// Loads a track into a stopped deck, at the point of a liked mix
    void load(int trackId);
    void likeLastMix();
    void forgetMix(int fromId, int toId);
    void newSet();
    QString saveReport(bool open);

  signals:
    void stateChanged();
    void suggestionsChanged();
    void setChanged();

  private:
    struct VocalMap {
        double secondsPerStep = 0.1;
        std::vector<bool> active;
    };
    struct Deck {
        QString group;
        TrackPointer pTrack;
        bool playing = false;
        bool audible = false;
        double frame = 0.0;
        QDateTime audibleSince;
        double audibleSeconds = 0.0;
        double audibleFromFrame = 0.0;
        bool logged = false;
        // Save My Mix
        double musicEnd = -1.0;
        bool loopArmed = false;
        bool loopRunning = false;
        bool loopDone = false;
        // Vocal Guard
        std::shared_ptr<VocalMap> pVocals;
        bool vocalsAsked = false;
        double duckedFrom = -1.0;
        double duckedTo = -1.0;
        double duckQuiet = 0.0;
    };
    struct Played {
        TrackId id;
        QString artist;
        QString title;
        double bpm = 0.0;
        QString key;
        int energy = 0;
        QDateTime start;
    };
    struct Mix {
        TrackId from;
        TrackId to;
        QString fromTitle;
        QString toTitle;
        double fromFrame = 0.0;
        double toFrame = 0.0;
        double beats = 0.0;
        QDateTime start;
        double driftSum = 0.0;
        int driftCount = 0;
        double vocalSeconds = 0.0;
        bool keyFits = false;
        int score = 0;
        bool liked = false;
    };
    struct Slip {
        QDateTime when;
        double ms = 0.0;
        QString tracks;
    };

    void tick();
    void updateDecks(double seconds);
    /// Phrase Sync chosen while decks are playing
    void updateSyncEngine();
    void updateSaveMyMix();
    void updateVocalGuard(double seconds);
    void updateTransition(double seconds);
    void finishTransition();
    void updateLoad();
    void publishState();
    void askVocals(Deck* pDeck);
    void restoreVocal(Deck* pDeck);
    bool vocalAt(const Deck& deck, double fromSeconds, double toSeconds) const;
    const Deck* leader() const;
    TrackPointer nextTrack() const;
    int memoryIndex(TrackId from, TrackId to) const;
    void loadMemory();
    void saveMemory() const;
    void setMessage(const QString& text);

    const UserSettingsPointer m_pConfig;
    const std::shared_ptr<PlayerManager> m_pPlayerManager;
    const std::shared_ptr<TrackCollectionManager> m_pTracks;
    const std::shared_ptr<RecordingManager> m_pRecording;

    std::unique_ptr<ControlPushButton> m_pOpen;
    std::unique_ptr<ControlPushButton> m_pSaveMyMix;
    std::unique_ptr<ControlPushButton> m_pVocalGuard;
    std::unique_ptr<ControlObject> m_pVocalClash;
    std::unique_ptr<ControlPushButton> m_pPreview;
    std::unique_ptr<ControlPushButton> m_pLike;

    QTimer m_timer;
    QThreadPool m_worker;
    std::vector<Deck> m_decks;
    TrackPointer m_pSelected;

    std::vector<Played> m_played;
    std::vector<Mix> m_mixes;
    std::vector<Slip> m_slips;
    std::vector<Mix> m_memory;
    QDateTime m_setStart;

    // The transition going on: decks, and how long it has been over
    int m_mixFrom = -1;
    int m_mixTo = -1;
    Mix m_mix;
    double m_mixOver = 0.0;
    double m_slipTime = 0.0;
    double m_slipWorst = 0.0;

    int m_clash = 0;
    double m_clashHold = 0.0;
    TrackId m_leaderId;
    BpmControl::SyncEngine m_syncEngine = BpmControl::syncEngine();
    int m_ticks = 0;

    TrackId m_pendingId;
    QString m_pendingGroup;
    double m_pendingFrame = -1.0;
    int m_pendingTicks = 0;

    int m_previewSerial = 0;
    bool m_rendering = false;
    QString m_previewTitle;
    QString m_message;
    int m_messageTicks = 0;

    QVariantMap m_state;
    QVariantList m_suggestions;
};

} // namespace mixxx

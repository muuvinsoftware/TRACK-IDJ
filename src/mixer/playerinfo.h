// Helper class to have easy access
#pragma once

#include <QAtomicInt>
#include <QMap>
#include <QMutex>
#include <QObject>

#include "control/pollingcontrolproxy.h"
#include "proto/keys.pb.h"
#include "track/track_decl.h"

class PlayerInfo : public QObject {
    Q_OBJECT
  public:
    static PlayerInfo& create();
    static PlayerInfo& instance();
    static void destroy();
    TrackPointer getTrackInfo(const QString& group);
    void setTrackInfo(const QString& group, const TrackPointer& trackInfoObj);
    TrackPointer getCurrentPlayingTrack();
    int getCurrentPlayingDeck();
    /// Tempo and key of the track as heard: with the tempo fader (and the key
    /// shift) of the deck that is playing it. Of the file when it is not the
    /// track playing.
    double getPlayingBpm(const TrackPointer& pTrack);
    mixxx::track::io::key::ChromaticKey getPlayingKey(const TrackPointer& pTrack);
    QMap<QString, TrackPointer> getLoadedTracks();
    QStringList getPlayerGroupsWithTracksLoaded(const TrackPointerList& tracks) const;
    bool isTrackLoaded(const TrackPointer& pTrack) const;
    bool isFileLoaded(const QString& track_location) const;

    int numDecks() const;
    int numPreviewDecks() const;
    int numSamplers() const;

  signals:
    void currentPlayingDeckChanged(int deck);
    void currentPlayingTrackChanged(TrackPointer pTrack);
    /// The tempo or the key of the playing deck changed and settled
    void currentPlayingTempoChanged(TrackPointer pTrack);
    void trackChanged(const QString& group, TrackPointer pNewTrack, TrackPointer pOldTrack);

  private:
    class DeckControls {
        public:
          DeckControls(const QString& group)
                  : m_play(group, "play"),
                    m_pregain(group, "pregain"),
                    m_volume(group, "volume"),
                    m_orientation(group, "orientation"),
                    m_rateRatio(group, "rate_ratio"),
                    m_pitch(group, "pitch") {
          }

          PollingControlProxy m_play;
          PollingControlProxy m_pregain;
          PollingControlProxy m_volume;
          PollingControlProxy m_orientation;
          PollingControlProxy m_rateRatio;
          PollingControlProxy m_pitch;
    };

    void clearControlCache();
    void timerEvent(QTimerEvent* pTimerEvent) override;
    void updateCurrentPlayingDeck();
    void updateCurrentPlayingTempo();
    DeckControls* getDeckControls(int i);

    PlayerInfo();
    ~PlayerInfo() override;

    mutable QMutex m_mutex;

    PollingControlProxy m_xfader;
    PollingControlProxy m_numDecks;
    PollingControlProxy m_numSamplers;
    PollingControlProxy m_numPreviewDecks;

    // QMap is faster than QHash for small count of elements < 50
    QMap<QString, TrackPointer> m_loadedTrackMap;
    QAtomicInt m_currentlyPlayingDeck;
    QList<DeckControls*> m_deckControlList;

    // Tempo and key last told, and of the last check
    double m_toldBpm = 0.0;
    double m_checkedBpm = 0.0;
    mixxx::track::io::key::ChromaticKey m_toldKey = mixxx::track::io::key::INVALID;
    mixxx::track::io::key::ChromaticKey m_checkedKey = mixxx::track::io::key::INVALID;

    static PlayerInfo* m_pPlayerinfo;
};

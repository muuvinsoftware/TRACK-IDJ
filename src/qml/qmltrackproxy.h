#pragma once
#include <QColor>
#include <QObject>
#include <QPointer>
#include <QQmlEngine>
#include <QString>
#include <QUrl>
#include <QtGlobal>

#include "mixer/basetrackplayer.h"
#include "qml/qmlbeatsmodel.h"
#include "qml/qmlcuesmodel.h"
#include "track/track_decl.h"
#include "util/parented_ptr.h"

namespace mixxx {
namespace qml {

class QmlTrackProxy : public QObject {
    Q_OBJECT

    Q_PROPERTY(QString artist READ getArtist WRITE setArtist NOTIFY artistChanged)
    Q_PROPERTY(QString title READ getTitle WRITE setTitle NOTIFY titleChanged)
    Q_PROPERTY(QString album READ getAlbum WRITE setAlbum NOTIFY albumChanged)
    Q_PROPERTY(QString albumArtist READ getAlbumArtist WRITE setAlbumArtist
                    NOTIFY albumArtistChanged)
    Q_PROPERTY(QString genre READ getGenre STORED false NOTIFY genreChanged)
    Q_PROPERTY(QString composer READ getComposer WRITE setComposer NOTIFY composerChanged)
    Q_PROPERTY(QString grouping READ getGrouping WRITE setGrouping NOTIFY groupingChanged)
    Q_PROPERTY(int stars READ getStars WRITE setStars NOTIFY starsChanged)
    Q_PROPERTY(QString year READ getYear WRITE setYear NOTIFY yearChanged)
    Q_PROPERTY(QString trackNumber READ getTrackNumber WRITE setTrackNumber
                    NOTIFY trackNumberChanged)
    Q_PROPERTY(QString trackTotal READ getTrackTotal WRITE setTrackTotal NOTIFY trackTotalChanged)
    Q_PROPERTY(QString comment READ getComment WRITE setComment NOTIFY commentChanged)
    Q_PROPERTY(QString keyText READ getKeyText WRITE setKeyText NOTIFY keyTextChanged)
    Q_PROPERTY(QColor color READ getColor WRITE setColor NOTIFY colorChanged)
    Q_PROPERTY(double duration READ getDuration NOTIFY durationChanged)
    Q_PROPERTY(int sampleRate READ getSampleRate NOTIFY sampleRateChanged)
    Q_PROPERTY(QUrl coverArtUrl READ getCoverArtUrl NOTIFY coverArtUrlChanged)
    Q_PROPERTY(QUrl trackLocationUrl READ getTrackLocationUrl NOTIFY trackLocationUrlChanged)

    Q_PROPERTY(mixxx::qml::QmlBeatsModel* beatsModel READ getBeatsModel CONSTANT);
    // Tempo range of the beat grid (BPM of 8 beat windows, without the 5 %
    // most extreme ones) and whether the tempo varies (more than 1 %)
    Q_PROPERTY(double bpmMin READ getBpmMin NOTIFY tempoRangeChanged)
    Q_PROPERTY(double bpmMax READ getBpmMax NOTIFY tempoRangeChanged)
    Q_PROPERTY(bool variableTempo READ isVariableTempo NOTIFY tempoRangeChanged)
    Q_PROPERTY(mixxx::qml::QmlCuesModel* hotcuesModel READ getCuesModel CONSTANT);

    QML_NAMED_ELEMENT(Track)
    QML_UNCREATABLE("Only accessible via Mixxx.PlayerManager and Mixxx.Library")
  public:
    explicit QmlTrackProxy(TrackPointer track, QObject* parent = nullptr);

    QString getTrack() const;
    QString getTitle() const;
    QString getArtist() const;
    QString getAlbum() const;
    QString getAlbumArtist() const;
    QString getGenre() const;
    QString getComposer() const;
    QString getGrouping() const;
    QString getYear() const;
    int getStars() const;
    QString getTrackNumber() const;
    QString getTrackTotal() const;
    QString getComment() const;
    QString getKeyText() const;
    QColor getColor() const;
    double getDuration() const;
    int getSampleRate() const;
    QUrl getCoverArtUrl() const;
    QUrl getTrackLocationUrl() const;

    QmlBeatsModel* getBeatsModel() const {
        return m_pBeatsModel.get();
    }

    QmlCuesModel* getCuesModel() const {
        return m_pHotcuesModel.get();
    }

    /// How sure the beat grid is, bar by bar (written by the beat analysis):
    /// one line per bar "<start as a fraction of the track> <0 to 4>", empty
    /// while not measured yet
    Q_INVOKABLE QString gridConfidence() const;

    /// How much bass the track has at this point of it (position as a
    /// fraction of the track), from the low band of its analyzed waveform:
    /// the strongest low in about half a second around it, against the low
    /// of the loud parts of the whole track (1 = as much as there; 0 = none).
    /// -1 while the waveform is not analyzed.
    Q_INVOKABLE double bassPresence(double position) const;


    TrackPointer internal() const {
        return m_pTrack;
    }

    double getBpmMin() const {
        return m_bpmMin;
    }
    double getBpmMax() const {
        return m_bpmMax;
    }
    bool isVariableTempo() const {
        return m_bpmMin > 0 && m_bpmMax / m_bpmMin - 1.0 > 0.01;
    }

  public slots:
    void slotBeatsChanged();
    void slotHotcuesChanged();

    void setArtist(const QString& artist);
    void setTitle(const QString& title);
    void setAlbum(const QString& album);
    void setAlbumArtist(const QString& albumArtist);
    void setComposer(const QString& composer);
    void setGrouping(const QString& grouping);
    void setStars(int stars);
    void setYear(const QString& year);
    void setTrackNumber(const QString& trackNumber);
    void setTrackTotal(const QString& trackTotal);
    void setComment(const QString& comment);
    void setKeyText(const QString& keyText);
    void setColor(const QColor& color);

  signals:
    void albumChanged();
    void titleChanged();
    void artistChanged();
    void albumArtistChanged();
    void genreChanged();
    void composerChanged();
    void groupingChanged();
    void starsChanged();
    void yearChanged();
    void trackNumberChanged();
    void trackTotalChanged();
    void commentChanged();
    void keyTextChanged();
    void colorChanged();
    void durationChanged();
    void sampleRateChanged();
    void coverArtUrlChanged();
    void trackLocationUrlChanged();
    void cuesChanged();
    void tempoRangeChanged();

  private:
    void updateTempoRange(const mixxx::BeatsPointer& pBeats,
            mixxx::audio::FramePos trackEndPosition,
            mixxx::audio::SampleRate sampleRate);

    TrackPointer m_pTrack;
    double m_bpmMin = 0;
    double m_bpmMax = 0;
    parented_ptr<QmlBeatsModel> m_pBeatsModel;
    parented_ptr<QmlCuesModel> m_pHotcuesModel;
    // Low of the loud parts of the track, measured once per waveform
    mutable const void* m_pBassWaveform = nullptr;
    mutable double m_bassReference = 0.0;
};

} // namespace qml
} // namespace mixxx

Q_DECLARE_METATYPE(mixxx::qml::QmlTrackProxy*)

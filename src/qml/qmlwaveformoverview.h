#pragma once

#include <QPainter>
#include <QPointer>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickPaintedItem>
#include <QString>
#include <memory>

#include "control/controlproxy.h"
#include "qmltrackproxy.h"
#include "waveform/renderers/cuecoloredsections.h"
#include "waveform/renderers/tracksections.h"
#include "waveform/waveform.h"

class ControlProxy;

namespace mixxx {
namespace qml {

class QmlWaveformOverview : public QQuickPaintedItem {
    Q_OBJECT
    Q_FLAGS(Channels)
    Q_PROPERTY(QString group READ getGroup WRITE setGroup NOTIFY groupChanged)
    Q_PROPERTY(mixxx::qml::QmlTrackProxy* track READ getTrack WRITE setTrack
                    NOTIFY trackChanged REQUIRED)
    Q_PROPERTY(mixxx::qml::QmlWaveformOverview::Channels channels READ
                    getChannels WRITE setChannels NOTIFY channelsChanged)
    Q_PROPERTY(mixxx::qml::QmlWaveformOverview::Renderer renderer READ
                    renderer WRITE setRenderer NOTIFY rendererChanged)
    Q_PROPERTY(bool stereo READ stereo WRITE setStereo NOTIFY stereoChanged)
    Q_PROPERTY(bool normalized READ normalized WRITE setNormalized NOTIFY
                    normalizedChanged)
    Q_PROPERTY(bool minuteMarkers READ minuteMarkers WRITE setMinuteMarkers
                    NOTIFY minuteMarkersChanged)
    Q_PROPERTY(double analyzerProgress READ analyzerProgress WRITE setAnalyzerProgress
                    NOTIFY analyzerProgressChanged)
    Q_PROPERTY(QColor colorHigh MEMBER m_colorHigh NOTIFY colorHighChanged)
    Q_PROPERTY(QColor colorMid MEMBER m_colorMid NOTIFY colorMidChanged)
    Q_PROPERTY(QColor colorLow MEMBER m_colorLow NOTIFY colorLowChanged)
    /// Filtered as solid layers in the exact colors: lows, mids, highs in front
    Q_PROPERTY(bool layered MEMBER m_layered NOTIFY layeredChanged)
    /// "prism", "horizon" or "comet": drawn in this look, like the decks
    Q_PROPERTY(QString look MEMBER m_look NOTIFY lookChanged)
    /// From each hot cue to the next one the waveform takes the cue color
    Q_PROPERTY(bool cueColoredSections MEMBER m_cueColoredSections NOTIFY
                    cueColoredSectionsChanged)
    /// The loud parts of the track fill the height, drawn sharp on the pixels
    /// of the screen
    Q_PROPERTY(bool fillHeight MEMBER m_fillHeight NOTIFY fillHeightChanged)
    QML_NAMED_ELEMENT(WaveformOverview)

  public:
    enum class ChannelFlag : int {
        LeftChannel = 1,
        RightChannel = 2,
        BothChannels = LeftChannel | RightChannel,
    };
    Q_DECLARE_FLAGS(Channels, ChannelFlag)

    enum class Renderer {
        RGB = 1,
        Filtered = 2,
        HSV = 3,
    };
    Q_ENUM(Renderer)

    QmlWaveformOverview(QQuickItem* parent = nullptr);
    ~QmlWaveformOverview() override = default;

    void paint(QPainter* painter) override;
    void componentComplete() override;

    void setTrack(QmlTrackProxy* track);
    QmlTrackProxy* getTrack() const;
    void setGroup(const QString& group);
    QString getGroup() const {
        return m_group;
    }

    void setChannels(Channels channels);
    Channels getChannels() const;
    Renderer renderer() const {
        return m_renderer;
    }
    void setRenderer(Renderer renderer);
    bool stereo() const {
        return m_stereo;
    }
    void setStereo(bool stereo);
    bool normalized() const {
        return m_normalized;
    }
    void setNormalized(bool normalized);
    bool minuteMarkers() const {
        return m_minuteMarkers;
    }
    void setMinuteMarkers(bool minuteMarkers);
    double analyzerProgress() const {
        return m_analyzerProgress;
    }
    void setAnalyzerProgress(double analyzerProgress);

    /// TrackSense: the play position (0 to 1) of the start of the section
    /// under a point of the section strip, or -1 off the strip
    Q_INVOKABLE double sectionPositionAt(double x, double y) const;

  private slots:
    void slotWaveformUpdated();
    void slotCuesUpdated();
    void slotPlayPositionChanged();

  signals:
    void groupChanged();
    void trackChanged();
    void channelsChanged(mixxx::qml::QmlWaveformOverview::Channels channels);
    void rendererChanged(mixxx::qml::QmlWaveformOverview::Renderer renderer);
    void stereoChanged();
    void normalizedChanged();
    void minuteMarkersChanged();
    void analyzerProgressChanged();
    void colorHighChanged(const QColor& color);
    void colorMidChanged(const QColor& color);
    void colorLowChanged(const QColor& color);
    void cueColoredSectionsChanged();
    void layeredChanged();
    void lookChanged();
    void fillHeightChanged();

  private:
    void drawFilled(QPainter* pPainter,
            const Waveform& waveform,
            int completion,
            const std::vector<CueColoredSection>& cueSections);
    void drawLayered(QPainter* pPainter,
            Channels channels,
            ConstWaveformPointer pWaveform,
            int completion) const;
    void drawFiltered(QPainter* pPainter,
            Channels channels,
            ConstWaveformPointer pWaveform,
            int completion) const;
    void drawRgb(QPainter* pPainter,
            Channels channels,
            ConstWaveformPointer pWaveform,
            int completion) const;
    void drawHsv(QPainter* pPainter,
            Channels channels,
            ConstWaveformPointer pWaveform,
            int completion) const;
    void drawMinuteMarkers(QPainter* pPainter, double duration) const;
    QColor getRgbPenColor(ConstWaveformPointer pWaveform, int completion) const;
    QColor getRgbPenColor(qreal low, qreal mid, qreal high) const;
    TrackSectionPosition currentSectionPosition() const;
    QString m_group;
    // TrackSense
    std::unique_ptr<ControlProxy> m_pPlayPosition;
    std::unique_ptr<ControlProxy> m_pPhraseBar;
    std::vector<TrackSection> m_sections;
    double m_trackFrames{0.0};
    TrackSectionPosition m_sectionPosition;
    QPointer<QmlTrackProxy> m_pTrack;
    std::unique_ptr<ControlProxy> m_pReplayGain;
    std::unique_ptr<ControlProxy> m_pReplayGainEnabled;
    std::unique_ptr<ControlProxy> m_pReplayGainBoost;
    std::unique_ptr<ControlProxy> m_pReplayGainDefaultBoost;
    Channels m_channels;
    Renderer m_renderer;
    bool m_stereo;
    bool m_normalized;
    bool m_minuteMarkers;
    double m_analyzerProgress{-1.0};
    QColor m_colorHigh;
    QColor m_colorMid;
    QColor m_colorLow;
    bool m_cueColoredSections{false};
    bool m_layered{false};
    QString m_look;
    bool m_fillHeight{false};
    // Band colors used while painting (the ones of the hot cue section)
    QColor m_paintColorHigh;
    QColor m_paintColorMid;
    QColor m_paintColorLow;
};

} // namespace qml
} // namespace mixxx

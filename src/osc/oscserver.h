#pragma once

#include <QHash>
#include <QHostAddress>
#include <QObject>
#include <QTimer>
#include <QUdpSocket>
#include <QVariant>
#include <vector>

#include "preferences/usersettings.h"
#include "track/trackid.h"
#include "waveform/renderers/tracksections.h"

/// OSC (Open Sound Control) over UDP, to share the decks with other apps
/// (lights, video, visuals, a tablet) and to control Mixxx from them.
///
/// Receives on [OSC],ReceivePort (9000):
///   /mixxx/deck/1/play 1          sets [Channel1],play (no value: 1)
///   /mixxx/Master/crossfader -0.5 sets [Master],crossfader
///   /mixxx/get/deck/1/bpm         answers /mixxx/deck/1/bpm <value> to the sender
///   /mixxx/deck/1/load "C:/x.mp3" loads that file into deck 1
/// Sends to [OSC],SendHost:SendPort (127.0.0.1:9001) ten times a second,
/// only what changed, for each deck N:
///   /mixxx/deck/N/title s, artist s, bpm f, key s, position f (0..1),
///   time f (seconds), duration f, playing i, volume f, phrase_bar i,
///   section s (TrackSense part), section_color s (#rrggbb), bars_to_next i
class OscServer : public QObject {
    Q_OBJECT
  public:
    explicit OscServer(UserSettingsPointer pConfig, QObject* pParent = nullptr);
    ~OscServer() override;

    /// The server of the app (nullptr before it starts or after it stops)
    static OscServer* instance();

    /// Reads [OSC] of the settings again (after the preferences change)
    void reconfigure();

    static const ConfigKey kEnabledKey;
    static const ConfigKey kReceivePortKey;
    static const ConfigKey kSendHostKey;
    static const ConfigKey kSendPortKey;
    static constexpr int kDefaultReceivePort = 9000;
    static constexpr int kDefaultSendPort = 9001;

  signals:
    /// /mixxx/deck/N/load "path": load the file into deck N
    void loadFileToDeck(const QString& location, int deckNumber);

  private slots:
    void slotReadPending();
    void slotSendState();

  private:
    struct DeckCache {
        TrackId trackId;
        std::vector<mixxx::TrackSection> sections;
        int age = 0;
    };

    void handleMessage(const QByteArray& packet,
            const QHostAddress& sender,
            quint16 senderPort,
            int depth);
    void handleControl(const QString& address,
            const QVariantList& arguments,
            const QHostAddress& sender,
            quint16 senderPort);
    void send(const QString& address, const QVariant& value);
    void sendTo(const QString& address,
            const QVariant& value,
            const QHostAddress& host,
            quint16 port);

    UserSettingsPointer m_pConfig;
    QUdpSocket m_socket;
    QTimer m_timer;
    QHostAddress m_sendHost;
    quint16 m_sendPort = kDefaultSendPort;
    bool m_enabled = false;
    /// The last value sent for each address: only changes are sent
    QHash<QString, QVariant> m_sent;
    QHash<int, DeckCache> m_decks;
    int m_resendAll = 0;
};

#include "osc/oscserver.h"

#include <QNetworkDatagram>
#include <QtEndian>
#include <algorithm>
#include <cmath>
#include <cstring>

#include "control/controlobject.h"
#include "mixer/playerinfo.h"
#include "moc_oscserver.cpp"
#include "track/track.h"

const ConfigKey OscServer::kEnabledKey{QStringLiteral("[OSC]"), QStringLiteral("Enabled")};
const ConfigKey OscServer::kReceivePortKey{QStringLiteral("[OSC]"), QStringLiteral("ReceivePort")};
const ConfigKey OscServer::kSendHostKey{QStringLiteral("[OSC]"), QStringLiteral("SendHost")};
const ConfigKey OscServer::kSendPortKey{QStringLiteral("[OSC]"), QStringLiteral("SendPort")};

namespace {

OscServer* s_pInstance = nullptr;

constexpr int kSendIntervalMs = 100;
// Everything is sent again every 5 s, for apps that start after Mixxx
constexpr int kResendAllTicks = 50;
constexpr int kMaxBundleDepth = 4;

// --- OSC 1.0 encoding: strings padded with zeros to 4 bytes, numbers big
// endian, a type tag string after the address ---

void appendPadded(QByteArray* pOut, const QByteArray& text) {
    pOut->append(text);
    pOut->append('\0');
    while (pOut->size() % 4 != 0) {
        pOut->append('\0');
    }
}

void appendInt32(QByteArray* pOut, qint32 value) {
    char bytes[4];
    qToBigEndian(value, bytes);
    pOut->append(bytes, 4);
}

void appendFloat32(QByteArray* pOut, float value) {
    quint32 bits;
    static_assert(sizeof(bits) == sizeof(value));
    std::memcpy(&bits, &value, sizeof(bits));
    char bytes[4];
    qToBigEndian(bits, bytes);
    pOut->append(bytes, 4);
}

QByteArray encodeMessage(const QString& address, const QVariant& value) {
    QByteArray out;
    appendPadded(&out, address.toUtf8());
    switch (value.typeId()) {
    case QMetaType::Int:
    case QMetaType::Bool:
        appendPadded(&out, ",i");
        appendInt32(&out, value.toInt());
        break;
    case QMetaType::QString:
        appendPadded(&out, ",s");
        appendPadded(&out, value.toString().toUtf8());
        break;
    default:
        appendPadded(&out, ",f");
        appendFloat32(&out, value.toFloat());
        break;
    }
    return out;
}

/// Reads a padded string at pos; false when the packet ends first
bool readPadded(const QByteArray& packet, int* pPos, QByteArray* pText) {
    const int end = packet.indexOf('\0', *pPos);
    if (end < 0) {
        return false;
    }
    *pText = packet.mid(*pPos, end - *pPos);
    *pPos = (end + 4) & ~3;
    return *pPos <= packet.size();
}

bool readUInt32(const QByteArray& packet, int* pPos, quint32* pValue) {
    if (*pPos + 4 > packet.size()) {
        return false;
    }
    *pValue = qFromBigEndian<quint32>(packet.constData() + *pPos);
    *pPos += 4;
    return true;
}

/// "Channel1" -> "[Channel1]", "deck/2" -> "[Channel2]"; the rest of the
/// path is the key. Empty group when the path is not a control.
bool controlOf(const QStringList& parts, ConfigKey* pKey, QString* pAddress) {
    if (parts.size() == 3 && (parts[0] == QLatin1String("deck") ||
                                     parts[0] == QLatin1String("sampler"))) {
        bool ok = false;
        const int number = parts[1].toInt(&ok);
        if (!ok || number < 1) {
            return false;
        }
        *pKey = ConfigKey(parts[0] == QLatin1String("deck")
                        ? QStringLiteral("[Channel%1]").arg(number)
                        : QStringLiteral("[Sampler%1]").arg(number),
                parts[2]);
        *pAddress = QStringLiteral("/mixxx/%1/%2/%3").arg(parts[0], parts[1], parts[2]);
        return true;
    }
    if (parts.size() == 2 && !parts[0].isEmpty() && !parts[1].isEmpty()) {
        QString group = parts[0];
        if (!group.startsWith(QLatin1Char('['))) {
            group = QStringLiteral("[%1]").arg(group);
        }
        *pKey = ConfigKey(group, parts[1]);
        *pAddress = QStringLiteral("/mixxx/%1/%2").arg(parts[0], parts[1]);
        return true;
    }
    return false;
}

} // namespace

OscServer::OscServer(UserSettingsPointer pConfig, QObject* pParent)
        : QObject(pParent),
          m_pConfig(pConfig) {
    s_pInstance = this;
    connect(&m_socket, &QUdpSocket::readyRead, this, &OscServer::slotReadPending);
    connect(&m_timer, &QTimer::timeout, this, &OscServer::slotSendState);
    m_timer.setInterval(kSendIntervalMs);
    reconfigure();
}

OscServer::~OscServer() {
    if (s_pInstance == this) {
        s_pInstance = nullptr;
    }
}

// static
OscServer* OscServer::instance() {
    return s_pInstance;
}

void OscServer::reconfigure() {
    m_timer.stop();
    m_socket.close();
    m_sent.clear();
    m_decks.clear();
    m_enabled = m_pConfig->getValue(kEnabledKey, false);
    const int receivePort = std::clamp(
            m_pConfig->getValue(kReceivePortKey, kDefaultReceivePort), 1, 65535);
    m_sendPort = static_cast<quint16>(std::clamp(
            m_pConfig->getValue(kSendPortKey, kDefaultSendPort), 1, 65535));
    const QString host = m_pConfig->getValue(kSendHostKey, QStringLiteral("127.0.0.1"));
    m_sendHost = QHostAddress(host);
    if (m_sendHost.isNull()) {
        m_sendHost = QHostAddress::LocalHost;
        qWarning() << "OSC: endereco de envio invalido" << host << "- usando 127.0.0.1";
    }
    if (!m_enabled) {
        return;
    }
    if (!m_socket.bind(QHostAddress::AnyIPv4,
                static_cast<quint16>(receivePort),
                QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        qWarning() << "OSC: nao foi possivel abrir a porta" << receivePort
                   << m_socket.errorString();
    } else {
        qInfo() << "OSC: recebendo na porta" << receivePort << ", enviando para"
                << m_sendHost.toString() << m_sendPort;
    }
    m_timer.start();
}

void OscServer::slotReadPending() {
    while (m_socket.hasPendingDatagrams()) {
        const QNetworkDatagram datagram = m_socket.receiveDatagram();
        if (datagram.isValid()) {
            handleMessage(datagram.data(),
                    datagram.senderAddress(),
                    static_cast<quint16>(datagram.senderPort()),
                    0);
        }
    }
}

void OscServer::handleMessage(const QByteArray& packet,
        const QHostAddress& sender,
        quint16 senderPort,
        int depth) {
    int pos = 0;
    QByteArray address;
    if (!readPadded(packet, &pos, &address)) {
        return;
    }
    // A bundle: a time tag and messages with their size
    if (address == "#bundle") {
        if (depth >= kMaxBundleDepth || pos + 8 > packet.size()) {
            return;
        }
        pos += 8;
        quint32 size = 0;
        while (readUInt32(packet, &pos, &size)) {
            if (size == 0 || size % 4 != 0 || pos + static_cast<int>(size) > packet.size()) {
                return;
            }
            handleMessage(packet.mid(pos, size), sender, senderPort, depth + 1);
            pos += size;
        }
        return;
    }
    if (!address.startsWith('/')) {
        return;
    }
    QVariantList arguments;
    QByteArray types;
    if (pos < packet.size() && packet.at(pos) == ',') {
        if (!readPadded(packet, &pos, &types)) {
            return;
        }
        for (int i = 1; i < types.size(); ++i) {
            quint32 bits = 0;
            switch (types.at(i)) {
            case 'i':
                if (!readUInt32(packet, &pos, &bits)) {
                    return;
                }
                arguments << static_cast<qint32>(bits);
                break;
            case 'f': {
                if (!readUInt32(packet, &pos, &bits)) {
                    return;
                }
                float value;
                std::memcpy(&value, &bits, sizeof(value));
                arguments << static_cast<double>(value);
                break;
            }
            case 'd': {
                quint32 low = 0;
                if (!readUInt32(packet, &pos, &bits) || !readUInt32(packet, &pos, &low)) {
                    return;
                }
                const quint64 all = (static_cast<quint64>(bits) << 32) | low;
                double value;
                std::memcpy(&value, &all, sizeof(value));
                arguments << value;
                break;
            }
            case 'h': {
                quint32 low = 0;
                if (!readUInt32(packet, &pos, &bits) || !readUInt32(packet, &pos, &low)) {
                    return;
                }
                arguments << static_cast<double>(static_cast<qint64>(
                        (static_cast<quint64>(bits) << 32) | low));
                break;
            }
            case 's': {
                QByteArray text;
                if (!readPadded(packet, &pos, &text)) {
                    return;
                }
                arguments << QString::fromUtf8(text);
                break;
            }
            case 'T':
                arguments << 1.0;
                break;
            case 'F':
            case 'N':
                arguments << 0.0;
                break;
            default:
                // A type that carries data we do not know (blob, ...): stop
                // here, with the arguments read so far
                i = static_cast<int>(types.size());
                break;
            }
        }
    }
    handleControl(QString::fromUtf8(address), arguments, sender, senderPort);
}

void OscServer::handleControl(const QString& address,
        const QVariantList& arguments,
        const QHostAddress& sender,
        quint16 senderPort) {
    if (!address.startsWith(QLatin1String("/mixxx/"))) {
        return;
    }
    QStringList parts = address.mid(7).split(QLatin1Char('/'), Qt::SkipEmptyParts);
    // /mixxx/deck/N/load "path": a file into a deck
    if (parts.size() == 3 && parts[0] == QLatin1String("deck") &&
            parts[2] == QLatin1String("load")) {
        bool ok = false;
        const int deck = parts[1].toInt(&ok);
        if (ok && deck >= 1 && !arguments.isEmpty() &&
                arguments.first().typeId() == QMetaType::QString) {
            const QString location = arguments.first().toString();
            qInfo() << "OSC: carregando" << location << "no deck" << deck;
            emit loadFileToDeck(location, deck);
        }
        return;
    }
    const bool get = !parts.isEmpty() && parts[0] == QLatin1String("get");
    if (get) {
        parts.removeFirst();
    }
    ConfigKey key;
    QString replyAddress;
    if (!controlOf(parts, &key, &replyAddress)) {
        return;
    }
    ControlObject* pControl = ControlObject::getControl(key,
            ControlFlag::NoAssertIfMissing | ControlFlag::NoWarnIfMissing);
    if (!pControl) {
        qWarning() << "OSC: controle desconhecido" << key;
        return;
    }
    if (get) {
        sendTo(replyAddress, pControl->get(), sender, senderPort);
        return;
    }
    // Without a value it is a button press
    double value = 1.0;
    if (!arguments.isEmpty()) {
        bool ok = false;
        value = arguments.first().toDouble(&ok);
        if (!ok || !std::isfinite(value)) {
            return;
        }
    }
    pControl->set(value);
}

void OscServer::send(const QString& address, const QVariant& value) {
    const auto it = m_sent.constFind(address);
    if (it != m_sent.constEnd() && it.value() == value) {
        return;
    }
    m_sent.insert(address, value);
    sendTo(address, value, m_sendHost, m_sendPort);
}

void OscServer::sendTo(const QString& address,
        const QVariant& value,
        const QHostAddress& host,
        quint16 port) {
    m_socket.writeDatagram(encodeMessage(address, value), host, port);
}

void OscServer::slotSendState() {
    if (!m_enabled) {
        return;
    }
    if (++m_resendAll >= kResendAllTicks) {
        m_resendAll = 0;
        m_sent.clear();
    }
    const auto valueOf = [](const QString& group, const QString& item) {
        ControlObject* pControl = ControlObject::getControl(ConfigKey(group, item),
                ControlFlag::NoAssertIfMissing | ControlFlag::NoWarnIfMissing);
        return pControl ? pControl->get() : 0.0;
    };
    const int decks = std::clamp(static_cast<int>(valueOf(QStringLiteral("[App]"),
                                         QStringLiteral("num_decks"))),
            0,
            8);
    for (int deck = 1; deck <= decks; ++deck) {
        const QString group = QStringLiteral("[Channel%1]").arg(deck);
        const QString prefix = QStringLiteral("/mixxx/deck/%1/").arg(deck);
        const TrackPointer pTrack = PlayerInfo::instance().getTrackInfo(group);
        DeckCache& cache = m_decks[deck];
        const TrackId trackId = pTrack ? pTrack->getId() : TrackId();
        if (trackId != cache.trackId || ++cache.age >= 10) {
            cache.trackId = trackId;
            cache.age = 0;
            cache.sections = pTrack ? mixxx::trackSections(pTrack)
                                    : std::vector<mixxx::TrackSection>();
        }
        send(prefix + QStringLiteral("title"), pTrack ? pTrack->getTitle() : QString());
        send(prefix + QStringLiteral("artist"), pTrack ? pTrack->getArtist() : QString());
        send(prefix + QStringLiteral("key"), pTrack ? pTrack->getKeyText() : QString());
        const double bpm = valueOf(group, QStringLiteral("bpm"));
        send(prefix + QStringLiteral("bpm"), std::round(bpm * 100.0) / 100.0);
        const double duration = pTrack ? pTrack->getDuration() : 0.0;
        const double position = std::clamp(valueOf(group, QStringLiteral("playposition")), 0.0, 1.0);
        send(prefix + QStringLiteral("duration"), std::round(duration * 10.0) / 10.0);
        // Rounded so that only real changes go out (a tenth of a second)
        send(prefix + QStringLiteral("time"), std::round(position * duration * 10.0) / 10.0);
        send(prefix + QStringLiteral("position"), std::round(position * 1000.0) / 1000.0);
        send(prefix + QStringLiteral("playing"),
                static_cast<int>(valueOf(group, QStringLiteral("play")) > 0.0));
        send(prefix + QStringLiteral("volume"),
                std::round(valueOf(group, QStringLiteral("volume")) * 100.0) / 100.0);
        const int phraseBar = static_cast<int>(valueOf(group, QStringLiteral("phrase_bar")));
        send(prefix + QStringLiteral("phrase_bar"), phraseBar);

        QString section;
        QString sectionColor;
        int barsToNext = -1;
        if (pTrack && !cache.sections.empty()) {
            const double frame = position * duration * pTrack->getSampleRate();
            const mixxx::TrackSectionPosition at = mixxx::trackSectionPosition(
                    cache.sections, pTrack->getBeats(), frame, phraseBar);
            if (at.index >= 0 && at.index < static_cast<int>(cache.sections.size())) {
                section = cache.sections[at.index].label;
                sectionColor = cache.sections[at.index].color.name();
                barsToNext = at.barsToNext;
            }
        }
        send(prefix + QStringLiteral("section"), section);
        send(prefix + QStringLiteral("section_color"), sectionColor);
        send(prefix + QStringLiteral("bars_to_next"), barsToNext);
    }
    send(QStringLiteral("/mixxx/Master/crossfader"),
            std::round(valueOf(QStringLiteral("[Master]"), QStringLiteral("crossfader")) * 100.0) /
                    100.0);
}

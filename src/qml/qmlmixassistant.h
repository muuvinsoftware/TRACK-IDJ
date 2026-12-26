#pragma once

#include <QJSEngine>
#include <QObject>
#include <QPointer>
#include <QQmlEngine>
#include <QVariant>

#include "mixer/mixassistant.h"

namespace mixxx {
namespace qml {

/// SMART MIX for the skins (Mixxx.MixAssistant). The assistant itself lives
/// as long as the app: a change of skin keeps the set and the memory.
class QmlMixAssistant : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool available READ available CONSTANT)
    Q_PROPERTY(QVariantMap state READ state NOTIFY stateChanged)
    Q_PROPERTY(QVariantList suggestions READ suggestions NOTIFY suggestionsChanged)
    Q_PROPERTY(QVariantList path READ path NOTIFY setChanged)
    Q_PROPERTY(QVariantMap report READ report NOTIFY setChanged)
    QML_NAMED_ELEMENT(MixAssistant)
    QML_SINGLETON
  public:
    explicit QmlMixAssistant(QObject* parent = nullptr);

    static QmlMixAssistant* create(QQmlEngine* pQmlEngine, QJSEngine* pJsEngine);
    static inline QPointer<MixAssistant> s_pAssistant;

    bool available() const;
    QVariantMap state() const;
    QVariantList suggestions() const;
    QVariantList path() const;
    QVariantMap report() const;

    Q_INVOKABLE void refresh();
    Q_INVOKABLE void preview(int trackId);
    Q_INVOKABLE void stopPreview();
    Q_INVOKABLE void load(int trackId);
    Q_INVOKABLE void likeLastMix();
    Q_INVOKABLE void newSet();
    Q_INVOKABLE void openReport();

  signals:
    void stateChanged();
    void suggestionsChanged();
    void setChanged();

  private:
    const QPointer<MixAssistant> m_pAssistant;
};

} // namespace qml
} // namespace mixxx

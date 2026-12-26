#include "qml/qmlmixassistant.h"

#include "moc_qmlmixassistant.cpp"

namespace mixxx {
namespace qml {

QmlMixAssistant::QmlMixAssistant(QObject* parent)
        : QObject(parent), m_pAssistant(s_pAssistant) {
    if (m_pAssistant) {
        connect(m_pAssistant, &MixAssistant::stateChanged, this, &QmlMixAssistant::stateChanged);
        connect(m_pAssistant,
                &MixAssistant::suggestionsChanged,
                this,
                &QmlMixAssistant::suggestionsChanged);
        connect(m_pAssistant, &MixAssistant::setChanged, this, &QmlMixAssistant::setChanged);
    }
}

QmlMixAssistant* QmlMixAssistant::create(QQmlEngine* pQmlEngine, QJSEngine*) {
    return new QmlMixAssistant(pQmlEngine);
}

bool QmlMixAssistant::available() const {
    return m_pAssistant;
}

QVariantMap QmlMixAssistant::state() const {
    return m_pAssistant ? m_pAssistant->state() : QVariantMap();
}

QVariantList QmlMixAssistant::suggestions() const {
    return m_pAssistant ? m_pAssistant->suggestions() : QVariantList();
}

QVariantList QmlMixAssistant::path() const {
    return m_pAssistant ? m_pAssistant->path() : QVariantList();
}

QVariantMap QmlMixAssistant::report() const {
    return m_pAssistant ? m_pAssistant->report() : QVariantMap();
}

void QmlMixAssistant::refresh() {
    if (m_pAssistant) {
        m_pAssistant->refreshSuggestions();
    }
}

void QmlMixAssistant::preview(int trackId) {
    if (m_pAssistant) {
        m_pAssistant->preview(trackId);
    }
}

void QmlMixAssistant::stopPreview() {
    if (m_pAssistant) {
        m_pAssistant->stopPreview();
    }
}

void QmlMixAssistant::load(int trackId) {
    if (m_pAssistant) {
        m_pAssistant->load(trackId);
    }
}

void QmlMixAssistant::likeLastMix() {
    if (m_pAssistant) {
        m_pAssistant->likeLastMix();
    }
}

void QmlMixAssistant::newSet() {
    if (m_pAssistant) {
        m_pAssistant->newSet();
    }
}

void QmlMixAssistant::openReport() {
    if (m_pAssistant) {
        m_pAssistant->saveReport(true);
    }
}

} // namespace qml
} // namespace mixxx

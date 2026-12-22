#include "track/trackstructure.h"

#include <QCoreApplication>
#include <QMutexLocker>
#include <QThread>

#include "moc_trackstructure.cpp"

namespace mixxx {

TrackStructure* TrackStructure::instance() {
    static TrackStructure* const s_pInstance = []() {
        auto* pInstance = new TrackStructure();
        // Lives in the main thread whatever thread asks first (the analyzer)
        if (QCoreApplication::instance()) {
            pInstance->moveToThread(QCoreApplication::instance()->thread());
        }
        return pInstance;
    }();
    return s_pInstance;
}

void TrackStructure::set(TrackId trackId, std::vector<StructurePart> parts) {
    if (!trackId.isValid()) {
        return;
    }
    {
        const QMutexLocker locker(&m_mutex);
        m_parts.insert(trackId, std::move(parts));
    }
    emit changed(trackId);
}

std::vector<StructurePart> TrackStructure::get(TrackId trackId) const {
    const QMutexLocker locker(&m_mutex);
    return m_parts.value(trackId);
}

} // namespace mixxx

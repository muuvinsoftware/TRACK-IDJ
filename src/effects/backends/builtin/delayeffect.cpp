#include "effects/backends/builtin/delayeffect.h"

#include "effects/backends/effectmanifest.h"

// static
QString DelayEffect::getId() {
    return "org.mixxx.effects.delay";
}

// static
EffectManifestPointer DelayEffect::getManifest() {
    EffectManifestPointer pManifest = EchoEffect::getManifest();
    pManifest->setId(getId());
    pManifest->setName(QObject::tr("Delay"));
    pManifest->setShortName(QObject::tr("Delay"));
    pManifest->setDescription(QObject::tr(
            "Rhythmic delay: repeats the sound every 3/4 beat, a few times, "
            "spread over the stereo field"));
    for (const auto& pParameter : pManifest->parameters()) {
        const QString id = pParameter->id();
        if (id == QStringLiteral("delay_time")) {
            // 3/4 beat (dotted 1/8), the classic DJ delay
            pParameter->setRange(0.0, 0.75, 2.0);
        } else if (id == QStringLiteral("feedback_amount")) {
            // A few repeats, not an endless echo
            pParameter->setRange(0.0, 0.35, 1.0);
        } else if (id == QStringLiteral("pingpong_amount")) {
            pParameter->setRange(0.0, 0.5, 1.0);
        }
    }
    return pManifest;
}

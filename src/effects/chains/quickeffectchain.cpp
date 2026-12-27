#include "effects/chains/quickeffectchain.h"

#include <QDomDocument>
#include <vector>

#include "control/controlobject.h"
#include "effects/effectslot.h"
#include "effects/presets/effectchainpreset.h"
#include "effects/presets/effectchainpresetmanager.h"
#include "moc_quickeffectchain.cpp"

namespace {

struct SmartCfxParameter {
    const char* id;
    double value;
    // Turning the knob to either side of the middle raises the parameter
    bool linked;
};

struct SmartCfxEntry {
    const char* name;
    const char* effectId;
    std::vector<SmartCfxParameter> parameters;
};

// The effect each SMART CFX adds to the filter
const std::vector<SmartCfxEntry>& smartCfxList() {
    static const std::vector<SmartCfxEntry> list = {
            {"Smart Echo",
                    "org.mixxx.effects.echo",
                    {{"delay_time", 1.0, false},
                            {"feedback_amount", 0.6, false},
                            {"pingpong_amount", 0.0, false},
                            {"send_amount", 0.0, true},
                            {"quantize", 1.0, false},
                            {"triplet", 0.0, false}}},
            {"Smart Reverb",
                    "org.mixxx.effects.reverb",
                    {{"decay", 0.7, false},
                            {"bandwidth", 1.0, false},
                            {"damping", 0.15, false},
                            {"send_amount", 0.0, true}}},
            {"Smart Trans",
                    "org.mixxx.effects.tremolo",
                    {{"depth", 0.0, true},
                            {"rate", 2.0, false},
                            {"width", 0.5, false},
                            {"waveform", 0.1, false},
                            {"phase", 0.0, false},
                            {"quantize", 1.0, false},
                            {"triplet", 0.0, false}}},
            {"Smart Flanger",
                    "org.mixxx.effects.flanger",
                    {{"speed", 8.0, false},
                            {"mix", 0.0, true}}}};
    return list;
}

QString parameterXml(const QString& id, double value, const QString& link) {
    return QStringLiteral(
            "<Parameter><Id>%1</Id><Value>%2</Value><LinkType>%3</LinkType>"
            "<LinkInversion>0</LinkInversion><Hidden>0</Hidden></Parameter>")
            .arg(id, QString::number(value), link);
}

QString effectXml(const QString& id, const QString& parameters) {
    return QStringLiteral(
            "<Effect><MetaParameterValue>0.5</MetaParameterValue><Id>%1</Id>"
            "<BackendType>Built-In</BackendType><Parameters>%2</Parameters></Effect>")
            .arg(id, parameters);
}

EffectChainPresetPointer smartCfxPreset(const SmartCfxEntry& entry) {
    const QString filter = effectXml(QStringLiteral("org.mixxx.effects.filter"),
            parameterXml(QStringLiteral("lpf"), 22050, QStringLiteral("LINKED_LEFT")) +
                    parameterXml(QStringLiteral("q"), 0.707107, QStringLiteral("NONE")) +
                    parameterXml(QStringLiteral("hpf"), 13, QStringLiteral("LINKED_RIGHT")));
    QString parameters;
    for (const auto& parameter : entry.parameters) {
        parameters += parameterXml(QString::fromLatin1(parameter.id),
                parameter.value,
                parameter.linked ? QStringLiteral("LINKED_LEFT_RIGHT")
                                 : QStringLiteral("NONE"));
    }
    QDomDocument doc;
    doc.setContent(QStringLiteral(
            "<EffectChain><Name>%1</Name><MixMode>DRY/WET</MixMode>"
            "<SuperParameterValue>0.5</SuperParameterValue><Effects>%2%3</Effects>"
            "</EffectChain>")
                    .arg(QString::fromLatin1(entry.name),
                            filter,
                            effectXml(QString::fromLatin1(entry.effectId), parameters)));
    return EffectChainPresetPointer::create(doc.documentElement());
}

} // namespace

QuickEffectChain::QuickEffectChain(
        const ChannelHandleAndGroup& handleAndGroup,
        EffectsManager* pEffectsManager,
        EffectsMessengerPointer pEffectsMessenger)
        : PerGroupEffectChain(
                  handleAndGroup,
                  formatEffectChainGroup(handleAndGroup.name()),
                  SignalProcessingStage::Postfader,
                  pEffectsManager,
                  pEffectsMessenger) {
    for (int i = 0; i < kNumEffectsPerUnit; ++i) {
        addEffectSlot(formatEffectSlotGroup(handleAndGroup.name(), i));
        m_effectSlots.at(i)->setEnabled(true);
    }
    enableForInputChannel(handleAndGroup);
    // The base EffectChain class constructor connects to the signal for the list of StandardEffectChain presets,
    // but QuickEffectChain has a separate list, so disconnect the signal which is inappropriate for this subclass.
    disconnect(m_pChainPresetManager.data(),
            &EffectChainPresetManager::effectChainPresetListUpdated,
            this,
            &QuickEffectChain::slotPresetListUpdated);
    m_pControlNumChainPresets->forceSet(m_pChainPresetManager->numQuickEffectPresets());
    connect(m_pChainPresetManager.data(),
            &EffectChainPresetManager::quickEffectChainPresetListUpdated,
            this,
            &QuickEffectChain::slotPresetListUpdated);

    m_pControlSmartCfx = std::make_unique<ControlObject>(
            ConfigKey(formatEffectChainGroup(handleAndGroup.name()),
                    QStringLiteral("smart_cfx")));
    connect(m_pControlSmartCfx.get(),
            &ControlObject::valueChanged,
            this,
            [this](double value) { loadSmartCfx(static_cast<int>(value)); });
    m_pControlSmartCfxCount = std::make_unique<ControlObject>(
            ConfigKey(formatEffectChainGroup(handleAndGroup.name()),
                    QStringLiteral("smart_cfx_count")));
    m_pControlSmartCfxCount->forceSet(static_cast<double>(smartCfxList().size()));
    m_pControlSmartCfxCount->setReadOnly();
}

QString QuickEffectChain::formatEffectChainGroup(const QString& group) {
    return QString("[QuickEffectRack1_%1]").arg(group);
}

QString QuickEffectChain::formatEffectSlotGroup(
        const QString& group, const int iEffectSlotNumber) {
    return QString("[QuickEffectRack1_%1_Effect%2]")
            .arg(group,
                    QString::number(iEffectSlotNumber + 1));
}

int QuickEffectChain::presetIndex() const {
    return m_pChainPresetManager->quickEffectPresetIndex(m_presetName);
}

EffectChainPresetPointer QuickEffectChain::presetAtIndex(int index) const {
    return m_pChainPresetManager->quickEffectPresetAtIndex(index);
}

void QuickEffectChain::loadChainPreset(EffectChainPresetPointer pPreset) {
    EffectChain::loadChainPreset(pPreset);
    if (pPreset) {
        setSuperParameter(pPreset->superKnob(), true);
    }
}

void QuickEffectChain::loadSmartCfx(int index) {
    const auto& list = smartCfxList();
    if (index < 0 || index > static_cast<int>(list.size())) {
        return;
    }
    // Coming from no effect the knob had no use and may be anywhere: start in the
    // middle, where the filter lets everything through
    const double knob = isEmpty() ? 0.5 : m_pControlChainSuperParameter->get();
    loadChainPreset(index == 0
                    ? m_pChainPresetManager->getDefaultQuickEffectPreset()
                    : smartCfxPreset(list.at(index - 1)));
    setSuperParameter(knob, true);
}

int QuickEffectChain::numPresets() const {
    VERIFY_OR_DEBUG_ASSERT(m_pChainPresetManager) {
        return 0;
    }
    return m_pChainPresetManager->numQuickEffectPresets();
}

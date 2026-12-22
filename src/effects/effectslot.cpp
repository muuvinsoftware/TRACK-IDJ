#include "effects/effectslot.h"

#include <QDebug>
#include <algorithm>
#include <cmath>

#include "control/controlencoder.h"
#include "control/controlpushbutton.h"
#include "effects/backends/effectmanifest.h"
#include "effects/defs.h"
#include "effects/effectbuttonparameterslot.h"
#include "effects/effectchain.h"
#include "effects/effectknobparameterslot.h"
#include "effects/effectparameter.h"
#include "effects/effectsmanager.h"
#include "effects/beatfx.h"
#include "effects/padeffects.h"
#include "effects/effectsmanager.h"
#include "effects/effectsmessenger.h"
#include "effects/presets/effectpreset.h"
#include "effects/presets/effectpresetmanager.h"
#include "effects/visibleeffectslist.h"
#include "engine/effects/engineeffect.h"
#include "moc_effectslot.cpp"
#include "util/math.h"

// The maximum number of effect parameters we're going to support.
constexpr unsigned int kDefaultMaxParameters = 16;

EffectSlot::EffectSlot(const QString& group,
        EffectsManager* pEffectsManager,
        EffectsMessengerPointer pEffectsMessenger,
        const unsigned int iEffectnumber,
        EffectChain* pChainSlot,
        EngineEffectChain* pEngineEffectChain)
        : m_iEffectNumber(iEffectnumber),
          m_group(group),
          m_pEffectsManager(pEffectsManager),
          m_pPresetManager(pEffectsManager->getEffectPresetManager()),
          m_pBackendManager(pEffectsManager->getBackendManager()),
          m_pMessenger(pEffectsMessenger),
          m_pVisibleEffects(m_pEffectsManager->getVisibleEffectsList()),
          m_pChain(pChainSlot),
          m_pEngineEffectChain(pEngineEffectChain),
          m_pEngineEffect(nullptr) {
    VERIFY_OR_DEBUG_ASSERT(m_pEngineEffectChain) {
        return;
    }

    m_pControlLoaded = std::make_unique<ControlObject>(ConfigKey(m_group, "loaded"));
    m_pControlLoaded->setReadOnly();

    m_pControlNumParameters.insert(EffectParameterType::Knob,
            QSharedPointer<ControlObject>(
                    new ControlObject(ConfigKey(m_group, "num_parameters"))));
    m_pControlNumParameters.insert(EffectParameterType::Button,
            QSharedPointer<ControlObject>(
                    new ControlObject(ConfigKey(m_group, "num_button_parameters"))));
    for (const auto& pControlNumParameters : std::as_const(m_pControlNumParameters)) {
        pControlNumParameters->setReadOnly();
    }

    m_pControlNumParameterSlots.insert(EffectParameterType::Knob,
            QSharedPointer<ControlObject>(
                    new ControlObject(ConfigKey(m_group, "num_parameterslots"))));
    m_pControlNumParameterSlots.insert(EffectParameterType::Button,
            QSharedPointer<ControlObject>(
                    new ControlObject(ConfigKey(m_group, "num_button_parameterslots"))));
    for (const auto& pControlNumParameterSlots : std::as_const(m_pControlNumParameterSlots)) {
        pControlNumParameterSlots->setReadOnly();
    }

    // Default to disabled to prevent accidental activation of effects
    // at the beginning of a set.
    m_pControlEnabled = std::make_unique<ControlPushButton>(ConfigKey(m_group, "enabled"));
    m_pControlEnabled->setButtonMode(mixxx::control::ButtonMode::PowerWindow);
    connect(m_pControlEnabled.get(),
            &ControlObject::valueChanged,
            this,
            &EffectSlot::updateEngineState);

    m_pControlNextEffect = std::make_unique<ControlPushButton>(
            ConfigKey(m_group, "next_effect"));
    connect(m_pControlNextEffect.get(),
            &ControlObject::valueChanged,
            this,
            &EffectSlot::slotNextEffect);

    m_pControlPrevEffect = std::make_unique<ControlPushButton>(
            ConfigKey(m_group, "prev_effect"));
    connect(m_pControlPrevEffect.get(),
            &ControlObject::valueChanged,
            this,
            &EffectSlot::slotPrevEffect);

    m_pControlLoadedEffect = std::make_unique<ControlObject>(
            ConfigKey(m_group, "loaded_effect"));
    m_pControlLoadedEffect->connectValueChangeRequest(
            this,
            &EffectSlot::slotLoadedEffectRequest);

    // The Pad FX pads of a controller load the effect the DJ chose for them
    m_pControlLoadPadEffect = std::make_unique<ControlObject>(
            ConfigKey(m_group, "load_pad_effect"));
    m_pControlLoadPadEffect->connectValueChangeRequest(
            this,
            &EffectSlot::slotLoadPadEffectRequest);

    // Beat FX of a club mixer: the effect list and the beat values of BEAT
    // FX SELECT and BEAT ◀ ▶ of a controller (1-based, 0 = not a Beat FX)
    m_pControlBeatFx = std::make_unique<ControlObject>(ConfigKey(m_group, "beat_fx"));
    m_pControlBeatFx->connectValueChangeRequest(this, &EffectSlot::slotBeatFxRequest);
    m_pControlBeatFxCount = std::make_unique<ControlObject>(ConfigKey(m_group, "beat_fx_count"));
    m_pControlBeatFxCount->setReadOnly();
    m_pControlBeatFxCount->forceSet(mixxx::beatFxList().size());
    m_pControlBeatFxNext = std::make_unique<ControlPushButton>(ConfigKey(m_group, "beat_fx_next"));
    connect(m_pControlBeatFxNext.get(), &ControlObject::valueChanged, this, [this](double v) {
        if (v > 0) {
            const int count = static_cast<int>(mixxx::beatFxList().size());
            const int current = static_cast<int>(m_pControlBeatFx->get()) - 1;
            loadBeatFx(current < 0 ? 0 : (current + 1) % count);
        }
    });
    m_pControlBeatFxPrev = std::make_unique<ControlPushButton>(ConfigKey(m_group, "beat_fx_prev"));
    connect(m_pControlBeatFxPrev.get(), &ControlObject::valueChanged, this, [this](double v) {
        if (v > 0) {
            const int count = static_cast<int>(mixxx::beatFxList().size());
            const int current = static_cast<int>(m_pControlBeatFx->get()) - 1;
            loadBeatFx(current < 0 ? count - 1 : (current + count - 1) % count);
        }
    });
    m_pControlBeatFxStep = std::make_unique<ControlObject>(ConfigKey(m_group, "beat_fx_step"));
    m_pControlBeatFxStep->connectValueChangeRequest(this, &EffectSlot::slotBeatFxStepRequest);
    m_pControlBeatFxSteps = std::make_unique<ControlObject>(ConfigKey(m_group, "beat_fx_steps"));
    m_pControlBeatFxSteps->setReadOnly();
    m_pControlBeatFxStepUp = std::make_unique<ControlPushButton>(ConfigKey(m_group, "beat_fx_step_up"));
    connect(m_pControlBeatFxStepUp.get(), &ControlObject::valueChanged, this, [this](double v) {
        if (v > 0 && m_pControlBeatFx->get() > 0) {
            setBeatFxStep(static_cast<int>(m_pControlBeatFxStep->get()) - 1 + 1);
        }
    });
    m_pControlBeatFxStepDown = std::make_unique<ControlPushButton>(ConfigKey(m_group, "beat_fx_step_down"));
    connect(m_pControlBeatFxStepDown.get(), &ControlObject::valueChanged, this, [this](double v) {
        if (v > 0 && m_pControlBeatFx->get() > 0) {
            setBeatFxStep(static_cast<int>(m_pControlBeatFxStep->get()) - 1 - 1);
        }
    });

    connect(m_pVisibleEffects.get(),
            &VisibleEffectsList::visibleEffectsListChanged,
            this,
            &EffectSlot::visibleEffectsListChanged);

    // Ignoring no-ops is important since this is for +/- tickers.
    m_pControlEffectSelector = std::make_unique<ControlEncoder>(
            ConfigKey(m_group, "effect_selector"), false);
    connect(m_pControlEffectSelector.get(),
            &ControlObject::valueChanged,
            this,
            &EffectSlot::slotEffectSelector);

    m_pControlClear =
            std::make_unique<ControlPushButton>(ConfigKey(m_group, "clear"));
    connect(m_pControlClear.get(),
            &ControlObject::valueChanged,
            this,
            &EffectSlot::slotClear);

    m_pControlShowPresetList =
            std::make_unique<ControlPushButton>(ConfigKey(m_group, "show_preset_list"));
    m_pControlShowPresetList->connectValueChangeRequest(
            this,
            [this](double value) {
                emit presetListShowRequest(value > 0);
            });
    // All WEffectSelector of this slot receive this. If one of them is visible,
    // it'll return a 'confirm' signal which we handle in slotPresetListVisibleChanged
    // and set the control accordingly.

    for (unsigned int i = 0; i < kDefaultMaxParameters; ++i) {
        addEffectParameterSlot(EffectParameterType::Knob);
        addEffectParameterSlot(EffectParameterType::Button);
    }

    m_pControlMetaParameter = std::make_unique<ControlPotmeter>(
            ConfigKey(m_group, "meta"), 0.0, 1.0);
    // QObject::connect cannot connect to slots with optional parameters using function
    // pointer syntax if the slot has more parameters than the signal, so use a lambda
    // to hack around this limitation.
    connect(m_pControlMetaParameter.get(),
            &ControlObject::valueChanged,
            this,
            [=, this](double value) { slotEffectMetaParameter(value); });
    m_pControlMetaParameter->set(0.0);
    m_pControlMetaParameter->setDefaultValue(0.0);

    m_pControlLoaded->forceSet(0.0);
}

EffectSlot::~EffectSlot() {
    //qDebug() << debugString() << "destroyed";
    unloadEffect();
}

void EffectSlot::addToEngine() {
    VERIFY_OR_DEBUG_ASSERT(!isLoaded()) {
        return;
    }

    VERIFY_OR_DEBUG_ASSERT(!m_pEngineEffect) {
        return;
    }

    m_pEngineEffect = new EngineEffect(
            m_pManifest,
            m_pBackendManager,
            m_pChain->getActiveChannels(),
            m_pEffectsManager->registeredInputChannels(),
            m_pEffectsManager->registeredOutputChannels());

    EffectsRequest* request = new EffectsRequest();
    request->type = EffectsRequest::ADD_EFFECT_TO_CHAIN;
    request->pTargetChain = m_pEngineEffectChain;
    request->AddEffectToChain.pEffect = m_pEngineEffect;
    request->AddEffectToChain.iIndex = m_iEffectNumber;
    m_pMessenger->writeRequest(request);
}

void EffectSlot::removeFromEngine() {
    VERIFY_OR_DEBUG_ASSERT(isLoaded()) {
        return;
    }

    EffectsRequest* request = new EffectsRequest();
    request->type = EffectsRequest::REMOVE_EFFECT_FROM_CHAIN;
    request->pTargetChain = m_pEngineEffectChain;
    request->RemoveEffectFromChain.pEffect = m_pEngineEffect;
    request->RemoveEffectFromChain.iIndex = m_iEffectNumber;
    m_pMessenger->writeRequest(request);

    m_pEngineEffect = nullptr;
}

void EffectSlot::updateEngineState() {
    if (!m_pEngineEffect) {
        return;
    }

    EffectsRequest* pRequest = new EffectsRequest();
    pRequest->type = EffectsRequest::SET_EFFECT_PARAMETERS;
    pRequest->pTargetEffect = m_pEngineEffect;
    pRequest->SetEffectParameters.enabled = m_pControlEnabled->toBool();
    m_pMessenger->writeRequest(pRequest);

    for (const auto& parameterList : std::as_const(m_allParameters)) {
        for (auto const& pParameter : parameterList) {
            pParameter->updateEngineState();
        }
    }
}

void EffectSlot::initializeInputChannel(ChannelHandle inputChannel) {
    if (!m_pEngineEffect) {
        return;
    }
    m_pEngineEffect->initializeInputChannel(inputChannel);
};

EffectManifestPointer EffectSlot::getManifest() const {
    return m_pManifest;
}

void EffectSlot::addEffectParameterSlot(EffectParameterType parameterType) {
    EffectParameterSlotBasePointer pParameterSlot =
            EffectParameterSlotBasePointer();
    if (parameterType == EffectParameterType::Knob) {
        pParameterSlot = QSharedPointer<EffectKnobParameterSlot>::create(
                m_group, m_iNumParameterSlots[parameterType]);
    } else if (parameterType == EffectParameterType::Button) {
        pParameterSlot = QSharedPointer<EffectButtonParameterSlot>::create(
                m_group, m_iNumParameterSlots[parameterType]);
    }
    ++m_iNumParameterSlots[parameterType];
    const auto pCONumParameterSlots = m_pControlNumParameterSlots[parameterType];
    pCONumParameterSlots->forceSet(pCONumParameterSlots->get() + 1);
    VERIFY_OR_DEBUG_ASSERT(m_iNumParameterSlots[parameterType] == pCONumParameterSlots->get()) {
        return;
    }
    m_parameterSlots[parameterType].append(pParameterSlot);
}

unsigned int EffectSlot::numParameters(
        EffectParameterType parameterType) const {
    return m_allParameters.value(parameterType).size();
}

void EffectSlot::setEnabled(bool enabled) {
    m_pControlEnabled->set(enabled);
}

EffectParameterSlotBasePointer EffectSlot::getEffectParameterSlot(
        EffectParameterType parameterType, unsigned int slotNumber) {
    VERIFY_OR_DEBUG_ASSERT(slotNumber <=
            (unsigned)m_parameterSlots.value(parameterType).size()) {
        return nullptr;
    }
    return m_parameterSlots.value(parameterType).at(slotNumber);
}

void EffectSlot::loadEffectFromPreset(const EffectPresetPointer pPreset) {
    EffectManifestPointer pManifest;
    if (pPreset && !pPreset->isEmpty()) {
        pManifest = m_pBackendManager->getManifest(pPreset);
    }
    // The effect units load the DJ Pro counterpart of a stock effect they
    // still name (the quick effects and EQs keep theirs)
    if (pManifest && m_group.startsWith(QStringLiteral("[EffectRack1_EffectUnit"))) {
        const QString replacementId = mixxx::djProEffectId(pManifest->id());
        if (replacementId != pManifest->id()) {
            const EffectManifestPointer pReplacement =
                    m_pBackendManager->getManifest(replacementId, EffectBackendType::BuiltIn);
            if (pReplacement) {
                loadEffectWithDefaults(pReplacement);
                return;
            }
        }
    }
    if (!pManifest) {
        loadEffectInner(nullptr, nullptr, true);
        return;
    }
    loadEffectInner(pManifest, pPreset, true);
}

void EffectSlot::loadEffectWithDefaults(const EffectManifestPointer pManifest) {
    EffectPresetPointer pPreset = m_pPresetManager->getDefaultPreset(pManifest);
    loadEffectInner(pManifest, pPreset, false);
}

void EffectSlot::loadEffectInner(const EffectManifestPointer pManifest,
        EffectPresetPointer pEffectPreset,
        bool adoptMetaknobFromPreset) {
    if (kEffectDebugOutput) {
        if (pManifest) {
            qDebug() << this << m_group << "loading effect" << pManifest->id();
        } else {
            qDebug() << this << m_group << "unloading effect";
        }
    }
    unloadEffect();
    DEBUG_ASSERT(!m_pManifest);

    // The function shall be called only with both pointers set or both null.
    DEBUG_ASSERT(pManifest.isNull() == pEffectPreset.isNull());
    if (!pManifest || !pEffectPreset) {
        // No new effect to load; just unload the old effect and return.
        emit effectChanged();
        return;
    }

    // Don't load an effect into the '---' preset. The preset would remain
    // selected in WEffectChainPresetSelector and WEffectChainPresetButton and
    // therefore couldn't be used to clear the chain.
    // Instead, load an empty, nameless preset, then load the desired effect.
    if (m_pChain->isEmptyPlaceholderPresetLoaded()) {
        m_pChain->loadEmptyNamelessPreset();
    }

    m_pManifest = pManifest;
    addToEngine();

    // Create EffectParameters. Every parameter listed in the manifest must have
    // an EffectParameter created, regardless of whether it is loaded in a slot.
    for (const auto& pManifestParameter : m_pManifest->parameters()) {
        // match the manifest parameter to the preset parameter
        EffectParameterPreset parameterPreset;
        if (pEffectPreset) {
            for (const auto& p : pEffectPreset->getParameterPresets()) {
                if (p.id() == pManifestParameter->id()) {
                    parameterPreset = p;
                    break;
                }
            }
        }
        EffectParameterPointer pParameter(new EffectParameter(
                m_pEngineEffect,
                m_pMessenger,
                pManifestParameter,
                parameterPreset));
        m_allParameters[pManifestParameter->parameterType()].append(pParameter);
    }

    // Map the parameter slots to the EffectParameters.
    // The slot order is determined by the order parameters are listed in the preset.
    int numTypes = static_cast<int>(EffectParameterType::NumTypes);
    for (int parameterTypeId = 0; parameterTypeId < numTypes;
            ++parameterTypeId) {
        const EffectParameterType parameterType =
                static_cast<EffectParameterType>(parameterTypeId);

        if (pEffectPreset && !pEffectPreset.isNull()) {
            m_loadedParameters[parameterType].clear();
            for (const auto& parameterPreset :
                    pEffectPreset->getParameterPresets()) {
                if (parameterPreset.hidden() || parameterPreset.isNull()) {
                    continue;
                }

                const auto& allParameters = m_allParameters.value(parameterType);
                for (const auto& pParameter : allParameters) {
                    if (pParameter->manifest()->id() == parameterPreset.id()) {
                        m_loadedParameters[parameterType].append(pParameter);
                        break;
                    }
                }
            }
        }
    }

    loadParameters();

    m_pControlMetaParameter->setDefaultValue(pManifest->metaknobDefault());

    m_pControlLoaded->forceSet(1.0);

    if (m_pEffectsManager->isAdoptMetaknobSettingEnabled()) {
        if (adoptMetaknobFromPreset) {
            // Update the ControlObject value, but do not sync the parameters
            // with slotEffectMetaParameter. This allows presets to intentionally
            // save parameters in a state inconsistent with the metaknob.
            m_pControlMetaParameter->set(pEffectPreset->metaParameter());
        } else {
            slotEffectMetaParameter(m_pControlMetaParameter->get(), true);
        }
    } else {
        m_pControlMetaParameter->set(pEffectPreset->metaParameter());
        slotEffectMetaParameter(pEffectPreset->metaParameter(), true);
    }

    // ControlObjects are 1-indexed
    m_pControlLoadedEffect->setAndConfirm(m_pVisibleEffects->indexOf(pManifest) + 1);

    syncBeatFx();
    emit effectChanged();
    updateEngineState();
}

void EffectSlot::unloadEffect() {
    if (!isLoaded()) {
        return;
    }

    m_pControlLoaded->forceSet(0.0);
    m_pControlLoadedEffect->setAndConfirm(0.0);
    m_pControlBeatFx->setAndConfirm(0.0);
    m_pControlBeatFxStep->setAndConfirm(0.0);
    m_pControlBeatFxSteps->forceSet(0.0);
    for (const auto& pControlNumParameters : std::as_const(m_pControlNumParameters)) {
        pControlNumParameters->forceSet(0.0);
    }

    for (const auto& slotList : std::as_const(m_parameterSlots)) {
        // Do not delete the slots; clear the parameters from the slots
        // The parameter slots are used by the next effect, but the EffectParameters
        // are deleted below.
        for (auto pSlot : std::as_const(slotList)) {
            pSlot->clear();
        }
    }
    for (auto& parameterList : m_allParameters) {
        parameterList.clear();
    }
    for (auto& parameterList : m_loadedParameters) {
        parameterList.clear();
    }
    for (auto& parameterList : m_hiddenParameters) {
        parameterList.clear();
    }

    m_pControlMetaParameter->setDefaultValue(0.0);

    m_pManifest.clear();

    removeFromEngine();
}

void EffectSlot::loadParameters() {
    //qDebug() << this << m_group << "loading parameters";
    int numTypes = static_cast<int>(EffectParameterType::NumTypes);
    for (int parameterTypeId = 0; parameterTypeId < numTypes;
            ++parameterTypeId) {
        const EffectParameterType parameterType =
                static_cast<EffectParameterType>(parameterTypeId);

        m_pControlNumParameters[parameterType]->forceSet(
                numParameters(parameterType));

        int slot = 0;
        const auto& loadedParameters = m_loadedParameters.value(parameterType);
        for (const auto& pParameter : loadedParameters) {
            // LV2 effects may have more parameters than there are slots available
            if ((unsigned)slot >= kDefaultMaxParameters) {
                return;
            }
            VERIFY_OR_DEBUG_ASSERT(
                    slot <= m_parameterSlots.value(parameterType).size()) {
                break;
            }
            m_parameterSlots.value(parameterType)
                    .at(slot)
                    ->loadParameter(pParameter);
            slot++;
        }

        // Clear any EffectParameterSlots that still have a loaded parameter from before
        // but the loop above did not load a new parameter into them.
        for (; slot < m_parameterSlots.value(parameterType).size(); slot++) {
            m_parameterSlots.value(parameterType).at(slot)->clear();
        }

        m_hiddenParameters[parameterType].clear();
        const auto& allParameters = m_allParameters.value(parameterType);
        for (const auto& pParameter : allParameters) {
            if (!m_loadedParameters.value(parameterType).contains(pParameter)) {
                m_hiddenParameters[parameterType].append(pParameter);
            }
        }
    }
}

void EffectSlot::hideParameter(EffectParameterPointer pParameter) {
    auto parameterType = pParameter->manifest()->parameterType();
    VERIFY_OR_DEBUG_ASSERT(
            m_allParameters.value(parameterType).contains(pParameter)) {
        return;
    }
    VERIFY_OR_DEBUG_ASSERT(
            !m_hiddenParameters.value(parameterType).contains(pParameter)) {
        return;
    }
    m_loadedParameters[parameterType].removeAll(pParameter);
    loadParameters();
    emit parametersChanged();
}

void EffectSlot::showParameter(EffectParameterPointer pParameter) {
    auto parameterType = pParameter->manifest()->parameterType();
    VERIFY_OR_DEBUG_ASSERT(
            m_allParameters.value(parameterType).contains(pParameter)) {
        return;
    }
    VERIFY_OR_DEBUG_ASSERT(
            !m_loadedParameters.value(parameterType).contains(pParameter)) {
        return;
    }
    m_loadedParameters[parameterType].append(pParameter);
    loadParameters();
    emit parametersChanged();
}

void EffectSlot::swapParameters(EffectParameterType type, int index1, int index2) {
    if (index1 == index2) {
        return;
    }
    VERIFY_OR_DEBUG_ASSERT(m_loadedParameters[type].size() > index1) {
        return;
    }
    VERIFY_OR_DEBUG_ASSERT(m_loadedParameters[type].size() > index2) {
        return;
    }
#if QT_VERSION >= QT_VERSION_CHECK(5, 13, 0)
    m_loadedParameters[type].swapItemsAt(index1, index2);
#else
    m_loadedParameters[type].swap(index1, index2);
#endif
    loadParameters();
    emit parametersChanged();
}

void EffectSlot::slotPrevEffect(double v) {
    if (v > 0) {
        loadEffectWithDefaults(m_pVisibleEffects->previous(m_pManifest));
    }
}

void EffectSlot::slotNextEffect(double v) {
    if (v > 0) {
        loadEffectWithDefaults(m_pVisibleEffects->next(m_pManifest));
    }
}

void EffectSlot::slotLoadedEffectRequest(double value) {
    // ControlObjects are 1-indexed
    int index = static_cast<int>(value) - 1;
    if (index < 0 || index >= m_pVisibleEffects->getList().size()) {
        return;
    }
    // loadEffectInner calls setAndConfirm
    loadEffectWithDefaults(m_pVisibleEffects->at(index));
}

void EffectSlot::slotLoadPadEffectRequest(double value) {
    const int pad = static_cast<int>(value);
    if (pad < 1 || pad > mixxx::kPadEffectCount) {
        return;
    }
    const UserSettingsPointer pConfig = m_pEffectsManager->getConfig();
    const QString effectId = mixxx::padEffectIds(pConfig.data()).at(pad - 1);
    // Any effect of the effect list (built-in or LV2), else a built-in one
    EffectManifestPointer pManifest;
    for (const auto& pVisible : m_pVisibleEffects->getList()) {
        if (pVisible->id() == effectId) {
            pManifest = pVisible;
            break;
        }
    }
    if (!pManifest) {
        pManifest = m_pBackendManager->getManifestFromUniqueId(effectId);
    }
    if (!pManifest) {
        qWarning() << "Pad FX" << pad << ": efeito nao encontrado" << effectId;
        return;
    }
    if (pManifest != m_pManifest) {
        loadEffectWithDefaults(pManifest);
    }
    m_pControlLoadPadEffect->setAndConfirm(pad);
}

void EffectSlot::slotBeatFxRequest(double value) {
    const int index = static_cast<int>(value) - 1;
    if (index < 0 || index >= static_cast<int>(mixxx::beatFxList().size())) {
        return;
    }
    loadBeatFx(index);
}

void EffectSlot::slotBeatFxStepRequest(double value) {
    if (m_pControlBeatFx->get() <= 0) {
        return;
    }
    setBeatFxStep(static_cast<int>(value) - 1);
}

void EffectSlot::loadBeatFx(int index) {
    const auto& list = mixxx::beatFxList();
    if (index < 0 || index >= static_cast<int>(list.size())) {
        return;
    }
    const mixxx::BeatFxEntry& entry = list.at(index);
    const QString effectId = QString::fromLatin1(entry.effectId);
    EffectManifestPointer pManifest;
    for (const auto& pVisible : m_pVisibleEffects->getList()) {
        if (pVisible->id() == effectId) {
            pManifest = pVisible;
            break;
        }
    }
    if (!pManifest) {
        pManifest = m_pBackendManager->getManifestFromUniqueId(effectId);
    }
    if (!pManifest) {
        qWarning() << "Beat FX: efeito nao encontrado" << effectId;
        return;
    }
    m_loadingBeatFx = index;
    if (pManifest != m_pManifest) {
        loadEffectWithDefaults(pManifest);
    }
    m_loadingBeatFx = -1;
    if (!isLoaded()) {
        return;
    }
    // The sound of the Beat FX and its default beat value
    for (const auto& preset : entry.presets) {
        setParameterById(QString::fromLatin1(preset.parameterId), preset.value);
    }
    m_pControlBeatFx->setAndConfirm(index + 1);
    m_pControlBeatFxSteps->forceSet(entry.steps.size());
    setBeatFxStep(entry.defaultStep);
}

void EffectSlot::setBeatFxStep(int step) {
    const int index = static_cast<int>(m_pControlBeatFx->get()) - 1;
    const auto& list = mixxx::beatFxList();
    if (index < 0 || index >= static_cast<int>(list.size())) {
        return;
    }
    const mixxx::BeatFxEntry& entry = list.at(index);
    if (entry.steps.isEmpty()) {
        return;
    }
    step = std::clamp(step, 0, static_cast<int>(entry.steps.size()) - 1);
    setParameterById(QString::fromLatin1(entry.parameterId), entry.steps.at(step).knob);
    m_pControlBeatFxStep->setAndConfirm(step + 1);
}

void EffectSlot::syncBeatFx() {
    const auto& list = mixxx::beatFxList();
    int index = m_loadingBeatFx;
    if (index < 0 && m_pManifest) {
        for (int i = 0; i < static_cast<int>(list.size()); ++i) {
            if (m_pManifest->id() == QLatin1String(list.at(i).effectId)) {
                index = i;
                break;
            }
        }
    }
    if (index < 0) {
        m_pControlBeatFx->setAndConfirm(0.0);
        m_pControlBeatFxStep->setAndConfirm(0.0);
        m_pControlBeatFxSteps->forceSet(0.0);
        return;
    }
    const mixxx::BeatFxEntry& entry = list.at(index);
    m_pControlBeatFx->setAndConfirm(index + 1);
    m_pControlBeatFxSteps->forceSet(entry.steps.size());
    // The step nearest to the value the effect has now
    const double value = parameterValueById(QString::fromLatin1(entry.parameterId), -1.0);
    int step = entry.defaultStep;
    if (value >= 0.0) {
        double best = 2.0;
        for (int i = 0; i < static_cast<int>(entry.steps.size()); ++i) {
            const double distance = std::fabs(entry.steps.at(i).knob - value);
            if (distance < best) {
                best = distance;
                step = i;
            }
        }
    }
    m_pControlBeatFxStep->setAndConfirm(step + 1);
}

bool EffectSlot::setParameterById(const QString& id, double value) {
    // Through the knob or button of its slot, so the skin follows
    for (auto it = m_parameterSlots.constBegin(); it != m_parameterSlots.constEnd(); ++it) {
        for (const auto& pSlot : it.value()) {
            if (!pSlot) {
                continue;
            }
            const EffectManifestParameterPointer pManifest = pSlot->getManifest();
            if (!pManifest || pManifest->id() != id) {
                continue;
            }
            const double range = pManifest->getMaximum() - pManifest->getMinimum();
            const double normalized = range > 0.0
                    ? (value - pManifest->getMinimum()) / range
                    : value;
            pSlot->setParameter(std::clamp(normalized, 0.0, 1.0));
            return true;
        }
    }
    // A hidden parameter has no slot
    for (const auto& parameters : std::as_const(m_allParameters)) {
        for (const auto& pParameter : parameters) {
            if (pParameter->manifest()->id() == id) {
                pParameter->setValue(value);
                return true;
            }
        }
    }
    return false;
}

double EffectSlot::parameterValueById(const QString& id, double fallback) const {
    for (const auto& parameters : std::as_const(m_allParameters)) {
        for (const auto& pParameter : parameters) {
            if (pParameter->manifest()->id() == id) {
                return pParameter->getValue();
            }
        }
    }
    return fallback;
}

void EffectSlot::visibleEffectsListChanged() {
    if (isLoaded()) {
        // ControlObjects are 1-indexed
        m_pControlLoadedEffect->setAndConfirm(
                m_pVisibleEffects->indexOf(m_pManifest) + 1);
    }
}

void EffectSlot::slotEffectSelector(double v) {
    if (v > 0) {
        loadEffectWithDefaults(m_pVisibleEffects->next(m_pManifest));
    } else if (v < 0) {
        loadEffectWithDefaults(m_pVisibleEffects->previous(m_pManifest));
    }
}

void EffectSlot::slotClear(double v) {
    if (v > 0) {
        unloadEffect();
        emit effectChanged();
    }
}

void EffectSlot::syncSofttakeover() {
    for (const auto& parameterSlotList : std::as_const(m_parameterSlots)) {
        for (const auto& pParameterSlot : std::as_const(parameterSlotList)) {
            if (pParameterSlot->parameterType() == EffectParameterType::Knob) {
                pParameterSlot->syncSofttakeover();
            }
        }
    }
}

double EffectSlot::getMetaParameter() const {
    return m_pControlMetaParameter->get();
}

// This function is for the superknob to update individual effects' meta knobs
// slotEffectMetaParameter does not need to update m_pControlMetaParameter's value
void EffectSlot::setMetaParameter(double v, bool force) {
    if (!m_metaknobSoftTakeover.ignore(*m_pControlMetaParameter, v) ||
            !m_pControlEnabled->toBool() || force) {
        m_pControlMetaParameter->set(v);
        slotEffectMetaParameter(v, force);
    }
}

void EffectSlot::slotEffectMetaParameter(double v, bool force) {
    // Clamp to [0.0, 1.0]
    if (v < 0.0 || v > 1.0) {
        qWarning() << debugString() << "value out of limits";
        v = math_clamp(v, 0.0, 1.0);
        m_pControlMetaParameter->set(v);
    }
    if (!m_pControlEnabled->toBool()) {
        force = true;
    }

    // Only knobs are linked to the metaknob; not buttons
    const auto& knobParameters = m_parameterSlots.value(EffectParameterType::Knob);
    for (const auto& pParameterSlot : std::as_const(knobParameters)) {
        if (pParameterSlot->parameterType() == EffectParameterType::Knob) {
            pParameterSlot->onEffectMetaParameterChanged(v, force);
        }
    }
}

void EffectSlot::slotPresetListVisibleChanged(bool visible) {
    m_pControlShowPresetList->setAndConfirm(visible ? 1.0 : 0.0);
}

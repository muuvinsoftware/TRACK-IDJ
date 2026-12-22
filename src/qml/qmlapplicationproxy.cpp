#include "qml/qmlapplicationproxy.h"

#include <QCoreApplication>
#include <QDir>
#include <QLocale>

#include "config.h"
#include "controllers/keyboard/keyboardeventfilter.h"
#include "defs_urls.h"
#include "effects/padeffects.h"
#include "library/basetracktablemodel.h"
#include "moc_qmlapplicationproxy.cpp"
#include "preferences/configobject.h"
#include "skin/skin.h"
#include "skin/skinloader.h"
#include "util/cmdlineargs.h"
#include "util/experiment.h"
#include "util/menubarhelper.h"
#include "util/translations.h"
#include "util/versionstore.h"

namespace {
const ConfigKey kDebuggerEnabledConfigKey(
        QStringLiteral("[ScriptDebugger]"), QStringLiteral("Enabled"));
} // namespace

namespace mixxx {
namespace qml {

QmlApplicationProxy::QmlApplicationProxy(QObject* pParent)
        : QObject(pParent) {
    VERIFY_OR_DEBUG_ASSERT(s_pKeyboardEventFilter) {
        return;
    }
    connect(s_pKeyboardEventFilter.get(),
            &KeyboardEventFilter::shortcutsEnabled,
            this,
            &QmlApplicationProxy::keyboardShortcutsEnabledChanged);
    connect(s_pKeyboardEventFilter.get(),
            &KeyboardEventFilter::keyboardConfigReloaded,
            this,
            &QmlApplicationProxy::menuShortcutsChanged);
#if !defined(Q_OS_MACOS)
    connect(s_pKeyboardEventFilter.get(),
            &KeyboardEventFilter::altPressedWithoutKeys,
            this,
            &QmlApplicationProxy::applicationMenuRequested);
#endif
}

bool QmlApplicationProxy::keyboardShortcutsEnabled() const {
    return s_pKeyboardEventFilter && s_pKeyboardEventFilter->isEnabled();
}

void QmlApplicationProxy::setKeyboardShortcutsEnabled(bool enabled) {
    VERIFY_OR_DEBUG_ASSERT(s_pKeyboardEventFilter) {
        return;
    }
    if (s_pKeyboardEventFilter->isEnabled() == enabled) {
        return;
    }
    s_pKeyboardEventFilter->setEnabled(enabled);
}

bool QmlApplicationProxy::developerMode() const {
    return CmdlineArgs::Instance().getDeveloper();
}

bool QmlApplicationProxy::experimentStatsEnabled() const {
    return Experiment::isExperiment();
}

bool QmlApplicationProxy::baseStatsEnabled() const {
    return Experiment::isBase();
}

bool QmlApplicationProxy::debuggerEnabled() const {
    return s_pConfig && s_pConfig->getValue<bool>(kDebuggerEnabledConfigKey, false);
}

void QmlApplicationProxy::setDebuggerEnabled(bool enabled) {
    VERIFY_OR_DEBUG_ASSERT(s_pConfig) {
        return;
    }
    if (debuggerEnabled() == enabled) {
        return;
    }
    s_pConfig->setValue(kDebuggerEnabledConfigKey, enabled);
    emit debuggerEnabledChanged();
}

QUrl QmlApplicationProxy::settingsDirectoryUrl() const {
    return s_pConfig ? QUrl::fromLocalFile(s_pConfig->getSettingsPath()) : QUrl();
}

QString QmlApplicationProxy::applicationName() const {
    return VersionStore::applicationName();
}

QString QmlApplicationProxy::version() const {
    return VersionStore::displayVersion();
}

QString QmlApplicationProxy::platform() const {
    return VersionStore::platform();
}

bool QmlApplicationProxy::vinylControlAvailable() const {
#ifdef __VINYLCONTROL__
    return true;
#else
    return false;
#endif
}

bool QmlApplicationProxy::liveBroadcastingAvailable() const {
#ifdef __BROADCAST__
    return true;
#else
    return false;
#endif
}

QUrl QmlApplicationProxy::documentationUrl(
        const QString& fileName, const QString& onlineUrl) const {
    VERIFY_OR_DEBUG_ASSERT(s_pConfig) {
        return QUrl(onlineUrl);
    }
    QDir resourceDir(s_pConfig->getResourcePath());
#if defined(MIXXX_INSTALL_DOCDIR_RELATIVE_TO_DATADIR)
    if (!resourceDir.exists(fileName)) {
        resourceDir.cd(MIXXX_INSTALL_DOCDIR_RELATIVE_TO_DATADIR);
    }
#endif
    return resourceDir.exists(fileName)
            ? QUrl::fromLocalFile(resourceDir.absoluteFilePath(fileName))
            : QUrl(onlineUrl);
}

QUrl QmlApplicationProxy::userManualUrl() const {
    return documentationUrl(MIXXX_MANUAL_FILENAME, MIXXX_MANUAL_URL);
}

bool QmlApplicationProxy::userManualExternal() const {
    return !userManualUrl().isLocalFile();
}

QUrl QmlApplicationProxy::keyboardShortcutsUrl() const {
    return documentationUrl(MIXXX_KBD_SHORTCUTS_FILENAME, MIXXX_MANUAL_SHORTCUTS_URL);
}

bool QmlApplicationProxy::keyboardShortcutsExternal() const {
    return !keyboardShortcutsUrl().isLocalFile();
}

bool QmlApplicationProxy::supportsGlobalMenuBar() const {
    return desktopSupportsGlobalMenuBar();
}

void QmlApplicationProxy::setExperimentStatsEnabled(bool enabled) {
    if (enabled) {
        Experiment::setExperiment();
    } else {
        Experiment::disable();
    }
    emit statsModeChanged();
}

void QmlApplicationProxy::setBaseStatsEnabled(bool enabled) {
    if (enabled) {
        Experiment::setBase();
    } else {
        Experiment::disable();
    }
    emit statsModeChanged();
}

QString QmlApplicationProxy::menuShortcut(
        const QString& command, const QString& defaultShortcut) const {
    VERIFY_OR_DEBUG_ASSERT(s_pKeyboardEventFilter) {
        return defaultShortcut;
    }
    const auto pKeyboardConfig = s_pKeyboardEventFilter->getKeyboardConfig();
    VERIFY_OR_DEBUG_ASSERT(pKeyboardConfig) {
        return defaultShortcut;
    }
    return pKeyboardConfig->getValue(
            ConfigKey(QStringLiteral("[KeyboardShortcuts]"), command),
            defaultShortcut);
}

void QmlApplicationProxy::reloadSkin() {
    if (s_reloadCallback) {
        s_reloadCallback();
    }
}

QString QmlApplicationProxy::language() const {
    return QLocale().name();
}

QString QmlApplicationProxy::padEffect(int pad) const {
    if (pad < 1 || pad > mixxx::kPadEffectCount) {
        return QString();
    }
    return mixxx::padEffectIds(s_pConfig.data()).at(pad - 1);
}

void QmlApplicationProxy::setPadEffect(int pad, const QString& effectId) {
    if (!s_pConfig || pad < 1 || pad > mixxx::kPadEffectCount) {
        return;
    }
    // An effect already on another pad swaps places with the effect of
    // this pad, so no two pads share an effect
    const QStringList current = mixxx::padEffectIds(s_pConfig.data());
    const QString chosen = mixxx::djProEffectId(effectId);
    for (int other = 1; other <= mixxx::kPadEffectCount; ++other) {
        if (other != pad && current.at(other - 1) == chosen) {
            s_pConfig->setValue(mixxx::padEffectConfigKey(other), current.at(pad - 1));
        }
    }
    s_pConfig->setValue(mixxx::padEffectConfigKey(pad), chosen);
    emit padEffectsChanged();
}

namespace {
const ConfigKey kCompatibleTrackColorKey("[Library]", "CompatibleTrackColor");
} // namespace

QString QmlApplicationProxy::compatibleTrackColor() const {
    const QColor color = BaseTrackTableModel::compatibleTrackColor();
    return color.isValid() ? color.name() : QString();
}

void QmlApplicationProxy::setCompatibleTrackColor(const QString& color) {
    const QColor chosen(color);
    if (s_pConfig) {
        s_pConfig->setValue(kCompatibleTrackColorKey,
                chosen.isValid() ? chosen.name() : QStringLiteral("off"));
    }
    BaseTrackTableModel::setCompatibleTrackColor(chosen);
}

bool QmlApplicationProxy::configFlag(
        const QString& group, const QString& key, bool defaultValue) const {
    if (!s_pConfig) {
        return defaultValue;
    }
    return s_pConfig->getValue(ConfigKey(group, key), defaultValue);
}

void QmlApplicationProxy::setConfigFlag(const QString& group, const QString& key, bool value) {
    if (!s_pConfig) {
        return;
    }
    s_pConfig->setValue(ConfigKey(group, key), value);
}

// static
void QmlApplicationProxy::loadCompatibleTrackColor() {
    if (!s_pConfig) {
        return;
    }
    // Not saved yet: the blue of BaseTrackTableModel
    const QString saved = s_pConfig->getValueString(kCompatibleTrackColorKey);
    if (saved.isEmpty()) {
        return;
    }
    BaseTrackTableModel::setCompatibleTrackColor(
            saved == QStringLiteral("off") ? QColor() : QColor(saved));
}

void QmlApplicationProxy::setLanguage(const QString& localeName) {
    if (!s_pConfig || localeName == language()) {
        return;
    }
    s_pConfig->setValue(ConfigKey(QStringLiteral("[Config]"), QStringLiteral("Locale")),
            localeName);
    // Write the choice to disk right away so it survives any way of closing
    s_pConfig->save();
    mixxx::Translations::initializeTranslations(
            s_pConfig, QCoreApplication::instance(), localeName);
    qInfo().noquote() << QStringLiteral("Idioma da interface: %1").arg(localeName);
    emit languageChanged();
    // Rebuild the interface (skin and library) in the new language right
    // away: audio, decks and controllers keep running
    reloadSkin();
}

QVariantList QmlApplicationProxy::availableSkins() const {
    QVariantList skins;
    if (!s_pConfig) {
        return skins;
    }
    const mixxx::skin::SkinLoader skinLoader(s_pConfig);
    QList<mixxx::skin::SkinPointer> all = skinLoader.getUserSkins();
    all += skinLoader.getSystemSkins();
    for (const auto& pSkin : std::as_const(all)) {
        if (!pSkin || pSkin->type() != mixxx::skin::SkinType::QML) {
            continue;
        }
        QVariantMap entry;
        entry.insert(QStringLiteral("name"), pSkin->name());
        entry.insert(QStringLiteral("displayName"), pSkin->displayName());
        skins.append(entry);
    }
    return skins;
}

QString QmlApplicationProxy::currentSkin() const {
    if (!s_pConfig) {
        return QString();
    }
    return s_pConfig->getValueString(
            ConfigKey(QStringLiteral("[Config]"), QStringLiteral("ResizableSkin")));
}

bool QmlApplicationProxy::switchSkin(const QString& skinName) {
    return requestSkinSwitch(skinName);
}

bool QmlApplicationProxy::requestSkinSwitch(const QString& skinName) {
    if (!s_switchSkinCallback) {
        return false;
    }
    return s_switchSkinCallback(skinName);
}

QmlApplicationProxy* QmlApplicationProxy::create(
        QQmlEngine* pQmlEngine, QJSEngine* pJsEngine) {
    Q_UNUSED(pJsEngine);
    return new QmlApplicationProxy(pQmlEngine);
}

} // namespace qml
} // namespace mixxx

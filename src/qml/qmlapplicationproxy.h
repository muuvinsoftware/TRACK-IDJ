#pragma once

#include <QJSEngine>
#include <QObject>
#include <QVariantList>
#include <QQmlEngine>
#include <QUrl>
#include <functional>
#include <memory>

#include "preferences/usersettings.h"

class KeyboardEventFilter;
class VinylControlManager;

namespace mixxx {
namespace qml {

class QmlApplicationProxy : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool keyboardShortcutsEnabled READ keyboardShortcutsEnabled WRITE
                    setKeyboardShortcutsEnabled NOTIFY keyboardShortcutsEnabledChanged)
    Q_PROPERTY(bool developerMode READ developerMode CONSTANT)
    Q_PROPERTY(bool experimentStatsEnabled READ experimentStatsEnabled NOTIFY statsModeChanged)
    Q_PROPERTY(bool baseStatsEnabled READ baseStatsEnabled NOTIFY statsModeChanged)
    Q_PROPERTY(bool debuggerEnabled READ debuggerEnabled WRITE setDebuggerEnabled NOTIFY
                    debuggerEnabledChanged)
    Q_PROPERTY(QUrl settingsDirectoryUrl READ settingsDirectoryUrl CONSTANT)
    Q_PROPERTY(QString applicationName READ applicationName CONSTANT)
    Q_PROPERTY(QString version READ version CONSTANT)
    Q_PROPERTY(QString platform READ platform CONSTANT)
    Q_PROPERTY(bool vinylControlAvailable READ vinylControlAvailable CONSTANT)
    Q_PROPERTY(bool liveBroadcastingAvailable READ liveBroadcastingAvailable CONSTANT)
    Q_PROPERTY(QUrl userManualUrl READ userManualUrl CONSTANT)
    Q_PROPERTY(bool userManualExternal READ userManualExternal CONSTANT)
    Q_PROPERTY(QUrl keyboardShortcutsUrl READ keyboardShortcutsUrl CONSTANT)
    Q_PROPERTY(bool keyboardShortcutsExternal READ keyboardShortcutsExternal CONSTANT)
    Q_PROPERTY(bool supportsGlobalMenuBar READ supportsGlobalMenuBar CONSTANT)
    /// Language of the interface, like "pt_BR", "en_US" or "es_ES"
    Q_PROPERTY(QString language READ language NOTIFY languageChanged)
    QML_NAMED_ELEMENT(Application)
    QML_SINGLETON

  public:
    explicit QmlApplicationProxy(QObject* pParent = nullptr);

    bool keyboardShortcutsEnabled() const;
    void setKeyboardShortcutsEnabled(bool enabled);
    bool developerMode() const;
    bool experimentStatsEnabled() const;
    bool baseStatsEnabled() const;
    bool debuggerEnabled() const;
    void setDebuggerEnabled(bool enabled);
    QUrl settingsDirectoryUrl() const;
    QString applicationName() const;
    QString version() const;
    QString platform() const;
    bool vinylControlAvailable() const;
    bool liveBroadcastingAvailable() const;
    QUrl userManualUrl() const;
    bool userManualExternal() const;
    QUrl keyboardShortcutsUrl() const;
    bool keyboardShortcutsExternal() const;
    bool supportsGlobalMenuBar() const;
    QString language() const;

    Q_INVOKABLE void setExperimentStatsEnabled(bool enabled);
    Q_INVOKABLE void setBaseStatsEnabled(bool enabled);
    Q_INVOKABLE QString menuShortcut(
            const QString& command, const QString& defaultShortcut) const;
    Q_INVOKABLE void reloadSkin();
    /// QML skins that can be switched to without restarting, as a list of
    /// {"name": folder name, "displayName": name shown to the user}
    Q_INVOKABLE QVariantList availableSkins() const;
    /// Name (folder) of the skin that is loaded now
    Q_INVOKABLE QString currentSkin() const;
    /// Switches to another QML skin right away: only the interface is
    /// reloaded, audio, decks and controllers keep running. Returns false
    /// when the skin can not be switched without a restart.
    Q_INVOKABLE bool switchSkin(const QString& skinName);
    /// Same as switchSkin(), for C++ callers like the preferences dialog
    static bool requestSkinSwitch(const QString& skinName);
    /// Changes the language of the interface right away and saves it
    Q_INVOKABLE void setLanguage(const QString& localeName);
    /// Id of the effect of Pad FX pad 1..8
    Q_INVOKABLE QString padEffect(int pad) const;
    /// Chooses the effect of Pad FX pad 1..8 (saved in the settings)
    Q_INVOKABLE void setPadEffect(int pad, const QString& effectId);
    /// Color of the library rows of the tracks that mix with the one
    /// playing, "#rrggbb", or "" when the highlight is off
    Q_INVOKABLE QString compatibleTrackColor() const;
    /// Chooses that color ("" turns it off), saved in the settings
    Q_INVOKABLE void setCompatibleTrackColor(const QString& color);
    /// An on/off preference of the app ([group] key) for the menus of the
    /// skins: intelligent cues ([Controls] smart_cues), Smart Cue
    /// ([Controls] smart_cue)
    Q_INVOKABLE bool configFlag(const QString& group, const QString& key, bool defaultValue) const;
    Q_INVOKABLE void setConfigFlag(const QString& group, const QString& key, bool value);

    static QmlApplicationProxy* create(QQmlEngine* pQmlEngine, QJSEngine* pJsEngine);
    static void registerUserSettings(UserSettingsPointer pConfig) {
        s_pConfig = std::move(pConfig);
        loadCompatibleTrackColor();
    }
    static void registerKeyboardEventFilter(
            std::shared_ptr<KeyboardEventFilter> pKeyboardEventFilter) {
        s_pKeyboardEventFilter = std::move(pKeyboardEventFilter);
    }
    static void registerVinylControlManager(VinylControlManager* pVinylControlManager) {
        s_pVinylControlManager = pVinylControlManager;
    }
    static VinylControlManager* vinylControlManager() {
        return s_pVinylControlManager;
    }
    static void registerReloadCallback(std::function<void()> reloadCallback) {
        s_reloadCallback = std::move(reloadCallback);
    }
    static void registerSwitchSkinCallback(
            std::function<bool(const QString&)> switchSkinCallback) {
        s_switchSkinCallback = std::move(switchSkinCallback);
    }

  signals:
    void applicationMenuRequested();
    void keyboardShortcutsEnabledChanged();
    void menuShortcutsChanged();
    void statsModeChanged();
    void debuggerEnabledChanged();
    void languageChanged();
    void padEffectsChanged();

  private:
    /// Applies the saved color of the tracks that mix with the one playing
    static void loadCompatibleTrackColor();

    QUrl documentationUrl(const QString& fileName, const QString& onlineUrl) const;

    static inline UserSettingsPointer s_pConfig;
    static inline std::shared_ptr<KeyboardEventFilter> s_pKeyboardEventFilter;
    static inline VinylControlManager* s_pVinylControlManager{nullptr};
    static inline std::function<void()> s_reloadCallback;
    static inline std::function<bool(const QString&)> s_switchSkinCallback;
};

} // namespace qml
} // namespace mixxx

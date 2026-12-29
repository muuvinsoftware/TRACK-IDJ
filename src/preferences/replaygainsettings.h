#pragma once

#include "preferences/usersettings.h"
#include "track/track_decl.h"

class ReplayGainSettings {
  public:
    ReplayGainSettings(UserSettingsPointer pConfig);

    /// The tracks play at the level of a DJ set (-12 LUFS, with room for two
    /// decks at the same time) and not at the -18
    /// LUFS of ReplayGain
    static constexpr int kInitialReplayGainBoostDefault = 6;
    static constexpr int kInitialDefaultBoostDefault = -4;
    /// Moves a profile that still has the old default levels to the new ones,
    /// once. A level chosen by the user stays.
    void updateDefaultLevels();

    int getInitialReplayGainBoost() const;
    void setInitialReplayGainBoost(int value);
    int getInitialDefaultBoost() const;
    void setInitialDefaultBoost(int value);
    bool getReplayGainEnabled() const;
    void setReplayGainEnabled(bool value);
    bool getReplayGainAnalyzerEnabled() const;
    void setReplayGainAnalyzerEnabled(bool value);
    int getReplayGainAnalyzerVersion() const;
    void setReplayGainAnalyzerVersion(int value);
    bool getReplayGainReanalyze() const;
    void setReplayGainReanalyze(bool value);

    bool isAnalyzerEnabled(int version) const;
    bool isAnalyzerDisabled(int version, TrackPointer tio) const;

  private:
    // Pointer to config object
    UserSettingsPointer m_pConfig;
};

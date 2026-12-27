import Mixxx 1.0 as Mixxx
import QtQuick

// Creates the [Skin] controls of the DJ PRO S skin. It is instantiated by
// main.qml before the main window is loaded, so every control exists before
// any proxy looks it up. All of them are persistent: the layout the user
// picked comes back after a restart.
Item {
    visible: false

    // Waveform color preset, see Theme.waveformPresets
    Mixxx.SkinControlCreator {
        group: "[Skin]"
        key: "core_waveform_colors"
        persist: true
        // 3 Band, o modelo do usuario
        defaultValue: 0
    }
    // Panels toggled in the top bar (FX, MIX, SP)
    Mixxx.SkinControlCreator {
        group: "[Skin]"
        key: "djpros_show_fx"
        persist: true
        defaultValue: 1
    }
    Mixxx.SkinControlCreator {
        group: "[Skin]"
        key: "djpros_show_mixer"
        persist: true
        defaultValue: 1
    }
    Mixxx.SkinControlCreator {
        group: "[Skin]"
        key: "djpros_show_sampler"
        persist: true
        defaultValue: 1
    }
    // Barra de ajuste do beatgrid acima de cada deck (Editar Grid)
    Mixxx.SkinControlCreator {
        group: "[Skin]"
        key: "core_show_grid_bar"
        persist: true
        defaultValue: 1
    }
    // Library maximized (list button next to the search)
    Mixxx.SkinControlCreator {
        group: "[Skin]"
        key: "djpros_library_maximized"
        persist: true
        defaultValue: 0
    }
    // Cover art below the library sidebar (square button next to the search)
    Mixxx.SkinControlCreator {
        group: "[Skin]"
        key: "djpros_show_cover"
        persist: true
        defaultValue: 1
    }
    // Bottom bar of the library with the number of tracks and their length
    Mixxx.SkinControlCreator {
        group: "[Skin]"
        key: "djpros_show_library_summary"
        persist: true
        defaultValue: 1
    }
    // Sampler bank shown in the sampler bar (0 = samplers 1-8)
    Mixxx.SkinControlCreator {
        group: "[Skin]"
        key: "djpros_sampler_bank"
        persist: true
        defaultValue: 0
    }
    // Interface size in percent (EXIBIR > Tamanho da interface)
    // Library sidebar (search and folders) hidden with its OCULTAR button
    Mixxx.SkinControlCreator {
        group: "[Skin]"
        key: "djpros_sidebar_hidden"
        persist: true
        defaultValue: 0
    }
    Mixxx.SkinControlCreator {
        group: "[Skin]"
        key: "djpros_ui_scale"
        persist: true
        defaultValue: 100
    }
    // Used by the waveform and overview renderers (intro/outro ranges)
    Mixxx.SkinControlCreator {
        group: "[Skin]"
        key: "show_intro_outro_cues"
        persist: true
        defaultValue: 1
    }
    // Flips each time the crossfader of the FLX4 is touched (read by the
    // controller script: created here so it never looks up a missing control)
    Mixxx.SkinControlCreator {
        group: "[Skin]"
        key: "pulse_xf_touch"
        persist: false
        defaultValue: 0
    }
    // Beat grid keys and waveforms above the controller (VIEW)
    Mixxx.SkinControlCreator {
        group: "[Skin]"
        key: "flx4p_show_waves"
        persist: true
        defaultValue: 1
    }
}

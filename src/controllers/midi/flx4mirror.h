#pragma once

#include <QHash>
#include <QString>
#include <QStringList>
#include <array>

#include "control/controlobject.h"
#include "preferences/usersettings.h"

/// Shows the DDJ-FLX4 on the screen: every knob, fader, jog wheel and button
/// that moves on the controller is copied to a [Flx4] control, which the skin
/// draws. It only reads the MIDI messages: what they do is decided by the
/// mapping, as always.
///   pos_*    position of a knob or fader, 0 .. 1 (-1 until it moves)
///   press_*  1 while a button is held, with or without SHIFT
///   jog_*    movement of a jog wheel, in ticks (720 = one turn)
namespace flx4mirror {

struct Position {
    int status;
    int msb;
    int lsb; // -1: only 7 bits
    const char* key;
};

constexpr std::array<Position, 21> kPositions{{
        {0xB0, 0x00, 0x20, "pos_tempo_1"},
        {0xB1, 0x00, 0x20, "pos_tempo_2"},
        // TEMPO moved with SHIFT held
        {0xB0, 0x05, 0x25, "pos_tempo_1"},
        {0xB1, 0x05, 0x25, "pos_tempo_2"},
        {0xB0, 0x04, 0x24, "pos_trim_1"},
        {0xB1, 0x04, 0x24, "pos_trim_2"},
        {0xB0, 0x07, 0x27, "pos_high_1"},
        {0xB1, 0x07, 0x27, "pos_high_2"},
        {0xB0, 0x0B, 0x2B, "pos_mid_1"},
        {0xB1, 0x0B, 0x2B, "pos_mid_2"},
        {0xB0, 0x0F, 0x2F, "pos_low_1"},
        {0xB1, 0x0F, 0x2F, "pos_low_2"},
        {0xB0, 0x13, 0x33, "pos_volume_1"},
        {0xB1, 0x13, 0x33, "pos_volume_2"},
        {0xB6, 0x17, 0x37, "pos_cfx_1"},
        {0xB6, 0x18, 0x38, "pos_cfx_2"},
        {0xB6, 0x08, 0x28, "pos_master"},
        {0xB6, 0x0C, 0x2C, "pos_headmix"},
        {0xB6, 0x1F, 0x3F, "pos_crossfader"},
        {0xB4, 0x02, -1, "pos_depth"},
        {0xB5, 0x02, -1, "pos_depth"},
}};

struct Button {
    int status;
    int note;
    int shiftNote; // the same key with SHIFT, -1: none
    const char* key;
};

// Keys of the decks: 0x90 deck 1, 0x91 deck 2
constexpr std::array<Button, 13> kDeckButtons{{
        {0x90, 0x0B, 0x0E, "press_play_"},
        {0x90, 0x0C, 0x48, "press_cue_"},
        {0x90, 0x10, 0x4C, "press_in_"},
        {0x90, 0x11, 0x4E, "press_out_"},
        {0x90, 0x4D, 0x50, "press_exit_"},
        {0x90, 0x51, 0x3E, "press_call_left_"},
        {0x90, 0x53, 0x3D, "press_call_right_"},
        {0x90, 0x58, 0x60, "press_sync_"},
        {0x90, 0x54, 0x68, "press_headphone_"},
        {0x90, 0x1B, 0x69, "press_mode1_"},
        {0x90, 0x1E, 0x6B, "press_mode2_"},
        {0x90, 0x20, 0x6D, "press_mode3_"},
        {0x90, 0x22, 0x6F, "press_mode4_"},
}};

// Keys of the mixer. The BEAT FX keys send 0x94, 0x95 or both.
constexpr std::array<Button, 10> kMixerButtons{{
        {0x96, 0x46, 0x68, "press_load_1"},
        {0x96, 0x47, 0x7A, "press_load_2"},
        {0x96, 0x41, 0x42, "press_browse"},
        {0x96, 0x00, 0x08, "press_smart_cfx"},
        {0x96, 0x01, -1, "press_smart_fader"},
        {0x96, 0x63, 0x78, "press_master_cue"},
        {0x94, 0x63, 0x64, "press_fx_select"},
        {0x94, 0x4A, 0x66, "press_fx_left"},
        {0x94, 0x4B, 0x6B, "press_fx_right"},
        {0x94, 0x47, 0x43, "press_fx_on"},
}};

inline QString padKey(int deck, int pad) {
    return QStringLiteral("press_pad_%1_%2").arg(deck).arg(pad);
}

/// All the controls above, for whoever creates them. Positions start at -1.
inline QStringList positionKeys() {
    QStringList keys;
    for (const Position& position : kPositions) {
        keys.append(QString::fromLatin1(position.key));
    }
    keys.removeDuplicates();
    return keys;
}

inline QStringList pressKeys() {
    QStringList keys{QStringLiteral("jog_1"), QStringLiteral("jog_2")};
    for (const Button& button : kDeckButtons) {
        keys.append(QString::fromLatin1(button.key) + QChar('1'));
        keys.append(QString::fromLatin1(button.key) + QChar('2'));
    }
    for (const Button& button : kMixerButtons) {
        keys.append(QString::fromLatin1(button.key));
    }
    for (int deck = 1; deck <= 2; ++deck) {
        for (int pad = 1; pad <= 8; ++pad) {
            keys.append(padKey(deck, pad));
        }
    }
    return keys;
}

/// One message of the FLX4 (always called from the controller thread)
inline void show(int status, int control, int value) {
    static const QString kGroup = QStringLiteral("[Flx4]");
    struct Target {
        enum class Type { Msb, Lsb, Single, Press, Jog } type;
        ConfigKey key;
        int index = 0;
    };
    static const QHash<int, Target> kTargets = [] {
        QHash<int, Target> targets;
        const auto id = [](int s, int c) { return (s << 8) | c; };
        for (int i = 0; i < static_cast<int>(kPositions.size()); ++i) {
            const Position& p = kPositions[i];
            const ConfigKey key(kGroup, QString::fromLatin1(p.key));
            if (p.lsb < 0) {
                targets.insert(id(p.status, p.msb), {Target::Type::Single, key, i});
                continue;
            }
            targets.insert(id(p.status, p.msb), {Target::Type::Msb, key, i});
            targets.insert(id(p.status, p.lsb), {Target::Type::Lsb, key, i});
        }
        const auto addButton = [&](int s, const Button& b, const QString& name) {
            const Target target{Target::Type::Press, ConfigKey(kGroup, name)};
            targets.insert(id(s, b.note), target);
            if (b.shiftNote >= 0) {
                targets.insert(id(s, b.shiftNote), target);
            }
        };
        for (const Button& b : kDeckButtons) {
            addButton(0x90, b, QString::fromLatin1(b.key) + QChar('1'));
            addButton(0x91, b, QString::fromLatin1(b.key) + QChar('2'));
        }
        for (const Button& b : kMixerButtons) {
            addButton(b.status, b, QString::fromLatin1(b.key));
            if (b.status == 0x94) {
                addButton(0x95, b, QString::fromLatin1(b.key));
            }
        }
        for (int deck = 1; deck <= 2; ++deck) {
            // Pads: each pad mode has its own notes, 8 in a row; the next
            // status is the same pad with SHIFT
            for (int s : {0x95 + 2 * deck, 0x96 + 2 * deck}) {
                for (int note = 0; note < 0x80; note += 16) {
                    for (int pad = 0; pad < 8; ++pad) {
                        targets.insert(id(s, note + pad),
                                {Target::Type::Press, ConfigKey(kGroup, padKey(deck, pad + 1))});
                    }
                }
            }
            // Jog wheel: top, side, and top with SHIFT
            for (int c : {0x21, 0x22, 0x23, 0x29}) {
                targets.insert(id(0xAF + deck, c),
                        {Target::Type::Jog,
                                ConfigKey(kGroup, QStringLiteral("jog_%1").arg(deck))});
            }
        }
        return targets;
    }();
    static std::array<int, kPositions.size()> s_msb{};

    if ((status & 0xF0) == 0x80) { // note off
        status |= 0x10;
        value = 0;
    }
    const auto it = kTargets.constFind((status << 8) | control);
    if (it == kTargets.constEnd()) {
        return;
    }
    switch (it->type) {
    case Target::Type::Single:
        ControlObject::set(it->key, value / 127.0);
        break;
    case Target::Type::Msb:
        s_msb[it->index] = value;
        break;
    case Target::Type::Lsb:
        ControlObject::set(it->key, ((s_msb[it->index] << 7) | value) / 16383.0);
        break;
    case Target::Type::Press:
        ControlObject::set(it->key, value > 0 ? 1.0 : 0.0);
        break;
    case Target::Type::Jog:
        ControlObject::set(it->key, ControlObject::get(it->key) + value - 64);
        break;
    }
}

} // namespace flx4mirror

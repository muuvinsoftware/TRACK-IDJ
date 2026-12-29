<div align="center">

<img src="images/logo.png" width="128" alt="TRACK IDJ logo" />

# TRACK IDJ

### Professional DJ software by MUUVIN SOFTWARE

![Version](https://img.shields.io/badge/version-1.0.0-2b2d31?style=for-the-badge)
![Status](https://img.shields.io/badge/status-TEST_VERSION-ff8c00?style=for-the-badge)
![Platform](https://img.shields.io/badge/platform-Windows_10%2F11_(64--bit)-1f6feb?style=for-the-badge)
![License](https://img.shields.io/badge/license-GPL--2.0--or--later-2ea043?style=for-the-badge)
![Based on](https://img.shields.io/badge/based_on-Mixxx-e53237?style=for-the-badge)

**[⬇ Download for Windows](../../releases/tag/v1.0.0)** · **[📖 User Guide (EN)](manuals/TRACK_IDJ_User_Guide_EN.pdf)** · **[📖 Manual (PT-BR)](manuals/TRACK_IDJ_Manual_PT-BR.pdf)** · **[🐞 Report / Request](../../issues)** · **[📧 Contact](mailto:muuvinsoftware@gmail.com)**

<br>

<img src="images/banner.png" width="720" alt="TRACK IDJ" />

</div>

---

> ## 🧪 This is a TEST version
>
> **TRACK IDJ 1.0.0 is a test version, not the final release.** It is stable enough to play and mix with, but it is still a work in progress: some things may change, and you may find rough edges or bugs.
>
> ### 💬 Your feedback is very welcome
>
> Every comment helps build the final version. Tell us what you think, for example:
>
> - 🐞 **Bugs**: anything that crashes, freezes, sounds wrong or does not work as expected.
> - 🎮 **Controllers**: whether your controller was detected and works, and what is missing.
> - 💡 **Ideas**: features you would like to see, in TRACK IDJ or the skins.
> - 🎨 **Skins and usability**: what is easy, what is confusing, what could look better.
>
> 👉 Open an **[issue](../../issues)** or write to **[muuvinsoftware@gmail.com](mailto:muuvinsoftware@gmail.com)**. ⭐ If you like TRACK IDJ, a star on this repository really helps.

**TRACK IDJ** is a two-deck DJ application for Windows. It plays, mixes and records your music with a club-style mixer, beat-synced effects, smart cues and a library that suggests the next track. It works out of the box with the **Pioneer DDJ-FLX4** and sets up more than **160 other controllers** by itself.

TRACK IDJ is built on **[Mixxx](https://mixxx.org)**, the free and open source DJ software, and is free software under the **GNU GPL v2 or later**. See [License](#-license--a-derivative-of-mixxx).

> 💻 **Windows today, macOS and Linux next.** Version 1.0.0 is for Windows 10/11 (64-bit). **Native versions for macOS and Linux are planned** for future releases. See [Roadmap](#-roadmap).

---

## 🎛️ Four skins, one engine

TRACK IDJ ships with four hand-made skins. Switch at any time in **VIEW › Skin**; your library, cues and settings stay the same.

### FLEX 4 - PIONEER DJ — the DDJ-FLX4 itself, on the screen

The whole controller in **3D and 4K**, in its real proportions, with relief, light and shadow on every piece. **Every key, knob, fader, jog wheel and light follows the controller**, and everything also works with the mouse. On top: the waveforms of both decks, the overview of each track and the beat grid keys. The library opens over the decks with **LIBRARY** and closes by itself when a track is loaded.

![FLEX 4 - PIONEER DJ skin](images/skin_flx4pioneer.png)

![The library over the decks](images/skin_flx4pioneer_library.png)

### FLX4 - DJ — the screen mirrors your controller

8 pads with all pad modes, loop section, SHIFT, BEAT SYNC and a big jog wheel, laid out like the DDJ-FLX4, so you rarely need to look at the laptop. The screenshot shows a track with its **intelligent cues** (colored marks 1 to 8).

![FLX4 - DJ skin](images/skin_flx4dj.png)

### Titan — everything at hand

Three effects per deck always visible, pads, beat jump, loops, the **⇄ MIX** assistant and the **BASS CLASH** warning, all without opening a menu.

![Titan skin](images/skin_titan.png)

### Aura — built for dark venues

Large waveforms on top, a center mixer like a club mixer between two players, and colored platter rings per deck.

![Aura skin](images/skin_aura.png)

<details>
<summary><b>🔎 Annotated screenshots: what every part of the screen does</b></summary>

<br>

The numbers are explained, element by element, in the [User Guide](manuals/TRACK_IDJ_User_Guide_EN.pdf) (chapters 5 to 8).

![FLEX 4 - PIONEER DJ annotated](images/skin_flx4pioneer_annotated.png)
![FLX4 - DJ annotated](images/skin_flx4dj_annotated.png)
![Titan annotated](images/skin_titan_annotated.png)
![Aura annotated](images/skin_aura_annotated.png)

</details>

---

## 🎚️ PREPARATION: get your tracks ready before the set

Press **PREPARATION** on the top bar of the FLEX 4 - PIONEER DJ skin. One screen to check the grid, mark the cues and organize your tracks, one after the other.

![PREPARATION screen](images/preparation.png)

- 🎯 **GRID CHECK**: how many milliseconds the kicks are from the beat lines, measured on the audio at 4 points of the track. Fixed and flexible grids.
- 🔧 **BEAT GRID tools**: move, halve, double, tap, SET, ALIGN and UNDO, for the whole track or only **from here on**.
- 🎹 **8 pads**: hot cues, memory cues, loops and phrases. **SUGGEST CUES** fills the free pads on the kicks and never changes the cues you made.
- 🥁 **Metronome** with 3 tones, to hear if the grid is right.
- 🏷️ **Checklist, tags, rating, genre and comment**, with search and filters.
- 📁 **Save where you want**: keep the file in its original folder or save a checked copy in another one. The original is never touched.
- 🪶 **Light**: the screen only exists while it is open, and it does not open while music plays.

![PREPARATION, loops and tags](images/preparation_tags.png)

---

## 🧠 SMART MIX: help that listens to your set

Press **SMART MIX** on the top bar and the panel opens over the library, in the colors of your skin.

![SMART MIX panel](images/smart_mix.png)

- 🎧 **Mix Preview**: pick the next track and hear in your headphones how the transition will sound, before you play it. The decks and the audience hear nothing.
- ❤️ **Mix Memory**: save a transition you liked with one click. When that track plays again, TRACK IDJ suggests the same mix and brings the next track to the same point.
- 📈 **Energy Path**: draws the energy of your set and suggests tracks to go up, hold or let it breathe, matching in tempo and key.
- 🛟 **Save My Mix**: when a track is ending and nothing else is playing, it holds the last 4 bars in a clean loop, on the beat, until you are ready. It is off until you switch it on.
- 📋 **Set Report**: the tracks with their times, your best mixes and where the beat slipped, saved as a page you can open and share.

---

## 🔬 Stems: being studied

Separating a track into vocal, drums, bass and melody (**stems**) is being studied and will be available further ahead, in a future version. It is not part of this version.

---

## ✨ Features

### 🎚️ Decks and sync
- Two decks with key shift and **sync key**, slip, reverse, brake, vinyl mode and repeat.
- **Master Tempo** (key lock) for mixing different styles: the track keeps its original key, and sync picks the relation that changes its speed the least (1:1, half or double time, 3:2, 4:3).
- **Four sync engines**: **BPM Sync** (tempo only), **Beat Sync** (tempo and phase), **Phrase Sync** and **Smart Sync**. Pick another one in the preferences and it works at once, while you play.
- **Every sync type starts from the point you chose**, on the beat of the other track. With **Phrase Sync**, the **PHRASE** button lines up whole sections (Intro, Verse, Build, Drop, Break, Outro), so both tracks reach their next section together.
- **Your phase is kept**: with sync on, nudge with the edge of the jog wheel or move the tempo fader, and TRACK IDJ keeps the position you set, in Beat Sync and BPM Sync.

### 📐 Beat grid
- Automatic analysis of BPM, key (Camelot) and beat grid, with a **flexible beat grid** for tracks with a variable tempo.
- **Lines on the attack of the drums**: the grid is measured on the whole hit (click and body), beat by beat, so two synced tracks hit together. Tracks whose tempo moves a little (tape, vinyl, samples) get a flexible grid by themselves, whatever sync engine you use.
- Beat grid row on every deck: move, BPM −/+, SET, ALIGN, MATCH, ½, ×2, TAP and LOCK. The grid is drawn in white in every skin, easy to see.
- **ALIGN, the whole track in one click**: stop near the first kick of a bar and press ALIGN. TRACK IDJ reads the audio of the whole track, puts every beat line on the drums and makes that kick the 1 of the bar. A steady tempo gets one exact BPM; a tempo that moves is followed beat by beat, and a part that runs ahead or behind (an edit, a loop) is moved onto its own kicks. The track is read in the background when it is loaded, so the key answers in less than a second. The result is the same from any kick you point at. ↶ undoes it, and the choice is saved with the track.
- **New tracks are aligned by themselves**: the analysis uses the same engine as ALIGN and keeps the grid that sits better on the drums. Grids adjusted by hand stay as they are.

### 🎯 Cues
- **8 hot cues** per track, each with its own color.
- **Intelligent cues**: up to 8 colored hot cues placed automatically at the sections of the music (intro, build-ups, drops, breaks, outro), only on tracks that have no cues yet. They are placed on the start of the kick, measured on the audio itself.
- **Smart Cue**: the hot cue you play becomes the main CUE point.

### 🥁 Pads and loops
- Pad modes: **HOT CUE, PAD FX, BEAT JUMP, BEAT LOOP / ROLL, SLICE, SAMPLER, KEYBOARD, KEY SHIFT**.
- Auto loops from 1/8 to 32 beats, manual LOOP IN / OUT, RELOOP/EXIT and loop adjust.

### 🎛️ Mixer and effects
- Trim, 3-band EQ, filter (CFX), channel faders, smooth crossfader, headphone cue and booth.
- **SMART CFX**: the CFX knobs play a combined effect instead of the filter; SHIFT + SMART CFX on the DDJ-FLX4 picks the next one.
- **Beat FX** like on the DDJ-FLX4 and effect units with Echo, Delay, Reverb, Flanger, Phaser, Filter, Digital LoFi, Gater, Tremolo, Autopan, Pitch shift, Glitch, Stutter, Beatmasher, Compressor and more.
- **Professional playing level**: every analyzed track is brought to the level of a DJ set (-12 LUFS), never above its own level, and the MASTER knob gives its level early in the turn. The only protection left acts when the sum of the decks goes over full scale.
- **BASS CLASH** warning and **mono bass while mixing**. It only warns, and never touches the EQ, the volume or the knobs.
- **⇄ MIX assistant**: shows when to bring the next track in, by phrase.

### 📚 Library
- **MATCHES** (Track Radar): one key under the folders shows up to 50 tracks of your collection that mix best with the track on air, ranked by harmonic key (Camelot), BPM (including half and double tempo) and energy. The tempo and the key are those you hear, with the tempo fader, and the list follows the track on air. Recently played tracks and tracks on a deck are left out.
- **Matching tracks** highlighted in color while you play.
- **Merge duplicate tracks**: playlists, crates, cues, locked grid, key, rating and play counts are merged into one track (the copies can go to the Recycle Bin).
- Playlists, crates, full set **history** with export, **Auto DJ**, track properties and tag editing, **backup and restore**.

### 🔴 Recording and view
- **REC** records the master to WAV, FLAC, MP3 and other formats.
- Interface size, waveform speed and colors, full-screen library.
- **Four waveform looks in every skin**: **3 Band**, **PRISM**, **HORIZON** and **COMET**, chosen in **VIEW**. The tracks in the library are drawn with the same look as the decks. FLEX 4 - PIONEER DJ also has Serato RGB.
- **TRACK IDJ remembers your settings**: skin, waveform look, library folder, loop sizes, headphones and more come back as you left them.
- Languages: **English, Português (Brasil), Español**. In Portuguese, the menus, library, preferences and messages are fully translated. The skins are always in English.

### 🎮 Controllers: plug and play
- **Pioneer DDJ-FLX4**: mapping included and enabled at the first start. Jogs, pads and pad modes, mixer, Beat FX, SMART CFX, SMART FADER (opens SMART MIX), browse and load, and its sound card. The CUE and PLAY/PAUSE keys stay lit.
- **More than 160 other controllers** (Pioneer, Numark, Hercules, Denon DJ, Reloop, Native Instruments, Behringer, Allen & Heath and more). When a controller is connected for the first time, TRACK IDJ **finds its mapping and enables it by itself**: by USB ids for HID controllers, or by the model name for MIDI controllers.
- The **pad tabs on the screen follow any controller**: play a hot cue, a beat jump or a beat loop on the controller and the deck shows that pad mode.
- Generic MIDI and HID controllers, plus the **Learning Wizard** for anything else.

---

## ⬇ Install

1. Download **TRACK-IDJ-Setup-1.0.0.exe** from **[Releases](../../releases/tag/v1.0.0)**.
2. Run it. No administrator rights are needed: the program installs for your Windows user.
3. Choose the language: **English** or **Português Brasileiro**.
4. Follow the wizard: **License Agreement › Read Me › Destination › Shortcut › Install › Finish**.

**License:** TRACK IDJ is a derivative of [Mixxx](https://mixxx.org) and uses the Mixxx license, the **GNU GPL v2 or later**. The installer shows it before anything is copied.

Your library, cues and settings are stored in `%LOCALAPPDATA%\TRACK IDJ`. Updating or uninstalling never deletes them.

<div align="center">
<img src="images/installer.png" width="820" alt="The TRACK IDJ installer: welcome, license, read me, destination, ready and finish" />
</div>

### System requirements

| | Minimum | Recommended |
|---|---|---|
| System | Windows 10 64-bit | Windows 11 64-bit |
| Memory | 4 GB RAM | 8 GB RAM or more |
| Graphics | OpenGL compatible (integrated graphics work) | |
| Screen | 1366 × 768 | 1920 × 1080 |
| Audio | Any Windows sound card | A DJ controller with its own sound card (e.g. DDJ-FLX4) |

---

## 📖 Manuals

Full guides with annotated screenshots of every skin, in two languages:

- **[TRACK IDJ User Guide (English, PDF)](manuals/TRACK_IDJ_User_Guide_EN.pdf)**
- **[TRACK IDJ Manual do Usuário (Português do Brasil, PDF)](manuals/TRACK_IDJ_Manual_PT-BR.pdf)**

---

## 🗺️ Roadmap

| Platform | Status |
|---|---|
| 🪟 **Windows 10/11** (64-bit) | ✅ **Available**: version 1.0.0 |
| 🍎 **macOS** (Apple Silicon and Intel) | 🔜 **Planned**: a native version is coming in a future release |
| 🐧 **Linux** (64-bit) | 🔜 **Planned**: a native version is coming in a future release |

The Mixxx engine that TRACK IDJ is built on already runs on all three systems, which is the base for the macOS and Linux versions. ⭐ **Star this repository** to follow the news.

---

## ⚖️ License: a derivative of Mixxx

**TRACK IDJ is a derivative work of [Mixxx](https://mixxx.org)**, the free and open source DJ software. Mixxx is Copyright © 2001-2026 Mixxx Development Team and contributors, and is released under the **GNU General Public License, version 2 or (at your option) any later version** (GPL-2.0-or-later).

TRACK IDJ is distributed under **the same license**. In practice, the GPL gives everyone the freedom to:

- ✅ **use** the program for any purpose;
- ✅ **study and change** it: the complete source code is in this repository;
- ✅ **share** it, changed or not.

When the program is shared, the same freedoms must be passed on: the source code must stay available under the GPL, and the copyright and license notices must be kept. TRACK IDJ is provided **without any warranty**.

What this means for this project:

- 📂 **The full source code of TRACK IDJ is published here**, as the GPL requires. The original Mixxx source is at [github.com/mixxxdj/mixxx](https://github.com/mixxxdj/mixxx).
- 📜 The complete license text, the GNU GPL v2 plus the licenses of the bundled libraries, is in **[LICENSE](LICENSE)** and **[COPYING](COPYING)**. It is also installed with the program and shown by the installer.
- 🙏 All original Mixxx author attributions and copyright notices are kept. The original Mixxx README is preserved in **[README.MIXXX.md](README.MIXXX.md)**.
- ™️ "Mixxx" is a registered trademark of Mixxx e.V. TRACK IDJ uses its own name and is **not made, endorsed or supported** by the Mixxx Development Team or Mixxx e.V.
- ™️ "rekordbox" is a trademark of AlphaTheta Corporation; "Pioneer DJ" and "DDJ-FLX4" are trademarks of their owners; "Serato" is a trademark of Serato Limited. They are named, and shown in the drawing of the controller in the FLEX 4 - PIONEER DJ skin, only to describe compatibility. **TRACK IDJ is an independent project: it is not affiliated with, made, sponsored or endorsed by any of them.**
- 🧩 Bundled components (Qt, FFmpeg, PortAudio, Rubber Band, SoundTouch, TagLib, Chromaprint, libKeyFinder and others) keep their own licenses, listed in [LICENSE](LICENSE).

---

## 🛠️ Building from source

TRACK IDJ builds like Mixxx: CMake with the Mixxx build environment (Qt 6, MSVC on Windows). See **[CONTRIBUTING.md](CONTRIBUTING.md)** and the Mixxx build guides at [mixxx.org/wiki](https://github.com/mixxxdj/mixxx/wiki).

```powershell
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build
```

---

## 💬 Contact us

**Feedback is very welcome!** Found a bug, have an idea, or want support for your controller? Open an **[issue](../../issues)**. TRACK IDJ is in its test phase, and every report helps shape the final version.

📧 **E-mail:** [muuvinsoftware@gmail.com](mailto:muuvinsoftware@gmail.com)

<div align="center">

**TRACK IDJ** · made by **MUUVIN SOFTWARE** · built on **Mixxx** · free software under the **GNU GPL v2 or later**

</div>

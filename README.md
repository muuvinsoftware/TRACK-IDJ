<div align="center">

<img src="images/logo.png" width="120" alt="TRACK IDJ logo" />

# TRACK IDJ

### Professional DJ software by MUUVIN SOFTWARE

![Version](https://img.shields.io/badge/version-1.0.0-8a4dff?style=for-the-badge)
![Status](https://img.shields.io/badge/status-TEST_VERSION-ff8c00?style=for-the-badge)
![Platform](https://img.shields.io/badge/platform-Windows_10%2F11_(64--bit)-1f6feb?style=for-the-badge)
![License](https://img.shields.io/badge/license-GPL--2.0--or--later-2ea043?style=for-the-badge)
![Based on](https://img.shields.io/badge/based_on-Mixxx-e53237?style=for-the-badge)

**[⬇ Download for Windows](../../releases/latest)** · **[📖 User Guide (EN)](manuals/TRACK_IDJ_User_Guide_EN.pdf)** · **[📖 Manual (PT-BR)](manuals/TRACK_IDJ_Manual_PT-BR.pdf)** · **[🐞 Report / Request](../../issues)** · **[📧 Contact](mailto:muuvinsoftware@gmail.com)**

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
> - 💡 **Ideas**: features you would like to see, in TRACK IDJ, REDGRID or the skins.
> - 🎨 **Skins and usability**: what is easy, what is confusing, what could look better.
>
> 👉 Open an **[issue](../../issues)** or write to **[muuvinsoftware@gmail.com](mailto:muuvinsoftware@gmail.com)**. ⭐ If you like TRACK IDJ, a star on this repository really helps.

**TRACK IDJ** is a two-deck DJ application for Windows. It plays, mixes and records your music with a club-style mixer, beat-synced effects, AI stems, smart cues and a library that suggests the next track. It works out of the box with the **Pioneer DDJ-FLX4** and sets up more than **160 other controllers** by itself.

TRACK IDJ is built on **[Mixxx](https://mixxx.org)**, the free and open source DJ software, and is free software under the **GNU GPL v2 or later**. See [License](#-license--a-derivative-of-mixxx).

> 💻 **Windows today, macOS and Linux next.** Version 1.0.0 is for Windows 10/11 (64-bit). **Native versions for macOS and Linux are planned** for future releases. See [Roadmap](#-roadmap).

---

## 🎛️ Three skins, one engine

TRACK IDJ ships with three hand-made skins. Switch at any time in **VIEW › Skin**; your library, cues and settings stay the same.

### FLX4 - DJ — the screen mirrors your controller

8 pads with all pad modes, loop section, SHIFT, BEAT SYNC and a big jog wheel, laid out like the DDJ-FLX4, so you rarely need to look at the laptop. The screenshot shows a track with its **intelligent cues** (colored marks 1 to 8).

![FLX4 - DJ skin](images/skin_flx4dj.png)

### Titan — everything at hand

Three effects per deck always visible, pads, beat jump, loops, the **TRACK IDJ LIMITER**, the **⇄ MIX** assistant and the **BASS CLASH** warning, all without opening a menu.

![Titan skin](images/skin_titan.png)

### Aura — built for dark venues

Large waveforms on top, a center mixer like a club mixer between two players, and colored platter rings per deck.

![Aura skin](images/skin_aura.png)

<details>
<summary><b>🔎 Annotated screenshots: what every part of the screen does</b></summary>

<br>

The numbers are explained, element by element, in the [User Guide](manuals/TRACK_IDJ_User_Guide_EN.pdf) (chapters 5 to 7).

![FLX4 - DJ annotated](images/skin_flx4dj_annotated.png)
![Titan annotated](images/skin_titan_annotated.png)
![Aura annotated](images/skin_aura_annotated.png)

</details>

---

## 🔴 REDGRID: the preparation module

**REDGRID** is the preparation workspace of TRACK IDJ: the place to get your tracks ready before the gig, **similar to the _Preparation_ view of rekordbox**. Click the red **REDGRID** tab on the top bar and it opens inside the window, in the colors of your skin. Click it again to go back to the decks.

Everything you adjust in REDGRID (beat grids, cues, loops, key, grid lock, playlists) goes straight into the TRACK IDJ library, even for a track already loaded on a deck.

![REDGRID inside TRACK IDJ](images/redgrid_full.png)

### ⚡ Automatic analysis, 10 tracks at a time

Pick a music folder and a BPM range, choose the **flexible grid** mode (Off, Automatic or Always) and press **START**. REDGRID analyzes **up to 10 tracks at the same time** and finds the **beat grid** (fixed or flexible), the **BPM** and the **key** of each one, with a **confidence score** and the **accuracy in milliseconds**. Tracks that need a look are listed under **Review**. It also places **automatic cues and loops** at the sections of the music (intro, break, drop, outro). Your own cues and keys are never replaced.

![Analysis lanes](images/redgrid_lanes.png)

### 🎚️ Waveform and grid editor

- RGB waveform with zoom from **x2 to x256**, a player and a **metronome** to check the grid by ear.
- Grid tools: move the grid, BPM − / +, **Align**, **1 here** (downbeat at this point), ÷2 / ×2, add or remove **flexible grid markers**, **lock** the grid and **Snap**.
- **CUE 1 to CUE 8** to place hot cues by hand.

![Waveform editor](images/redgrid_editor.png)

### 🏷️ Tags and library health

- **Tag editor**: title, artist, remixer, album, label, genre, year, key, rating, comment and cover art.
- **Collection check**: finds missing files, duplicates and tracks without a grid, and builds playlists by BPM and by key.
- Your music files always stay where they are. REDGRID never moves or deletes them, and grids edited in REDGRID are never overwritten by the automatic analysis.

> 🔄 **REDGRID is under constant development.** New tools and improvements arrive with every TRACK IDJ update.

---

## 🎤 Stems: how they work

Stems are the separate parts of a track. TRACK IDJ splits every track into four: **VOCAL**, **DRUMS**, **BASS** and **MELODY** (everything else: synths, keys, guitars, pads). Play the vocal of one track over the beat of another, drop the bass out of a track while mixing, or put an echo on the vocal only.

![STEMS pad mode](images/stems_deck.png)

1. **🧠 Separation by AI.** A neural network, **HTDemucs** (Meta AI Research), listens to the track and rebuilds each of the four parts. It runs on the **processor**, so no graphics card is needed. It works in 30-second blocks joined with a short crossfade, so memory stays low for tracks of any length.
2. **🔇 In the background, never hurting the audio.** The separation runs at the lowest Windows priority with few threads: the audio of the decks always comes first. The track loaded on a deck jumps to the front of the queue, and the rest of the library is separated little by little.
3. **💾 Done once per track.** The four parts are saved as lossless FLAC files (about 200 MB per track) in the TRACK IDJ stems cache. Your music files are only read, never changed.
4. **🎛️ Played as one track.** When the stems are ready, the deck plays the four parts together, **in perfect sync** with the original (TRACK IDJ measures and corrects any offset), and controls the volume of each part. The beat grid, cues, waveform and tags still come from the original file.

**On the deck:** in **STEMS** pad mode, the top row turns each part on or off and the bottom row plays one part alone (**SOLO**). **STEM FX** puts an effect (echo, roll) on a single part.

> ✅ The AI stems engine is installed with TRACK IDJ and works **offline**: nothing is downloaded and no account is needed.

> 🛠️ **Stems are being improved.** This feature is in an improvement phase: separation speed, the quality of each part and memory use will get better in the next updates. On computers with little free memory the separation can take longer, because it waits so as never to disturb the audio.

---

## ✨ Features

### 🎚️ Decks and sync
- Two decks with **key lock** (high quality time-stretch), key shift and **sync key**, slip, reverse, brake, vinyl mode and repeat.
- **Three sync engines**: **Beat Sync** (tempo and phase), **BPM Sync** (tempo only) and **Smart Sync**.
- **Your phase is kept**: with sync on, nudge with the edge of the jog wheel or move the tempo fader, and TRACK IDJ keeps the position you set, in Beat Sync and BPM Sync.

### 📐 Beat grid and REDGRID
- Automatic analysis of BPM, key (Camelot) and beat grid, with a **flexible beat grid** for tracks with a variable tempo.
- Beat grid row on every deck: move, BPM −/+, SET, MATCH, ½, ×2, TAP and LOCK. The grid is drawn in white in every skin, easy to see.
- **REDGRID**: the preparation module, similar to rekordbox Preparation (see [REDGRID](#-redgrid-the-preparation-module)).

### 🎯 Cues
- **8 hot cues** per track, each with its own color.
- **Intelligent cues**: up to 8 colored hot cues placed automatically at the sections of the music (intro, build-ups, drops, breaks, outro), only on tracks that have no cues yet.
- **Smart Cue**: the hot cue you play becomes the main CUE point.

### 🥁 Pads, loops and stems
- Pad modes: **HOT CUE, PAD FX, BEAT JUMP, BEAT LOOP / ROLL, SLICE, SAMPLER, KEYBOARD, KEY SHIFT, STEMS**.
- Auto loops from 1/8 to 32 beats, manual LOOP IN / OUT, RELOOP/EXIT and loop adjust.
- **AI stems**: each track split into **VOCAL, DRUMS, BASS and MELODY** by AI, done once in the background (see [Stems](#-stems-how-they-work)). Mute a part, play one alone (SOLO) or put an effect on one part only (**STEM FX**).

### 🎛️ Mixer and effects
- Trim, 3-band EQ, filter (CFX), channel faders, smooth crossfader, headphone cue and booth.
- **Beat FX** like on the DDJ-FLX4 and effect units with Echo, Delay, Reverb, Flanger, Phaser, Filter, Digital LoFi, Gater, Tremolo, Autopan, Pitch shift, Glitch, Stutter, Beatmasher, Compressor and more.
- **TRACK IDJ LIMITER**: protects the master and your recordings (gain, true-peak ceiling, character) and shows the loudness of the set in LUFS.
- **BASS CLASH** warning and **mono bass while mixing**. It only warns, and never touches the EQ, the volume or the knobs.
- **⇄ MIX assistant**: shows when to bring the next track in, by phrase.

### 📚 Library
- **Track Radar**: up to 50 tracks of your collection that mix best with the track on air, ranked by harmonic key (Camelot), BPM (including half and double tempo) and energy. Recently played tracks and tracks on a deck are left out.
- **Matching tracks** highlighted in color while you play.
- **Merge duplicate tracks**: playlists, crates, cues, locked grid, key, rating and play counts are merged into one track (the copies can go to the Recycle Bin).
- Playlists, crates, full set **history** with export, **Auto DJ**, track properties and tag editing, **MP3 320 kbps** folder converter, **backup and restore**.

### 🔴 Recording and view
- **REC** records the master (after the limiter) to WAV, FLAC, MP3 and other formats.
- Interface size, waveform speed and colors, full-screen library.
- Languages: **English, Português (Brasil), Español**.

### 🎮 Controllers: plug and play
- **Pioneer DDJ-FLX4**: mapping included and enabled at the first start. Jogs, pads and pad modes, mixer, Beat FX, browse and load, and its sound card.
- **More than 160 other controllers** (Pioneer, Numark, Hercules, Denon DJ, Reloop, Native Instruments, Behringer, Allen & Heath and more). When a controller is connected for the first time, TRACK IDJ **finds its mapping and enables it by itself**: by USB ids for HID controllers, or by the model name for MIDI controllers.
- The **pad tabs on the screen follow any controller**: play a hot cue, a beat jump or a beat loop on the controller and the deck shows that pad mode.
- Generic MIDI and HID controllers, plus the **Learning Wizard** for anything else.

---

## ⬇ Install

1. Download **TRACK-IDJ-Setup-1.0.0.exe** from **[Releases](../../releases/latest)**.
2. Run it. No administrator rights are needed: the program installs for your Windows user.
3. Follow the wizard (**Next › I accept the agreement › Next › Install › Finish**). The installer is in English and Brazilian Portuguese.

Your library, cues and settings are stored in `%LOCALAPPDATA%\TRACK IDJ`. Updating or uninstalling never deletes them.

<div align="center">
<img src="images/installer_panel.png" width="200" alt="TRACK IDJ installer" />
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
- 🧠 The stem separation uses the **HTDemucs** model of [Demucs](https://github.com/facebookresearch/demucs) (Meta AI Research, MIT license).
- ™️ "rekordbox" is a trademark of AlphaTheta Corporation; "Pioneer DJ" and "DDJ-FLX4" are trademarks of their owners. They are named only to describe compatibility and similar features; TRACK IDJ is not affiliated with them.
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

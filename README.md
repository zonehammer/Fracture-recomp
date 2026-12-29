<p align="center"><img src="docs/banner.jpg" alt="Fracture Recompiled - Shattered Edition, native PC port" width="100%"></p>

# Fracture Recompiled

<p align="center">
  <a href="https://ko-fi.com/zonehammer"><img src="docs/ko-fi.svg" alt="Brought back a favourite? These ports are free. If you're having fun, buy me a coffee and help fuel the next one: ko-fi.com/zonehammer" width="100%"></a>
</p>

A work-in-progress native Windows port of **Fracture** (Xbox 360, 2008, Day 1 Studios / LucasArts) made by **static
recompilation**: the game's PowerPC code is translated to C++ and compiled for x64, then
run on a small runtime that plays the part of the console. Graphics and audio use
[Xenia](https://github.com/xenia-project/xenia)'s GPU and audio emulation; the
recompiler is [XenonRecomp](https://github.com/hedge-dev/XenonRecomp).

It is built on the runtime, launcher and tools of
[WET Recompiled](https://github.com/zonehammer/wet-recomp),
[Conan Recompiled](https://github.com/zonehammer/conan-recomp) and
[Fight Night Champion Recompiled](https://github.com/zonehammer/fightnight-recomp).

**This repository contains no game data.** You need your own copy of Fracture (title ID
`4C4107D4`). The build extracts your disc and generates the C++ on your machine;
nothing derived from the game is ever committed.

## Status

**Early work in progress (0.0.x): not playable yet.** The game's code is recompiled and
the runtime is being brought up. Follow the commits for progress.

### What's new in 0.0.6

- **Cheats:** Fracture's own four cheats, Invulnerable, Infinite ammo, Extra damage and Special skin,
  are in the launcher's new Cheats row and the F1 menu's Cheats tab, with no codes to enter.
- **The F1 menu works with a controller:** hold **Back + Start** (View + Menu; Create + Options on a
  DualSense) to open or close it. D-pad or left stick moves, A picks, B goes back or closes, LB / RB
  change tab, the right stick scrolls. The game doesn't see the controller while it's open.
- **New launcher look:** the Shattered Edition art across the top, like the other recomps' launchers.
- **Launcher and F1 menu in sync:** Ultrawide, its HUD-in-the-middle option and Native mouse look are
  now in the launcher too. Both save to the same `fracture.ini`.
- The diagnostic keys (F3, F7-F10) only work with `FR_DEBUG_KEYS=1` set, so they can't be pressed by
  accident.

### What's new in 0.0.5

- **No more automatic screenshots:** the game no longer saves a picture of the screen every 5 seconds next to the exe (several GB on some PCs, and a short hitch each time). You can delete the `frames` folder next to the game's exe.

### What's new in 0.0.4

- **Smooth 40 FPS on handhelds and TVs (frame pacing).** With V-Sync on and a frame rate that divides
  the screen's refresh rate (40 at 120 Hz, 30 or 60 at 60 Hz), every frame now stays on screen for the
  same time. Before, frames were shown for 2, 3 or 4 refreshes in turn, which looked choppy on
  fixed-refresh screens such as the ROG Ally X even at a steady 40 FPS.
- **The Handheld preset now turns V-Sync on** as well (from the next start), so the even pacing applies.

### What's new in 0.0.3

- **Setup works on PCs that have LLVM installed** but not Visual Studio's C++ tools.

### What's new in 0.0.2

- **Handheld preset** (launcher and F1) for ROG Ally-class PCs: 720p upscaled with AMD
  FSR, FXAA, 40 FPS, shaders built before play. 40 FPS added to both frame rate lists.
- **One player:** every controller drives player 1, so a second listed pad (Steam's
  virtual pad on the Ally) no longer brings up a sign-in prompt.
- **Fixed models that could break or turn see-through** until a restart (the GPU kept
  drawing old game memory).
- **Faster loading and lower CPU use:** fairer lock handover between game threads (big
  gains under Proton), idle threads no longer spin, network wait fixed.

## Installing (Windows 10/11, 64-bit)

You need your own Fracture disc image (tested with *Fracture (Europe)*), or the folder of an already extracted disc, and about 6 GB of free space.

1. Download **FractureSetup.exe** from the
   [latest release](https://github.com/zonehammer/fracture-recomp/releases/latest).
2. Run it, choose your disc image (or extracted folder) and a folder to install to, and press
   **Install**. It downloads the build tools it needs (Git, CMake, Ninja, Clang, Python),
   gets this source code, extracts your disc and builds the game on your PC. The first build
   takes a while (10-30 minutes).
3. Start **Fracture Recompiled** from the desktop shortcut: the launcher has the settings,
   then press **Play**. In game, F1 (or Back + Start on a controller) opens the settings overlay.

The launcher's **Check for updates** / **Update now** gets and builds new releases; your
saves and settings stay.

## Building by hand

1. Install [Python 3](https://www.python.org/downloads/) (tick "Add python.exe to PATH"),
   [Git for Windows](https://git-scm.com), CMake and Ninja (`pip install cmake ninja`) and
   the latest **llvm-mingw** release (`llvm-mingw-<date>-ucrt-x86_64.zip` from
   [github.com/mstorsjo/llvm-mingw/releases](https://github.com/mstorsjo/llvm-mingw/releases)),
   unzipped with its `bin` folder on your `PATH`.
2. Build:

   ```bat
   git clone --recursive https://github.com/zonehammer/fracture-recomp.git
   cd fracture-recomp
   python tools\build.py --iso "D:\path\to\Fracture.iso"
   ```

   This extracts the disc into `game\extracted`, recompiles `default.xex` into
   `generated\ppc` and builds everything.
3. Run `build\runtime\FractureLauncher.exe` (settings, then Play) or
   `build\runtime\FractureRecomp.exe`. Problems: include `fracture.log` (next to the exe).

## How it works

1. `tools/prepare_game.py` extracts the disc into `game/extracted/`.
2. A patched XenonRecomp translates `default.xex` into C++ files in `generated/ppc/`,
   guided by `config/Fracture_config.toml` and `config/Fracture_switch_tables.toml`
   (`tools/fix_switch_bounds.py` sizes functions whose jump tables run past the
   analyser's estimate).
3. `runtime/` provides what the console did: guest memory, threads and synchronisation,
   files, input, achievements and the kernel/XAM functions.
4. The GPU commands the game submits run through Xenia's command processor and shader
   translator; XMA audio is decoded by Xenia's decoder and played with XAudio2.

## Credits

- Icon art: zonehammer.

- [XenonRecomp](https://github.com/hedge-dev/XenonRecomp) (hedge-dev): the recompiler.
- [Xenia Canary](https://github.com/xenia-canary/xenia-canary): the resolve readback /
  downscale and the reference for host occlusion queries.
- [FNC Reborn](https://github.com/whompay/FNCReborn): fixes carried over from Fight Night
  (vector multiply-add rounding, EDRAM ranges).
- [Xenia](https://github.com/xenia-project/xenia): GPU and audio emulation, and the
  reference for the console's behaviour.
- [SDL2](https://www.libsdl.org/), [Dear ImGui](https://github.com/ocornut/imgui),
  [FFmpeg](https://ffmpeg.org/), [NVIDIA Image Scaling](https://github.com/NVIDIAGameWorks/NVIDIAImageScaling).

## Legal

Fracture Recompiled's own code is released under the [MIT licence](LICENSE); the third-party
projects keep their own licences. This project contains no game code or assets and is
intended for people who own a legitimate copy of Fracture. It is not affiliated
with or endorsed by Day 1 Studios or LucasArts. Fracture is a trademark of its
respective owner.

# Fracture Recompiled: handover sheet

For the next agent picking this up. Started 4 Dec 2026 from a copy of the Dark Sector repo
(zonehammer/darksector-recomp), following the user's recomp playbook.

## 1. What this is

A native Windows port of **Fracture** (Xbox 360, Day 1 Studios / LucasArts, USA/Europe
disc, title ID `4C4107D4`), built like the user's other recomps (WET, Conan, Fight Night
Champion, Dark Sector):

- XenonRecomp translates the game's PowerPC code to C++ (`generated/ppc`).
- Our runtime supplies the kernel/XAM layer (`runtime/src/kernel`).
- Xenia's GPU and audio code (`thirdparty/xenia`, patched by `patches/`) renders and plays sound.

Naming: FR / Fracture everywhere (`FR_*` switches, `fracture.log`, `fracture.ini`,
`GAME_FR`, `fr::` namespace). The engine calls itself "Despair" (thread names).

## 2. User's PC

- Disc image: `G:\Fracture Recomp\Fracture (USA, Europe) (En,Ja,Fr,De,Es,It,Ko).iso`
- Extracted disc: `G:\Fracture Recomp\extracted` (132 files, 3.9 GB, verified against the
  disc's file table).
- Repo: `G:\Fracture Recomp\fracture-recomp`.

Build and run (first time):

```
cd /d "G:\Fracture Recomp"
git clone https://github.com/zonehammer/fracture-recomp.git
cd /d "G:\Fracture Recomp\fracture-recomp"
python tools\build.py --iso "G:\Fracture Recomp\extracted"
cd /d "G:\Fracture Recomp\fracture-recomp\build\runtime"
FractureRecomp.exe --console
```

Later: `cd /d` into the repo, `git pull`, `python tools\build.py`, then run as above.

## 3. Recompiler config (config/)

- Code is spread over ~35 executable sections (one per engine module), ~16 MB.
- Register helpers (unique pattern matches): savegprlr 0x82248D00, restgprlr 0x82248D50,
  savefpr 0x8224DEC0, restfpr 0x8224DF0C, savevmx 0x824D7250 / 0x824D72E4 (64),
  restvmx 0x824D74E8 / 0x824D757C (64).
- setjmp 0x824D8090, longjmp 0x824D8360 (MSVC CRT, same shape as Dark Sector's).
- Switch tables: 690 from XenonAnalyse, 11 from `tools/find_jump_tables.py`, 80 from
  `tools/find_inline_tables.py` (no bounds check, table right after the bctr; XenonAnalyse
  and find_jump_tables skip these, and the first one taken crashed at startup).
  find_jump_tables agrees with XenonAnalyse on the labels of all 688 tables both find.
- 189 functions widened by `tools/fix_switch_bounds.py`.
- Result: no unknown instructions, no traps. 27 `// ERROR` lines remain, all in tiny
  dead stubs (`b` back into the previous function's epilogue, inside that function's
  .pdata range, referenced by nothing in the image). The parent compiles that code itself.

## 4. State

Test 1 (user's PC, 4 Dec): builds, logos and intro videos play, sound works, menus work,
a new game starts. Problems seen:

- **Pause menu over the first level that wouldn't close: fixed** (fr_pause.cpp).
  The game's action map ("Default", 32 bindings) hands every bound action to its
  handler every frame; handlers look at the action's value, but
  PauseMenuComponent::ShowPauseMenu (sub_82E33E78) doesn't, so the menu opened as
  play started and reopened every frame (Resume did nothing). The bindings'
  trigger flags (m_isNewOnOnly / m_isNewOffOnly / m_isOnOnly / m_isOffOnly at
  +132..135) all load as false on our runtime - root cause not found yet. The
  hook lets ShowPauseMenu through only when its action data (weak_ptr in r4;
  px+12 = data+8; value +12, previous +16) goes from up to down. Verified
  headless: no pause by itself; Start opens; Resume closes; repeatable.
  FR_ALLOW_AUTO_PAUSE=1 turns the hook off. Watch for other actions misbehaving
  for the same reason (Start/Stop pairs like StartSprint/StopSprint run every frame).
- XamUserWriteProfileSettings took the 4th argument as the overlapped (it is the
  settings array; the 5th is the overlapped), so it overwrote the game's
  TITLE_SPECIFIC1 settings and never completed the request. Fixed; written settings
  are kept in game\hdd\profile_settings.bin and returned by later reads (type from
  the setting id when the title leaves it 0, as Fracture does for its 1000-byte blob).
- **Recompiler fallthrough: fixed** (patches/xenonrecomp-fr.patch). XenonRecomp splits
  some functions at a branch or call; on hardware the code runs on into the next
  function, ours returned instead (117 functions, the recompiler log prints "Function at X
  falls through into Y"). Now a tail call into the next function. This fixed the missing
  weapon reticle, the green boxes on the intro videos and the crash at the end of the
  tutorial (a PacTurret cast returned the wrong base and the turret was deleted while in
  use). Check this first on any new recomp before chasing odd bugs. The heap, turret and
  reticle diagnostics written while hunting it have been removed.
- **Black screen after death: fixed** (fr_pause.cpp). The game never started the fade-in
  after respawning; a fade-out left finished for 2 s fades back in
  (FR_FADE_LIFT_SECONDS, 0 = off).

Headless now reaches the menus and the intro of a new game: the XMA stand-in never wrote
to an output ring exactly one frame long (FMOD's streams), so FMOD spun on its kicks
(134 million in 2 minutes) and the title ignored START. Fixed (>= instead of >).

Script to a new game headless:
`FR_AUTOPRESS="START,WAIT:2,START,WAIT:2,START,WAIT:2,START,WAIT:2,START,WAIT:6,A,WAIT:2,UP,A,WAIT:10,A,WAIT:3,A,WAIT:3,A,WAIT:20,EXIT" FR_AUTOPRESS_DELAY=8`

Diagnostics: `FR_TRACE_XAM=1` (system calls with args/results), `FR_NO_STARTUP_NOTIFY=1`,
`FR_NO_UI_NOTIFY=1`, `FR_PADS_ALL=1`, `FR_SIGNIN_LIVE=1`, `FR_NOTIFY_AT="sec:id:param,..."`,
`FR_TRACE_SETTINGS=1`, `FR_ALLOW_AUTO_PAUSE=1`. Headless pause check: the log's
"Pause menu: N calls ... ignored" lines stop while the game is paused.

## 5. Rules from the user

As for Dark Sector (see the playbook): consult before deep bug hunts (findings + options +
recommendation + time cap); headless first; one test at a time with numbered checks and
switches instead of rebuilds; read logs and frames from the PC yourself and copy them aside
(`fracture_testN.log`) before the next run; full Command Prompt commands every rebuild;
Windows CI green before asking for a build; never commit game data or generated code;
full release notes with every release.

## 6. Working headless (cloud container)

- Game data: `/root/fr-work/extracted` (`game/extracted` symlinks to it). Stage from
  `G:\Fracture Recomp\extracted`; the two packs over the 400 MB bridge limit have to be
  split for staging and joined again in the container.
- Generated code: `/root/fr-work/gen/ppc` (`generated/ppc` symlinks to it); recompile into
  a side folder and copy only changed files so ninja stays incremental.
- `cmake -S . -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_C_COMPILER=clang
  -DCMAKE_CXX_COMPILER=clang++ -DFR_RENDERER=OFF`, then `ninja -C build/linux`.
- Run: `FractureRecomp --game <extracted> --hdd <hdd> --log fr.log`; scripted input with
  `FR_AUTOPRESS="WAIT:20,START,..."` and `FR_AUTOPRESS_DELAY`.
- Stacks: attach gdb (`handle SIGSEGV nostop noprint pass`), `thread apply all bt`; guest
  functions show as `__imp__sub_XXXXXXXX`.

## 7. Credits to keep in the README

XenonRecomp, Xenia / Xenia Canary, FNC Reborn (fixes inherited through Fight Night).
Fracture is © LucasArts; developed by Day 1 Studios.

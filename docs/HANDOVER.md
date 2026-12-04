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
- `G:\Fracture Recomp\_staging`: the two packs over the 400 MB bridge limit, split for
  staging to the cloud container. Safe to delete.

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

Headless (Linux, `FR_RENDERER=OFF`): boots, starts the engine's worker, loader, FMOD and
XMA threads, sets up the GPU and presents at a steady 30 FPS. It then stays on its first
screen: it polls the pad, but scripted presses change nothing, and no movie (.bik) is
ever opened, not even the menu background (`streamed\Menus\mm_background.bik`).
The main thread is in the game's frame loop (82D0C9C8 > 82C64C38 > ...); the workers are idle.

Done so far beyond the template:
- NtSignalAndWaitForSingleObjectEx (as Xenia).
- NtQueryInformationFile class 26 (XCTD compression) -> STATUS_INVALID_PARAMETER (as Xenia).
- The startup notifications Xenia sends the first listener (UI, sign-in, input devices).

Next: the first Windows build shows what that screen is (snapshots in `build\runtime\frames`).

## 5. Rules from the user

As for Dark Sector (see the playbook): consult before deep bug hunts (findings + options +
recommendation + time cap); headless first; one test at a time with numbered checks and
switches instead of rebuilds; read logs and frames from the PC yourself and copy them aside
(`fracture_testN.log`) before the next run; full Command Prompt commands every rebuild;
Windows CI green before asking for a build; never commit game data or generated code;
full release notes with every release.

## 6. Working headless (cloud container)

- Game data: `/root/fr-work/extracted` (`game/extracted` symlinks to it). Stage from
  `G:\Fracture Recomp\extracted` plus the split packs in `_staging`, then join them.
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

# Compiling

Run these commands from the repository root (the folder that contains `setup.ps1` and `dist\`), not from `dist\`. Use an **x86 Visual Studio 2022 Developer Command Prompt** (`VsDevCmd.bat -arch=x86`), the environment the build was verified with. It is a `cmd.exe` prompt, so `set UseEnv=true` applies to the same process as the CMake commands; on this machine that variable is what fixes the Windows SDK lookup (see [Build failures worth knowing](#build-failures-worth-knowing)).

## One-shot scripts

| Script | Configuration | Output |
|---|---|---|
| `dist\_COMPILE_RELEASE.bat` | `Release` | `build-dist\Release\BO1Zombies.exe` + `BO1Zombies.pdb` |
| `dist\_COMPILE_DEBUG.bat` | `Debug` | `build-dist\Debug\BO1Zombies.exe` + `BO1Zombies.pdb` |

Both scripts then stage the runnable copy into **`dist\game`**: the exe, its PDB, the DLLs / runtimes / `localization.txt` that `setup.ps1` puts next to it, and `mods\` plus `main\playlists_sp.info` (what CMake's `copy_mods` / `copy_base_data` targets put next to the exe in `build-dist\%CFG%`). Without `mods\` the launcher's `fs_mods "kbcoop task8shots"` finds nothing and the zombies round logic is missing. Whichever script you ran last is what `dist\game` holds.

Start either script from an **x86 Visual Studio 2022 Developer Command Prompt** (`VsDevCmd.bat -arch=x86`), not from a plain `cmd.exe` and not by double-clicking: a session that never ran `VsDevCmd` has no compiler toolchain set up. The scripts do set `UseEnv=true` themselves (line 15) and change to the repository root, so the prompt only has to be the developer one — no extra arguments are needed.

They change to the repository root with `%~dp0..`, drop their old build folder with `rmdir /s /q` (the Windows replacement for `rm -rf`), configure once with `cmake -S . -B build-dist` and then build one configuration, so either works from any current directory.

The staging steps, identical in both scripts:

1. `rmdir /s /q build-dist\%CFG%` — no stale object files.
2. `cmake -S . -B build-dist ...` then `cmake --build build-dist --config %CFG%`.
3. `rmdir /s /q dist\game` — and it stops with `Cannot remove ... close the game or a debugger` if the folder is still in use, instead of copying on top of a running game.
4. `if not exist ... md dist\game` — `md` and `mkdir` are the same cmd built-in, and both fail when the folder already exists, so the call is guarded.
5. `setup.ps1 -GameDir ... -OutDir "dist\game"`, which puts `binkw32.dll`, the Steam DLLs, `d3dx9_43.dll`, `xinput1_3.dll`, the VC++ runtime and `localization.txt` next to where the exe will be.
6. `xcopy /e /i /y /q` of `mods\` and `data\main\` into `dist\game`, the same folders `copy_mods` / `copy_base_data` put next to the build exe. `mods\` is what `fs_mods` loads, `main\playlists_sp.info` is the front-end playlist data.
7. `copy /y` of `BO1Zombies.exe` and `BO1Zombies.pdb` (and `BO1Zombies_profile.exe` when it exists) from `build-dist\%CFG%` into `dist\game`.

Every step checks `errorlevel`; a failed build prints `Build failed - see the messages above.` and leaves the previous `dist\game` alone.

## The commands by hand

```bat
set UseEnv=true
cmake -S . -B build-dist -G "Visual Studio 17 2022" -DDXSDK_DIR="C:/dev/software/Microsoft DirectX SDK (June 2010)"
cmake --build build-dist --config Release
powershell -NoProfile -ExecutionPolicy Bypass -File setup.ps1 -GameDir "C:\dev\projects\github\pluto_t5_full_game" -OutDir "dist\game"
xcopy /e /i /y /q "mods" "dist\game\mods"
xcopy /e /i /y /q "data\main" "dist\game\main"
copy /y "build-dist\Release\BO1Zombies.exe" "dist\game\BO1Zombies.exe"
copy /y "build-dist\Release\BO1Zombies.pdb" "dist\game\BO1Zombies.pdb"
```

For a Debug build, change the configuration and the source folder of the two `copy` lines:

```bat
set UseEnv=true
cmake -S . -B build-dist -G "Visual Studio 17 2022" -DDXSDK_DIR="C:/dev/software/Microsoft DirectX SDK (June 2010)"
cmake --build build-dist --config Debug
powershell -NoProfile -ExecutionPolicy Bypass -File setup.ps1 -GameDir "C:\dev\projects\github\pluto_t5_full_game" -OutDir "dist\game"
xcopy /e /i /y /q "mods" "dist\game\mods"
xcopy /e /i /y /q "data\main" "dist\game\main"
copy /y "build-dist\Debug\BO1Zombies.exe" "dist\game\BO1Zombies.exe"
copy /y "build-dist\Debug\BO1Zombies.pdb" "dist\game\BO1Zombies.pdb"
```

What each line does:

1. `set UseEnv=true` — tells the build to take paths from the current environment for this cmd session only.
2. `cmake -S . -B build-dist ...` — configures the `build-dist` build tree with Visual Studio 2022 and the June 2010 DirectX SDK. Debug, Release and Profile are all configured at once (`CMakeLists.txt:5`), so the configuration is chosen on the build line.
3. `cmake --build build-dist --config Release` (or `--config Debug`) — builds one configuration into `build-dist\Release` or `build-dist\Debug`, each with its own `BO1Zombies.exe` and `BO1Zombies.pdb`.
4. `setup.ps1 -GameDir ... -OutDir ...` — records the game asset folder in `gamedir.txt` and fills the output folder with the DLLs, runtimes and `localization.txt` the exe needs next to it. It never copies the install itself.
5. `copy /y "build-dist\..." "dist\game\..."` — the raw build folder is what CMake writes; `dist\game` is the folder a launcher runs, with the exe, the PDB (what makes a crash dump readable) and the DLLs together. Running `setup.ps1` again with `-OutDir "build-dist\Release"` instead keeps the DLLs beside the raw build if you prefer that layout.

If you use PowerShell instead of cmd, set the environment variable with `$env:UseEnv = "true"` before the CMake lines. The build alone does not give the launchers a runnable folder: point a launcher's **Game folder** at `dist\game` after running a script (see below).

## Using a build made by these scripts

- `dist\game` is the runnable folder: exe, PDB, `binkw32.dll`, the Steam DLLs, `d3dx9_43.dll`, `xinput1_3.dll`, the VC++ runtime, `localization.txt` and `mods\`. Point a launcher's **Game folder** at it (browse to `dist\game`, or paste `game` — a relative value is read from the HTA's folder) and the choice is saved in `Documents\BO1Zombies\launcher_*.json`.
- The launchers' built-in default is `..\build-dist\Release`, which is CMake's raw output folder: it holds the exe and the PDB but **not** the DLLs unless `setup.ps1` was run with `-OutDir "build-dist\Release"`. Use the Game folder box for anything the two scripts produced, or run setup.ps1 for that folder once.
- Keep the PDB next to the exe: a debugger or a `.dmp` then resolves the symbols with no further setup.
- A Debug build is unoptimised and asserts: far slower, with engine assert dialogs, so it is for testing only. The playable dist stays on whatever Release build you point it at.
- `dist\game` is build output and is git-ignored; delete or rebuild it any time with either script.

## Build failures worth knowing

`set UseEnv=true` missing gives `C1083: cannot open include file: 'stdio.h'` or `LNK1104: cannot open file 'ucrtd.lib'` during CMake's compiler check — the option must be set before configure as well as build. A wrong `-DDXSDK_DIR` gives `C3646 ... 'details'` / `XAUDIO2_DEVICE_DETAILS` in `src/sound/snd_driver_xaudio2.h`, because the Windows SDK `xaudio2.h` is picked up instead of the June 2010 one. Both are explained in the repository `COMPILING.md`.

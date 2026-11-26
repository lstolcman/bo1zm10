# Task 20 - full "build everything" verification (`bo1zmax_full_game`)

Status: **DONE (2026-11-26)**. Build id **`2026-11-26-16-43-48-0b329ed`**, source
`main` @ `0b329ed` (clean), output root
`C:\dev\projects\github\bo1zmax_full_game\build_verification\2026-11-26-16-43-48-0b329ed\`.

This is the release verification Task 21 packages. The folder is a plain file
tree, not a git repository; all source edits and commits stay in `bo1zm10`.
The assets were only ever read in place from
`C:\dev\projects\github\pluto_t5_full_game` through `fs_cdpath`.

## 1. Step 0 - loose-file fallback (commit `0b329ed`)

A release folder with only the exe, DLLs and our mods used to need copies of
`localization.txt` and (optionally) `codlogo.bmp`: `Win_InitLocalization` opened
`localization.txt` with a relative `FS_FileOpenReadText` and asserted when it
was missing. Commit `0b329ed` adds the fallback:

- `src/win32/win_common.cpp/.h` - `Sys_CmdlineInstallDir` (the command-line
  `fs_cdpath` parse moved out of `DB_CmdlineInstallDir`), `Sys_InstallDir`
  (`fs_cdpath` once registered, else the command line), `Sys_ResolveLooseFile`
  (working directory first, then `<install>\<name>`) and
  `Sys_LooseFile_LogStartup` (the `bo1_loosefile:` log line, printed after
  `FS_InitFilesystem` because the file is opened earlier).
- `win_localize.cpp` uses the resolved path, `win_syscon.cpp` resolves the
  optional `codlogo.bmp` icon, `db_registry.cpp` delegates to the shared parse,
  `common.cpp` prints the pending note.
- `cod.bmp` is not read by this codebase. `mods/README.md` already existed from
  the distribution-plan commit and is the per-mod detail; it was not duplicated.
- A working-directory copy still wins; a missing optional file is silent; a
  missing `localization.txt` still asserts as before.

## 2. Fresh build

| item | value |
|---|---|
| output | `<root>\build\` (fresh out-of-tree; `bo1zm10\build` untouched) |
| configure | `cmake -S C:\dev\projects\github\bo1zm10 -B <root>\build -G "Visual Studio 17 2022" -DBO1_GIT_EXECUTABLE=C:/dev/software/git/cmd/git.exe "-DDXSDK_DIR=C:/dev/software/Microsoft DirectX SDK (June 2010)"` -> **exit 0**, `logs\configure.log` |
| build | `cmake --build <root>\build --config Release` -> **exit 0**, `logs\build.log` |
| toolchain | VS 2022 BuildTools 17.14, MSVC 19.44.35230.0 (toolset 14.44.35207), CMake 4.5.1, DirectX SDK June 2010, Win32/x86, Windows 10.0.19044 |
| exe | `BO1Zombies.exe` **11,317,760 B**, SHA-256 `e2f1d8545044750c7e1c4143b4d1e895b23cc8857e0124569db6ba1482dd56e7` |
| PDB | `BO1Zombies.pdb` **13,725,696 B**, SHA-256 `4a891e8a576e72a1da65c9a762a69759f531e31331a49e5c075a19decf27ea7e` |
| build info | Task 16c header: SHA `0b329ede8c3cd09fa306b2f63352e2be761b4800`, short `0b329ed`, dirty `0`, branch `main`, `2026-11-26T15:44:09Z`, Release/Win32, MSVC 19.44.35230.0 (CMake 4.5.1) |

No compiler or linker errors. The only linker warnings are the 100 known
`LNK4099` `libvpx.pdb` warnings. `-DDXSDK_DIR` was required because the
CMakeLists default (`C:/Program Files (x86)/Microsoft DirectX SDK (June 2010)`)
is not the installed path on this machine. Every smoke log confirms the runtime
identity: `bo1_version "BO1 0b329ed 2026-11-26T15:44:09Z Release Win32"` and the
`version` dvar `| port build BO1 0b329ed ...` suffix.

## 3. Runtime tree (what Task 21 ships)

`<root>\runtime\` - 80 files, 36,697,976 bytes:

- fresh `BO1Zombies.exe` + `BO1Zombies.pdb`;
- runtime DLLs only: `binkw32.dll`, `steam_api.dll`, `Steam.dll`,
  `steamclient.dll`, `tier0_s.dll`, `vstdlib_s.dll`, `d3dx9_43.dll`,
  `xinput1_3.dll`, `msvcp140.dll`, `vcruntime140.dll`;
- `main\playlists_sp.info` from `data\main`;
- `mods\` copied from the repo: default `kbcoop`, `task8shots`, `task10lobby`,
  `_stack`; optional `hitmarker`, `zinfo`, `horde`, `spawnrate`, `unlimitedpap`,
  `noperks`, `nightmare`, `sandbox`; plus `mods\README.md`;
- **no** `mapkit`, no test mods (`task4shots`..`task7shots`, `task11ded`,
  `task12audit`, `task13scale`, `task17shots`), nothing from
  `bo1zm10\build\Release\mods`;
- **no game data**: no `localization.txt`, `codlogo.bmp`, `cod.bmp`,
  `main\*.iwd` or `zone\*.ff`. The only `.iwd` is our
  `mods\task10lobby\task10lobby.iwd`.

Exact paths, sizes and SHA-256 are in `manifest.md`. `build-info.txt` has the
same facts as `key=value` lines.

## 4. Eleven-zone smoke (fresh runtime exe, dedicated/headless)

One zone at a time, no parallel runs, assets read from `fs_cdpath`, per-run
`fs_homepath` outside the deliverable tree
(`%TEMP%\opencode\task20-smoke\<zone>`):

```
BO1Zombies.exe +set fs_b "<root>\runtime" +set fs_h "%TEMP%\...\<zone>"
  +set fs_cdpath "C:\dev\projects\github\pluto_t5_full_game"
  +set fs_mods "kbcoop task8shots task10lobby" +set bo1_headless 1 +set dedicated 1
  +set bo1_zombies 1 +set logfile 2 +set net_ip 127.0.0.1 +set net_port 3074
  +set bo1_autoquit 45000 +devmap <zone>
```

| zone | result | `Server:` | hooks | install `localization.txt` | errors | log |
|---|---|---:|---:|---:|---:|---|
| `zombie_cod5_prototype` | PASS | yes | 2 | yes | 0 | `smoke\zombie_cod5_prototype.log` (734,038 B) |
| `zombie_cod5_asylum` | PASS | yes | 2 | yes | 0 | `smoke\zombie_cod5_asylum.log` (736,744 B) |
| `zombie_cod5_factory` | PASS | yes | 2 | yes | 0 | `smoke\zombie_cod5_factory.log` (738,328 B) |
| `zombie_cod5_sumpf` | PASS | yes | 2 | yes | 0 | `smoke\zombie_cod5_sumpf.log` (738,859 B) |
| `zombie_theater` | PASS | yes | 2 | yes | 0 | `smoke\zombie_theater.log` (740,484 B) |
| `zombie_pentagon` | PASS | yes | 2 | yes | 0 | `smoke\zombie_pentagon.log` (738,723 B) |
| `zombie_cosmodrome` | PASS | yes | 2 | yes | 0 | `smoke\zombie_cosmodrome.log` (736,740 B) |
| `zombie_coast` | PASS | yes | 2 | yes | 0 | `smoke\zombie_coast.log` (798,709 B) |
| `zombie_temple` | PASS | yes | 2 | yes | 0 | `smoke\zombie_temple.log` (738,807 B) |
| `zombie_moon` | PASS | yes | 2 | yes | 0 | `smoke\zombie_moon.log` (738,042 B) |
| `zombietron` | PASS\* | yes | n/a | yes | 0 | `smoke\zombietron.log` (702,309 B) |

All 11 exited 0 after 47-48 s with the clean
`bo1_autoquit: ... Quitting.` line; no timeout. Each log has
`bo1_loosefile: 'localization.txt' is not in the working directory; using the
game install copy 'C:\dev\projects\github\pluto_t5_full_game\localization.txt'`
- the step-0 fallback, proven with no `localization.txt` in the runtime.
Ten zones print `fs_mods: hooks of mods/kbcoop` and
`fs_mods: hooks of mods/task8shots` (`task10lobby` has no hooks file).

\* `zombietron` is Dead Ops Arcade: it boots, prints `Server: zombietron`,
reads the install `localization.txt`, exits 0 and has no
`Com_ERROR:`/`BO1_HEADLESS ASSERT`, but it never runs `_zombiemode_ffotd`, so
no `fs_mods: hooks of mods/...` line can appear on that map - the same map
behaviour recorded in Task 9. It is not a failure of this build; the missing
line is inherent to Dead Ops.

## 5. Headed run and JPG

One automated headed 800x600 run of the **fresh runtime exe** (no test input,
no `bo1_testclient_*`/`bo1_clientCommands` on the host):

- command: same `fs_b`/`fs_h`/`fs_cdpath`, default `fs_mods`,
  `bo1_zombies 1 +set bo1_expectedplayers 1 +set r_fullscreen 0
  +set r_customMode 800x600 +devmap zombie_cod5_prototype`, autoquit 120 s;
- real 800x600 client-area capture with `PrintWindow(PW_RENDERFULLCONTENT)`,
  `smoke\headed.log` clean (`Server: zombie_cod5_prototype`, the install
  `localization.txt` line, both hook lines, no `Com_ERROR:`/assert), exit 0;
- committed **`docs/shots/task20-build-smoke.jpg` - 800x600, 97,369 B**, SHA-256
  `c0668c4f292fce0d1b8960557465cb26799bf0068d189468eafb2215f588c58c`; copy
  `smoke\task20-build-smoke.jpg`. It is a real in-game Nacht frame (`Round`
  chalk, 500-point HUD), not a fake.

## 6. `pluto_t5_full_game` before/after

Snapshot of all 427 files (full path, size, `LastWriteTimeUtc`):
`logs\pluto-files-before.txt` and `-after.txt`, summaries in
`logs\pluto-before.txt`/`-after.txt`. Both are 427 files /
12,138,748,288 bytes with listing SHA-256
`b228b44f0f10eec260bcabd3e51d7c55127498de8b016959a3fec92ec99fdc1c`;
`Compare-Object` reports **0 differences**. No file from
`pluto_t5_full_game` was copied, written or modified, and none of its data is
inside the verification tree.

## 7. Repo state

- Source change: `0b329ed` (step-0 fallback + `COMPILING.md` note).
- This doc and `docs/shots/task20-build-smoke.jpg` are the Task 20 evidence
  commit; `PLAN.md`, `handoff.md` and `PROGRESS.md` record the result.
- `git status` shows only those files plus the untracked user `todos/` and the
  four 0-byte `task8*` artifacts (never staged). No build output is in the
  repo; the whole verification tree is outside it.
- `bo1zm10\build` was not deleted, cleaned or reused.

## 8. Limitations

- Boot/return-to-menu only (dedicated, no clients); not the Task 9 10-player
  soak, and no per-zone JPGs.
- `zombietron` does not load the zombie hook chain (see the footnote).
- The engine writes its early `BO1 build:` lines into `<exe>\main\`; the two
  files created by the verification runs were moved out of `runtime\`, so the
  tree is the fresh shippable one. A player's first run recreates them.
- Loose-file lookup uses `GetFileAttributesA` (ANSI, `MAX_PATH`).
- Task 16's headless asset-wait flake and Task 18 are untouched; Task 21
  (packaging) is next and reuses this exact build id.

# Task 21 - final packaging + README (`bo1zmax_full_game\distribution`)

Status: **DONE (2026-11-26)**. Build id **`2026-11-26-16-43-48-0b329ed`**
(source `main` @ `0b329ed`), the same id as Task 20. Output:

```
C:\dev\projects\github\bo1zmax_full_game\distribution\2026-11-26-16-43-48-0b329ed\
```

Plain files, not a git repository. The package ships Task 20's `runtime\` plus
the launcher layer; the game data in `pluto_t5_full_game` was read in place and
is unchanged.

## 1. Package contents

| item | value |
|---|---|
| files | **91** (90 payload + `build-info.txt`) |
| bytes | **37,149,507** |
| payload bytes | **37,147,705** (90 files) |
| payload SHA-256 | `3c31ea70834134f99c2154063c7e3e90cb9b0fbd26b9f2dd1684aabcf86ac5b5` |
| runtime source | `build_verification\2026-11-26-16-43-48-0b329ed\runtime\` |

The payload hash is over the sorted `relative/path<TAB>bytes<TAB>sha256` lines
of every file except `build-info.txt`; the hash definition is also in
`build-info.txt`. `package_files`/`package_bytes` there include
`build-info.txt`.

Contents:

- `README.md` - the gamer instructions (what to download, layout, first launch,
  host/join/LAN/IP/UDP 3074/firewall, 10 players, names, mods, controls,
  Options -> Audio, troubleshooting, what not to edit, update/uninstall,
  licensing, tested build).
- `build-info.txt` - Task 20's `build-info.txt` copied verbatim, plus
  `packaged_at`, package id/count/size/hash, the payload hash note and the
  relative source/runtime/distribution paths.
- `bo1zmax.cfg` - launcher config only (`GameDir=..\pluto_t5_full_game`,
  `FsMods=kbcoop task8shots task10lobby`), relative paths.
- `Play.bat`, `Host 10 Players.bat`, `Join Game.bat`, `Dedicated Server.bat` -
  `%~dp0`-based wrappers; PowerShell `-NoProfile -ExecutionPolicy Bypass`; work
  from any current directory.
- `tools\launch.ps1` - path resolution, modes and the `+set` line.
- `BO1Zombies.exe` + `BO1Zombies.pdb`.
- The 10 runtime DLLs (`binkw32`, `steam_api`, `Steam`, `steamclient`,
  `tier0_s`, `vstdlib_s`, `d3dx9_43`, `xinput1_3`, `msvcp140`,
  `vcruntime140`).
- `main\playlists_sp.info` (only file in `main\`).
- `mods\` - default `kbcoop`, `task8shots`, `task10lobby`, `_stack`; optional
  `hitmarker`, `zinfo`, `horde`, `spawnrate`, `unlimitedpap`, `noperks`,
  `nightmare`, `sandbox`; `mods\README.md`.
- `screenshots\` - three evidence JPGs: `task21-package.jpg` (committed
  composite), `task21-package-layout.jpg` (real Explorer capture) and
  `task21-game-10p.jpg` (real 800x600 back-buffer frame).

**Our files only.** The package contains no `main\*.iwd`, no `zone\*.ff`, no
`main\video`, no `localization.txt`, no `codlogo.bmp`/`cod.bmp`, no MapKit and
no test mods. The only `.iwd` is our `mods\task10lobby\task10lobby.iwd`. Asset
extensions checked: 0 forbidden files. `Test-Path .git` is false; the
distribution is plain files.

**Runtime hashes match Task 20.** All **80/80** runtime files (exe, PDB, DLLs,
mods, `main\playlists_sp.info`) are byte-identical by SHA-256 to
`build_verification\2026-11-26-16-43-48-0b329ed\runtime\`; 0 differences. The
only files added for Task 21 are the 11 launcher/evidence files listed above
(README, build-info, cfg, 4 bats, launcher, 3 JPGs).

## 2. Launcher

`tools\launch.ps1` derives its folder from `$PSScriptRoot`; no absolute path or
drive letter is stored in it, the cfg, the bats or the README. It needs no
administrator rights and never copies or extracts game files.

Game-data lookup order:

1. `-GameDir <path>`
2. `GameDir=` in `bo1zmax.cfg` (relative to the package)
3. `gamedir.txt` (one line; `setup.ps1` compatibility)
4. `<package>\..\pluto_t5_full_game` (documented default)
5. `<package>\pluto_t5_full_game` (package inside the data folder)

A candidate is accepted only with `zone\Common\` (directory) and
`main\iw_00.iwd` (file). On failure the launcher prints a plain message naming
`pluto_t5_full_game`, the supported layouts and the `GameDir=`/`-GameDir`
options; a future Steam lookup (registry/`libraryfolders.vdf`, as
`setup.ps1:23-40`) is documented as the next candidate, not implemented.

It changes to the package folder and passes `fs_b`/`fs_h` = package (the port
registers the base/home dvars under those names; the source variables are
`fs_basepath`/`fs_homepath`), `fs_cdpath` = assets, `fs_mods` from the cfg,
`bo1_zombies 1`, `logfile 2`, `net_ip 0.0.0.0` and 800x600 windowed by default.
Modes:

| mode | line |
|---|---|
| Host | `sv_maxclients 10 com_maxclients 10 bo1_expectedplayers <Players> net_port 3074` + `+devmap zombie_cod5_prototype`; `-Players 1` for `Play.bat`, 10 for `Host 10 Players.bat` |
| Join | `+connect <host>[:3074]`; prompts if `-Server` is missing (the bat prompts too) |
| Dedicated | `bo1_headless 1 dedicated 1` + the same 10-player dvars + `+devmap` |

Test-only switches (also used by this task's harness): `-Headless` (Join
becomes a pure headless client; Host becomes dedicated), `-HomePath` (per-client
fs_h), `-LocalPort` (unique local UDP port for multiple clients on one PC),
`-Name`, `-ClientCommands` (written to a small exec cfg because a `+` inside a
command-line dvar value would be split by `Com_ParseCommandLine`; allowed only
with `-Headless`), `-NoInactivity` (`g_inactivity 0` for passive test clients),
`-AutoQuitMs`, `-Width`/`-Height`/`-MaxFps`. No `bo1_testclient_*` and no
`bo1_clientCommands` on a headed host were used.

## 3. README

`README.md` covers every required subject: the two downloads (data folder +
package), the sibling layout and folder-name rules (any package name; data
folder rename via `GameDir=`), the "inside the data folder" alternative, first
launch, host/join, LAN/IP + UDP 3074 + firewall/port-forward, 10 players and the
name dvar, default and optional mods with a link to `mods/README.md`, controls,
Options -> Audio sound device, troubleshooting (Task 14b waiting list, Task 16
fixed client-load crash and the retry advice for a stuck client, missing data,
wrong working directory, 800x600), what not to edit, update by pasting new
exe/DLL/mod files, uninstall = delete the package folder, the licensing note
(game data stays Activision's; none shipped) and the tested build id/date.

The dedicated section states the real limitation: this build's headless mode
binds to 127.0.0.1, so `Dedicated Server.bat` is for local testing; LAN play
uses `Host 10 Players.bat`.

## 4. Different path and drive letter (X: test)

Only `C:` exists, so the test used:

```powershell
subst X: C:\Users\Ryzen3600\AppData\Local\Temp\opencode\task21-smoke
Copy-Item <distribution>\<id> X:\bo1zmax -Recurse
New-Item -ItemType Junction -Path X:\pluto_t5_full_game -Target C:\dev\projects\github\pluto_t5_full_game
```

The junction is a link (never a 20 GB copy); it is under `%TEMP%`. All runs came
from the **copy** at `X:\bo1zmax`; the pristine distribution on `C:` was never
run. Each client/host got its own `fs_h` under
`%TEMP%\opencode\task21-slots\<tag>\{host,c1..c10}`. `subst X: /d` removed the
mapping at the end; the real assets and the distribution remain.

## 5. Runs

### 5.1 Host mode - `Play.bat` and `Host 10 Players.bat`

From `X:\bo1zmax`, each bat was started with `cmd /c`, the real CoD window was
found, and the run was closed with `WM_CLOSE` after `Server:
zombie_cod5_prototype` appeared (3 s). Both `tools\launch.ps1` printed
`exited with code 0`. The logs show the install-copy `localization.txt` line,
both default mod hook lines and no `Com_ERROR:`/assert. The Host 10 launcher
line contains `bo1_expectedplayers "10"`; Play uses `"1"`.

### 5.2 Dedicated mode

A 30 s smoke from `X:\bo1zmax`:

```
tools\launch.ps1 -Mode Dedicated -Players 10 -HomePath <slot> -AutoQuitMs 30000
```

Exit 0; log `<slot>\main\console_mp.log`: `Server: zombie_cod5_prototype`,
`bo1_loosefile: ... using the game install copy
'X:\pluto_t5_full_game\localization.txt'`, `fs_mods: hooks of mods/kbcoop`,
`mods/task8shots`, `bo1_autoquit: 30000 ms after init ... Quitting.`
After the last launcher edits (a comment and two validation guards: `+` in a
folder path, `-ClientCommands` only with `-Headless`), the shipped launcher was
smoked again for 20 s: exit 0, same server/loosefile/hook lines, clean autoquit.

### 5.3 10-player game from the package

Dedicated host from `tools\launch.ps1 -Mode Dedicated -Players 10 -NoInactivity`
plus **10 headless pure clients** from `tools\launch.ps1 -Mode Join -Headless
-Server 127.0.0.1:3074 -Name "Player N" -HomePath <slot> -LocalPort
<29160+100*N> -AutoQuitMs 170000`; Player 1 was launched last at 800x600/30 fps
with the headless-only `bo1_clientCommands` schedule, Players 2-10 at
640x480/10 fps. No test mod is in the package; the default `task8shots` supplied
the 10-player guards. `-NoInactivity` sets the server `g_inactivity 0`, so the
passive test clients are not kicked after two minutes.

Evidence (`%TEMP%\opencode\task21\tenp-t21-10p-e-host.log` and `-c1..c10.log`):

```
Client 0..9 connecting from 127.0.0.1:29260,29360,...,30060,29160
g_inactivity "0"
bo1_waitnames: 10 names (10 loading): 'Player 2|...|Player 9|Player 1|Player 10'
task8_spawn t=45850 n=10 structs=4 counts=0/3/4/3
start_of_round t=56100 rn=1 n=10 unfrozen=10
bo1_loosefile: 'localization.txt' is not in the working directory; using the game install copy 'X:\pluto_t5_full_game\localization.txt'
bo1_autoquit: 220005 ms after init; sv_running 1, mapname 'zombie_cod5_prototype', level.time 222200. Quitting.
```

- All 10 clients: `connection state 10` (CA_ACTIVE) and exit 0; host exit 0.
- `start_of_round ... n=10`, `bo1_waitnames: 10 names`.
- Counts across **all 11 logs** (host + 10 clients): `Com_ERROR:` **0**,
  `BO1_HEADLESS ASSERT` **0**, `Timing out client` **0**, `Exceeded limit`
  **0**, `0xC0000005` **0**; host log `BO1_SNAPFULL` **0**. The logs do contain
  the known non-fatal retail `Error: Could not load material ...` lines; they
  are not `Com_ERROR`/assert.
- Player 1's Tab shot:
  `bo1_clientCommands: 93025 ms after CA_ACTIVE; screenshotJpeg task21-10p`,
  `bo1_backbuffer: back buffer 800x600 saved to main\screenshots\task21-10p.jpg`.
  The JPG is **800x600, 173,965 B**, SHA-256
  `a4cadc5c00a74208f6bfc99c9085aa3e864f16482e4f663e8c674d9ce025e8f2`.
  It shows 10 rows: `Player 1`..`Player 10` with Points 2700/2850, Kills 0,
  Headshots 0 and Ping 10-42 ms. The slot order is not numeric (`Player 1`
  between `Player 9` and `Player 10`, as in the Task 10/17 evidence).
- The engine's `Current search path` in the host log lists
  `X:\bo1zmax\mods\...`, `X:\bo1zmax\main`, the per-run home `...\host\main`,
  and the game data `X:\pluto_t5_full_game\main\iw_*.iwd` (fs_cdpath), proving
  reads from the assets junction and writes under the package/test slots.

**Retry record (all recorded, none counted as a pass):**

1. `t21-10p-b` - 9/10. Player 10's log shows `connection state 0` and the
   server has no connection row for it; the nine clients connected from
   `127.0.0.1:3075..3083`. All test clients had the default `net_port 3074`;
   `tools\launch.ps1` gained the test-only `-LocalPort`, and each client then
   used `29160+100*N`.
2. `t21-10p-c` - 10/10 and a 10-row screenshot, but the passive clients were
   kicked after ~120 s: several client logs contain
   `Com_ERROR: Server Disconnected - Kicked from server due to inactivity.`
   The screenshot was taken before the kick, but the run is not clean by the
   acceptance rule. Fixed with the test-only `-NoInactivity` (server
   `g_inactivity 0`).
3. `t21-10p-d` - the known Task 16 headless asset-wait flake hit Player 1:
   the host log has `Timing out client #0(Player 1), state was 4`, the round
   started with 9 and no screenshot was produced. The run was retried, not
   hidden.
4. `t21-10p-e` - clean: 10/10, all 11 logs with zero `Com_ERROR`/assert/
   timeout/`Exceeded limit`/`0xC0000005`, all exit 0, screenshot produced. This
   is the evidence above.

### 5.4 `screenshots\` evidence

| file | size | SHA-256 | what it is |
|---|---:|---|---|
| `docs/shots/task21-package.jpg` (committed) | 135,104 B | `80ec6e55a96e153f1914d796f2c0eb93284500e68bbd705affd8cbcdb151cc23` | 800x600 composite: top = two native crops of the real package folder in Explorer (main, mods, screenshots, tools, exe, PDB, cfg, README, all four bats, DLLs); bottom = the real 10-row Tab frame from the clean 10p-e run. Both labelled. |
| `docs/shots/task21-package-layout.jpg` (committed) | 116,512 B | `0199c9bca3e8b0053d46edc32ab504f7c333bc982ad54ec80016f1ce937af5bb` | 800x600 real Explorer window of the distribution folder (details view). |
| `screenshots/task21-game-10p.jpg` | 173,965 B | `a4cadc5c...e8f2` | raw 800x600 back-buffer Tab capture from the clean 10p-e run. |

The distribution copies are under `screenshots\`; the committed copies are
under `docs/shots\`. The composite is not a fake: both panels are the captured
Explorer window and the engine's own back buffer; the bottom panel was cropped,
not drawn or retouched.

## 6. `localization.txt` fallback (no file in the package)

The package has no `localization.txt` (verified by the forbidden-file check).
Every host/client of the 10-player run and the dedicated smoke logged:

```
bo1_loosefile: 'localization.txt' is not in the working directory; using the game install copy 'X:\pluto_t5_full_game\localization.txt'
```

That is the Task 20 step-0 fallback (`0b329ed`): the working directory is
checked first, then `<fs_cdpath>\localization.txt`.

## 7. `pluto_t5_full_game` before/after

Metadata snapshots (full path, size, `LastWriteTimeUtc`) of the **real** assets
folder, taken before and after all runs:

| snapshot | files | bytes | listing SHA-256 |
|---|---:|---:|---|
| `%TEMP%\opencode\task21\pluto-before.txt` | 427 | 12,138,748,288 | `108d539a5510c0f23f3365e08e4691e37e147e4bb41a2d8b5c5ecbf156ed9c21` |
| `%TEMP%\opencode\task21\pluto-after.txt` | 427 | 12,138,748,288 | `108d539a5510c0f23f3365e08e4691e37e147e4bb41a2d8b5c5ecbf156ed9c21` |

`Compare-Object` over the two listings: **0 differences**; no file under the
assets folder has a LastWriteTime in the test window. The X: junction was only
read. (The listing format/hash is this task's; Task 20's own formatted listing
recorded the same 427 files / 12,138,748,288 B.)

## 8. Forbidden-file / absolute-path / package checks

Saved at `%TEMP%\opencode\task21\package-check.txt`:

- 91 files / 37,149,507 B; 80/80 runtime files match Task 20 by SHA-256.
- forbidden files: **0** (no `localization.txt`, `codlogo.bmp`, `cod.bmp`,
  `.ff`, `.bmp`, `zone\`, `main\video`, `main\*.iwd`; the only `.iwd` is
  `mods\task10lobby\task10lobby.iwd`); no `mapkit`; no `task4shots`..`task7shots`,
  `task11ded`, `task12audit`, `task13scale`, `task17shots`.
- mod dirs: `hitmarker`, `horde`, `kbcoop`, `nightmare`, `noperks`, `sandbox`,
  `spawnrate`, `task10lobby`, `task8shots`, `unlimitedpap`, `zinfo`, `_stack`.
- absolute paths: **0** in every `.ps1`, `.bat`, `.cfg`, `.md` and `.txt` in
  the package (grep for `[A-Za-z]:[\\/]`). The test harness under `%TEMP%` may
  use absolute paths; the package files do not.
- `main_iwd=0`; `Test-Path .git` false.
- The bats use `%~dp0`, quote the paths and call PowerShell with
  `-NoProfile -ExecutionPolicy Bypass`; `tools\launch.ps1` uses
  `$PSScriptRoot`, `Join-Path` and relative cfg values.

## 9. Repo state

Committed in `bo1zm10`: this doc, the two 800x600 JPGs, `PLAN.md`,
`handoff.md`, `PROGRESS.md`. `git status` shows only those (plus the untracked
user `todos/` and the four 0-byte `task8*` artifacts, which are never staged).
No build output and no package file is in `bo1zm10`; the distribution lives in
`bo1zmax_full_game` as plain files.

## 10. Limitations

- The 10-player test is one map (`zombie_cod5_prototype`, Nacht der Untoten);
  the clean run (`t21-10p-e`) is the evidence after three recorded retries
  (local port, inactivity kicks, one known Task 16 asset-wait flake). Other maps
  with 10 players were not re-tested for this package; Task 20 boot-tested all
  eleven zones and Task 9 tested 10 players per map on an earlier build.
- The optional mods ship but were not run in combination in this package; their
  details come from the tasks that built them.
- LAN/Internet play, firewall prompts and the `Join Game.bat` prompt were not
  exercised on two machines; the launcher modes were run locally (Host, Join,
  Dedicated) from the X: copy. The dedicated server is loopback-only in this
  build (the engine's headless suffix forces `net_ip 127.0.0.1`); the README
  says so and directs LAN play to the windowed host.
- `screenshotJpeg` writes to the package's `main\screenshots`, not to
  `fs_homepath`; the screenshot is under the package copy, which is still under
  `%TEMP%`.
- The retries are recorded above; the clean 10/10 run (`t21-10p-e`) is the
  evidence. The known Task 16 asset-wait flake occurred once (`t21-10p-d`,
  Player 1) and was retried, not hidden.
- No installer/updater, no Steam lookup (documented as future), no Steam
  distribution.

## 11. Cross-references

Task 20 (`docs/task20-build-verification.md`) - the build and runtime this
package ships; Task 10 (`docs/task10-lobby.md`) - the 10-row lobby and relative
path rules; Task 15 (`docs/task15-audio.md`) - the sound-device menu; Task 14b
(`docs/task14b-waiting-list.md`) and Task 16 (`docs/task16-crash.md`) - the
README troubleshooting; `mods/README.md` - the mod table the package README
links. Task 18 is parked and not in this package.

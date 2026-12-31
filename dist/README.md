# BO1 Zombies — 640x480 windowed, ultra minimal launchers

The `.hta` launchers start the staged build in `dist\game` with the verified argument groups and the low-spec settings. Game assets are read from `dist\pluto_t5_full_game` (`fs_cdpath`), and the game keeps its config, logs and saves in `Documents\BO1Zombies` (`fs_homepath`), the same folder as the launcher settings. Clients join with `+connect`, so the `task10lobby` mod is not loaded.

They are HTA applications: double-click to run, nothing is installed or copied. Each launcher shows the exact command line it will run in a green preview box before a start; it updates live as the options, folders or additional arguments change (the host launchers show `<map>` in `+devmap` for LAN or `+map` for Internet until a map picture is clicked). The folder defaults sit next to each launcher, so a copied or moved `dist` keeps working. To rebuild the game first, see [COMPILING.md](COMPILING.md).

The `.bat` launchers that used to live here (`Host Menu.bat`, `Host.bat`, `Host Auto Map.bat`, `Host Dedicated.bat`, `Join.bat`, `dev\*.bat` and `dev\grid_runs\*.bat`) are gone: each one's arguments are covered by a panel or a default in the launchers below. `_COMPILE_RELEASE.bat`, `_COMPILE_DEBUG.bat` and `_CLEAN.bat` stay: the two compile scripts are the one-shot builds and stage the runnable copy into `dist\game`, and the cleanup script removes that output again (see [COMPILING.md](COMPILING.md)).

## Files

| File | What it does |
|---|---|
| `Server Host.hta` | Windowed launcher for hosting: one picture per map (titles from `maps\maps.json`), a dedicated-server checkbox (checked by default), the minimum-players box, max players, bind IP and port, the headed host's player name, window / quality / resolution radios, and the game / assets folder boxes with a Browse button. Left-click a picture to start the server on that map. |
| `Server Host DEDICATED INTERNET.hta` | Dedicated-only host for the public master: one picture per map, server name, bind IP, port, max players, the master choice, minimum players, late joiners, the folder boxes and an additional command line arguments box. No Dedicated tick and no window / quality / resolution panel: every start is a visible console server that announces to `bo1_master1` (UDP, default `master.bo1zm.one.pl` port 20900). Starts maps with `+map`, so `sv_cheats` is `0` and connected clients cannot use cheat commands. |
| `Server Host DEDICATED LAN.hta` | The same dedicated-only host for a LAN, without the master panel. Every start passes `bo1_master1 ""`, so the server never announces and never appears in a server list; clients join with `Server Join via IP.hta` and this PC's LAN address. Starts maps with `+devmap`, so `sv_cheats` is `1` and cheats are available for private/LAN testing. |
| `Server Join via IP.hta` | Windowed client launcher: player name, host IP and port, the same window / quality / resolution radios, the same game / assets folder boxes and an additional command line arguments box. `Join server` runs `+connect`. With nothing saved yet it starts fullscreen at medium quality; a saved file always wins. |
| `Join server DEBUG.hta` | Multi-client launcher for testing on one PC: pick 1 to 10 clients, each named `Player 1` … `Player N` and placed in a 4-per-row, 5 px-gap grid (ten clients are 4 + 4 + 2). 640x480 and ultra low are the defaults, 400x300, 800x600 and high are the alternatives. Windowed only. Its additional command line arguments box applies to every client. |
| `Run game.hta` | The `Server Join via IP.hta` panels without the join target: player name, window / quality / resolution, the game / assets folders and an additional command line arguments box. Starts the local game at its own front end (Zombies > Solo) with no `+connect` and no `+devmap`. |
| `run game.bat` | The same run from a shell or a double-click, with no panel and no server target. The file holds no machine-specific path: `%~dp0` covers the script folder and the `fs_cdpath` passed to the game is the relative `..\pluto_t5_full_game`, so a copied or moved `dist` still runs. |
| `updater.exe` | Small self-contained Win32 C++ updater (static CRT, 7-Zip C decoder built in). In a release archive it lives inside `<short>-release\updater.exe`; in this developer `dist\` folder it sits next to the HTAs. The HTAs check the master `/version` endpoint on open and, if the user accepts an update, copy the updater to a unique `Documents\BO1Zombies\updater-<stamp>.exe` (stale copies cleaned before each run), launch it asynchronously with `--relaunch-hta`, and close the launcher window. It downloads the release `.7z` over HTTPS, verifies size + SHA-256, replaces the versioned release folder and refreshes `*.hta` and `maps\` with rollback; unrelated folders/files (`frp`, assets, `run game.bat`) are preserved. After exit 0 or 1 it opens the updated `.hta` again; a failure (exit 2) leaves the updater log window open and does not relaunch. Exit codes: 0 = already up to date, 1 = updated, other = error. See [`updater/README.md`](../updater/README.md). |

### Release layout

A distributed release zip has one fixed top-level folder `bo1zm10\`: the five `*.hta` launchers and `maps\` at its root, plus one versioned child `<short>-release\` holding `updater.exe` and `game\` (`BO1Zombies.exe`, DLLs, `mods\`, `main\`, `version.txt`). Put `pluto_t5_full_game\` next to `bo1zm10\`. Launcher window titles are prefixed `bo1zm10` and show the detected release suffix, e.g. `bo1zm10 - Run game (a48f5b2-release)`, matching `BO1Zombies.exe`'s `FileVersion` and window title.

There is no `current.txt`: the HTAs scan direct subfolders of their own folder for `<7+ hex>-<release|debug|profile>[-dirty]` containing `game\BO1Zombies.exe` and `game\version.txt`. With more than one valid folder (for example a stale old release left behind because a game was still running), the newest `build date` wins. The lookup runs again on every Start/update click so a launcher left open during an update immediately finds the new release.

### Update check and self-update

Each `.hta` calls `https://master.bo1zm.one.pl/version` after opening and compares the local `game\version.txt` build hash (first 7 chars, `-dirty` stripped) with the manifest `commit` (or `tag` minus `-release`). Equal, unreachable, non-200 or malformed responses are silent and the launcher opens normally. When the build differs, a prompt shows the installed/latest versions with their build type suffix (for example `2d69cdf-release` and `a48f5b2-release`); **OK** starts the update and **Cancel** skips. The HTA copies the current release's `updater.exe` into `Documents\BO1Zombies`, saves its settings, starts the updater from that folder with `--install <bo1zm10 folder> --gui --relaunch-hta "<this hta path>"` (plus `--game <custom folder>` when the user chose a game folder outside the launcher folder), and closes its own window immediately so the update never leaves the old launcher UI or locks open. With `--gui` the updater hides its console and shows a small progress window: a read-only log box of what is happening and a progress bar for the current stage (checking, downloading, verifying, extracting, installing), with a Close button after it finishes. The updater installs the complete new `<newhash>-release\` child, refreshes the root `*.hta` and `maps\` files with rollback, then deletes the old release folder. After exit 1 (updated) or 0 (already up to date) it opens the same `.hta` path again with `mshta.exe`, so the updated launcher UI is shown; on a failure (exit 2) it keeps the error in its log window and does not relaunch. Running the updater from Documents and closing the HTA first means it can replace files in the launcher folder cleanly. Legacy flat `dist\` folders with `game\` directly inside are still updated in place. Master details are in [`masterserver/README.md`](../masterserver/README.md).

### Builds

`_COMPILE_RELEASE.bat` and `_COMPILE_DEBUG.bat` are the two one-shot builds, described in [COMPILING.md](COMPILING.md). Each one builds `build-dist\Release` or `build-dist\Debug`, builds `updater\updater.exe` into **`dist\updater.exe`**, and then copies the runnable set into **`dist\game`**: `BO1Zombies.exe`, `BO1Zombies.pdb`, the engine DLLs, the DirectX / VC++ runtimes, `localization.txt`, `mods\` and `main\playlists_sp.info`. Whichever script ran last is what `dist\game` holds. They accept optional `clean` and `-GameDir <path>` arguments (e.g. `_COMPILE_RELEASE.bat -GameDir "D:\Games\Call of Duty Black Ops"`) and work from a plain `cmd.exe` as well as the x86 Visual Studio 2022 Developer Command Prompt. `_CREATE_RELEASE.bat` packs `bo1zm10\` with the HTAs and `maps\` at its root and `<hash>-release\{updater.exe, game\}` (without PDBs) inside, into `<hash>-release.7z`.

The launchers' built-in game folder is `game` (`dist\game`), the staged copy with the exe and the engine DLLs. `build-dist\Release` is CMake's raw output: the exe and PDB, but not those DLLs, so the launchers point at `dist\game` instead.

### `fs_*` launch values

| Dvar | Default | Points at | Job |
|---|---|---|---|
| `fs_basepath` | current directory (`Sys_Cwd()`) | `dist\game` | **Where the program lives.** The folder with `BO1Zombies.exe`, the engine DLLs, the runtimes and `mods\`. It is the base for `main\`, `zone\` and for `fs_mods` (`mods\<name>`). |
| `fs_homepath` | `fs_basepath` default | `Documents\BO1Zombies`, or `Documents\BO1ZombiesServer` for the host launchers (`Server Host.hta`, `Server Host DEDICATED INTERNET.hta`, `Server Host DEDICATED LAN.hta`) | **Where the game writes.** `players\config*.cfg` (writes use `fs_homepath`), `main\console_mp.log` and the saves. Reads from `fs_homepath` are added last, so they win over the same file in `fs_basepath`. Each launcher creates it next to its `launcher_*.json`; the host gets its own folder so a host and a client on one PC never share configs or settings. |
| `fs_cdpath` | `Sys_DefaultCDPath()` | `dist\pluto_t5_full_game` | **The original installed assets, read-only.** Supplies `main\` (iwds), `zone\` (fastfiles), `main\video` and `localization.txt`. Added before `fs_basepath`/`fs_homepath`, so a file in the game folder shadows the install. Nothing is ever copied from it. |
| `fs_mods` | empty | `kbcoop,task8shots,zcap,mysterybox` on run/join launchers (join launchers always include `mysterybox` for the client box script override; `Run game.hta` drops it at 1x), `kbcoop,task8shots,zinfo,zcap,spawnrate,mysterybox` on the two dedicated host launchers (extended zombies on, spawn rate above 1, box toggles on/speed above 1: the defaults) | **The mod stack, comma-separated.** Adds `fs_basepath\mods\kbcoop`, then `fs_basepath\mods\task8shots`, `mods\zinfo` on the dedicated hosts, `mods\zcap` when extended zombies is on, `mods\spawnrate` on the dedicated host launchers when the spawn rate is above 1, and the single `mods\mysterybox` when Mystery Box speed is above 1, a box toggle needs it, or teddy bears per round is 0 or more (always on the two join launchers for the client box script override), then the automatic `mods\_stack`, so later mods win for plain files. With extended zombies off, `zcap` is omitted; with spawn rate 1, `spawnrate` is omitted; on dedicated hosts at Mystery Box 1x `mysterybox` is omitted only when both box toggles are off (A off forces B off) and teddy bears per round is -1; with A on (default) or teddy 0 or more the mod stays loaded with `mysteryboxspeed_mult 1` and `mysteryboxspeed_despawn 12` so lid open/close timing and despawn stay retail (the mod's post-close re-open wait is `1.5 / N`, so 1.5 s at 1x; the retail 3 s wait applies only when the mod is omitted). It must be on the command line (read before any `exec`) and only applies while the engine boots `main`. A quoted space list is an optional fallback; do not quote the whole `+set` clause. |

`fs_basepath` and `fs_homepath` are the canonical ET-Legacy-style dvar names registered by the engine (the C source variables keep the same names). The old names `fs_b` and `fs_h` are no longer read. Retail shipped with `fs_homepath == fs_basepath`; here they differ on purpose: the program folder stays replaceable by any rebuild, while `Documents\BO1Zombies` keeps settings, `players\config*.cfg`, logs and saves across `dist` copies. The host launchers use `Documents\BO1ZombiesServer` for `fs_homepath` and their launcher settings instead, so hosting and joining on one PC do not share a config. Delete those folders to reset the game and the launchers to defaults.

### Extended zombies (`zcap`, enabled by default)

All five windowed launchers (`Run game.hta`, `Server Join via IP.hta`, `Join server DEBUG.hta`, `Server Host DEDICATED LAN.hta` and `Server Host DEDICATED INTERNET.hta`) have an **Extended zombies (24 to 60 live, scaling to 10 players)** checkbox under a **Zombies** legend. It is checked by default.

- **On (default):** `zcap` is appended to `fs_mods` (`kbcoop,task8shots,zcap` for run/join; `kbcoop,task8shots,zinfo,zcap` for the dedicated hosts), and the command line gets `+set bo1_mod_maxactors 84` and `+set zcap 1`. The `zcap` mod keeps the live zombie cap at retail 24 up to 4 players and scales it as 6 per player up to 60 at 10 players (`max(24, players * 6)`, capped at 60); `bo1_mod_maxactors 84` is the actor pool that gives the extra slots headroom.
- **Off:** `zcap` is left out of `fs_mods` (the base stack stays `kbcoop,task8shots`, or `kbcoop,task8shots,zinfo` on the dedicated hosts), and neither `bo1_mod_maxactors` nor `zcap` is passed on the command line. The game then runs the retail 24 live-zombie cap without `zcap` scaling.
- **Match required:** the host and every player must use the same setting and actor cap. All five launchers default to on (including `Server Join via IP.hta` and `Join server DEBUG.hta`) so clients match the dedicated hosts by default; if you uncheck it, uncheck it everywhere (or use Additional command line arguments to force matching values).
- **Saved:** the checkbox is the boolean `extended` key in the launcher settings JSON (`launcher_client.json`, `launcher_client_debug.json`, `launcher_server.json`). An older saved file without the key keeps the default checked=true and is rewritten with `"extended": true`. Unchecking it and saving stores `"extended": false`.

### Zombie spawn rate (`spawnrate`, dedicated hosts only, default 5.0x)

Only the two dedicated host launchers (`Server Host DEDICATED LAN.hta` and `Server Host DEDICATED INTERNET.hta`) have a **Zombie spawn rate** range slider (`1` to `10`, step 0.5) under the **Zombies** legend: the label above it shows the live value (`Zombie spawn rate: 5.0x`, or `1.0x (stock)` at minimum) and the slider below is a thin track line with a round thumb. The value defaults to `5.0` (half steps: 1.0, 1.5, 2.0, ... 10.0). The client join launchers (`Server Join via IP.hta`, `Join server DEBUG.hta`) and `Run game.hta` do not expose it and do not add `spawnrate` to `fs_mods`.

- **1.0 (stock):** `spawnrate` is left out of `fs_mods` and no `spawnrate_mult` is passed: the server runs the retail spawn speed (no spawnrate mod).
- **1.5 to 10.0 (default 5.0):** `spawnrate` is appended to `fs_mods` (after `zcap`) and the command line gets `+set spawnrate_mult <N>`. The mod divides the retail per-zombie spawn delay by the multiplier, adds a second spawner to make up the rate the retail loop cannot reach, removes the round-start chalk delay and shortens the between-round gap to 3 s (zombies also sprint to their barriers; the mod's own defaults).
- **Server-side only:** `spawnrate` is GSC loaded on the server (no client assets, configstrings, dvars or network format change). An old client whose launcher/mods folder does not include `spawnrate` can join a server running it; only the shared settings (`extended` / `bo1_mod_maxactors`) still need to match.
- **Saved:** the value is the number `spawnrate` key in the dedicated hosts' shared `launcher_server.json` alongside `extended`. An older saved file without the key keeps the default 5.0 and is rewritten with `"spawnrate": 5`.

### Mystery Box lid speed/despawn, immediate reveal after lid open, gun pool and teddy cap (`mysterybox`, host launchers, default 6x / 4 s, all base guns on, upgrades off, one teddy per round)

The three host launchers (`Run game.hta`, `Server Host DEDICATED LAN.hta` and `Server Host DEDICATED INTERNET.hta`) have two integer range sliders under the **Zombies** legend: **Mystery Box speed** (`1` to `10`, step 1, default `6`, label `6x` or `1x (stock)`) and **Mystery Box gun despawn** (`2` to `12`, step 1, default `4`, label `4 s`, or `12 s (stock)` and disabled at 1x). The two dedicated host launchers (`Server Host DEDICATED LAN.hta` and `Server Host DEDICATED INTERNET.hta`) also have a number field and two checkboxes under the same legend: **Teddy bears per round** (`mysterybox_teddy_per_round`, default `1`; `1` = one per round, `0` = zero teddies, `-1` = retail unlimited, higher = that many per round), **All loaded base guns in the Mystery Box** (`mysterybox_all_base_guns`, checked by default; unchecked returns the retail box pool) and **Allow Pack-a-Punch upgraded guns in the Mystery Box** (`mysterybox_upgraded_guns`, unchecked by default; requires the all-base checkbox). Turning all-base off forces Allow upgraded guns off and shows a warning in the launcher; in game `mysterybox_upgraded_guns 1` with `mysterybox_all_base_guns 0` is ignored with the warning `cannot run upgraded drops while all-base toggle is off`. Both dedicated HTAs save/load the teddy value and the two toggles (`mysteryboxteddyperround`, `mysteryboxallbase`, `mysteryboxupgraded` in `launcher_server.json`) and always show/pass `+set mysterybox_teddy_per_round <N>`, `+set mysterybox_all_base_guns <0|1>` and `+set mysterybox_upgraded_guns <0|1>`. The two join launchers (`Server Join via IP.hta` and `Join server DEBUG.hta`) have no sliders, number field or box toggles.

All loaded base guns (except `m1911_zm`, `m1911_upgraded_zm`, `hand`, `minigun_zm`, `*lh*`, `gl_m16_upgraded_zm`, `mk_aug_upgraded_zm` and the Ballistic Knife bowie/sickle duplicates) are added to the final box pool when A is on; `ak47_zm` is included. B adds the loaded canonical Pack-a-Punch upgrades only with A on. The per-map single-holder string dvars (`bo1_<mapname>_single_gun_holders`; absent = built-in stock defaults, present empty = limits disabled, listed gun = one holder team-wide, upgrades share the base cap, invalid tokens logged and ignored) are read by the same mod; see [`mods/mysterybox/README.md`](../mods/mysterybox/README.md).

- **1x (stock) with both box toggles off and teddy -1 (or `Run game.hta` at 1x):** `mysterybox` is left out of `fs_mods` and neither `mysteryboxspeed_mult` nor `mysteryboxspeed_despawn` is passed: the game runs the full retail box timing (including the 12 s despawn), retail pool and retail teddy rules. The despawn slider is ignored at 1x and shown as `12 s (stock)`.
- **Dedicated host at 1x with all-base on (default) or teddy 0 or more:** the single `mysterybox` mod must still load for the all-base pool (and single-holder variables) or the teddy cap, so the launcher passes `+set mysteryboxspeed_mult 1` and `+set mysteryboxspeed_despawn 12` to keep lid open/close timing and despawn at retail values (the loaded mod's post-close trigger wait is `1.5 / N`, so 1.5 s at 1x). Because the mod is loaded, the final chosen gun still appears immediately after the lid opens (no randomizing/float-up/rise). `Run game.hta` has no box toggles or teddy field and still omits the mod at 1x.
- **Teddy cap (`mysterybox_teddy_per_round`):** absent or empty means `1` when the mod is loaded. `1` allows at most one teddy per round, `0` suppresses every teddy (the box always gives the normal weapon), any negative value (`-1`) keeps the retail probabilistic teddy rules with no cap, and `N > 1` allows at most `N` per round. The check runs after Moon's free-location callback, counts teddies per `level.round_number`, and only counts a teddy that actually wins the roll; suppressed and allowed teddies log `mysterybox: teddy suppressed|allowed round=... count=... cap=...`.
- **2x to 10x (default 6x):** `mysterybox` is appended to `fs_mods` (after `zcap`, and after `spawnrate` on the dedicated hosts) and the command line gets `+set mysteryboxspeed_mult <N>` and `+set mysteryboxspeed_despawn <D>` (2-12 s, default 4 s). The mod divides the lid open/close (0.5/N) and the post-close trigger re-enable wait (1.5/N: 1.5 s at 1x, 0.25 s at 6x default, 0.15 s at 10x); the final weighted gun is spawned immediately after the lid opens at its floating height (no server spawn cycle, no client float-up/randomizing, no rise animation). The despawn setting is independent of the multiplier and drives both the grab-window timeout and the gun sink-back animation. At the defaults the lid opens/closes in about 0.083 s instead of 0.5 s, the F prompt returns 0.25 s after the lid closes instead of 3 s, and the gun stays 4 s instead of 12 s.
- **Client script:** `mysterybox` ships a patched `clientscripts/_zombiemode_weapons.csc`; `Server Join via IP.hta` and `Join server DEBUG.hta` always load `mysterybox` in `fs_mods` so clients run it. The client script no longer cycles random weapon models or plays a float-up rise; it only cleans up client models, and the server no longer sets the box random flag, so an unmodded client also sees the immediate final server model. The server still pushes `mysteryboxspeed_mult` and `mysteryboxspeed_despawn` to every player with `SetClientDvars` (the client script no longer uses them). `Run game.hta` loads `mysterybox` only above 1x because its local server and client are the same process. The box pool and holder limits are server-side only.
- **Engine:** `mysterybox` needs the rebuilt `BO1Zombies.exe` with the `DvarExists` script builtin (`src/game_mp/g_scr_main_mp.cpp`), used to separate an absent single-holder dvar from a present empty one.
- **Saved:** the values are the integer keys `mysteryboxspeed` and `mysteryboxdespawn` in the settings JSON: `launcher_client.json` for `Run game.hta` (kept untouched by `Server Join via IP.hta`) and `launcher_server.json` for the two dedicated hosts, plus the integer key `mysteryboxteddyperround` and the boolean keys `mysteryboxallbase` and `mysteryboxupgraded` in `launcher_server.json` for the two dedicated hosts. An older saved file without the keys keeps the defaults (6, 4, teddy 1, all-base true, upgraded false) and is rewritten with them; speed/despawn are clamped to 1-10 and 2-12, teddy values below -1 are clamped to -1, and a saved upgraded=true with all-base=false is forced off and the file rewritten.

### `Server Host.hta` and `Server Join via IP.hta`

Both are HTA applications (double-click; no install). They build the same argument groups as the batch files, so the cvars are the ones verified in this README, not new ones.

| Control | Value passed |
|---|---|
| Map picture click (host) | `+devmap <map>` on the LAN host (`sv_cheats 1`, cheats available) or `+map <map>` on the Internet host (`sv_cheats 0`, cheats disabled), where `<map>` is the picture file name without `.jpg` (`zombie_theater` for Kino der Toten) |
| Dedicated server (host, checked by default) | `+set dedicated 1` and `+set bo1_join_freeze_ms 120000`; no window/quality/resolution cvars and no player name, visible console (the removed `Host Dedicated.bat` behaviour) |
| Player name (host, only when not dedicated) | `+set name "<name>"`: a headed host joins its own server under this name. Defaults to the Windows account name; the box is disabled while dedicated is ticked |
| Bind IP / Port (host) | `+set net_ip <ip>` and `+set net_port <port>`; defaults `0.0.0.0` (all interfaces) and `29000` |
| Max players (1-10, default 10) | `+set sv_maxclients <n>` and `+set com_maxclients <n>`; 10 is the 10-player co-op limit and the default |
| Minimum players to start a round (1-10, default 1) | `+set bo1_roundminplayers <n>`; the dvar is clamped to at least 1 |
| Late joiners (host) | `+set bo1_late_join_mode 1` (**the default here**) = a player who connects after the round started is spawned into that round; `0` = they spectate until the next round end (the mod's own default). See `docs/task56-late-join-mode.md` |
| Game folder / Assets folder (both) | `+set fs_basepath "<game>"`, `+set fs_homepath "<Documents>\BO1Zombies"` and `+set fs_cdpath "<assets>"`. The game folder must contain `BO1Zombies.exe`; the home path is where the game writes its config, logs and saves, and the launcher creates it. Defaults are `game` and `pluto_t5_full_game`, relative to the HTA's own folder; `fs_homepath` comes from the Windows Documents folder, so it survives a moved `dist` |
| Window: Windowed / Fullscreen | `r_fullscreen 0` + `r_borderless 0` + `r_customMode "WxH"` / `r_fullscreen 0` + `r_borderless 1` + `vid_xpos 0` + `vid_ypos 0`: Fullscreen (borderless desktop) covers the monitor at its native resolution on the windowed D3D device (no display-mode switch; the resolution list applies to Windowed only). Fullscreen (borderless desktop) is the default in `Server Join via IP.hta` and `Run game.hta`; an old `r_fullscreen 1` command line is also mapped to this borderless path (Task 92) |
| Quality: Low / Medium / High | the verified minimal set / sharp textures with the expensive extras off / no graphics cvars (your `players\config.cfg`, i.e. `Documents\BO1Zombies\players\config.cfg`, or `Documents\BO1ZombiesServer\...` for the host). Medium is the default in `Server Join via IP.hta` until you pick a quality |
| Depth of field (`r_dof_enable`) | `0` (disabled) by default: DOF gives an ultra-minor visual change for about 20-30% FPS cost, and the default off state keeps the faster INTZ depth path. To enable localized ADS/target depth-of-field on zombie maps, set `r_dof_enable 1` in `Documents\BO1Zombies\players\config.cfg` or add `+set r_dof_enable 1` to a launch; the renderer then skips INTZ (the INTZ DOF shader blurs the whole screen) and uses the R32F float-Z path. A runtime `r_dof_enable 0 -> 1` needs `vid_restart` |
| Zombie ammo HUD visibility (`bo1_ammo_hud_always_visible`) | `1` (enabled) by default on zombie maps: the bottom-right weapon/ammo HUD stays visible while idle and while the local player is actively playing, even if a remote/late-join server leaves `ammoCounterHide` stuck at `1` (Task 86 and its late-join follow-up). Set it to `0` in `Documents\BO1Zombies\players\config.cfg` or add `+set bo1_ammo_hud_always_visible 0` to a launch to hide the whole zombie weapon/ammo HUD; it stays hidden even after firing/reloading. It remains hidden while unspawned, spectating, downed, dead or on the game-over screen. Mods/hardcore configs can disable it per player with GSC `setclientdvar("bo1_ammo_hud_always_visible", "0")`; the value is read live. Multiplayer maps are unchanged |
| Resolution: 640x480 / 800x600 / 1024x768 / 1366x768 / 1920x1080 / Native | the `r_customMode` or `r_mode` value; Native (the default) is the screen size the HTA reports (3840x2160 on the 4K test box) |
| Join target (join) | `+wait 300 +connect <ip>:<port>`, defaults `127.0.0.1:29000` (this PC); another machine on the LAN uses the host's LAN address, and a server on the Internet uses its public IP or name and the forwarded port |
| Frame-rate default (join/run) | `+set com_maxfps 60` in the generated base group; the engine default is `85`, and the other network cvars use the engine defaults |
| Additional command line arguments (join) | the typed text is added after the generated values and before the final `+wait 300 +connect`, so the connect command stays last. A line break becomes a space; an argument that contains spaces needs its own quotes |

The pictures are optional. Each entry in `maps\maps.json` is `"<title>": "<picture>.jpg"`, and the title is shown under the picture with the map name (the picture file name without `.jpg`, which is the `+devmap` / `+map` name) on a second line; only the picture itself starts the server, so the title and map name can be selected and copied without a misclick; clicking the map name line selects the whole map name so Ctrl+C copies it. If the picture file is missing the map is listed by its title and map name alone and still starts when clicked (a click made while selecting text does not start it). If `maps\maps.json` is gone the launcher falls back to a built-in list of the eleven retail maps (title and `+devmap` name), so the map names still appear — with no `maps\` folder at all it is names only, no pictures. Any extra `.jpg` in `maps\` that the built-in list does not name is added too, titled by its file name.

#### Game and assets folders

Both launchers have **Game folder** (where the program lives) and **Assets folder** (the original installed assets) boxes. The built-in defaults are `game` (`dist\game`) and `pluto_t5_full_game` (`dist\pluto_t5_full_game`) **relative to the HTA's own folder**, so a copied or moved `dist` keeps working; on first run (no saved assets path) `pluto_t5_full_game` is also looked for one folder up; the resolved absolute paths are what the boxes show (and what is saved in the `assets` key). The game's own home path is not a box: it is `Documents\BO1Zombies`, or `Documents\BO1ZombiesServer` for the host launcher.

- **Browse…** opens the Windows folder dialog: the resizable variant, folders only, with the whole machine visible (Desktop, every drive, Libraries, Network) and a **Folder:** box at the bottom where a path can be typed or pasted. Cancelling leaves the box as it was.
- A path can also be typed or pasted straight into a box. A path copied from Explorer's *Copy as path* keeps its quotes — they are stripped, a trailing `\` is dropped, and a relative path is read from the HTA's folder, so `..\build-dist\Release` still works.
- A launch stops with a message in the status box when the game folder, `BO1Zombies.exe` or the assets folder is missing; nothing is started.
- A saved folder that no longer exists (an old build was deleted, the folder was moved) falls back to the built-in default and the swap is reported in the status box, so the launcher never starts "nothing" silently. Both folders are saved in the settings JSON as `game` and `assets`.

MSHTA can only host the classic `SHBrowseForFolder` dialog. The newer Explorer "Select Folder" dialog (`IFileOpenDialog` with `FOS_PICKFOLDERS`) is not reachable from an HTA without a helper process, which is why the dialog keeps the classic look; the Folder box covers typing and pasting a path.

The launchers remember what you used: `launcher_client.json` (shared by `Server Join via IP.hta` and `Run game.hta`) and `launcher_client_debug.json` (`Join server DEBUG.hta`) live in `Documents\BO1Zombies`, and `launcher_server.json` lives in `Documents\BO1ZombiesServer`. The two dedicated-only host launchers (`Server Host DEDICATED INTERNET.hta` and `Server Host DEDICATED LAN.hta`) share `launcher_server.json`; they store `srvname`, `bindip`, `port`, `minplayers`, `maxplayers`, `latejoin`, `extraargs`, `extended`, `spawnrate`, `mysteryboxspeed`, `mysteryboxdespawn`, `mysteryboxteddyperround`, `mysteryboxallbase` and `mysteryboxupgraded` (INTERNET also stores `master`), so an old file's `pname` / `dedicated` / `win` / `quality` / `res` entries are dropped on the first open and the file is rewritten. All five launchers store the `extended` checkbox there too; the two dedicated host launchers also store `spawnrate`, `mysteryboxspeed`, `mysteryboxdespawn` and `mysteryboxteddyperround`, and `Run game.hta` stores `mysteryboxspeed` and `mysteryboxdespawn` in `launcher_client.json`. `Run game.hta` ignores the `hostip` and `port` keys in `launcher_client.json` and keeps them untouched, while `Server Join via IP.hta` keeps the `master`, `mysteryboxspeed` and `mysteryboxdespawn` keys of `Run game.hta`; the other launcher's keys are never read or rewritten. For the join and run launchers the settings folder is also the `fs_homepath` folder, so the game's `players\config.cfg`, `main\console_mp.log` and saves land next to them; the host writes its game files and `launcher_server.json` to `Documents\BO1ZombiesServer`. The folder is created on the first change. The values are checked twice a second and the file is written only when something actually differs, plus once right before a launch and once when the window closes, so a change is kept even if the launcher is closed straight away. Keeping it outside `dist` means a copied or updated dist folder stays clean and the settings survive an update. The file is plain JSON and can be edited by hand:

```json
{
  "srvname": "BO1 Zombies Server",
  "bindip": "0.0.0.0",
  "port": 29000,
  "master": "master.bo1zm.one.pl",
  "minplayers": 1,
  "maxplayers": 10,
  "latejoin": 1,
  "extended": true,
  "spawnrate": 5,
  "mysteryboxspeed": 6,
  "mysteryboxdespawn": 4,
  "mysteryboxteddyperround": 1,
  "mysteryboxallbase": true,
  "mysteryboxupgraded": false,
  "extraargs": ""
}
```

The old `Server Host.hta`, if present from an older copy, still reads `Documents\BO1Zombies\launcher_server.json`; the dedicated twins use `Documents\BO1ZombiesServer\launcher_server.json`. The LAN twin also drops `master`, which the INTERNET twin writes.

```json
{
  "pname": "Player",
  "hostip": "127.0.0.1",
  "port": 29000,
  "win": "fullscreen",
  "quality": "medium",
  "res": "native",
  "extended": true,
  "mysteryboxspeed": 6,
  "mysteryboxdespawn": 4
}
```

```json
{
  "pname": "Player",
  "master": "master.bo1zm.one.pl",
  "win": "fullscreen",
  "quality": "medium",
  "res": "native",
  "extended": true,
  "mysteryboxspeed": 6,
  "mysteryboxdespawn": 4
}
```

The player name starts as the Windows account name (`%USERNAME%`, `Ryzen3600` here) whenever there is no saved name yet; the field stays editable and the next save keeps whatever you put there.

The first join or run-game launch — no saved file yet — opens **borderless fullscreen** at **medium** quality. From the first save onwards the file is what counts: click another quality or window mode once and every later launch starts with that, including after a launcher update. Quality you tune in the game itself lives in `Documents\BO1Zombies\players\config.cfg`; pick **High** to pass no graphics cvars at all, so that file decides.

A file from an older build is read for whatever still applies: missing keys, unknown keys and values the launcher does not know — a port outside 1-65535, a resolution that is not in the list, an unknown quality — are dropped, and the file is then rewritten in the current form. A file that cannot be read at all is ignored and the built-in defaults apply. Delete the file to go back to the defaults.

#### Switching saving off, or choosing what is saved

Each launcher has a small config block near the top of its `<script>`, next to `DEF_GAME` / `DEF_ASSETS`:

```js
var SAVE_SETTINGS = true;   // false: no launcher_*.json is read or written

// Server Host DEDICATED INTERNET.hta / Server Host DEDICATED LAN.hta
var SAVE_KEYS = [
  "srvname",
  "bindip",
  "port",
  "master",
  "minplayers",
  "latejoin",
  "extraargs",
  "assets",
  // "game"
];
```

- `SAVE_SETTINGS = false` — the JSON is neither read nor written; every start uses the built-in defaults, and the status line says saving is off. No folder is created.
- `SAVE_KEYS` — one name per row. **A name that is commented out is neither stored nor loaded**, and it is not deleted: uncomment it to save that value again. `"assets"` is saved and read back in every launcher; `"game"` stays commented out, so the game folder box always starts at its built-in default. The keys differ per launcher:

| Launcher | `SAVE_KEYS` names |
|---|---|
| `Server Host.hta` | `pname`, `bindip`, `port`, `minplayers`, `maxplayers`, `latejoin`, `dedicated`, `win`, `quality`, `res` |
| `Server Host DEDICATED INTERNET.hta` | `srvname`, `bindip`, `port`, `master`, `minplayers`, `maxplayers`, `latejoin`, `extraargs`, `assets`, `extended`, `spawnrate`, `mysteryboxspeed`, `mysteryboxdespawn`, `mysteryboxteddyperround`, `mysteryboxallbase`, `mysteryboxupgraded` |
| `Server Host DEDICATED LAN.hta` | `srvname`, `bindip`, `port`, `minplayers`, `maxplayers`, `latejoin`, `extraargs`, `assets`, `extended`, `spawnrate`, `mysteryboxspeed`, `mysteryboxdespawn`, `mysteryboxteddyperround`, `mysteryboxallbase`, `mysteryboxupgraded` (no `master`) |
| `Server Join via IP.hta` | `pname`, `hostip`, `port`, `assets`, `win`, `quality`, `res`, `extraargs`, `extended` (keeps `master`, `mysteryboxspeed`, `mysteryboxdespawn` of `Run game.hta`) |
| `Run game.hta` | `pname`, `master`, `assets`, `win`, `quality`, `res`, `extraargs`, `extended`, `mysteryboxspeed`, `mysteryboxdespawn` |
| `Join server DEBUG.hta` | `hostip`, `port`, `assets`, `players`, `quality`, `res`, `extraargs`, `extended` |

A name left out of `SAVE_KEYS` is simply absent from the file, so `settingsOutdated`/`applySettings` treat it as "not stored" rather than as an invalid value: the box or radio keeps its HTML default.

### `Server Host DEDICATED INTERNET.hta` and `Server Host DEDICATED LAN.hta`

Dedicated-only twins of the host launcher: the same map grid and folder boxes, without the **Dedicated server** tick, the player name, or the **Window** / **Quality** / **Resolution** panels. Every map click starts a visible console server:

| Control | Value passed |
|---|---|
| Every start (both) | `+set dedicated 1`, `+set bo1_join_freeze_ms 120000`, no `name` and no window / quality / resolution cvars; the window is a visible console (`sh.Run(..., 1, ...)`) |
| Server name | `+set sv_hostname "<name>"`, the text the server list shows |
| Bind IP / Port | `+set net_ip <ip>` and `+set net_port <port>`; defaults `0.0.0.0` (all interfaces) and `29000` |
| Master (INTERNET) | `+set bo1_master1 "<master>"`; the drop-down offers the public master (`master.bo1zm.one.pl`, default) and the test master (`test2.master.bo1zm.one.pl`). A domain name or IPv4 with an optional `:port` is accepted; the engine uses UDP port `20900` when the port is omitted. A custom host or IP:port can be passed as an override in **Additional command line arguments** |
| Master (LAN) | there is no master panel; the launcher always passes `+set bo1_master1 ""`. The empty value is the engine's "unused" case (`src/server_mp/sv_main_pc_mp.cpp`), so the server sends no UDP heartbeat and does not appear in any server list |
| Minimum players, Max players, Late joiners | the same `bo1_roundminplayers`, `sv_maxclients`/`com_maxclients` and `bo1_late_join_mode` values as `Server Host.hta` |
| Mystery Box speed / gun despawn / teddy / pool | the two integer sliders under **Zombies** (`+set mysteryboxspeed_mult <1-10>`, `+set mysteryboxspeed_despawn <2-12>`), the **Teddy bears per round** number field (`+set mysterybox_teddy_per_round <-1 or 0..>`; default 1 = one per round, 0 = zero teddies, -1 = retail unlimited) and the two checkboxes (`+set mysterybox_all_base_guns <0|1>`, `+set mysterybox_upgraded_guns <0|1>`). `mysterybox` is appended to `fs_mods` when speed is above 1, a box toggle needs it, or teddy is 0 or more; at 1x with the mod loaded `mysteryboxspeed_mult 1` and `mysteryboxspeed_despawn 12` are passed (lid open/close and despawn stay retail; the mod's post-close wait is `1.5 / N`, so 1.5 s at 1x); with speed 1, both box toggles off and teddy -1 the mod and speed dvars are omitted (retail lid timing, randomizing reveal, 3 s post-close wait, pool and teddies) |
| Additional command line arguments | the typed text is added after the generated `+set` values and before the final `+devmap` (LAN host) or `+map` (Internet host), so the map command stays last. A line break becomes a space; an argument that contains spaces needs its own quotes |

A LAN client joins with `Server Join via IP.hta` and this PC's LAN address (`192.168.x.x:29000`); allow `BO1Zombies.exe` through Windows Firewall on both machines. The INTERNET launcher needs the same UDP port forwarded on the router. Both twins share `launcher_server.json`; the LAN one does not store `master`, so that key comes back when the INTERNET or the old host launcher is opened again.

### `Join server DEBUG.hta` — 1 to 10 clients on one PC

Replaces the removed `dev\Run All Clients.bat` and `dev\grid_runs\` scripts with a window: pick the client count, press one button, get that many clients.

| Control | Value passed |
|---|---|
| Clients to start (1-10, default 1) | one process per player, `+set name "Player N"` for each; there is no name box, the number is the name |
| Grid | `COLS=4`, `DECOR_W=16`, `DECOR_H=39`, `MARGIN_PX=5`: `STEP_X = width + 16 + MARGIN`, `STEP_Y = height + 39 + MARGIN`, first window at `(0,0)`; `MARGIN` is `MARGIN_PX` converted for the display scale so the visible gap stays at or below 5 px. Ten clients fill 4 + 4 + 2, with two windows in the third row |
| Resolution (640x480 default, 400x300, 800x600) | `+set r_customMode "WxH"` in every client; the step follows the choice (421x344, 661x524 or 821x644 at 100%) |
| Quality (ultra low default, high) | ultra low = the `Join.bat` groups that the other launchers call "Low" (`r_picmip 3`, `com_maxfps 30`, effects and shadows off, `r_normalMap Flat`); high = no graphics cvars, `Documents\BO1Zombies\players\config.cfg` decides |
| Frame-rate default | `+set com_maxfps 60` in the base group; ultra low still passes its own `com_maxfps 30` for ten clients on one PC |
| Window | always `r_fullscreen 0` + `r_borderless 0` + `vid_xpos` / `vid_ypos`: the grid needs movable windows |
| Host IP / Port | `+wait 300 +connect <ip>:<port>`, default `127.0.0.1:29000`; the removed dev scripts used `192.168.1.21`. No client passes `net_port`: the engine scans up to 16 consecutive ports from its default 29000 until it finds a free one, so clients on one PC bind 29000, 29001, … without an explicit port (`src/win32/win_net.cpp:755-768`) |
| Game / assets folders | the same two boxes as the other launchers, feeding `+set fs_basepath` / `fs_homepath` / `fs_cdpath` |
| Additional command line arguments | added to every client after the generated values and before `+wait 300 +connect`, so the connect command stays last. A line break becomes a space; quote an argument that contains spaces |
| Start button | `Start N client(s)`; the status box lists every window position plus the first full command line |

Positions with 640x480 at 100% (`STEP_X=661`, `STEP_Y=524`): row 1 is `Player 1` `(0,0)`, `Player 2` `(661,0)`, `Player 3` `(1322,0)`, `Player 4` `(1983,0)`; row 2 is `Player 5` `(0,524)` through `Player 8` `(1983,524)`; row 3 is `Player 9` `(0,1048)` and `Player 10` `(661,1048)`. A full four-window row is about 2625 units wide and the three-row layout about 1530 units tall in launcher coordinates (multiply by the display scale for physical pixels).

Two notes that matter in practice:

- The HTA's **window title** states what the next click does: `BO1 Zombies - Join server DEBUG - 4 clients, 640x480 windowed, ultra low`. The game windows themselves all carry the build title (`Com_GetBO1WindowTitle()`, `src/universal/com_buildinfo.cpp:88`), so they are told apart by position; after a start the status box prints every player's position.
- Settings live in `Documents\BO1Zombies\launcher_clients.json` (keys `hostip`, `port`, `players`, `quality`, `res`, `extraargs`, `game`, `assets`, `extended`), with the same poll/save and out-of-date rewrite rules as the other two launchers.

If a script error ever happens, its message, line and character are written to `Documents\BO1Zombies\launcher-error.txt` as well as shown in the usual dialog, so a report does not have to rely on a screenshot of the line number.

The minimum-players box is a real minimum for round 1. `bo1_roundminplayers` (`src/qcommon/common.cpp:2452`, default 1, min 1) is the count the round waits for, and the port answers `getnumexpectedplayers()` with the players that are fully in the level, never fewer than that minimum (`src/game_sp/g_scr_sp_players.cpp`), so the stock start gate is satisfied at 3 connected with a minimum of 1. Before, that comparison needed an exact match and three clients could wait out the whole window. The value cannot go below 1. The join-freeze window is only the fallback for a group that never reaches the minimum.

The HTA window is DPI aware, so on a scaled display (150% on the 4K box) the page is zoomed to match instead of rendering 13 px text at device size. The join, run-game and debug client launchers put the join target / player panels in the left column and Window / Quality / Resolution in the right column (1120 base width); the two dedicated host launchers use a 1540 base width. After `init()` fills the preview and status, every launcher shrinks its height to the rendered page (`body.scrollHeight` plus the window frame plus 40 CSS px of spare bottom room for preview lines that appear when options change) and centers the window on the screen, so there is no large blank band and no scrollbar. The height is capped at the screen height on a small display, which then falls back to the window's own scrollbar. Fullscreen modes must exist in the display adapter's mode list; an unsupported `r_mode` falls back to the mode in `players\config.cfg`.

### `Run game.hta` and `run game.bat` — the game without a server

`Run game.hta` is `Server Join via IP.hta` without the join target. It starts the local game at its own front end (Zombies > Solo), so there is no `+connect`, no `+devmap`, and no `bo1_pureclient`: a pure client skips the local listen server and the boot front end (`src/qcommon/common.cpp:3490`), which a solo run needs.

| Control | Value passed |
|---|---|
| Player name | `+set name "<name>"`; starts as the Windows account name |
| Master server | `+set bo1_master1 "<master>"`; `master.bo1zm.one.pl` by default (UDP port 20900 when no `:port` is given), with `test2.master.bo1zm.one.pl` as the test option |
| Window / Quality / Resolution | the same `videoPairs()` / `qualityPairs()` groups as `Server Join via IP.hta` |
| Game / assets folders | `+set fs_basepath` / `fs_homepath` / `fs_cdpath`, with `fs_homepath` in `Documents\BO1Zombies` |
| Frame-rate default | `+set com_maxfps 60` in the base group (engine default `85`) |
| Mystery Box speed / gun despawn | the two integer sliders under **Zombies** in `Run game.hta`: the local server/client loads `mysterybox` and gets `+set mysteryboxspeed_mult <1-10>` and `+set mysteryboxspeed_despawn <2-12>` above 1x (the loaded mod also defaults to `mysterybox_teddy_per_round 1`, shows the final chosen gun immediately after the lid opens and returns the F prompt `1.5 / N` after the lid closes: 0.25 s at 6x default, 0.15 s at 10x); at 1x the mod and both dvars are omitted (retail randomizing reveal, 3 s post-close wait, 12 s despawn and retail teddies) |
| Additional command line arguments | added after the generated values, so it can override a default; quotes are needed for values with spaces |
| Run game button | the exe with the boot, path, video and quality groups, and no final command |

`run game.bat` is the same run without the panel: `%USERNAME%` as the player name, `%~dp0` for `dist\game`, the relative `..\pluto_t5_full_game` for the assets, and borderless windowed with the graphics left to `players\config.cfg`.

## How the launchers are built

Each launcher builds the same argument groups in the same order as the removed batch files: boot (`bo1_zombies`, name, `logfile 2`, the client flags a join needs), paths (`fs_basepath`, `fs_homepath`, `fs_cdpath`, `fs_mods`), network where a server is involved (`net_ip`, `net_port`, `sv_maxclients`/`com_maxclients` from the **Max players** box, `bo1_roundminplayers`), then the window / quality groups, then the final `+devmap` (LAN host), `+map` (Internet host) or `+connect`. Client launchers set `com_maxfps 60`; the other network cvars use the engine defaults. The dedicated-only twins skip the name and the window / quality groups entirely. A non-empty **Additional command line arguments** box is inserted after those groups and before the final `+devmap` / `+map` / `+connect`, so the map or connect command stays last. `+devmap` sets `sv_cheats 1`; `+map` leaves it `0` on the online host session, which is why the Internet host does not offer cheat commands to clients. The fixed values are near the top of each `.hta` (`MODS`, `DEF_GAME`, `DEF_ASSETS`) plus `videoPairs()` / `qualityPairs()` where they apply; everything else comes from the panels.

| Launcher | Covers |
|---|---|
| `Server Host.hta`, a map picture click | the removed `Host Menu.bat` / `Host.bat` / `Host Auto Map.bat` / `dev\Host N Players.bat` (map = the picture, players = the Minimum players box) |
| `Server Host.hta`, Dedicated server ticked | the removed `Host Dedicated.bat` (`+set dedicated 1`, `bo1_join_freeze_ms 120000`, visible console) |
| `Server Host DEDICATED INTERNET.hta` | the removed `Host Dedicated.bat` plus the master announce: always `+set dedicated 1`, `bo1_join_freeze_ms 120000`, visible console, `bo1_master1` set to the public master |
| `Server Host DEDICATED LAN.hta` | the same dedicated run with `+set bo1_master1 ""` (no announce, LAN only) |
| `Server Join via IP.hta` | the removed `Join.bat` / `dev\Join Ryzen.bat` (name, IP and port are boxes) |
| `Join server DEBUG.hta` | the removed `dev\Run All Clients.bat` / `dev\grid_runs\Run*.bat` / `dev\Join Player N.bat` (client count and grid in one window) |
| `Run game.hta` / `run game.bat` | a local run: the boot and path groups (`bo1_zombies 1`, name, `logfile 2`, `fs_mods`), the window group, and no final `+connect` / `+devmap`; the bat fixes borderless windowed and leaves the graphics to `config.cfg` |

In the windowed launchers, video is chosen in the **Window** / **Quality** / **Resolution** panels instead of the old `PROFILE` variable: fullscreen sets `r_mode` + `r_displayRefresh "60 Hz"`, windowed sets `r_customMode` + `vid_xpos`/`vid_ypos 0`, and **Low** is the same minimal graphics set the batch files applied. The dedicated-only twins have no such panels because a console server draws nothing.

## Examples

- Host on Kino with 4 players expected: open `Server Host.hta`, set **Minimum players** to `4`, left-click the Kino picture.
- Dedicated console server on Five: open `Server Host.hta`, tick **Dedicated server**, set **Minimum players**, click the Five picture.
- Internet dedicated server on Five: open `Server Host DEDICATED INTERNET.hta`, set **Minimum players**, click the Five picture; the server lists itself on the public master.
- LAN dedicated server on Five: open `Server Host DEDICATED LAN.hta`, set **Minimum players**, click the Five picture; friends on the LAN join with `Server Join via IP.hta` and this PC's `192.168.x.x:29000`.
- Join the Ryzen host as `Player 3`: open `Server Join via IP.hta`, host IP `192.168.1.21`, port `29000`, name `Player 3`, press **Join server**.
- Ten clients on one desktop: open `Join server DEBUG.hta`, pick `10` clients, press **Start**.

### Dedicated server

`Server Host DEDICATED INTERNET.hta` and `Server Host DEDICATED LAN.hta` always start the game as a visible console server, the way the removed `Host Dedicated.bat` did: the console takes the admin commands (`status`, `say`, `bo1_lobbystart`, `kick`). There is no **Dedicated** tick to forget. The server binds UDP 29000 on all interfaces unless the Bind IP box says otherwise, so allow that port in Windows Firewall on the server and clients. The INTERNET launcher announces the server with a UDP heartbeat to `bo1_master1` (the public `master.bo1zm.one.pl:20900` by default, or the test master `test2.master.bo1zm.one.pl`), so it appears in the server list; forward UDP 29000 on the router for players outside the network. The LAN launcher passes `bo1_master1 ""`, so it announces nowhere and never appears in a list; LAN clients join directly with `Server Join via IP.hta` or `Join server DEBUG.hta`. Clients fetch the server list from the master over UDP and verify each listed server with UDP getinfo. The master's HTML table on plain HTTP TCP 8000 is only for the owner's reverse proxy / browser and is not used by the game protocol. `bo1_headless` is deliberately not used: the headless suffix forces `net_ip 127.0.0.1` last, which would make a LAN server unreachable (`docs/task11-dedicated.md:72-74`).

## Why these cvars

| Cvar | Value | Reason |
|---|---|---|
| `r_fullscreen` | `0` | Windowed. |
| `r_borderless` | `0` | Must be 0: borderless mode ignores `r_customMode` and covers the whole monitor (`src/gfx_d3d/r_init.cpp:1114-1120`). |
| `r_customMode` | `"640x480"` | Parsed by `sscanf("%ix%i")`, so the `x` form is required (`r_init.cpp:1226-1239`). Quotes keep it one token. |
| `vid_xpos` / `vid_ypos` | `0` / `0` | Window position. |

There are no `r_width`, `r_height`, `vid_width` or `vid_height` cvars in this build. `r_mode` does not need changing: in windowed, non-borderless mode, `R_SetCustomResolution` tries `r_customMode` first (`r_init.cpp:1121`).

Verified minimal settings used by all launchers:

```
r_aaSamples 1, r_vsync 0, com_maxfps 60
r_picmip_manual 1, r_picmip 3
r_lodBiasRigid 4, r_lodBiasSkinned 4
r_normalMap Flat
r_distortion 0, fx_draw 0
r_fog 0, r_fog_disable 1
r_enableDlights 0, r_heroLighting 0
r_bloomExpansionSource 0, r_motionblur_enable 0
r_filmTweakEnable 0, r_flashLightShadows 0
r_spotLightShadows 0, r_enablePlayerShadow 0
sm_enable 0
```

`r_normalMap` is an enum, so the literal `Flat` is used, not `0`. Do not add `r_glow`, `r_specular`, `snd_enablefx`, `voice_enable`, `r_texturebits` or lowercase `r_lightmap` — they are not registered in this build. If you edit the command by hand, use the unquoted comma list `+set fs_mods kbcoop,task8shots,zcap` with `+set bo1_mod_maxactors 84` and `+set zcap 1` (extended zombies on, the launcher default). The dedicated host launchers use `+set fs_mods kbcoop,task8shots,zinfo,zcap`; for the retail 24 live-zombie cap, drop `zcap` from the list and omit `bo1_mod_maxactors` and `zcap`. The quoted space form is an optional fallback (quote the value only, never the whole `+set` clause). `task10lobby` is left out because this package joins through the console `+connect` command, not the LAN lobby.

## `sp_minplayers`?

It does not exist here. `party_minplayers` is registered (`src/game_mp/pregame.cpp:84-95`, default 2) but belongs to the MP pregame, not the zombies start gate. The actual gate is `bo1_roundminplayers` (`src/qcommon/common.cpp:2452`, default 1, minimum 1): the round starts when at least that many players are fully connected. The **Minimum players** box exists to set this count quickly; it cannot go below 1.

With `task8shots` loaded, a join window gives a group time to connect: once the first player joins, `bo1_join_freeze_ms` (default 20000 ms) is the window, and the round then starts with whoever is connected; the mod lowers `bo1_roundminplayers` to the connected count and sets `all_players_connected` (`mods/task8shots/maps/task8shots/_shots.gsc`). The window is only the fallback: a group of at least `bo1_roundminplayers` fully connected players ends it at once, even if more clients are still joining. `bo1_join_freeze_ms 0` switches back to the legacy `task8_connect_timeout_ms` timer (default 30000 ms). A strict "never start before N players" rule is `bo1_strict_wait 1` (see `mods/README.md`).

## Manual commands (equivalent to the launchers)

These assume the current directory is `build-dist\Release`, so `..\..\..\pluto_t5_full_game` resolves to the game assets folder. `fs_homepath` is the launcher's `Documents\BO1Zombies` home folder; any other writable folder works instead.

Host, straight into a map:

```powershell
.\BO1Zombies.exe +set bo1_zombies 1 +set fs_basepath "$PWD" +set fs_homepath "$env:USERPROFILE\Documents\BO1ZombiesServer" +set fs_cdpath "..\..\..\pluto_t5_full_game" +set fs_mods kbcoop,task8shots,zcap +set bo1_mod_maxactors 84 +set zcap 1 +set logfile 2 +set net_ip 0.0.0.0 +set net_port 29000 +set sv_maxclients 10 +set com_maxclients 10 +set bo1_roundminplayers 1 +set r_fullscreen 0 +set r_borderless 0 +set r_customMode "640x480" +set vid_xpos 0 +set vid_ypos 0 +set r_aaSamples 1 +set r_vsync 0 +set com_maxfps 60 +set r_picmip_manual 1 +set r_picmip 3 +set r_lodBiasRigid 4 +set r_lodBiasSkinned 4 +set r_normalMap Flat +set r_distortion 0 +set fx_draw 0 +set r_fog 0 +set r_fog_disable 1 +set r_enableDlights 0 +set r_heroLighting 0 +set r_bloomExpansionSource 0 +set r_motionblur_enable 0 +set r_filmTweakEnable 0 +set r_flashLightShadows 0 +set r_spotLightShadows 0 +set r_enablePlayerShadow 0 +set sm_enable 0 +devmap zombie_cod5_prototype
```

Host, menu instead of a map command: remove the final `+devmap zombie_cod5_prototype`. Swap `+devmap` for `+map` there to start the map with `sv_cheats 0` (as the Internet host does).

Client:

```powershell
.\BO1Zombies.exe +set bo1_zombies 1 +set fs_basepath "$PWD" +set fs_homepath "$env:USERPROFILE\Documents\BO1Zombies" +set fs_cdpath "..\..\..\pluto_t5_full_game" +set fs_mods kbcoop,task8shots,zcap +set bo1_mod_maxactors 84 +set zcap 1 +set name "Player 2" +set logfile 2 +set sv_maxclients 10 +set com_maxclients 10 +set com_maxfps 60 +set bo1_pureclient 1 +set bo1_assert_nonfatal 1 +set r_fullscreen 0 +set r_borderless 0 +set r_customMode "640x480" +set vid_xpos 0 +set vid_ypos 0 +set r_aaSamples 1 +set r_vsync 0 +set r_picmip_manual 1 +set r_picmip 3 +set r_lodBiasRigid 4 +set r_lodBiasSkinned 4 +set r_normalMap Flat +set r_distortion 0 +set fx_draw 0 +set r_fog 0 +set r_fog_disable 1 +set r_enableDlights 0 +set r_heroLighting 0 +set r_bloomExpansionSource 0 +set r_motionblur_enable 0 +set r_filmTweakEnable 0 +set r_flashLightShadows 0 +set r_spotLightShadows 0 +set r_enablePlayerShadow 0 +set sm_enable 0 +wait 300 +connect 192.168.1.21:29000
```

`29000` is the default port, so `+connect 192.168.1.21` also works. `+wait 300` is the documented form but is harmless rather than a real delay (`docs/bug-headed-join.md:78-80`). `+` commands are split up to 64 console lines at boot (`src/qcommon/common.cpp:2268-2282`), so put `+devmap`, `+map` or `+connect` last.

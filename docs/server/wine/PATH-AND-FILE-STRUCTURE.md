# Path and file structure - Wine dedicated servers

This page describes the on-disk layout of the full 32-bit `BO1Zombies.exe`
dedicated servers running under Wine on Debian. It follows the same split as
ET: Legacy: original game data stays in one fixed, read-only location; each
server has its own install/static files and its own writable home.

The engine uses three roots:

| Root | Dvar | Scope | Purpose |
|---|---|---|---|
| Base path | `fs_basepath` | Per server | exe, DLLs, `main/` playlist files, `mods/` |
| Home path | `fs_homepath` | Per server | writable `players/` config and `main/` logs |
| CD path | `fs_cdpath` | Shared, read-only | original IWDs, `zone/`, `localization.txt` |

The engine registers `fs_basepath` and `fs_homepath` with the canonical
ET-Legacy-style names (`src/universal/com_files.cpp`), and the source variables
use the same names. The command line and HTA launchers pass `fs_basepath` and
`fs_homepath`; the server units do the same. The old retail names `fs_b` and
`fs_h` are no longer read.

## Base path - `fs_basepath`

Default on the deployed LXC: `/opt/bo1zm-wine-server-<name>/base`, where
`<name>` is `allmaps` for the `all maps` server (UDP 29001) or `debug` for the
`debug test` server (UDP 29002).

```
/opt/bo1zm-wine-server-allmaps/
  base/                         <- fs_basepath
    BO1Zombies.exe
    Steam.dll
    steam_api.dll
    steamclient.dll
    tier0_s.dll
    vstdlib_s.dll
    binkw32.dll
    d3dx9_43.dll
    xinput1_3.dll
    msvcp140.dll
    vcruntime140.dll
    localization.txt -> /mnt/pluto_t5_full_game/localization.txt
    main/
      playlists_mp.info
      playlists_sp.info
    mods/
      kbcoop/
      task8shots/
      zinfo/
      zcap/
      mysterybox/
      _stack/
  home/                         <- fs_homepath
    players/config.cfg
    main/console_mp.log
    main/bo1_emergency.log
    main/games_mp.log
  prefix/                       <- Wine WINEPREFIX
```

The `base/` directory holds each server's own copies of the executable,
runtime DLLs, playlist files and mods. Nothing there is shared or symlinked
between servers; updating one server does not change another. `base/` and
`home/` are siblings under the server's top-level folder, so one server is
still one top-level directory. The Wine prefix is also per server and must
not be shared by two running Wine processes.

`localization.txt` is a symlink to the mounted game data so it is reused, not
copied. `main/` is a real directory, not a symlink to the read-only mount:
that lets each server keep its own `playlists_*.info` directly in `main/`.

Mods are installed per server in `fs_basepath/mods/` and loaded through
`+set fs_mods kbcoop,task8shots,zinfo,zcap,mysterybox` (comma-separated, unquoted). The engine
resolves `fs_mods` only below `fs_basepath` (`src/universal/com_files.cpp:2536-2539`),
so a `mods/` directory in `fs_homepath` is not searched. `_stack/` is the shared mod
hook directory and must be copied into each server's `mods/` too. The `mysterybox`
mod is one folder (`mods/mysterybox/`: several scripts in `maps/`, `clientscripts/`
and `README.md`); it needs the rebuilt `BO1Zombies.exe` (`DvarExists` builtin) and
reads `mysterybox_all_base_guns`, `mysterybox_upgraded_guns` and the per-map
`bo1_<mapname>_single_gun_holders` variables.

`prefix/` is the per-server 32-bit Wine `WINEPREFIX`.

## Home path - `fs_homepath`

Default on the deployed LXC: `/opt/bo1zm-wine-server-<name>/home`.

Contains everything the server writes at run time:

```
home/
  players/
    config.cfg
  main/
    console_mp.log
    bo1_emergency.log
    games_mp.log
```

`fs_homepath` is where configuration, logs and saves go. Early startup and
emergency logs (`console_mp.log`, `bo1_emergency.log`) also follow the
command-line `fs_homepath` (`src/win32/win_main.cpp` `Sys_EmergencyPath`), so
`fs_basepath/main` contains only the two playlist files. The engine adds
`fs_homepath/players` and `fs_homepath/main` to the search path, with the home copies taking
precedence over the base copies (`src/universal/com_files.cpp:2494-2510`).
It does not add `fs_homepath/mods`.

## Read-only game data - `fs_cdpath`

Mounted on the LXC at `/mnt/pluto_t5_full_game` from the shared host data
source, read-only (`ro`):

```
/mnt/pluto_t5_full_game/
  main/
    iw_00.iwd ... iw_41.iwd
    localized_English_iw00.iwd ...
  zone/
    Common/
    English/
    Zone/
  localization.txt
```

This is the single fixed, untouched copy of the original assets. It is about
11-12 GB; never copy the IWDs or `zone/` into a server directory and never
write into the mount. Every server points at it with:

```ini
+set fs_cdpath Z:\\mnt\\pluto_t5_full_game
```

Because `fs_cdpath` is on the search path, the engine reads `main/*.iwd` and
`zone/*.ff` from the mount even though each server's own `main/` directory
only contains the small playlist files. On Debian filesystems the engine is
case-sensitive; keep lowercase `zone/english` and `zone/common` aliases in the
mount if the data was copied from Windows with `English`/`Common`.

## Engine search paths

`FS_Startup` (`src/universal/com_files.cpp:2474-2550`) adds, in order:

1. `fs_cdpath/main` (localized and non-localized) - original assets.
2. `fs_basepath/players`, then `fs_homepath/players` if different - config fallback/current.
3. `fs_basepath/main_shared`, then `fs_basepath/main` - base files; `main_shared` is unused
   in this layout because `fs_basepath/main` is a real directory.
4. `fs_homepath/main` if `fs_homepath != fs_basepath` - writable home files.
5. `fs_basepath/mods/<name>` for each `fs_mods` entry, then `fs_basepath/mods/_stack`.

`fs_game` is left empty; setting it would redirect config and logs into
`mods/<game>` instead of `main/`.

## Command line and systemd units

A server starts with:

```sh
WorkingDirectory=/opt/bo1zm-wine-server-allmaps/base
WINEPREFIX=/opt/bo1zm-wine-server-allmaps/prefix
/usr/bin/wine /opt/bo1zm-wine-server-allmaps/base/BO1Zombies.exe \
  +set bo1_zombies 1 \
  +set dedicated 1 \
  +set sv_cheats 1 \
  +set sv_hostname "all maps" \
  +set logfile 2 \
  +set g_logSync 1 \
  +set fs_basepath 'Z:\opt\bo1zm-wine-server-allmaps\base' \
  +set fs_homepath 'Z:\opt\bo1zm-wine-server-allmaps\home' \
  +set fs_cdpath 'Z:\mnt\pluto_t5_full_game' \
  +set fs_mods kbcoop,task8shots,zinfo,zcap,mysterybox \
  +set bo1_mod_maxactors 84 \
  +set zcap 1 \
  +set mysterybox_all_base_guns 1 \
  +set mysterybox_upgraded_guns 0 \
  +set bo1_zombie_cod5_prototype_single_gun_holders "thundergun_zm,crossbow_explosive_zm,knife_ballistic_zm" \
  +set bo1_zombie_cod5_asylum_single_gun_holders "freezegun_zm,crossbow_explosive_zm,knife_ballistic_zm" \
  +set bo1_zombie_cod5_sumpf_single_gun_holders "tesla_gun_zm,crossbow_explosive_zm,knife_ballistic_zm" \
  +set bo1_zombie_cod5_factory_single_gun_holders "tesla_gun_zm,crossbow_explosive_zm,knife_ballistic_zm" \
  +set bo1_zombie_theater_single_gun_holders "thundergun_zm,crossbow_explosive_zm,knife_ballistic_zm" \
  +set bo1_zombie_pentagon_single_gun_holders "freezegun_zm,crossbow_explosive_zm,knife_ballistic_zm" \
  +set bo1_zombie_cosmodrome_single_gun_holders "thundergun_zm,crossbow_explosive_zm,knife_ballistic_zm,zombie_nesting_dolls" \
  +set bo1_zombie_coast_single_gun_holders "humangun_zm,sniper_explosive_zm,crossbow_explosive_zm,knife_ballistic_zm,zombie_nesting_dolls" \
  +set bo1_zombie_temple_single_gun_holders "crossbow_explosive_zm,knife_ballistic_zm,shrink_ray_zm" \
  +set bo1_zombie_moon_single_gun_holders "knife_ballistic_zm,microwavegundw_zm" \
  +set net_ip 0.0.0.0 \
  +set net_port 29001 \
  +set sv_maxclients 10 \
  +set com_maxclients 10 \
  +set bo1_roundminplayers 1 \
  +set bo1_master1 "master.bo1zm.one.pl" \
  +set bo1_late_join_mode 1 \
  +set g_inactivity 0 \
  +set sv_timeout 600 \
  +set sv_connectTimeout 300 \
  +set bo1_join_freeze_ms 120000 \
  +set scr_zm_extra_perk_all 1 \
  +devmap zombie_cod5_prototype
```

Deployed state on VM 114 (2026-12-30): both `allmaps` (UDP 29001) and `debug`
(UDP 29002) run the rebuilt Release `BO1Zombies.exe` with SHA-256
`FB094802153D8864F1EFC33882862E0433DD414CE8BDD6AD4E6C9DF340EBB072`; both
`base/mods/` copies include `zcap/` and `mysterybox/` (script SHA-256
`EF59786874000DDCE32E63FB79E47A199D63F6663C0B799177B77875BF918673`) and the units
pass `fs_mods kbcoop,task8shots,zinfo,zcap,mysterybox`, `bo1_mod_maxactors 84`,
`zcap 1`, `g_logSync 1`, `mysterybox_all_base_guns 1`, `mysterybox_upgraded_guns 0`
and all ten single-holder map variables.

Each additional instance uses its own `/opt/bo1zm-wine-server-<name>`
directory, own `base/`, `home/`, `prefix/`, mods and `net_port`; only
`fs_cdpath` points at the same shared read-only mount. The deployed rotation
is `zombie_cod5_prototype`, `zombie_cod5_asylum`, `zombie_cod5_sumpf`,
`zombie_cod5_factory`, `zombie_theater`, `zombie_pentagon`,
`zombie_cosmodrome`, `zombie_temple`, `zombie_moon` (COD5 maps first; Call of
the Dead `zombie_coast` and Dead Ops Arcade `zombietron` excluded).

## Playlist files

The two files in `fs_basepath/main/` are the offline replacements for retail
DemonWare WAD entries. They are parsed by the game's playlist parser, not by
the config system, so they stay as files rather than moving into config:

- `playlists_sp.info` - read once per server process on the first zombie map
  load (`BG_SetZombieExternalDvars`, `src/bgame/bg_misc.cpp:702-717`). Its
  `settings` block sets `scr_zm_extra_perk_all 1` and the per-map
  `scr_zm_extra_perk_*` dvars. If the file is missing, the log shows
  `Error: Unable to find file 'playlists_sp.info'` and the COD5 maps lose the
  Mule Kick machine. Every server needs the repo copy at
  `fs_basepath/main/playlists_sp.info`. The `+set scr_zm_extra_perk_all 1` argument
  in the units is a fallback for the Mule Kick machine but does not replace
  the file's per-map definitions or silence the missing-file error.
- `playlists_mp.info` - the MP/LAN menu playlist definition (`Zombie LAN
  Test`) used by the headed LAN-list path (`Playlist_ReadFromDisk`,
  `src/client_mp/cl_main_mp.cpp:3977`). The dedicated zombie server does not
  read it; the deployed servers copy it anyway so `main/` matches the Windows
  `dist\game\main\` layout.

## Comparison with Windows

The Windows layout uses the same three roots:

| Root | Windows helper |
|---|---|
| `fs_basepath` | `dist\game` |
| `fs_homepath` | `Documents\BO1Zombies` (client), `Documents\BO1ZombiesServer` (host) |
| `fs_cdpath` | `dist\pluto_t5_full_game` or the retail install |

The HTAs and `run game.bat` pass `fs_basepath`, `fs_homepath`, `fs_cdpath` and `fs_mods`
the same way as the Wine units.

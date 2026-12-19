# Example server configs

`dedicated.cfg` is a commented template for the dedicated server. It is not
loaded automatically: copy it into the server home as `main/dedicated.cfg` and
start the server with `+exec dedicated.cfg`.

Every command in these examples has an inline `//` comment. Boolean values
enumerate their options as `0: ..., 1: ...`, numeric values show their range,
and free-form strings, paths and master addresses describe their format. The
parser treats `//` outside quotes as a comment to the end of the line, so a
quoted value such as `master.bo1zm.one.pl` stays data.

The value list and launch arguments come from `dist/Server Host DEDICATED
INTERNET.hta` and `dist/Server Host DEDICATED LAN.hta`. The HTA passes
everything as `+set` pairs and keeps `+devmap` last; the template moves the
non-path values into a config file. The layout follows two local references:

- ET: Legacy, `misc/etmain/etl_server.cfg` - sectioned sample config with one
  `set` per setting and an inline explanation for each value.
- CoDUO:MP, `docs/dedicated-engine.md` and `docs/server-building.md` - real
  cvar names, explicit filesystem paths, and settings that belong on the
  command line because the engine reads them before configs run.

Every cvar in the template is registered or read by this tree; see
`src/server_mp/sv_init_mp.cpp`, `src/qcommon/common.cpp`, `src/game_mp/g_main_mp.cpp`,
`src/universal/com_files.cpp` and `mods/README.md`. The HTA also passes
`+set dedicated 1`; that dvar is not registered in the `bo1zombies_dedicated`
executable (`BO1_DEDICATED`) because the exe is dedicated at compile time. Use
it only with `BO1Zombies.exe`.

Do not set `g_gametype` for zombies. The HTA leaves it at its default `tdm`;
`zom` is the label announced to the master list
(`BO1_MasterGameType` in `src/server_mp/sv_main_pc_mp.cpp`), not a value for
`g_gametype`. Zombie mode comes from `+set bo1_zombies 1` and `+devmap zombie_*`.

## Old-map configs

Copy **all** `examples/*.cfg` into `<fs_homepath>/main/`; the map configs `exec`
`dedicated.cfg` and then start their map, so do not also pass `+devmap`.

| Config | Map | Internal name |
|---|---|---|
| `nacht-der-untoten.cfg` | Nacht der Untoten | `zombie_cod5_prototype` |
| `verruckt.cfg` | Verrückt | `zombie_cod5_asylum` |
| `shi-no-numa.cfg` | Shi No Numa | `zombie_cod5_sumpf` |
| `der-riese.cfg` | Der Riese | `zombie_cod5_factory` |
| `old-maps-rotation.cfg` | all four, in the order above | `sv_mapRotation` |
| `all10-maps-rotation.cfg` | all ten playable maps, in the order below | `sv_mapRotation` |

For example, to run Der Riese on Windows:

```powershell
BO1Zombies.exe +set bo1_zombies 1 +set dedicated 1 ^
  +set fs_basepath "<game folder>" +set fs_homepath "<server home>" +set fs_cdpath "<assets folder>" ^
  +set fs_mods kbcoop,task8shots +set net_ip 0.0.0.0 +set net_port 29000 ^
  +set sv_maxclients 10 +set com_maxclients 10 ^
  +set bo1_roundminplayers 1 +set bo1_late_join_mode 1 ^
  +set bo1_join_freeze_ms 120000 +set g_inactivity 0 ^
  +exec der-riese.cfg
```

The rotation config sets `sv_mapRotation "map <name> map <name> ..."` and
starts the first map itself. Advance with `map_rotate` on stdin/console. This
is the engine's real rotation parser (`SV_MapRotate_f`); `nextmap` is not a
server rotation in this port. At zombie game over the server suppresses
`map_rotate` until the restart (`docs/task48-gameover-r-restart.md`).

`all10-maps-rotation.cfg` uses the same parser with the ten playable zombie
maps: Nacht (`zombie_cod5_prototype`), Verrückt (`zombie_cod5_asylum`), Shi No
Numa (`zombie_cod5_sumpf`), Der Riese (`zombie_cod5_factory`), Kino der
Totten (`zombie_theater`), Pentagon (`zombie_pentagon`), Ascension
(`zombie_cosmodrome`), Coast (`zombie_coast`), Temple (`zombie_temple`) and
Moon (`zombie_moon`). `zombietron` is Dead Ops Arcade and is not included.
After game over, send `bo1_quickrestart` before `map_rotate`, or the latch
will suppress the rotation.

## Windows, `BO1Zombies.exe` (exact HTA arguments)

```powershell
BO1Zombies.exe ^
  +set bo1_zombies 1 +set dedicated 1 ^
  +set sv_hostname "BO1 Zombies Server" +set logfile 2 ^
  +set fs_basepath "<game folder>" +set fs_homepath "<server home>" +set fs_cdpath "<assets folder>" ^
  +set fs_mods kbcoop,task8shots ^
  +set net_ip 0.0.0.0 +set net_port 29000 ^
  +set sv_maxclients 10 +set com_maxclients 10 ^
  +set bo1_roundminplayers 1 +set bo1_late_join_mode 1 ^
  +set g_inactivity 0 +set bo1_join_freeze_ms 120000 ^
  +set bo1_master1 "master.bo1zm.one.pl" ^
  +devmap zombie_theater
```

`Server Host DEDICATED LAN.hta` is the same line with `bo1_master1 ""` and no
UDP heartbeat. The master value is a domain name or IPv4, optionally with
`:port` (default UDP port 20900); `bo1_master2` through `bo1_master4` stay empty
unless you configure extra masters. To use this template instead of passing
every value, add `+exec dedicated.cfg` before `+devmap` and keep the paths and
the three mod-side `+set` arguments (`bo1_roundminplayers`,
`bo1_late_join_mode`, `bo1_join_freeze_ms`) on the command line.

## Linux, `bo1zombies_dedicated`

The tested minimal config is `dist/linux/dedicated.cfg`. This template is a
more documented starting point; copy it to `~/.bo1zm10/main/dedicated.cfg`:

```sh
cd ~/bo1-run
~/build/bo1zm10-linux/bo1zombies_dedicated \
  +set bo1_zombies 1 \
  +set fs_basepath "$PWD" \
  +set fs_homepath "$HOME/.bo1zm10" \
  +set fs_cdpath /mnt/c/dev/projects/github/pluto_t5_full_game \
  +set fs_mods kbcoop,task8shots \
  +set net_ip 0.0.0.0 +set net_port 29000 \
  +set sv_maxclients 10 +set com_maxclients 10 \
  +set bo1_roundminplayers 1 +set bo1_late_join_mode 1 \
  +set g_inactivity 0 +set bo1_join_freeze_ms 120000 \
  +exec dedicated.cfg \
  +devmap zombie_theater
```

`bo1_zombies` already defaults to 1, so that line is optional; the Linux run
script in `tools/wsl-run-dedicated.sh` leaves it out. Console commands
(`status`, `map_restart`, `quit`) come from stdin; see `dist/linux/README.txt`
and `COMPILING.md` for the full run setup.

The examples pass the canonical `fs_basepath`/`fs_homepath` names. The older
`fs_b`/`fs_h` names are still accepted as a deprecated command-line fallback
with a startup warning; if both are supplied, the canonical name wins.

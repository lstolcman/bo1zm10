# Wine dedicated server on Debian 13 (full BO1Zombies.exe)

This is the canonical Linux dedicated server guide. It covers the **full
32-bit Windows `BO1Zombies.exe`** running as a dedicated server under Wine.
It is the only server executable: the same `BO1Zombies.exe` also runs the
Windows client and the Windows dedicated server (`+set dedicated 1` on
Windows or under Wine). The runtime dedicated path skips rendering, the
console window fallback and the UI message boxes when no desktop is
available.

Validated stack: Debian 13 (trixie) x86_64, Wine 10.0 (Debian `wine` +
`wine32:i386`), a 32-bit prefix (`WINEARCH=win32`), no X server and no Xvfb,
`DISPLAY` unset, `WINEDEBUG=-all`.

## Packages

```sh
sudo dpkg --add-architecture i386
sudo apt-get update
sudo apt-get install -y wine wine32:i386
```

No extra dependency is needed beyond what Debian 13 ships (Wine, systemd and
coreutils). Exact Debian versions used on the deployment host:
`wine-10.0 (Debian 10.0~repack-6)`.

## Wine prefix

Create a 32-bit prefix once, without a display. Allowing a few minutes for the
first `wineboot` is normal:

```sh
export WINEPREFIX=/opt/bo1zm-wine-server/prefix
export WINEARCH=win32
export WINEDEBUG=-all
unset DISPLAY
timeout 420 wineboot -u
```

The service examples use this prefix through `Environment=` entries; the
production server never needs an X11/Xvfb display.

## Filesystem layout

Each server is one self-contained directory with its own exe, DLLs, playlist
files, mods, writable `home/` and Wine prefix. The original game data stays on
the shared read-only mount and is never copied. Full details, per-file
contents and the playlist files: `docs/server/wine/PATH-AND-FILE-STRUCTURE.md`.

```sh
mkdir -p /opt/bo1zm-wine-server/base/main /opt/bo1zm-wine-server/base/mods \
         /var/log/bo1zm-wine-server
cd /opt/bo1zm-wine-server
mkdir -p home/main home/players
# copy the full 32-bit exe and the runtime DLLs into base/:
#   BO1Zombies.exe Steam.dll steam_api.dll steamclient.dll tier0_s.dll
#   vstdlib_s.dll binkw32.dll d3dx9_43.dll xinput1_3.dll msvcp140.dll vcruntime140.dll
cd /opt/bo1zm-wine-server/base
ln -sfn /mnt/pluto_t5_full_game/localization.txt localization.txt
# each server owns its own copies of the mods (never shared between instances):
cp -a <repo>/mods/kbcoop <repo>/mods/task8shots <repo>/mods/_stack <repo>/mods/zinfo <repo>/mods/zcap <repo>/mods/mysterybox mods/
# the two playlist files live directly in the real main/ directory
cp <repo>/data/main/playlists_sp.info <repo>/data/main/playlists_mp.info main/
chmod 0644 ./*.exe ./*.dll
```

Deployment paths on the verified host:

- `/opt/bo1zm-wine-serverN/base/` — `fs_basepath`; `BO1Zombies.exe`, runtime DLLs,
  `localization.txt` symlink, real `main/` with `playlists_sp.info` and
  `playlists_mp.info`, per-server `mods/`.
- `/opt/bo1zm-wine-serverN/` `home/` — `fs_homepath`; `players/config.cfg`,
  `main/console_mp.log` and `main/games_mp.log`.
- `/opt/bo1zm-wine-serverN/prefix/` — the per-server `win32` Wine prefix.
- `/opt/bo1zm-wine-serverN/base/mods/` — per-server copies of the mod stack
  (`kbcoop`, `task8shots`, `_stack`, `zinfo`, `zcap`, `mysterybox`, and the other repo mods); the unit
  loads `kbcoop,task8shots,zinfo,zcap,mysterybox`.
- `/mnt/pluto_t5_full_game` — shared read-only `fs_cdpath` with the original
  `main/*.iwd`, `zone/` and `localization.txt`.
- `/var/log/bo1zm-wine-serverN/server.log` — stdout/stderr of the service.

Each additional instance uses the next `/opt/bo1zm-wine-serverN` directory and
its own `base/`, `home/`, `prefix/`, mods, port and log. There is no shared
`/root/bo1zm/mods`, no `run/` directory, no `main_shared/` directory, and no
`main` symlink. Do not share `prefix/` between two running Wine processes.

The engine is case-sensitive on Debian filesystems. If the mounted game data
has `zone/English` and `zone/Common`, add lowercase aliases in the game data's
`zone/` directory:

```sh
ln -s English /mnt/pluto_t5_full_game/zone/english
ln -s Common  /mnt/pluto_t5_full_game/zone/common
```

## Exact server command

This is the command run by the service examples:

```sh
/usr/bin/wine /opt/bo1zm-wine-server/base/BO1Zombies.exe \
  +set bo1_zombies 1 \
  +set dedicated 1 \
  +set sv_cheats 1 \
  +set sv_hostname "BO1 Zombies Server" \
  +set logfile 2 \
  +set g_logSync 1 \
  +set fs_basepath 'Z:\opt\bo1zm-wine-server\base' \
  +set fs_homepath 'Z:\opt\bo1zm-wine-server\home' \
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
  +set net_port 29000 \
  +set sv_maxclients 10 \
  +set com_maxclients 10 \
  +set bo1_roundminplayers 1 \
  +set bo1_master1 "master.bo1zm.one.pl" \
  +set bo1_late_join_mode 1 \
  +set g_inactivity 0 \
  +set sv_timeout 600 \
  +set sv_connectTimeout 300 \
  +set bo1_join_freeze_ms 120000 \
  +devmap zombie_cod5_prototype
```

Environment for the command:

```sh
export WINEPREFIX=/opt/bo1zm-wine-server/prefix
export WINEARCH=win32
export LANG=C.UTF-8
export WINEDEBUG=-all
unset DISPLAY
```

Keep the mod-side dvars (`bo1_roundminplayers`, `bo1_late_join_mode`,
`bo1_join_freeze_ms`, `mysterybox_all_base_guns`, `mysterybox_upgraded_guns`, and the
per-map `bo1_<mapname>_single_gun_holders`) and `fs_mods` as `+set` arguments: the mod
reads them while the map loads. Use the comma-separated
`kbcoop,task8shots,zinfo,zcap,mysterybox` form with no quotes around the whole `+set`
clause (the same `fs_mods` parsing caveat applies to Windows launches). `zinfo` is the
optional Tab zombie counter, `zcap` is the player-scaled live-zombie cap (24 at 1-4
players up to 60 at 10, `zcap 0` keeps retail 24; do not stack it with `mods/horde`),
and `mysterybox` is the one Mystery Box mod (all loaded base guns default on,
upgraded drops default off and depending on all-base, single-holder limits, lid open/close
speed and post-close trigger re-enable wait (0.5 / mysteryboxspeed_mult for lid open/close and 1.5 / mysteryboxspeed_mult for post-close, so 0.050 s
and 0.15 s at 10x, 0.083 s and 0.25 s at 6x default, 0.5 s and 1.5 s at 1x when the mod is loaded), immediate final-gun
reveal after lid open, despawn time; needs the rebuilt `BO1Zombies.exe` with the `DvarExists` builtin). All
must be copied into each server's `base/mods/` alongside `kbcoop` and `task8shots`
(plus `_stack`). A single-holder variable that is absent uses the mod's built-in stock
default list; one set to `""` (as with `+set bo1_<map>_single_gun_holders ""`) disables
all single-holder limits for that map; a non-empty list sets those guns to one holder
team-wide (invalid tokens such as `10` are logged and ignored, and upgrades share the
base cap). `+set bo1_mod_maxactors 84` is the engine actor pool (default 84; zcap clamps
the live cap to `bo1_mod_maxactors - 8`) and is read when the map loads.
`+set g_logSync 1` makes the `games_mp.log` GSC log lines (`mysterybox: box config`,
`single-holder`, `box pool`, `zcap`, etc.) flush immediately so they show up while the
service is running. `+set sv_cheats 1` is passed explicitly; the final `+devmap` also
forces cheats on, so this stays consistent if the map command ever changes to `+map`.

`sv_timeout 600` (10 minutes) is the idle limit for an active client: a player
who minimizes the game or otherwise stops sending packets is dropped only after
that window. `sv_connectTimeout 300` (5 minutes) applies only to clients that
are still connecting or loading. `SV_CheckTimeouts`
(`src/server_mp/sv_main_mp.cpp`) handles `CS_ACTIVE` separately, so a silent
active client is never cut short by the shorter connect timeout.

The unit passes the canonical `fs_basepath` and `fs_homepath` names. The older
retail names `fs_b` and `fs_h` are no longer read.

`playlists_sp.info` is read once per server process on the first zombie map
load (`BG_SetZombieExternalDvars`); it sets `scr_zm_extra_perk_all 1` and the
per-map `scr_zm_extra_perk_*` values. If the file is missing, the log shows
`Error: Unable to find file 'playlists_sp.info'` and the COD5 maps lose the
Mule Kick machine (Nacht der Untoten, Verruckt, Shi No Numa, Der Riese). Keep
the repo copy in every server's `main/playlists_sp.info`. The
`+set scr_zm_extra_perk_all 1` argument in the units is a fallback for the
Mule Kick machine. `playlists_mp.info` is the headed LAN-list definition and
is not read by the dedicated server; it is kept in `main/` to match the
Windows `dist\game\main\` layout. Both require a service restart to take
effect.

## systemd unit

The repository keeps two deployed units in `examples/wine/server/`:
`bo1zm-wine-server-allmaps.service` (`all maps`, UDP 29001) and
`bo1zm-wine-server-debug.service` (`debug test`, UDP 29002, animation stall
diagnostics on). Copy the one you need to `/etc/systemd/system/`. Both use
`StandardInput=null`, append stdout and stderr to
`/var/log/bo1zm-wine-server-<name>/server.log`, and restart only on failure.
`examples/wine/server/logrotate-bo1zm` is the logrotate template for both
logs (`server.log` and `home/main/console_mp.log`).

```sh
sudo systemctl daemon-reload
sudo systemctl enable --now bo1zm-wine-server-allmaps.service
systemctl status bo1zm-wine-server-allmaps.service
ss -lunp | grep 29001
tail -40 /var/log/bo1zm-wine-server-allmaps/server.log
```

A healthy windowless start logs:

- `sys_gpu "Dedicated server (no renderer)"` (no Direct3D/X11 needed),
- `Sys_ShowConsole: dedicated server has no usable console window; continuing without one (log only)`,
- `bo1_windowtitle: "BO1Zombies Build ... Dedicated Server - 0.0.0.0:29001"`,
- `Server: zombie_cod5_prototype`,
- `mod: bo1_mod_maxactors 84 (sentients 100)`,
- `fs_mods: hooks of mods/kbcoop`, `fs_mods: hooks of mods/task8shots`,
  `fs_mods: hooks of mods/zinfo` and `fs_mods: hooks of mods/zcap` with no
  `skipped` line (`mysterybox` has no hooks file; its own startup lines appear in
  `home/main/games_mp.log`: `mysterybox: speed ...`, `mysterybox: box config ...`,
  `mysterybox: loaded ...`, `mysterybox: single-holder ...`, `mysterybox: box pool ...`),
- `UNCONN ... 0.0.0.0:29001` in `ss`.

While the dedicated server is windowless, `Sys_Print` mirrors every engine
line to stdout, so `server.log` receives the same lines as the engine log
(`home/main/console_mp.log` with `logfile 2`). The early emergency logs
(`console_mp.log`, `bo1_emergency.log`) also follow the command-line
`fs_homepath`, so `base/main/` contains only the playlist files. The mirror
stops for a dedicated server whose Task 68 console window exists, and always
stays off for a headed client.

## Console input: null, pipe, file, FIFO

The windowless dedicated full exe reads console commands from stdin through
its runtime dedicated path (the same path a windowless Windows dedicated
server uses). No new dvar or command-line flag is required.

### `StandardInput=null` (baseline)

`/dev/null` is reported by Wine as `FILE_TYPE_CHAR`. The reader treats it as a
quiet no-op: no input, no polling loop and no reader thread, while the server
keeps running frames. This is the production baseline unit.

### Anonymous pipe and regular file

Both work for one-shot command scripts:

```sh
printf 'status\n' | wine /opt/bo1zm-wine-server/base/BO1Zombies.exe [same +set arguments]
wine /opt/bo1zm-wine-server/base/BO1Zombies.exe [same +set arguments] < commands.txt
```

For a pipe/FIFO, a small background reader thread owns the blocking `ReadFile`;
the frame thread only pops complete lines from a bounded queue, so an idle
video/named pipe or FIFO never stalls frames. A regular file (`FILE_TYPE_DISK`)
is read directly to EOF on the frame thread (never blocks on a writer). Lines
are bounded to 511 bytes, split on `\n`, with one trailing `\r` stripped
(CRLF/LF), and a final line without a newline is executed at EOF. Commands
read during a map load are preserved and run after the load finishes.

### FIFO console (optional)

For a FIFO console, add a systemd socket unit with `ListenFIFO=` pointing at
`<server-root>` `home/server.in` and start the service with `StandardInput=socket`
and the same full-exe command:

```sh
sudo systemctl daemon-reload
sudo systemctl enable --now <console-socket>.socket
# after the server has loaded:
cd /opt/bo1zm-wine-server-<name>
printf 'status\n' > home/server.in
printf 'map_rotate\n' > home/server.in
printf 'quit\n' > home/server.in
```

`status` logs the map and player table (`map: zombie_cod5_prototype`,
`num score ping guid name ...`) and the server stays alive. `quit` runs the
normal shutdown (`quitting...`, `==== ShutdownGame (1) ====`) and exits
cleanly. After a zombie game over, `map_rotate` is latched until the restart:
write `bo1_quickrestart` and then `map_rotate` to the FIFO to advance a
rotation (`docs/task48-gameover-r-restart.md`).

Writer-session caveat: each `printf ... > .../server.in` is a short-lived
writer session (open, write, close). The reader retries a zero-byte
end-of-writer read after a short sleep, so a later writer is still read.
Using `ListenFIFO` is recommended because systemd keeps the FIFO open across
these short-lived writers. If you instead use `StandardInput=file:<fifo>` with
a FIFO created by `mkfifo`, opening the FIFO for reading can block service
startup until the first writer opens it; the working pattern is to send one
command right after `systemctl start`, for example
`printf 'status\n' > home/server.in` after `cd /opt/bo1zm-wine-server-<name>`, or keep a holder
writer open. Do not replace the FIFO with a regular file while the service is
running: a regular file is read once to EOF and is not a command channel.

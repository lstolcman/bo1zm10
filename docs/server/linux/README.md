# Linux dedicated server on Debian 13

This is the deployment note for the 32-bit `bo1zombies_dedicated` ELF. It is a
server-only build: no renderer, DirectX, X11, audio, input or local client.
Runtime is i386 even on an amd64 host.

## Packages

The binary is dynamically linked against i386 libraries. Debian 13 needs i386
added as a foreign architecture and the runtime libraries below. `libssl3t64:i386`
also brings in `libzstd1:i386` through its dependencies; apt handles that.

```sh
sudo dpkg --add-architecture i386
sudo apt-get update
sudo apt-get install -y \
  libc6:i386 libstdc++6:i386 libgcc-s1:i386 \
  libssl3t64:i386 zlib1g:i386 ca-certificates
```

Check the result with `ldd bo1zombies_dedicated`. Every `lib*.so` must resolve
under `/lib/i386-linux-gnu/` or `/lib32/`; the interpreter is `/lib/ld-linux.so.2`.
If building from source rather than deploying a prebuilt ELF, also install the
multilib build toolchain listed in `COMPILING.md` (`gcc-multilib`,
`g++-multilib`, `libc6-dev-i386`, `libssl-dev:i386`, `zlib1g-dev:i386`, cmake,
ninja, rsync, git, file).

## Filesystem layout

Use a run directory of symlinks so the game install is only read, never copied:

```sh
mkdir -p <run-dir> <home>/main
ln -s <game>/main      <run-dir>/main
ln -s <game>/zone      <run-dir>/zone
ln -s <game>/binkw32.dll   <run-dir>/binkw32.dll
ln -s <game>/localization.txt <run-dir>/localization.txt
ln -s <repo>/mods      <run-dir>/mods
chmod +x <server-root>/bo1zombies_dedicated
```

Do not skip `chmod +x`: without the executable bit systemd fails with
`status=203/EXEC`.

Debian's filesystems are case-sensitive, unlike the case-insensitive mount the
server was first tested on. The engine asks for lowercase zone paths such as
`zone/english/en_code_pre_gfx_mp.ff`. If the game data ships `zone/English` and
`zone/Common`, add lowercase aliases in the game data's `zone/` directory:

```sh
ln -s English <game>/zone/english
ln -s Common  <game>/zone/common
```

Without them startup stops with `Com_ERROR: Could not find zone
'...\zone\english\...'`.

## Config files

Copy the example configs into `<home>/main/`:

```sh
cp <repo>/examples/*.cfg <home>/main/
```

They are templates, not auto-loaded files. Start the server with
`+exec nacht-der-untoten.cfg` (or another map config) instead of a separate
`+devmap`: each map config ends with its own `devmap` command.

`//` comments are ignored by the command buffer parser (`Cbuf_ExecuteBufferInternal`
in `src/qcommon/cmd.cpp`), including `;` and `(text)` inside the comment. Older
binaries split on `;` before honoring `//` and could crash in
`Cmd_EvaluateExpression` on parenthesized comment text; if you deploy an older
build, keep comments free of those characters.

## systemd unit

Save as `/etc/systemd/system/bo1zm-nacht.service`, replacing the placeholders.
The mod-side dvars (`bo1_roundminplayers`, `bo1_late_join_mode`,
`bo1_join_freeze_ms`) must stay as `+set` arguments: the mod reads them while
the map loads, before a config `set` would take effect. The same is true of
`fs_mods`: use the comma-separated value with no quotes,
`+set fs_mods kbcoop,task8shots`. The quoted space form
`+set fs_mods "kbcoop task8shots"` still parses (quotes around the **value
only**) and is an optional fallback, but the comma form is suggested because
it needs no quotes at all. Never quote the whole `+set` clause
(`"+set fs_mods kbcoop task8shots"`): the trailing `"` sticks to the last name,
the engine logs `fs_mods: 'task8shots"' skipped`, and the server silently runs
without `task8shots`. The shipped `dist/*.hta` launchers emit the comma form.

```ini
[Unit]
Description=BO1 Zombies dedicated server - Nacht der Untoten
After=network-online.target
Wants=network-online.target

[Service]
Type=simple
WorkingDirectory=<run-dir>
ExecStart=<server-root>/bo1zombies_dedicated \
  bo1_assert_nonfatal \
  +set bo1_zombies 1 \
  +set fs_basepath <run-dir> \
  +set fs_homepath <home> \
  +set fs_cdpath <game> \
  +set fs_mods kbcoop,task8shots \
  +set net_ip 0.0.0.0 \
  +set net_port <forwarded-udp-port> \
  +set sv_maxclients 10 \
  +set com_maxclients 10 \
  +set bo1_roundminplayers 1 \
  +set bo1_late_join_mode 1 \
  +set bo1_join_freeze_ms 120000 \
  +exec nacht-der-untoten.cfg
StandardInput=null
StandardOutput=append:<home>/server.log
StandardError=append:<home>/server.log
Restart=on-failure
RestartSec=5
KillSignal=SIGINT
TimeoutStopSec=30

[Install]
WantedBy=multi-user.target
```

Enable and run:

```sh
sudo systemctl daemon-reload
sudo systemctl enable --now bo1zm-nacht.service
```

## Verification

```sh
systemctl status bo1zm-nacht.service
ss -lunp | grep <forwarded-udp-port>
tail -40 <home>/server.log
```

A healthy start shows `Server: zombie_cod5_prototype`, a `Serving map` line,
`UNCONN ... 0.0.0.0:<forwarded-udp-port>` in `ss`, and a
`bo1_master: heartbeat to <resolved master IPv4>:20900 (startup)` line (the
default master is `master.bo1zm.one.pl:20900`). It must also
show both `fs_mods: hooks of mods/kbcoop` and `fs_mods: hooks of mods/task8shots`
with no `fs_mods: '...' skipped` line. Those two lines prove the comma list
reached both mods; a `skipped` line is the whole-`+set`-clause quoting bug
described above. Without `task8shots`, players keep the
placement invulnerability and the round-start freeze that mod clears, so a late
joiner can be unkillable and unable to fire. Use the public address reported by
`curl icanhazip.com` on the host when handing clients the connect address; do
not hard-code it into committed config files.

Keep the generated `bo1_master_key` in the deployed config (not in the repo) so
a restart does not register a new key. The UDP master rejects a different key
for an existing server entry until that entry goes stale and allows takeover
only after its stale window. A restart with the archived key registers again
immediately.

For multiple instances, give each one its own run directory, home directory and
forwarded UDP port from the allocated range. `examples/old-maps-rotation.cfg`
documents the engine's `sv_mapRotation` / `map_rotate` rotation; zombie game over
suppresses `map_rotate` until the restart (`docs/task48-gameover-r-restart.md`).

### All-ten-maps rotation

`examples/all10-maps-rotation.cfg` rotates the ten playable zombie maps in this
order: `zombie_cod5_prototype`, `zombie_cod5_asylum`, `zombie_cod5_sumpf`,
`zombie_cod5_factory`, `zombie_theater`, `zombie_pentagon`,
`zombie_cosmodrome`, `zombie_coast`, `zombie_temple`, `zombie_moon`.
`zombietron` is Dead Ops Arcade and is not a zombie map, so it is not in the
rotation. Start with `+exec all10-maps-rotation.cfg` (no `+devmap`). For a
game-over restart, write `bo1_quickrestart` then `map_rotate` to the FIFO;
`map_rotate` alone is ignored while the Task 48 latch is set.

With `StandardInput=file:<home>/server.in` pointing at a FIFO, the first writer
also unblocks the server's stdin open at startup. On a freshly restarted unit,
write one command (for example `printf 'status\n' > <home>/server.in`) once the
service is active. Later short-lived writers keep working: the Linux console
reader no longer latches a FIFO's no-writer read as permanent EOF (Task 7).

# Example server configs

The repository keeps only the two deployed Wine server configs under
`examples/wine/server/`:

- `bo1zm-wine-server-allmaps.service` - hostname `all maps`, UDP 29001,
  all maps rotation (COD5 maps first; Call of the Dead `zombie_coast` and Dead
  Ops Arcade `zombietron` excluded).
- `bo1zm-wine-server-debug.service` - hostname `debug test`, UDP 29002, same
  rotation with animation stall logging enabled (`bo1_animcmd_debug 1`,
  `bo1_animstall_ms 500`, `bo1_animstall_hold_ms 2000`).

Both run the full `BO1Zombies.exe` under Wine with the per-server
`base/` (`fs_basepath`), `home/` (`fs_homepath`) and read-only shared
`/mnt/pluto_t5_full_game` (`fs_cdpath`) layout. See
`docs/server/wine/PATH-AND-FILE-STRUCTURE.md` and
`docs/server/wine/README.md` for the layout, launch arguments, logs and
playlist files. `examples/wine/server/logrotate-bo1zm` is the logrotate
template for those servers' `server.log` and `main/console_mp.log` files.
The old single-map, old-map, console and native Linux example configs were
removed; there is no native Linux build (Linux servers use Wine and the same
`BO1Zombies.exe`).

The launchers and units pass the canonical `fs_basepath`/`fs_homepath` names.
The older `fs_b`/`fs_h` names are no longer read.

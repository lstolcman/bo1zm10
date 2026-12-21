# Wine server deployment configs

The repository keeps only the two deployed full-exe Wine server configs:

| Unit file | Server | Port | Path | Notes |
|---|---|---|---|---|
| `bo1zm-wine-server-allmaps.service` | `all maps` | 29001 | `/opt/bo1zm-wine-server-allmaps` | all maps rotation, COD5 maps first, Call of the Dead (`zombie_coast`) and Dead Ops Arcade (`zombietron`) excluded |
| `bo1zm-wine-server-debug.service` | `debug test` | 29002 | `/opt/bo1zm-wine-server-debug` | same rotation as `all maps`, animation stall diagnostics on (`bo1_animcmd_debug 1`, `bo1_animstall_ms 500`, `bo1_animstall_hold_ms 2000`) |

Both units run the full 32-bit `BO1Zombies.exe` under Wine on Debian 13 with
`+set dedicated 1`. Both pass `+set sv_cheats 1` and load
`fs_mods kbcoop,task8shots,zinfo` (the Tab zombie counter `zinfo` is added on
top of the base stack and must be present in each server's `base/mods/`).
Each instance owns its own `base/` (`fs_basepath`),
`home/` (`fs_homepath`), `prefix/` and `base/mods/` copy; only the read-only
`/mnt/pluto_t5_full_game` mount is shared as `fs_cdpath`.

Copy a unit to `/etc/systemd/system/` and replace `rcon_password` before
enabling it. Full layout and playlist-file notes:
`docs/server/wine/PATH-AND-FILE-STRUCTURE.md`. The setup, command and console
notes are in `docs/server/wine/README.md`.

# Wine server deployment configs

The repository keeps only the two deployed full-exe Wine server configs:

| Unit file | Server | Port | Path | Notes |
|---|---|---|---|---|
| `bo1zm-wine-server-allmaps.service` | `all maps` | 29001 | `/opt/bo1zm-wine-server-allmaps` | all maps rotation, COD5 maps first, Call of the Dead (`zombie_coast`) and Dead Ops Arcade (`zombietron`) excluded |
| `bo1zm-wine-server-debug.service` | `debug test` | 29002 | `/opt/bo1zm-wine-server-debug` | same rotation as `all maps`, animation stall diagnostics on (`bo1_animcmd_debug 1`, `bo1_animstall_ms 500`, `bo1_animstall_hold_ms 2000`) |

Both units run the full 32-bit `BO1Zombies.exe` under Wine on Debian 13 with
`+set dedicated 1`. Both pass `+set sv_cheats 1`, load
`fs_mods kbcoop,task8shots,zinfo,zcap` and pass `+set bo1_mod_maxactors 84` and
`+set zcap 1` (the Tab zombie counter `zinfo` and player-scaled live-zombie cap
`zcap` are added on top of the base stack and must be present in each server's
`base/mods/`).
Each instance owns its own `base/` (`fs_basepath`),
`home/` (`fs_homepath`), `prefix/` and `base/mods/` copy; only the read-only
`/mnt/pluto_t5_full_game` mount is shared as `fs_cdpath`.

Deployed state on VM 114 (2026-12-29): both `bo1zm-wine-server-allmaps` and
`bo1zm-wine-server-debug` run the Release `BO1Zombies.exe` from `bc384b6-release`
with SHA-256
`C534F25A7A478397263E66854DE0528A05A23D76F7C7A2B625FF0120BF5683E8`, and
`base/mods/zcap/` is installed in both servers. The units load
`kbcoop,task8shots,zinfo,zcap` with `bo1_mod_maxactors 84` and `zcap 1`.

Copy a unit to `/etc/systemd/system/` and replace `rcon_password` before
enabling it. Full layout and playlist-file notes:
`docs/server/wine/PATH-AND-FILE-STRUCTURE.md`. The setup, command and console
notes are in `docs/server/wine/README.md`.

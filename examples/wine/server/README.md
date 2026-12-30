# Wine server deployment configs

The repository keeps only the two deployed full-exe Wine server configs:

| Unit file | Server | Port | Path | Notes |
|---|---|---|---|---|
| `bo1zm-wine-server-allmaps.service` | `all maps` | 29001 | `/opt/bo1zm-wine-server-allmaps` | all maps rotation, COD5 maps first, Call of the Dead (`zombie_coast`) and Dead Ops Arcade (`zombietron`) excluded |
| `bo1zm-wine-server-debug.service` | `debug test` | 29002 | `/opt/bo1zm-wine-server-debug` | same rotation as `all maps`, animation stall diagnostics on (`bo1_animcmd_debug 1`, `bo1_animstall_ms 500`, `bo1_animstall_hold_ms 2000`) |

Both units run the full 32-bit `BO1Zombies.exe` under Wine on Debian 13 with
`+set dedicated 1`. Both pass `+set sv_cheats 1`, load
`fs_mods kbcoop,task8shots,zinfo,zcap,mysterybox` and pass `+set bo1_mod_maxactors 84`,
`+set zcap 1`, `+set g_logSync 1` and the Mystery Box settings `+set mysterybox_all_base_guns 1`,
`+set mysterybox_upgraded_guns 0` plus all ten per-map single-holder variables
`+set bo1_<mapname>_single_gun_holders "<list>"` (the stock default lists; a single-holder
variable absent also uses the built-in defaults, present empty disables limits). The Tab zombie
counter `zinfo`, player-scaled live-zombie cap `zcap` and the single `mysterybox` mod (all loaded
base guns, optional upgrades, single-holder limits, reveal speed/despawn; needs the rebuilt
`DvarExists` exe) are added on top of the base stack and must be present in each server's
`base/mods/` (`_stack` too). `g_logSync 1` flushes `games_mp.log` so the `mysterybox:` startup
config/pool lines are visible while the service runs.
Each instance owns its own `base/` (`fs_basepath`),
`home/` (`fs_homepath`), `prefix/` and `base/mods/` copy; only the read-only
`/mnt/pluto_t5_full_game` mount is shared as `fs_cdpath`.

Deployed state on VM 114 (2026-12-30): both `bo1zm-wine-server-allmaps` (UDP 29001)
and `bo1zm-wine-server-debug` (UDP 29002) run the rebuilt Release `BO1Zombies.exe` with
SHA-256
`FB094802153D8864F1EFC33882862E0433DD414CE8BDD6AD4E6C9DF340EBB072` (the
`mysterybox` map script SHA-256
`EF59786874000DDCE32E63FB79E47A199D63F6663C0B799177B77875BF918673`), and
`base/mods/mysterybox/` is installed in both servers alongside `zcap`. The units load
`kbcoop,task8shots,zinfo,zcap,mysterybox` with `bo1_mod_maxactors 84`, `zcap 1`,
`mysterybox_all_base_guns 1`, `mysterybox_upgraded_guns 0`, all ten single-holder map
variables and `g_logSync 1`.

Copy a unit to `/etc/systemd/system/` and replace `rcon_password` before
enabling it. Full layout and playlist-file notes:
`docs/server/wine/PATH-AND-FILE-STRUCTURE.md`. The setup, command and console
notes are in `docs/server/wine/README.md`.

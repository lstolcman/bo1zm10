# Linux server deployment examples

Sanitized copies of every config that was set up on the deployment LXC, so a
fresh Linux server can be reproduced from the repo. No private values are
included: replace each placeholder before copying a file into place.

The deployment ran two systemd services from the same binary and mods, with a
separate run directory, home directory, FIFO, log and UDP port for each.

| Placeholder | Replace with |
|---|---|
| `<server-root>` | directory holding the dedicated ELF and the repo checkout |
| `<run-dir>` | symlink-only run directory (one per service) |
| `<home>` | writable server home (one per service) |
| `<game>` | game install with `main/` and `zone/` |
| `<forwarded-udp-port>` | externally forwarded UDP port |
| `<key>` | generated master key from the gitignored `dist/linux/bo1_master_key.txt` |

## Files in this folder

| Example | Deployment source | Copy it to |
|---|---|---|
| `bo1zm-nacht.service` | `/etc/systemd/system/bo1zm-nacht.service` | `/etc/systemd/system/bo1zm-nacht.service` |
| `bo1zm-rotation.service` | `/etc/systemd/system/bo1zm-rotation.service` | `/etc/systemd/system/bo1zm-rotation.service` |
| `logrotate-bo1zm` | `/etc/logrotate.d/bo1zm` | `/etc/logrotate.d/bo1zm` |
| `dedicated.cfg` | both homes' `main/dedicated.cfg` | `<home>/main/dedicated.cfg` in **both** homes |
| `all10-maps-rotation.cfg` | `home/main/all10-maps-rotation.cfg` | all-ten service's `<home>/main/` |

The other two deployed configs already have counterparts in the repo, so they
are not duplicated here:

- `home/main/nacht-der-untoten.cfg` — content-identical to
  `examples/nacht-der-untoten.cfg` (only line endings differ); the backup
  `nacht-der-untoten.cfg.pre-task7-single` is identical to it as well.
- `home-rotation/main/old-maps-rotation.cfg` — byte-identical to
  `examples/old-maps-rotation.cfg`.

Both deployed `dedicated.cfg` files had the same content: the shared template
plus one trailing `set bo1_master_key <key>` line. Keep the real key only in the
gitignored `dist/linux/bo1_master_key.txt`; a restart with an archived key
registers again immediately, while a new key must wait for the old entry's
stale window before the UDP master accepts it.

## How the two services differ

- `bo1zm-nacht.service` despite its name runs the **all-ten-maps rotation** on
  port **29000**. Its `WorkingDirectory` and `fs_basepath` point at the first run dir,
  `fs_homepath` at `home`, and it ends with `+exec all10-maps-rotation.cfg`. `exec`
  calls `dedicated.cfg`, which starts the first map with
  `devmap zombie_cod5_prototype`.
- `bo1zm-rotation.service` runs the **old four-map rotation** on port **29001**.
  It has its own run dir and home (`home-rotation`), its own binary copy
  (`bo1zombies_dedicated-rotation`), and ends with
  `+exec old-maps-rotation.cfg`.

Both pass `bo1_assert_nonfatal`, the unquoted comma list `fs_mods
kbcoop,task8shots` (the quoted space form is only an optional fallback; never
quote the whole `+set` clause), `net_ip 0.0.0.0`, 10 client slots and the three
mod-side `+set` dvars (`bo1_roundminplayers`, `bo1_late_join_mode`,
`bo1_join_freeze_ms`). Both
append stdout/stderr to their own `server.log` and use `Restart=on-failure`,
`KillSignal=SIGINT`, `TimeoutStopSec=30`. On the LXC the all-ten service was
enabled and the old-maps service was active but not enabled (started manually).

`logrotate-bo1zm` covers four paths in order: the two `server.log` files (one
per service) and the two `main/console_mp.log` files. Each `<home>` pair in that
file refers to a different service's home. Rotation is daily, keeps 30
compressed archives, uses `copytruncate` because stdout and
`console_mp.log` stay open, and adds a date/seconds suffix.

## FIFO console input

Both units use `StandardInput=file:<home>/server.in`, where `server.in` is a
FIFO created with `mkfifo`, not a regular file:

```sh
mkfifo <home>/server.in
printf 'status\n' > <home>/server.in
```

The **first writer matters**: on a freshly started unit that first write also
unblocks the server's open of the FIFO, so send one command once the service is
active. Later short-lived writers still work: since Task 7 the Linux console
reader no longer treats a FIFO with no writer as a permanent EOF. An
alternative is a keeper writer that holds the FIFO open, for example
`( sleep 2400 > <home>/server.in ) >/dev/null 2>&1 &`.

After game over, `map_rotate` is latched; write `bo1_quickrestart` and then
`map_rotate` to the FIFO to advance the rotation
(`docs/task48-gameover-r-restart.md`).

## Intentionally not copied

- Run directories: symlinks to `<game>/main`, `<game>/zone`, `binkw32.dll`,
  `localization.txt` and `<repo>/mods`, plus engine-created `\root\...`
  directories. Recreate them with the steps in `docs/server/linux/README.md`.
- `server.in` FIFO nodes: create them with `mkfifo` on the new host.
- Runtime logs (`server.log`, `main/console_mp.log`, `main/games_mp.log`,
  `gdb.log`) and archived/rotated logs: output, not configuration.
- Backups and superseded units: `bo1zm-nacht.service.pre-task7`,
  `nacht-der-untoten.cfg.pre-task7-single`, `.pre-task7`, `.pre-task8`,
  `.pre-console-fix`, `.pre-qportfix`, `.task8-new` and the
  `bo1zombies_dedicated*` ELF snapshots (build artifacts).
- Task 5 / Task 8 scratch harness: `home-task5/` (its `dedicated.cfg`,
  `task5-prototype.cfg`, FIFO and logs), `task5-lxc-start.sh`,
  `task5-lxc-sample.sh`, `debug-run.sh` and `task8-scratch/`. These were CPU/RSS
  and error-spam experiments, not part of either deployed service.

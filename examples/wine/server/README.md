# Wine server deployment examples

Sanitized systemd examples for the **full 32-bit `BO1Zombies.exe`** run as a
headless dedicated server under Wine on Debian 13. These are not for the Linux
ELF `bo1zombies_dedicated` (`examples/linux/server/`) and not for the Windows
`bo1zombies_dedicated.exe` target. Full setup, exact command and console notes:
`docs/server/wine/README.md`.

| Example | Purpose | Copy it to |
|---|---|---|
| `bo1zm-wine-server.service` | Baseline service, `StandardInput=null` (no console input) | `/etc/systemd/system/bo1zm-wine-server.service` |
| `bo1zm-wine-server-console.service` | Same full-exe command with FIFO console (`StandardInput=socket`) | `/etc/systemd/system/bo1zm-wine-server-console.service` |
| `bo1zm-wine-server-console.socket` | `ListenFIFO=/opt/bo1zm-wine-server/home/server.in` for the console service | `/etc/systemd/system/bo1zm-wine-server-console.socket` |

The paths in the units match the verified deployment layout
(`/opt/bo1zm-wine-server/base` as `fs_basepath`, `/opt/bo1zm-wine-server/home` as
`fs_homepath`, `/mnt/pluto_t5_full_game` as `fs_cdpath`,
`/var/log/bo1zm-wine-server/server.log`, port `29000`). Each server owns
`base/`, `home/`, `prefix/` and its `base/mods/` copy; only the read-only game
data mount is shared. If your host uses different paths or port, replace them
in both the unit and the `+set fs_basepath` / `fs_homepath` / `fs_cdpath` / `net_port`
arguments; keep the `Z:\...` form for paths passed to the Windows exe. Full
layout and playlist-file notes: `docs/server/wine/PATH-AND-FILE-STRUCTURE.md`.

FIFO console examples (while the server is running):

```sh
printf 'status\n'     > /opt/bo1zm-wine-server/home/server.in
printf 'map_rotate\n' > /opt/bo1zm-wine-server/home/server.in
printf 'quit\n'       > /opt/bo1zm-wine-server/home/server.in
```

Use one of the two service units at a time, not both against the same port and
home. The console socket/service pair keeps the FIFO open across short-lived
`printf > fifo` writers; with plain `StandardInput=file:<fifo>` send one
command after starting the unit to unblock the FIFO open, as described in
`docs/server/wine/README.md`.

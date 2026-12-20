# Linux dedicated server

There is no native Linux build or separate dedicated executable. Linux
dedicated servers run the Windows `BO1Zombies.exe` under Wine with
`+set dedicated 1`.

See `docs/server/wine/README.md` for the canonical Linux dedicated server
guide (packages, Wine prefix, filesystem layout, exact command, systemd units
and console input) and `examples/wine/server/` for the deployed units.

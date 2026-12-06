#!/usr/bin/env bash
# Task 72: one Linux dedicated server for the 10-player soak harness.
#
# The harness starts this through wsl.exe with stdin connected to a pipe, so the
# server's Sys_ConsoleInput reads "status" / "quit" exactly as in
# tools/wsl-run-dedicated.sh. Unlike that script, the run directory and fs_h are
# selectable, the map and port are arguments, and the pid file records the exec'd
# server's pid so the Windows side can sample /proc and stop it.
#
#   BO1_RUN_DIR=/home/x/bo1-run-t72 \
#   BO1_HOME_DIR=/mnt/c/.../home BO1_RUN_LOG=/mnt/c/.../server-stdout.log \
#   BO1_PID_FILE=/mnt/c/.../server.pid \
#   tools/wsl-soak-server.sh <map> <port> <maxclients>
#
# Env: BO1_SRC, BO1_GAME_DATA, BO1_BIN (same defaults as wsl-run-dedicated.sh).
set -euo pipefail

MAP="${1:?map}"
PORT="${2:?port}"
MAXCLIENTS="${3:?maxclients}"

SRC="${BO1_SRC:-/mnt/c/dev/projects/github/bo1zm10}"
GAME="${BO1_GAME_DATA:-/mnt/c/dev/projects/github/pluto_t5_full_game}"
RUN="${BO1_RUN_DIR:?BO1_RUN_DIR}"
HOME_DIR="${BO1_HOME_DIR:?BO1_HOME_DIR}"
BIN="${BO1_BIN:-$HOME/build/bo1zm10-linux/bo1zombies_dedicated}"
LOG="${BO1_RUN_LOG:?BO1_RUN_LOG}"
PID_FILE="${BO1_PID_FILE:?BO1_PID_FILE}"

if [ ! -x "$BIN" ]; then
    echo "server not built: $BIN" >&2
    exit 2
fi
if [ ! -d "$GAME/main" ] || [ ! -d "$GAME/zone" ]; then
    echo "game data not found under $GAME (set BO1_GAME_DATA)" >&2
    exit 3
fi
if [ ! -f "$HOME_DIR/main/dedicated.cfg" ]; then
    echo "dedicated.cfg missing: $HOME_DIR/main/dedicated.cfg" >&2
    exit 4
fi

mkdir -p "$RUN" "$HOME_DIR/main" "$(dirname "$LOG")"
ln -sfn "$GAME/main" "$RUN/main"
ln -sfn "$GAME/zone" "$RUN/zone"
ln -sfn "$GAME/binkw32.dll" "$RUN/binkw32.dll"
ln -sfn "$GAME/localization.txt" "$RUN/localization.txt"
ln -sfn "$SRC/mods" "$RUN/mods"

cd "$RUN"
echo $$ > "$PID_FILE"

# Pentagon's 955 live map entities exceed the retail 1022 networked limit with ten
# player slots; its eleven-bit range needs maxactors > 32 plus netents. Both the
# server and the pure clients must use it (the client parses 11-bit entity numbers).
EXTRA=()
if [ "$MAP" = "zombie_pentagon" ]; then
    EXTRA=(+set bo1_mod_maxactors 64 +set bo1_mod_netents 1)
fi

# bo1_assert_nonfatal: the skeleton/trace NaN asserts are non-fatal in the Linux
# server (docs/task70-linux-dedicated.md); without the token a joined game could
# stop in the assert handler. ">" truncates the per-run stdout log.
exec "$BIN" bo1_assert_nonfatal \
    +set fs_b "$RUN" \
    +set fs_h "$HOME_DIR" \
    +set fs_cdpath "$GAME" \
    +set fs_mods "kbcoop task8shots" \
    +set bo1_mod_scriptvars 2 \
    "${EXTRA[@]}" \
    +set net_ip 0.0.0.0 \
    +set net_port "$PORT" \
    +set sv_maxclients "$MAXCLIENTS" \
    +exec dedicated.cfg \
    +devmap "$MAP" > "$LOG" 2>&1

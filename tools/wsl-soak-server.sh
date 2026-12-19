#!/usr/bin/env bash
# Task 72: one Linux dedicated server for the 10-player soak harness.
#
# The harness starts this through wsl.exe with stdin connected to a pipe, so the
# server's Sys_ConsoleInput reads "status" / "quit" exactly as in
# tools/wsl-run-dedicated.sh. Unlike that script, the run directory and fs_homepath are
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

# bo1_assert_nonfatal: the skeleton/trace NaN asserts are non-fatal in the Linux
# server (docs/task70-linux-dedicated.md); without the token a joined game could
# stop in the assert handler. ">" truncates the per-run stdout log.
#
# Task 73: the headed lobby uses the task8shots strict expected-player gate
# (+set bo1_strict_wait 1). The mod's spawn function then waits for the live
# bo1_roundminplayers / the retail all_players_connected flag; the harness sets
# bo1_roundminplayers to Players+1 after the map loads and lowers it to Players
# only after every client has its god-on line, so no zombie can spawn before
# every player is protected. The dvar must be a command-line +set (a plain set
# in dedicated.cfg is too early for the mod, like task8_probe_ms).
# Task 73/74: the server-side test client (bo1_testclient + knife) only
# registers when Sys_IsHeadless() is true; the dedicated target is windowless
# but the dvar is separate. The headed harness sets BO1_HEADLESS=1 for its
# death-path run and 0 for the plain soaks.
HEADLESS="${BO1_HEADLESS:-0}"
exec "$BIN" bo1_assert_nonfatal \
    +set bo1_headless "$HEADLESS" \
    +set bo1_strict_wait 1 \
    +set fs_basepath "$RUN" \
    +set fs_homepath "$HOME_DIR" \
    +set fs_cdpath "$GAME" \
    +set fs_mods kbcoop,task8shots \
    +set bo1_mod_scriptvars 2 \
    +set task8_probe_ms 250 \
    +set net_ip 0.0.0.0 \
    +set net_port "$PORT" \
    +set sv_maxclients "$MAXCLIENTS" \
    +exec dedicated.cfg \
    +devmap "$MAP" > "$LOG" 2>&1

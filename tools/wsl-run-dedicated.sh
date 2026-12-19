#!/usr/bin/env bash
# Task 70: prepare the WSL run directory and start the Linux dedicated server.
#
# The run directory (~/bo1-run) contains only symlinks to the game data, the repo
# mods and the executable. fs_homepath (~/.bo1zm10) holds the config and logs.
#
# Foreground (default, stdin is the console/pipe):
#   tools/wsl-run-dedicated.sh
#   printf 'status\nquit\n' | tools/wsl-run-dedicated.sh
#
# FIFO mode (background, for scripts and the client-join test):
#   BO1_FIFO=1 tools/wsl-run-dedicated.sh
#   echo status > /tmp/bo1-server.in
#   echo quit   > /tmp/bo1-server.in
set -euo pipefail

SRC="${BO1_SRC:-/mnt/c/dev/projects/github/bo1zm10}"
GAME="${BO1_GAME_DATA:-/mnt/c/dev/projects/github/pluto_t5_full_game}"
RUN="${BO1_RUN_DIR:-$HOME/bo1-run}"
HOME_DIR="${BO1_HOME_DIR:-$HOME/.bo1zm10}"
BIN="${BO1_BIN:-$HOME/build/bo1zm10-linux/bo1zombies_dedicated}"
PORT="${BO1_PORT:-29000}"
FIFO="${BO1_FIFO_PATH:-/tmp/bo1-server.in}"
LOG="${BO1_RUN_LOG:-$HOME/build/bo1zm10-linux/run.log}"

if [ ! -x "$BIN" ]; then
    echo "server not built: $BIN" >&2
    echo "run tools/wsl-build-dedicated.sh first (or set BO1_BIN)" >&2
    exit 2
fi
if [ ! -d "$GAME/main" ] || [ ! -d "$GAME/zone" ]; then
    echo "game data not found under $GAME (set BO1_GAME_DATA)" >&2
    exit 3
fi

mkdir -p "$RUN" "$HOME_DIR/main" "$(dirname "$LOG")"
ln -sfn "$GAME/main" "$RUN/main"
ln -sfn "$GAME/zone" "$RUN/zone"
ln -sfn "$GAME/binkw32.dll" "$RUN/binkw32.dll"
ln -sfn "$GAME/localization.txt" "$RUN/localization.txt"
ln -sfn "$SRC/mods" "$RUN/mods"

if [ ! -f "$HOME_DIR/main/dedicated.cfg" ]; then
    cp "$SRC/dist/linux/dedicated.cfg" "$HOME_DIR/main/dedicated.cfg"
fi

cd "$RUN"
# The zombie/skeleton NaN asserts are non-fatal in the server (linux_main.cpp
# turns this command-line token into g_bo1AssertNonFatal). Without it the first
# AI frame in a joined game would break into the headless assert handler.
COMMON=(
    bo1_assert_nonfatal
    +set fs_basepath "$RUN"
    +set fs_homepath "$HOME_DIR"
    +set fs_cdpath "$GAME"
    +set fs_mods kbcoop,task8shots
    +set net_ip 0.0.0.0
    +set net_port "$PORT"
    +set sv_maxclients 4
    +set com_maxclients 4
    +set logfile 2
    +exec dedicated.cfg
    +devmap zombie_theater
)

if [ "${BO1_FIFO:-0}" = "1" ]; then
    rm -f "$FIFO"
    mkfifo "$FIFO"
    # Holder keeps the write end open so the server does not see EOF.
    ( sleep 86400 > "$FIFO" ) &
    holder=$!
    "$BIN" "${COMMON[@]}" > "$LOG" 2>&1 < "$FIFO" &
    server=$!
    echo "server pid $server (holder $holder)"
    echo "stdin fifo $FIFO"
    echo "log $LOG"
    echo "send: echo status > $FIFO"
    echo "stop: echo quit > $FIFO"
    echo "$server" > "$HOME/build/bo1zm10-linux/run.pid"
    echo "$holder" > "$HOME/build/bo1zm10-linux/run-holder.pid"
    exit 0
fi

set +e
"$BIN" "${COMMON[@]}" "$@" 2>&1 | tee "$LOG"
exit "${PIPESTATUS[0]}"

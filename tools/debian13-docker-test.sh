#!/usr/bin/env bash
# Task 71: build and run the 32-bit Linux dedicated server on Debian 13 (trixie)
# inside Docker, without touching the host distro and without copying game data.
#
# Run from a WSL shell (the Docker daemon lives inside WSL and is root-owned on
# this machine):
#
#   sudo /mnt/c/dev/projects/github/bo1zm10/tools/debian13-docker-test.sh
#
# Overrides:
#   BO1_SRC=/mnt/c/dev/projects/github/bo1zm10
#   BO1_GAME_DATA=/mnt/c/dev/projects/github/pluto_t5_full_game
#   BO1_MODS=/mnt/c/dev/projects/github/bo1zm10/mods
#   BO1_DEB13_IMAGE=debian:13
#   BO1_DEB13_VOLUME=bo1zm10-deb13-build
#   BO1_DEB13_LOGS=/tmp/bo1zm10-deb13-logs   (host dir mounted at /logs)
#
# The repo is mounted at /src, the retail data read-only at /game, the repo mods
# read-only at /mods and a named volume at /build. The run directory inside the
# container is a symlink farm, so no game file is copied. The build volume makes
# a second run incremental; apt runs again because the container is --rm.
#
# Exit codes: 0 = every check passed, 1 = a check failed, 2 = setup problem.
set -uo pipefail

# ---------------------------------------------------------------------------
# Inside the container
# ---------------------------------------------------------------------------
if [ "${1:-}" = "--inside" ]; then
    set -euo pipefail

    FAILS=0
    pass() { printf 'PASS: %s\n' "$*"; }
    fail() { printf 'FAIL: %s\n' "$*"; FAILS=$((FAILS + 1)); }

    trap 'rc=$?; printf "FAIL: inside step failed (line %s, exit %s): %s\n" "$LINENO" "$rc" "$BASH_COMMAND"; exit "$rc"' ERR

    mkdir -p /logs
    . /etc/os-release
    echo "container: ${PRETTY_NAME:-unknown} ($(dpkg --print-architecture))"
    echo "kernel: $(uname -r)"
    echo "cpus: $(nproc)"

    # ----- Debian 13 packages (i386 multiarch) -----
    echo "apt: enabling i386 and installing the build dependencies"
    dpkg --add-architecture i386
    apt-get update >/logs/apt.log 2>&1
    apt-get install -y \
        build-essential gcc-multilib g++-multilib libc6-dev-i386 \
        libssl-dev:i386 zlib1g-dev:i386 cmake ninja-build ca-certificates \
        rsync git file binutils pkg-config >>/logs/apt.log 2>&1
    if dpkg-query -W -f='${Status}' libstdc++6:i386 2>/dev/null | grep -q 'install ok installed'; then
        pass "libstdc++6:i386 present"
    else
        # Debian 13 pulls every other i386 runtime through libssl/zlib, but the
        # C++ runtime is only a build-time lib32 package. The server links
        # libstdc++.so.6, so install it explicitly if apt did not.
        echo "apt: installing libstdc++6:i386 (runtime dependency of the server)"
        apt-get install -y libstdc++6:i386 >>/logs/apt.log 2>&1
        pass "libstdc++6:i386 installed"
    fi
    {
        echo "gcc: $(gcc --version | head -1)"
        echo "cmake: $(cmake --version | head -1)"
        echo "ninja: $(ninja --version)"
    } | tee /logs/toolchain.txt

    # ----- configure + build -----
    # The repo is a bind mount owned by the WSL user; the container runs as
    # root, so git would refuse the work tree without this exception.
    git config --global --add safe.directory /src

    echo "cmake: configuring /build (Ninja, Release, cmake/linux-i386.cmake)"
    if ! cmake -S /src -B /build -G Ninja \
        -DCMAKE_BUILD_TYPE=Release \
        -DCMAKE_TOOLCHAIN_FILE=cmake/linux-i386.cmake \
        >/logs/configure.log 2>&1; then
        tail -40 /logs/configure.log
        fail "cmake configure"
        exit 1
    fi
    pass "cmake configure"
    grep -E 'CURL_CA_BUNDLE|CA bundle' /build/CMakeCache.txt | tee /logs/ca-cache.txt || true

    echo "cmake: building bo1zombies_dedicated"
    if ! cmake --build /build -j "$(nproc)" --target bo1zombies_dedicated \
        >/logs/build.log 2>&1; then
        tail -60 /logs/build.log
        fail "cmake build"
        exit 1
    fi
    tail -3 /logs/build.log
    pass "cmake build"

    BIN=/build/bo1zombies_dedicated
    [ -x "$BIN" ] && pass "artifact exists: $BIN" || fail "artifact missing: $BIN"

    # ----- binary checks -----
    file "$BIN" | tee /logs/binary.txt
    if file "$BIN" | grep -q 'ELF 32-bit'; then
        pass "ELF 32-bit"
    else
        fail "binary is not ELF 32-bit"
    fi

    ldd "$BIN" | tee -a /logs/binary.txt
    if ldd "$BIN" | grep -q 'not found'; then
        fail "ldd reports missing libraries"
    else
        pass "ldd resolves every library"
    fi
    if ldd "$BIN" | grep -Eq 'libX11|libGL|libEGL|libGLX|libSDL|libopenal|libasound'; then
        fail "ldd links a renderer/audio/X11 library"
    else
        pass "ldd has no X11/GL/audio library"
    fi

    # Task 71: the CA bundle must be baked into the static libcurl.
    if grep -aq '/etc/ssl/certs/ca-certificates.crt' "$BIN"; then
        pass "CA bundle path is in the binary"
    else
        fail "CA bundle path is missing from the binary"
    fi

    # ----- symlink-farm run (no game file is copied) -----
    RUN=/tmp/bo1-run
    rm -rf "$RUN"
    mkdir -p "$RUN/home/main"
    ln -s /game/main "$RUN/main"
    ln -s /game/zone "$RUN/zone"
    ln -s /game/binkw32.dll "$RUN/binkw32.dll"
    ln -s /game/localization.txt "$RUN/localization.txt"
    ln -s /mods "$RUN/mods"
    cp /src/dist/linux/dedicated.cfg "$RUN/home/main/dedicated.cfg"

    echo "run: starting the server on port 29100 (stdin FIFO)"
    mkfifo "$RUN/in"
    ( sleep 900 >"$RUN/in" ) &
    holder=$!
    (
        cd "$RUN"
        exec "$BIN" \
            bo1_assert_nonfatal \
            +set fs_b "$RUN" \
            +set fs_h "$RUN/home" \
            +set fs_cdpath /game \
            +set fs_mods "kbcoop task8shots" \
            +set net_ip 0.0.0.0 \
            +set net_port 29100 \
            +set sv_maxclients 4 \
            +set com_maxclients 4 \
            +set logfile 2 \
            +exec dedicated.cfg \
            +devmap zombie_theater \
            <"$RUN/in" >/logs/server.log 2>&1
    ) &
    server=$!

    loaded=0
    for _ in $(seq 1 240); do
        if grep -q "Loaded fastfile 'zombie_theater'" /logs/server.log 2>/dev/null; then
            loaded=1
            break
        fi
        kill -0 "$server" 2>/dev/null || break
        sleep 1
    done
    if [ "$loaded" = 1 ]; then
        pass "map load zombie_theater"
    else
        fail "map load zombie_theater"
    fi

    if [ "$loaded" = 1 ]; then
        printf 'status\n' >"$RUN/in"
        sleep 3
        if grep -q 'map: zombie_theater' /logs/server.log; then
            pass "status reports map: zombie_theater"
        else
            fail "status does not report map: zombie_theater"
        fi

        beat=0
        for _ in $(seq 1 60); do
            if grep -Eq 'bo1_master: https://master\.bo1zm\.one\.pl/heartbeat HTTP 2[0-9][0-9] ok' /logs/server.log; then
                beat=1
                break
            fi
            kill -0 "$server" 2>/dev/null || break
            sleep 1
        done
        if [ "$beat" = 1 ]; then
            pass "master heartbeat 2xx"
        else
            fail "master heartbeat 2xx"
        fi
    fi

    printf 'quit\n' >"$RUN/in"
    rc=1
    for _ in $(seq 1 60); do
        if ! kill -0 "$server" 2>/dev/null; then
            rc=0
            wait "$server" || rc=$?
            break
        fi
        sleep 1
    done
    if kill -0 "$server" 2>/dev/null; then
        fail "server did not exit 60 s after quit"
        kill -9 "$server" 2>/dev/null || true
    elif [ "$rc" = 0 ]; then
        pass "server exit 0 on quit"
    else
        fail "server exit $rc on quit"
    fi
    kill "$holder" 2>/dev/null || true

    grep -Eq 'bo1_master: https://master\.bo1zm\.one\.pl/heartbeat HTTP 2[0-9][0-9] ok' /logs/server.log \
        && pass "heartbeat line: $(grep -E 'bo1_master: https://master\.bo1zm\.one\.pl/heartbeat HTTP 2[0-9][0-9] ok' /logs/server.log | tail -1)" \
        || fail "no heartbeat success line"

    if grep -q 'unable to get local issuer certificate' /logs/server.log; then
        fail "TLS error: unable to get local issuer certificate"
    else
        pass "no local issuer certificate error"
    fi
    if grep -q 'Com_ERROR' /logs/server.log; then
        fail "Com_ERROR in the server log"
        grep -n 'Com_ERROR' /logs/server.log | head -5
    else
        pass "no Com_ERROR"
    fi

    # Keep the engine log next to the console log; the engine writes it to fs_h.
    if [ -f "$RUN/home/main/console_mp.log" ]; then
        cp "$RUN/home/main/console_mp.log" /logs/console_mp.log
    fi
    echo
    echo "server log tail:"
    tail -8 /logs/server.log
    echo
    if [ "$FAILS" -eq 0 ]; then
        echo "PASS: Debian 13 Docker test (all checks)"
        exit 0
    fi
    echo "FAIL: Debian 13 Docker test ($FAILS failed check(s))"
    exit 1
fi

# ---------------------------------------------------------------------------
# Host side (WSL)
# ---------------------------------------------------------------------------
SRC="${BO1_SRC:-/mnt/c/dev/projects/github/bo1zm10}"
GAME="${BO1_GAME_DATA:-/mnt/c/dev/projects/github/pluto_t5_full_game}"
MODS="${BO1_MODS:-$SRC/mods}"
IMAGE="${BO1_DEB13_IMAGE:-debian:13}"
VOLUME="${BO1_DEB13_VOLUME:-bo1zm10-deb13-build}"
LOGDIR="${BO1_DEB13_LOGS:-/tmp/bo1zm10-deb13-logs}"

for path in "$SRC/CMakeLists.txt" "$SRC/libs/curl/CMakeLists.txt" "$SRC/dist/linux/dedicated.cfg"; do
    if [ ! -f "$path" ]; then
        echo "FAIL: not found: $path (set BO1_SRC)"
        exit 2
    fi
done
for path in "$GAME/main" "$GAME/zone" "$MODS"; do
    if [ ! -d "$path" ]; then
        echo "FAIL: not found: $path (set BO1_GAME_DATA / BO1_MODS)"
        exit 2
    fi
done

if ! docker info >/dev/null 2>&1; then
    if [ "$(id -u)" -ne 0 ]; then
        echo "FAIL: docker is not reachable for user $(id -un)."
        echo "      On this machine the WSL daemon is root-owned; re-run as root:"
        echo "      sudo $0"
        exit 2
    fi
    echo "docker: daemon not running, starting dockerd (log /tmp/dockerd.log)"
    nohup dockerd >/tmp/dockerd.log 2>&1 &
    for _ in $(seq 1 30); do
        docker info >/dev/null 2>&1 && break
        sleep 1
    done
    if ! docker info >/dev/null 2>&1; then
        echo "FAIL: dockerd did not start in 30 s; tail of /tmp/dockerd.log:"
        tail -20 /tmp/dockerd.log
        exit 2
    fi
fi
echo "docker: $(docker info --format '{{.ServerVersion}}')"

if ! docker image inspect "$IMAGE" >/dev/null 2>&1; then
    echo "docker: pulling $IMAGE"
    docker pull "$IMAGE" || { echo "FAIL: could not pull $IMAGE"; exit 2; }
fi
echo "image: $IMAGE ($(docker image inspect "$IMAGE" --format '{{.Id}}' | cut -c1-19))"

mkdir -p "$LOGDIR"
chmod 777 "$LOGDIR" 2>/dev/null || true
echo "logs: $LOGDIR"

echo "docker: starting the Debian 13 test container"
docker run --rm \
    -v "$SRC:/src" \
    -v "$GAME:/game:ro" \
    -v "$MODS:/mods:ro" \
    -v "$VOLUME:/build" \
    -v "$LOGDIR:/logs" \
    "$IMAGE" \
    bash /src/tools/debian13-docker-test.sh --inside
rc=$?
if [ "$rc" -eq 0 ]; then
    echo "PASS: Debian 13 Docker run (container exit 0)"
else
    echo "FAIL: Debian 13 Docker run (container exit $rc)"
fi
echo "logs kept in $LOGDIR"
exit "$rc"

#!/usr/bin/env bash
# Task 70: build the 32-bit Linux dedicated server under WSL.
#
# Source of truth: the Windows checkout (default /mnt/c/dev/projects/github/bo1zm10).
# The build uses an ext4 mirror (~/src/bo1zm10), objects in ~/build/bo1zm10-linux,
# and installs the binary into dist/linux/. No game file is copied and rsync never
# uses --delete.
#
# Requirements (Ubuntu 24.04): see COMPILING.md, "Linux dedicated server".
set -euo pipefail

SRC="${BO1_SRC:-/mnt/c/dev/projects/github/bo1zm10}"
MIRROR="${BO1_LINUX_SRC:-$HOME/src/bo1zm10}"
BUILD="${BO1_LINUX_BUILD:-$HOME/build/bo1zm10-linux}"
JOBS="${BO1_LINUX_JOBS:-11}"
DIST="$SRC/dist/linux"

if [ ! -d "$SRC" ]; then
    echo "source not found: $SRC (set BO1_SRC)" >&2
    exit 2
fi
if [ ! -f "$SRC/libs/curl/CMakeLists.txt" ]; then
    echo "libs/curl is empty: run 'git submodule update --init libs/curl' in $SRC" >&2
    exit 3
fi

mkdir -p "$MIRROR" "$BUILD" "$DIST"

# Mirror the working tree to ext4. .git is linked, never copied (2.4 GB), and
# cmake/build_info.cmake still sees the real repository. dist/ is excluded: it
# holds staged game data and release archives, not source.
rsync -a \
    --exclude '/.git' \
    --exclude '/build' \
    --exclude '/build-dist' \
    --exclude '/build-*' \
    --exclude '/dist' \
    "$SRC/" "$MIRROR/"
ln -sfn "$SRC/.git" "$MIRROR/.git"

cd "$MIRROR"
cmake -S . -B "$BUILD" -G Ninja \
    -DCMAKE_BUILD_TYPE=Release \
    -DCMAKE_TOOLCHAIN_FILE=cmake/linux-i386.cmake
cmake --build "$BUILD" -j "$JOBS"

cp -f "$BUILD/bo1zombies_dedicated" "$DIST/bo1zombies_dedicated"
chmod +x "$DIST/bo1zombies_dedicated"
echo
echo "built: $DIST/bo1zombies_dedicated"
file "$DIST/bo1zombies_dedicated"

Task 70/71 - Linux 32-bit dedicated server (WSL / Debian 13)
===========================================================

bo1zombies_dedicated is the task 69 server-only executable rebuilt for
Linux x86 (32-bit) with gcc. It has no renderer, no DirectX, no X11, no
audio, no input and no local client. Windows remains the only client.

The run directory holds ONLY symlinks: main/, zone/, binkw32.dll,
localization.txt point at the retail data, mods/ points at the repo's
mods/. Nothing is copied and the retail install is never written.

Requirements (blank Ubuntu 24.04 under WSL2)
--------------------------------------------

    sudo dpkg --add-architecture i386
    sudo apt-get update
    sudo apt-get install -y build-essential gcc-multilib g++-multilib \
        libc6-dev-i386 libssl-dev:i386 zlib1g-dev:i386 \
        cmake ninja-build ca-certificates rsync git file binutils pkg-config

Debian 13 (trixie) needs the same list plus libstdc++6:i386. On Debian
the C++ multilib packages are build-time lib32 packages, so the i386
runtime the server links (libstdc++.so.6) is not pulled automatically:

    sudo apt-get install -y libstdc++6:i386

The repo's libs/curl submodule must be initialized in the Windows checkout:

    git submodule update --init libs/curl

Build (from a WSL shell)
------------------------

    /mnt/c/dev/projects/github/bo1zm10/tools/wsl-build-dedicated.sh

It rsyncs the working tree to ~/src/bo1zm10, configures a Ninja Release
build with cmake/linux-i386.cmake (-m32), builds with -j11 and installs the
binary to dist/linux/bo1zombies_dedicated. Objects stay in
~/build/bo1zm10-linux. The script never uses rsync --delete.

HTTPS: the vendored static libcurl is configured with
CURL_CA_BUNDLE=/etc/ssl/certs/ca-certificates.crt (the CMake equivalent
of autotools --with-ca-bundle), and the HTTP client also passes
CURLOPT_CAINFO=/etc/ssl/certs/ca-certificates.crt on Linux. The master
heartbeat to https://master.bo1zm.one.pl therefore verifies against the
system CA store (HTTP 204).

Debian 13 (trixie) test in Docker
---------------------------------

From a WSL shell (the Docker daemon runs inside WSL and is root-owned on
this machine):

    sudo /mnt/c/dev/projects/github/bo1zm10/tools/debian13-docker-test.sh

The script starts or reuses dockerd, then runs debian:13 with --rm and
mounts the repo at /src, the retail data read-only at /game, mods at
/mods and the named volume bo1zm10-deb13-build at /build. Inside it
adds i386, installs the packages above plus libstdc++6:i386, configures
with cmake/linux-i386.cmake, builds bo1zombies_dedicated, checks the
ELF/ldd/CA, then runs a port-29100 pipe test on a symlink farm. It
prints PASS:/FAIL: lines and exits non-zero on failure. Logs go to
/tmp/bo1zm10-deb13-logs (override with BO1_DEB13_LOGS). It copies no
game assets and a second run reuses the /build volume.

Prepare and run
---------------

    /mnt/c/dev/projects/github/bo1zm10/tools/wsl-run-dedicated.sh

The script creates ~/bo1-run with the symlinks, copies dedicated.cfg to
~/.bo1zm10/main/ when it is missing, and runs the server. The exact
copy-paste command it uses is:

    cd ~/bo1-run
    ~/build/bo1zm10-linux/bo1zombies_dedicated \
      bo1_assert_nonfatal \
      +set fs_b "$PWD" \
      +set fs_h "$HOME/.bo1zm10" \
      +set fs_cdpath /mnt/c/dev/projects/github/pluto_t5_full_game \
      +set fs_mods "kbcoop task8shots" \
      +set net_ip 0.0.0.0 \
      +set net_port 29000 \
      +set sv_maxclients 4 \
      +set com_maxclients 4 \
      +set logfile 2 \
      +exec dedicated.cfg \
      +devmap zombie_theater

Replace the fs_cdpath path if the retail data lives elsewhere. The config
is read from ~/.bo1zm10/main/dedicated.cfg; copy dist/linux/dedicated.cfg
there if you want the defaults back.

Stdin commands
--------------

The server reads stdin with select(), so a pipe, FIFO or SSH session works:

    status          print the server state (players, port, map)
    map_restart     reload the current map
    quit            shut down cleanly (exit 0)

With BO1_FIFO=1 the run script starts the server in the background and
keeps a writer open on /tmp/bo1-server.in:

    BO1_FIFO=1 tools/wsl-run-dedicated.sh
    echo status > /tmp/bo1-server.in
    echo quit   > /tmp/bo1-server.in

Without the FIFO, stop it with Ctrl-C (SIGINT) or `quit` on stdin. Ctrl-C
is an immediate process end; use `quit` for the clean shutdown.

Windows client
--------------

The client must be built from the same tree/commit as the server. Task 70
changed the Huffman tie-break in src/qcommon/huffman.cpp because MSVC's
qsort and glibc's qsort built different Huffman trees; an older client
binary desyncs the gamestate with
"CL_ParseGamestate: bad command byte". Rebuild build-dist\Release\BO1Zombies.exe
from this branch, then launch it with:

    +set bo1_zombies 1 +set bo1_pureclient 1 +set bo1_assert_nonfatal 1
    +set r_fullscreen 0
    +set fs_b "C:\dev\projects\github\bo1zm10\build-dist\Release"
    +set fs_h "%TEMP%\bo1z-client-home"
    +set fs_cdpath "C:\dev\projects\github\pluto_t5_full_game"
    +set fs_mods "kbcoop task8shots"
    +set net_ip 0.0.0.0
    +wait 300 +connect <server-ip>:29000

Status: green. A headed Windows client joined this server at
172.26.182.37:29000, completed `CL_InitCGame` in 19 s, reached
CA_ACTIVE (the client log shows `conn=10 hud=1`), stayed in the world for
more than 60 s, and was captured in-game. The Linux server stayed up with
`status` -> `map: zombie_theater`, no `Com_ERROR` and no crash. The full
evidence, the exact log lines and the root cause of the last blocker are in
docs/task70-linux-dedicated.md.

Zombie AI: the pmove and actor-think crashes are fixed. The server still
logs the animation NaN asserts from dobj_skel.cpp / cm_trace.cpp; they are
non-fatal with the `bo1_assert_nonfatal` command-line token (the run script
and the command above include it). `ai_disableSpawn` is a game dvar; set it
from the console after the map exists (a `+set` on the command line asserts
before the dvar is registered), not before.

WSL2 networking (NAT)
---------------------

The server binds 0.0.0.0; use the WSL address from `wsl -e hostname -I`
(e.g. 172.26.182.37:29000). In the default WSL2 NAT mode UDP to
127.0.0.1/localhost is not forwarded into the WSL VM, so a client on
Windows must connect to the WSL eth0 address. The Windows firewall (and
the Windows 11 Hyper-V firewall for WSL) must allow inbound UDP 29000.
A client command line also needs `+set net_ip 0.0.0.0`; the retail
default binds the client's UDP socket to localhost, which cannot send to
the WSL address.

Crash evidence
--------------

The Windows crash reporter/minidump and the R2 upload are not part of the
Linux build. Use the kernel core dump instead:

    ulimit -c unlimited
    sudo sysctl -w kernel.core_pattern=/tmp/core.%e.%p
    # reproduce, then:
    coredumpctl list
    coredumpctl gdb <pid>

With systemd-coredump the `coredumpctl` line above works; the core is also
in /var/lib/systemd/coredump. The server binary has -g debug info.

Logs
----

    ~/.bo1zm10/main/console_mp.log   engine log (logfile 2)
    ~/build/bo1zm10-linux/run.log    stdout when started with the run script
    /tmp/bo1-server.in               stdin FIFO in BO1_FIFO=1 mode

Known limitations
-----------------

- The client binary must match this branch (Huffman tie-break change).
- The master heartbeat verifies against the system CA bundle and succeeds
  (HTTP 204 from https://master.bo1zm.one.pl/heartbeat in both the WSL
  Ubuntu and the Debian 13 Docker runs). It is still non-fatal: the LAN
  join does not depend on it.
- Debian 13's libssl3t64 links libzstd1, so the i386 runtime also needs
  libzstd1:i386; apt installs it with libssl-dev:i386. Ubuntu's OpenSSL
  does not add that dependency.
- No Linux client, no renderer, no X11, no 64-bit build.
- Do not run two Windows game sets against the same WSL server while a
  task 69/70 test is in progress; one client is the acceptance case.

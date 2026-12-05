# Task 71 - Linux curl CA bundle + Debian 13 build and run

**Status: DONE (2026-12-05).** The vendored static libcurl now carries
`/etc/ssl/certs/ca-certificates.crt` as its CA bundle, the Linux HTTP client
sets the same path at run time, and the master heartbeat is accepted
(`HTTP 204 ok`) under both Ubuntu 24.04 WSL and Debian 13 (trixie, 13.8) in
Docker. The Debian 13 container configures, builds, runs `zombie_theater`,
answers `status`, sends the heartbeat and exits 0 on `quit`.

Branch `69-70-dedicated-server`, based on task 70 (`e4cef2c`). Nothing was
pushed. Windows keeps Schannel and its curl configuration did not change.

## Problem

Task 70's server log showed the master heartbeat failing while LAN hosting
worked:

```
bo1_master: https://master.bo1zm.one.pl/heartbeat failed: SSL peer certificate or SSH remote key was not OK: unable to get local issuer certificate
```

The Linux libcurl is built static with OpenSSL by
`cmake/linux_dedicated.cmake` (`CURL_USE_OPENSSL ON`, `CURL_ZLIB ON`, no
Schannel). A static curl does not read OpenSSL's compiled-in default store
unless it is configured with one, and the CMake build had no
`CURL_CA_BUNDLE`; the system `curl` trusted the same URL, so the CA store was
fine and only the vendored library lacked the path.

## Fix

| file | change | why |
|---|---|---|
| `cmake/linux_dedicated.cmake` | `set(CURL_CA_BUNDLE "/etc/ssl/certs/ca-certificates.crt" CACHE STRING "CA bundle (autotools --with-ca-bundle)" FORCE)` next to the other curl options | bakes the trust file into the static libcurl; `FORCE` keeps a stale cache from dropping it |
| `src/qcommon/bo1_http.cpp` | inside `Bo1_Http_Perform`, `#ifdef BO1_LINUX` sets `CURLOPT_CAINFO` to the same absolute path beside `CURLOPT_SSL_VERIFYPEER`/`VERIFYHOST` | belt and braces: a future libcurl built without the baked path still verifies; Windows keeps Schannel's system store and compiles none of this |

`CMakeLists.txt` (the Windows curl block, Schannel) was not touched.
`BO1_LINUX` is defined only by the `bo1zombies_dedicated` Linux target, so the
new `CURLOPT_CAINFO` line is not in the Windows builds.

## Bake verification

Ubuntu WSL build directory:

```
~/build/bo1zm10-linux/libs/curl/lib/curl_config.h:
#define CURL_CA_BUNDLE "/etc/ssl/certs/ca-certificates.crt"

grep -a -c '/etc/ssl/certs/ca-certificates.crt' libs/curl/lib/libcurl.a
3
strings -a libs/curl/lib/libcurl.a | grep ...   -> the path
grep -a -o '/etc/ssl/certs/ca-certificates.crt' bo1zombies_dedicated
/etc/ssl/certs/ca-certificates.crt
```

Inside the Debian 13 container the same value is in the build cache and in
the binary:

```
CURL_CA_BUNDLE:STRING=/etc/ssl/certs/ca-certificates.crt
PASS: CA bundle path is in the binary
```

## Ubuntu 24.04 WSL

Build: `tools/wsl-build-dedicated.sh`, gcc 13.3.0, Ninja `[983/983]`,
configure and build exit 0.

```
ELF 32-bit LSB pie executable, Intel 80386, version 1 (GNU/Linux),
dynamically linked, interpreter /lib/ld-linux.so.2, BuildID[sha1]=99c0543d...,
for GNU/Linux 3.2.0, with debug_info, not stripped
```

Run: `tools/wsl-run-dedicated.sh +set bo1_autoquit 30000` with a `status`
line on stdin, exit 0. The heartbeat and map lines:

```
bo1_master: heartbeat '0.0.0.0:29000' 'BlackOpsZombie' 'zombie_theater' 'zom' 0/4 pw 0 -> 1 url(s), 56 us (frame 11258 ms)
bo1_http: libcurl/8.13.0-DEV OpenSSL/3.0.13 zlib/1.2.3 ready (static)
bo1_master: https://master.bo1zm.one.pl/heartbeat HTTP 204 ok
bo1_autoquit: 30000 ms after init; sv_running 1, mapname 'zombie_theater', level.time 34950. Quitting.
Loaded fastfile 'zombie_theater' in 732ms (14ms waiting)
```

`HTTP 204 ok` is the master's answer; there is no
`unable to get local issuer certificate` and no `Com_ERROR` in the log.

## Debian 13 (trixie) in Docker

`tools/debian13-docker-test.sh` is the host wrapper and the in-container
test in one file. From WSL:

```
sudo /mnt/c/dev/projects/github/bo1zm10/tools/debian13-docker-test.sh
```

It reuses a running dockerd or starts one (the daemon needs root in this WSL),
pulls `debian:13` only when missing, and runs it with `--rm`:

| mount | purpose |
|---|---|
| `/mnt/c/dev/projects/github/bo1zm10:/src` | repo (curl submodule, `cmake/linux-i386.cmake`, `dist/linux/dedicated.cfg`) |
| `/mnt/c/dev/projects/github/pluto_t5_full_game:/game:ro` | retail data, read-only |
| `/mnt/c/dev/projects/github/bo1zm10/mods:/mods:ro` | repo mods, read-only |
| `bo1zm10-deb13-build:/build` | named volume, so a repeat run is incremental |

Inside: `dpkg --add-architecture i386`, `apt-get update`, then
`build-essential gcc-multilib g++-multilib libc6-dev-i386 libssl-dev:i386
zlib1g-dev:i386 cmake ninja-build ca-certificates rsync git file binutils
pkg-config`, configure with `-G Ninja -DCMAKE_BUILD_TYPE=Release
-DCMAKE_TOOLCHAIN_FILE=cmake/linux-i386.cmake`, build the
`bo1zombies_dedicated` target, check `file`/`ldd`/the CA path, create a
symlink farm in `/tmp/bo1-run`, and run a port-29100 FIFO test.

Debian package differences from the task list:

| package | reason |
|---|---|
| `libstdc++6:i386` | Debian's `g++-multilib` installs the build-time `lib32stdc++`, not the i386 runtime `libstdc++.so.6` the server links. The script checks `dpkg-query` and installs it when missing. The task-70 Ubuntu image already had the i386 runtime (its binary runs), but a blank Ubuntu following only the old list may not. |
| `libzstd1:i386` | not requested explicitly: Debian 13's `libssl3t64` depends on `libzstd1`, so `libssl-dev:i386` pulls it. Ubuntu OpenSSL 3.0 does not, which is why the WSL `ldd` has no libzstd. |
| `ca-certificates` | the path baked into libcurl must exist in the container. |

Toolchain: Debian GNU/Linux 13 (trixie), `/etc/debian_version` 13.8, gcc
14.2.0, CMake 3.31.6, Ninja 1.12.1, image
`sha256:3cda3ca472ce45507a5109c6a3907093e24d9ae67d55954c9a07a45665dafba2`.

Configure and build (`[982/982]`, exit 0; Ubuntu's CMake/Ninja generated
one more edge, both builds completed and linked):

```
PASS: cmake configure
PASS: cmake build
```

Artifact:

```
/build/bo1zombies_dedicated: ELF 32-bit LSB pie executable, Intel i386,
version 1 (GNU/Linux), dynamically linked, interpreter /lib/ld-linux.so.2,
BuildID[sha1]=22f1e7cd..., for GNU/Linux 3.2.0, with debug_info, not stripped
```

`ldd` (all resolved, no X11/GL/audio):

```
linux-gate.so.1
libssl.so.3 => /lib/i386-linux-gnu/libssl.so.3
libcrypto.so.3 => /lib/i386-linux-gnu/libcrypto.so.3
libz.so.1 => /lib/i386-linux-gnu/libz.so.1
libstdc++.so.6 => /lib/i386-linux-gnu/libstdc++.so.6
libm.so.6 => /lib/i386-linux-gnu/libm.so.6
libgcc_s.so.1 => /lib/i386-linux-gnu/libgcc_s.so.1
libc.so.6 => /lib/i386-linux-gnu/libc.so.6
libzstd.so.1 => /lib/i386-linux-gnu/libzstd.so.1   (via Debian OpenSSL)
/lib/ld-linux.so.2
```

Run (`+exec dedicated.cfg +devmap zombie_theater`, port 29100, `quit` on the
FIFO after the map and the heartbeat):

```
PASS: map load zombie_theater
PASS: status reports map: zombie_theater
PASS: master heartbeat 2xx
PASS: server exit 0 on quit
PASS: heartbeat line: bo1_master: https://master.bo1zm.one.pl/heartbeat HTTP 204 ok
PASS: no local issuer certificate error
PASS: no Com_ERROR
PASS: Debian 13 Docker test (all checks)
```

The container log also has the first heartbeat record:

```
bo1_master: heartbeat '0.0.0.0:29100' 'BlackOpsZombie' 'zombie_theater' 'zom' 0/4 pw 0 -> 1 url(s), 41 us (frame 11396 ms)
bo1_master: https://master.bo1zm.one.pl/heartbeat HTTP 204 ok
```

The second `HTTP 204 ok` at line 8886 is the `down` record queued by
`SV_Shutdown` on `quit`.

The script prints `PASS:`/`FAIL:` for every check, returns the container's
exit code, and `FAIL`s on a non-2xx heartbeat, a TLS error, `Com_ERROR`, a
missing map load, a non-ELF-32 binary, X11/GL/audio in `ldd`, or a non-zero
server exit.

## Re-runnable

A repeat run with the final script on the same named volume passed end to
end (`docker-run3`): the fresh `--rm` container reinstalled the packages,
configured `/build`, rebuilt incrementally (`[1/2]` com_buildinfo,
`[2/2] Linking`) and repeated every check:

```
PASS: Debian 13 Docker test (all checks)
PASS: Debian 13 Docker run (container exit 0)
EXIT=0
```

Logs: `%TEMP%\opencode\t71\docker-run3\`, console
`docker-run3-console.log`. An intermediate `docker-run2` was aborted by
editing the script file while its bash was still reading it (the shifted
read produced `ker-test.sh: command not found` after the checks had passed
and container exit 127); it is kept only as evidence of that artifact, not
of the script.

## Windows regression

The Windows curl block in `CMakeLists.txt` is unchanged (`git diff` has no
hunk there). `build-dist\CMakeCache.txt` still has `CURL_USE_SCHANNEL:BOOL=ON`,
`CURL_USE_OPENSSL:BOOL=OFF`, `CURL_ZLIB:BOOL=OFF` and no `CURL_CA_BUNDLE`.
From an x86 VS 2022 prompt with `UseEnv=true`:

```
BO1Zombies.vcxproj -> build-dist\Release\BO1Zombies.exe                  (11,783,168 B)
bo1zombies_dedicated.vcxproj -> build-dist\Release\bo1zombies_dedicated.exe (5,142,016 B)
WIN_BUILD_EXIT=0
```

Both targets exit 0. The `bo1_http.cpp` recompile on Windows compiles the
`#else` branch only.

## Files / evidence

- Committed: `cmake/linux_dedicated.cmake`, `src/qcommon/bo1_http.cpp`,
  `tools/debian13-docker-test.sh`, `dist/linux/README.txt`,
  `COMPILING.md`, this file, the task spec result and the task registry row.
- Not committed: `dist/linux/bo1zombies_dedicated` (ignored, ELF with `-g`),
  build trees and the Docker volume.
- Logs under `%TEMP%\opencode\t71\`: `wsl-build.log`,
  `wsl-run.log`, `wsl-run2.log`, `wsl-run-console2.log`, `wsl-exit.txt`
  (`EXIT=0`), `win-build.log`, `win-build2.log` (`WIN_BUILD_EXIT=0`),
  `docker\*` (first run: `host-console.log`,
  `apt.log`, `configure.log`, `build.log`, `server.log`, `console_mp.log`,
  `binary.txt`, `ca-cache.txt`, `toolchain.txt`), `docker-run3\*`
  (repeat run) and `docker-run2-console.log` (aborted mid-edit run).
- Docker volume: `bo1zm10-deb13-build` (`docker volume rm` to start cold).

## Limitations

- The CA path is the Debian/Ubuntu multiarch bundle path. A distro that keeps
  its bundle elsewhere needs `-DCURL_CA_BUNDLE=<path>` (or an install of
  `ca-certificates`) and the runtime `CURLOPT_CAINFO` constant would still
  point at the compiled default; both are intentionally absolute.
- The heartbeat check needs DNS, outbound HTTPS and the master to answer 2xx;
  it is a live check, not a fixture.
- The Docker test is amd64 + i386 multiarch only (no arm64, no 64-bit engine).
- The container is `--rm`, so apt packages are reinstalled on every run even
  though `/build` persists.
- Windows keeps Schannel; this task changed no Windows TLS behaviour and did
  not run a Windows master heartbeat.

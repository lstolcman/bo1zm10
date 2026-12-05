# Task 71 - Linux curl CA bundle + Debian 13 build and run

Status: DONE 2026-12-05 (WSL heartbeat 204, Debian 13.8 Docker build/run all PASS, Windows build green)

Branch: `69-70-dedicated-server` (continues after task 70)

## Goal

1. The Linux dedicated server must trust HTTPS correctly: the vendored static
   libcurl must be built with a CA bundle at
   `/etc/ssl/certs/ca-certificates.crt` (the CMake equivalent of autotools
   `--with-ca-bundle=/etc/ssl/certs/ca-certificates.crt`), so the master
   heartbeat to `https://master.bo1zm.one.pl` succeeds instead of failing with
   `unable to get local issuer certificate`.
2. The Linux build must **compile and run on Debian 13 (trixie)**, proven in a
   Docker container (`debian:13`, currently 13.8), not only on Ubuntu 24.04.

The Windows build keeps Schannel and must not change.

## Evidence of the bug (task 70)

Task 70's server log shows the heartbeat attempt failing with a TLS certificate
verification error (`unable to get local issuer certificate`) while LAN hosting
works. The Linux curl is built by `cmake/linux_dedicated.cmake`
(`CURL_USE_OPENSSL ON`, `CURL_ZLIB ON`, everything else off), but no
`CURL_CA_BUNDLE` is set, so the static libcurl has no default trust file.

## Decisions

| Area | Decision |
|---|---|
| Bundle path | `/etc/ssl/certs/ca-certificates.crt` on Linux. Set `CURL_CA_BUNDLE` as a CMake cache var with FORCE in `cmake/linux_dedicated.cmake`, next to the other curl options, with a comment naming the autotools equivalent. |
| Runtime belt | Also pass `CURLOPT_CAINFO` from `src/qcommon/bo1_http.cpp` on non-Windows builds with the same absolute path, so a future curl build without the baked-in path still verifies. Keep it behind `#ifndef _WIN32` (or equivalent), Windows untouched. |
| Verification of the bake | After configure, assert the value is in the built libcurl (e.g. `grep -a /etc/ssl/certs/ca-certificates.crt` in the libcurl object/archive or a `curl_version_info` print), and prove the runtime with a real heartbeat. |
| Docker | Docker Engine 29.1.3 runs inside WSL (started manually, `docker` needs root). `debian:13` image is available. Add `tools/debian13-docker-test.sh` that mounts the repo and the retail data read-only and does the full apt + configure + build + run inside the container. |
| Debian packages | `dpkg --add-architecture i386`; `build-essential gcc-multilib g++-multilib libc6-dev-i386 libssl-dev:i386 zlib1g-dev:i386 cmake ninja-build ca-certificates rsync git file binutils pkg-config`. Adjust only if Debian 13 names differ, and record why. |
| Scope | No engine behaviour changes beyond the CA options. No Windows changes. |

## What to do

1. Patch `cmake/linux_dedicated.cmake` (curl CA bundle) and
   `src/qcommon/bo1_http.cpp` (runtime `CURLOPT_CAINFO` on Linux).
2. Rebuild the Linux target under WSL and run it; assert the heartbeat is
   accepted (the log line the engine prints for the master result, HTTP 2xx, no
   TLS error). Save the exact line.
3. Write `tools/debian13-docker-test.sh`:
   - host-side wrapper that starts the container with `--rm`,
     `-v /mnt/c/dev/projects/github/bo1zm10:/src`,
     `-v /mnt/c/dev/projects/github/pluto_t5_full_game:/game:ro`,
     `-v bo1zm10-deb13-build:/build`, and runs an in-container script;
   - in-container: apt setup (i386), configure with Ninja, build the target,
     `file`/`ldd` assertions, run a short pipe test against `/game` via a
     symlink farm, assert map load and heartbeat, print PASS/FAIL lines.
   - It must be re-runnable and must not copy game assets.
4. Run the script; record the container build result, `file`/`ldd`, map load,
   heartbeat and every FAIL if any.
5. Update `dist/linux/README.txt` and `COMPILING.md` (Debian 13 packages and the
   Docker test), plus `docs/task71-curl-ca-bundle-debian13.md`, the task 71 row.
6. Commit(s) with the detailed message format from `AGENTS.md`.

## Acceptance

- WSL Ubuntu: Linux target builds; heartbeat log line shows success (no TLS
  error) against `https://master.bo1zm.one.pl`.
- Debian 13 container: configure + build exit 0; binary is ELF 32-bit; runs,
  loads `zombie_theater`, exits 0 on `quit`; heartbeat succeeds; no X11/GL in
  `ldd`.
- Windows: `BO1Zombies` and `bo1zombies_dedicated` targets still build, and the
  Windows curl config is unchanged (Schannel).
- Evidence paths recorded under `%TEMP%\opencode\t71\` and in the doc.

## Out of scope

Task 72 (10-player soaks and NaN asserts), packaging, 64-bit.

---

## Result / detailed summary

**DONE 2026-12-05.** Commits on `69-70-dedicated-server`: `68c5797` (CA
bundle in CMake and the HTTP client), `a8101c9` (`tools/debian13-docker-test.sh`)
and the documentation commit carrying this result. Nothing was pushed and no
Windows curl option changed.

### CA bundle

- `cmake/linux_dedicated.cmake` sets
  `CURL_CA_BUNDLE=/etc/ssl/certs/ca-certificates.crt` (cache STRING, FORCE)
  next to the other curl options.
- `src/qcommon/bo1_http.cpp` sets `CURLOPT_CAINFO` to the same path behind
  `#ifdef BO1_LINUX`.
- Bake proof: `~/build/bo1zm10-linux/libs/curl/lib/curl_config.h` has the
  `CURL_CA_BUNDLE` define, `libcurl.a` contains the path three times, and the
  linked `bo1zombies_dedicated` contains it.

### Ubuntu 24.04 WSL

- `tools/wsl-build-dedicated.sh`: gcc 13.3.0, configure + `[983/983]` build
  exit 0, ELF 32-bit LSB pie.
- `tools/wsl-run-dedicated.sh +set bo1_autoquit 30000` with `status` on stdin:
  exit 0 (`EXIT=0`), map `zombie_theater`, no `Com_ERROR`.
- Heartbeat:

  ```
  bo1_http: libcurl/8.13.0-DEV OpenSSL/3.0.13 zlib/1.2.3 ready (static)
  bo1_master: https://master.bo1zm.one.pl/heartbeat HTTP 204 ok
  ```

  No `unable to get local issuer certificate`.

### Debian 13 (trixie) Docker

- `tools/debian13-docker-test.sh`, image `debian:13` = 13.8
  (`sha256:3cda3ca472ce...`), gcc 14.2.0, CMake 3.31.6, Ninja 1.12.1.
- Configure and `[982/982]` build exit 0. `file`: ELF 32-bit LSB pie,
  Intel i386, interpreter `/lib/ld-linux.so.2`.
- `ldd`: libssl, libcrypto, libz, libstdc++, libm, libgcc_s, libc and
  libzstd (via Debian's libssl3t64); no X11/GL/audio, nothing `not found`.
- Package delta: `libstdc++6:i386` is installed explicitly (Debian's
  g++-multilib is build-time lib32 only); `libzstd1:i386` comes in through
  `libssl-dev:i386`.
- Run on port 29100 from a symlink farm: map load, `status` ->
  `map: zombie_theater`, heartbeat, `quit`:

  ```
  PASS: heartbeat line: bo1_master: https://master.bo1zm.one.pl/heartbeat HTTP 204 ok
  PASS: server exit 0 on quit
  PASS: no local issuer certificate error
  PASS: no Com_ERROR
  PASS: Debian 13 Docker test (all checks)
  PASS: Debian 13 Docker run (container exit 0)
  ```

- Repeat run on the same build volume was incremental (`[1/2]`, `[2/2]`)
  and repeated every PASS with `EXIT=0`.

### Windows

- `CMakeLists.txt` unchanged; `build-dist\CMakeCache.txt` still has
  `CURL_USE_SCHANNEL:BOOL=ON`, `CURL_USE_OPENSSL:BOOL=OFF`,
  `CURL_ZLIB:BOOL=OFF`, no `CURL_CA_BUNDLE`.
- `BO1Zombies` and `bo1zombies_dedicated` rebuilt Release x86:
  `BO1Zombies.exe` 11,783,168 B, `bo1zombies_dedicated.exe` 5,142,016 B,
  `WIN_BUILD_EXIT=0`.

### Evidence

`%TEMP%\opencode\t71\`: `wsl-build.log`, `wsl-run2.log`,
`wsl-run-console2.log`, `wsl-exit.txt`, `win-build2.log`,
`docker\*` (first run), `docker-run3\*` (repeat). Full write-up:
`docs/task71-curl-ca-bundle-debian13.md`.

### Limitations

- The CA path is the Debian/Ubuntu bundle location; another distro needs
  `-DCURL_CA_BUNDLE=<path>` and an installed `ca-certificates`.
- The Docker test is amd64 host + i386 multiarch; `--rm` reinstalls apt
  packages each run, only `/build` persists.
- The heartbeat check is live (DNS + HTTPS + master answering 2xx).
- Windows TLS was not changed and no Windows master heartbeat was run.


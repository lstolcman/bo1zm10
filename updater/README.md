# BO1 Zombies updater (`updater.exe`)

Small standalone Windows console updater for a `dist`-style launcher folder
(`game\`, `maps\`, `*.hta`, `updater.exe`). It checks the master `/version`
manifest, downloads the release 7z archive, verifies it, extracts it with the
7-Zip C decoder already vendored in `libs/7zip/C`, and swaps the install in
place with rollback.

The HTA launchers check `/version` themselves and ask the user. If the user
accepts, they copy `updater.exe` to `Documents\BO1Zombies\updater.exe` and run
that copy with:

```text
updater.exe -install "<launcher folder>" -game "<game folder>"
```

The updater runs from `Documents\BO1Zombies` (not from `dist`), so it can
replace `dist\updater.exe`, `dist\game\`, `dist\maps\` and `dist\*.hta`.

## Files

| File | Purpose |
|---|---|
| `updater/main.cpp` | Entire updater: WinHTTP, JSON, BCrypt SHA-256, 7z extraction, transactions, rollback. |
| `updater/CMakeLists.txt` | Standalone MSVC CMake project; compiles `libs/7zip/C` decoder C sources. |
| `updater/build.ps1` | Configure/build helper for Visual Studio 2022 (`x64` or `x86`, default `Release`). |
| `updater/README.md` | This document. |

`libs/7zip` is a git submodule (`https://github.com/ip7z/7zip.git`, tag `26.06`); run
`git submodule update --init libs/curl libs/7zip` on a fresh clone. The five HTAs
in `dist/` call this updater and `_COMPILE_RELEASE.bat` / `_COMPILE_DEBUG.bat`
stage it as `dist/updater.exe`.

## Build

Requirements: Visual Studio 2022 (MSVC) with the Windows SDK, CMake 3.20+,
and the repo checkout with `libs/7zip/C` present.

```powershell
# x64 Release (261,632 bytes; only WINHTTP.dll, bcrypt.dll, KERNEL32.dll imported)
cmake -S updater -B "$env:TEMP\opencode\updater-build-x64" -G "Visual Studio 17 2022" -A x64
cmake --build "$env:TEMP\opencode\updater-build-x64" --config Release

# x86 Release (206,848 bytes)
cmake -S updater -B "$env:TEMP\opencode\updater-build-x86" -G "Visual Studio 17 2022" -A Win32
cmake --build "$env:TEMP\opencode\updater-build-x86" --config Release

# or use the helper script:
powershell -NoProfile -ExecutionPolicy Bypass -File updater\build.ps1 -Arch x64 -Config Release
```

The target uses the static CRT (`/MT` / `MultiThreaded`), `/O1 /Os /GL /Gy
/GR- /GS-`, `/LTCG /OPT:REF /OPT:ICF /INCREMENTAL:NO`, and is a normal console
subsystem executable. No MFC/ATL/third-party DLLs are required. Release builds
are ~255 KiB (x64) / ~202 KiB (x86).

## Command line

```text
updater.exe -install <installDir> -game <gameDir> [-version-url <url>]
```

- `-install <installDir>` (required): launcher folder containing `game\`,
  `maps\`, `*.hta` and `updater.exe`. Must already exist and must not be a
  drive or share root.
- `-game <gameDir>` (optional): game folder to replace. Defaults to
  `<installDir>\game`. It may point outside the install folder (that folder is
  still replaced). It must not be a drive/share root, the install folder
  itself, or a parent of the install folder. It must not overlap
  `<installDir>\maps`.
- `-version-url <url>` (optional, hidden/test override): manifest URL. Default
  is `https://master.bo1zm.one.pl/version`. With the default, every URL
  (manifest, redirects, archive) must be `https`. When `-version-url` is
  explicitly passed, `http://` is also accepted for local/test servers, but
  other schemes are still rejected.

Forward and backslashes are accepted in `-install`/`-game` paths, paths are
converted to absolute normalized paths, surrounding quotes are stripped, and
spaces in paths are supported. `-flag=value` is also accepted for the three
flags. Unknown arguments, missing values, or a missing `-install` print usage
on stderr and exit with code 2.

## Exit codes

| Code | Meaning |
|---|---|
| `0` | Nothing to do: local and remote hashes are equal, or local `game\version.txt` is missing/invalid/unknown/unusable. Also used for missing local version without contacting the network. |
| `1` | Update downloaded, verified, extracted and applied successfully. |
| `2` | Error: bad CLI/usage, missing install folder, network/HTTP failure, bad manifest, checksum/size mismatch, unsafe/invalid archive, staged version mismatch, or install replace/rollback failure. Old install files are kept/restored. |

Decision for failures: network/HTTP/JSON/manifest/schema/validation failures
are errors (`2`) with a clear stderr message. Missing or invalid local
`version.txt` (including `build hash: unknown`) is "nothing to update" (`0`)
and does not touch the network. An equal local/remote 7-character hash is `0`
before any temp folder or download is created. Manifest schema/validation is
performed before the hash comparison, so a malformed manifest is `2` even if
the tag would have matched.

## Stdout progress lines

Progress is written to stdout, one line per event; errors and warnings go to
stderr. Typical successful update:

```text
check: local 2638f1b, remote a48f5b2 (a48f5b2-release)
download: https://master.bo1zm.one.pl/version/download
verify: size 6727714 ok
verify: sha256 810a9cce... ok
extract: expanding a48f5b2-release.7z
extract: 123 files, staged version a48f5b2 ok
replace: game -> C:\...\dist\game
replace: maps -> C:\...\dist\maps
replace: hta Join server DEBUG.hta -> C:\...\dist\Join server DEBUG.hta
replace: ...
replace: updater.exe -> C:\...\dist\updater.exe
done: updated to a48f5b2 (a48f5b2-release)
```

Equal version prints `check: ...` and `done: already up to date`. Missing local
version prints `check: no valid local version.txt in ...` and `done: no update
needed`. `verify: ... skipping ...` appears when the manifest `size` is `0` or
`sha256` is empty. Errors are prefixed `error: ` on stderr; non-fatal cleanup
problems on stderr use `warning: `.

## Manifest

Expected schema 1 JSON from `/version`:

```json
{
  "schema": 1,
  "tag": "a48f5b2-release",
  "commit": "a48f5b2",
  "published_at": "2026-12-29T12:03:58Z",
  "archive": {
    "name": "a48f5b2-release.7z",
    "size": 6727714,
    "sha256": "810a9ccebf8a208983495be7f54853913cd348c9a1ff99ee4fecae142a496c43",
    "url": "https://master.bo1zm.one.pl/version/download"
  }
}
```

Parsing/validation (`main.cpp` has a small UTF-8 JSON parser with escape and
surrogate handling, unknown fields skipped):

- `schema` must be the integer `1`.
- `tag` must be a non-empty string.
- `commit` is optional (or `null`); if missing/empty, `tag` minus a trailing
  `-release` (case-insensitive) is used. The remote short hash is the
  lowercase first 7 characters. Local and remote compare equal on those 7
  lowercase characters.
- `archive` is required and must contain `name` (non-empty string), `size`
  (non-negative integer), `sha256` (string; empty allowed, otherwise exactly
  64 hex characters) and `url` (non-empty string).
- `published_at` is accepted as a string (or null) and otherwise ignored.
- Malformed JSON, wrong types, missing required fields, bad schema or invalid
  hex all exit `2`.

`archive.url` may be absolute `http(s)://...`, protocol-relative `//...`,
root-relative `/...`, or relative to the version URL; it is resolved with
standard dot-segment normalization and then must pass the URL scheme check
(https by default, http only with explicit `-version-url`).

`game\version.txt` parsing (`build hash:` line): trims the value, strips a
trailing `-dirty` (case-insensitive), lowercases, validates that the value is
hex and at least 7 characters, and uses the first 7 characters. `unknown`,
empty or malformed values count as no local version (`0`).

## HTTP (WinHTTP)

- `GET` via WinHTTP, streaming the archive to disk. Certificates are validated
  by WinHTTP with normal system defaults; plain http is rejected unless
  `-version-url` was explicitly supplied.
- Redirects (301/302/303/307/308) are handled manually with a 5-redirect limit,
  `WINHTTP_OPTION_REDIRECT_POLICY_NEVER` explicitly set so WinHTTP does not
  follow redirects itself, and `Location` resolved relative to the current
  URL. Each hop passes the scheme check, so an HTTPS request cannot be
  redirected to HTTP by default. Non-200 final status is an error (`2`).
- Timeouts: manifest/metadata resolve/connect/send/receive 3000 ms each;
  download resolve/connect 10 s, send 30 s, receive 600 s (~10 min).
- Session uses `WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY` with fallback to
  `WINHTTP_ACCESS_TYPE_DEFAULT_PROXY`.
- The manifest response is capped at 1 MiB; the archive size is checked
  against the manifest after download (when manifest `size > 0`).

## Verify, extract and stage validation

1. Download to `%TEMP%\bo1-update-<pid>\update.7z`.
2. Verify file size against manifest `size` when `size > 0`.
3. Verify file SHA-256 with BCrypt when `sha256` is non-empty (case-insensitive
   hex compare). Mismatches exit `2`; install untouched.
4. Extract to `%TEMP%\bo1-update-<pid>\stage` using the 7-Zip C decoder:
   `7zDec.c`, `7zArcIn.c`, `7zStream.c`, `7zBuf.c`, `7zBuf2.c`, `7zCrc.c`,
   `7zCrcOpt.c`, `7zAlloc.c`, `7zFile.c`, `LzmaDec.c`, `Lzma2Dec.c`, `Bcj2.c`,
   `Bra*.c`, `Delta.c`, `CpuArch.c`, `Ppmd7*.c`, compiled as C with
   `Z7_EXTRACT_ONLY` and `Z7_PPMD_SUPPORT`. AES/encrypted 7z archives are not
   supported and fail with exit `2`.
5. Path safety: every entry name is validated before extraction. Rejected:
   absolute paths (leading `/` or `\`), drive/ADS colons, `..` and `.`
   components, empty components, `\0`/control characters, Windows-invalid
   characters, trailing dots/spaces, reserved device names (`CON`, `PRN`,
   `AUX`, `NUL`, `COM1-9`, `LPT1-9`, `CLOCK$`), symlink entries (Unix mode
   `0xA000` in the 7z attributes high bits), and reparse-point attribute
   entries. Relative paths are rebuilt from validated components under the
   stage folder, so nothing can escape the stage.
6. Each file's extraction result is checked against its expected uncompressed
   size and, when present, its per-file CRC32 (`db.CRCs`). The decoder also
   checks the folder CRC.
7. Stage root resolution: if `stage\game` exists as a directory, the stage root
   is `stage`; otherwise exactly one top-level directory containing a `game`
   directory is required (the `<tag>\` release wrapper).
8. Staged validation before touching the install: `game\BO1Zombies.exe` must
   exist, and staged `game\version.txt` must parse and its 7-character hash
   must equal the manifest remote commit. Any mismatch exits `2` with the
   install untouched.

## Install replace and rollback

`ApplyUpdate` builds a list of actions: always `game` -> `<gameDir>`; `maps` ->
`<installDir>\maps` only if the archive has a root `maps` directory; every
root `*.hta` file -> `<installDir>\<name>`; and `updater.exe`:

- If staged root has `updater.exe`, replace `<installDir>\updater.exe` with it.
- Else if `<installDir>\updater.exe` is missing, copy the running updater exe
  there; if it already exists, leave it unchanged.
- If the target path equals the running executable (direct launch from
  `install\updater.exe`), replacement is skipped with a note because Windows
  locks the running image; the normal HTA path runs from
  `Documents\BO1Zombies`, so this does not occur in normal use.

Transaction:

1. **Prepare**: for every action, clean stale `.bo1-update-new` /
   `.bo1-update-old` marker paths, create a complete new copy next to the
   target (`<target>.bo1-update-new`; directory tree copied recursively or file
   copied) without touching the target. Any failure removes prepared copies and
   exits `2` with the install untouched.
2. **Swap**: for each action, rename the existing target to
   `<target>.bo1-update-old` (if it exists; read-only bit cleared), then rename
   `<target>.bo1-update-new` to `<target>`. Both renames retry transient lock
   errors (access denied/sharing/lock violation/busy) up to 20 x 100 ms. If
   any swap fails, all actions are rolled back in reverse: newly placed targets
   are removed and backups renamed back. A locked HTA or running game therefore
   leaves the previous install restored and returns `2`.
3. **Report/cleanup**: after all swaps succeed, print `replace:` lines, remove
   `.bo1-update-old` backups and any leftover new paths (retried), then clean
   the temp folder and print `done:`. Cleanup warnings are reported to stderr
   but do not undo an already-complete update.

Unrelated install files/folders (for example `frp\`, `pluto_t5_full_game\`,
`run game.bat`, launcher JSON files, other files) are never touched. If the
archive has no `maps\`, existing `<installDir>\maps` is preserved. Replacing
`game`/`maps` replaces the whole folder (including nested files; files that
only existed in the old folder are not kept). No relaunch is performed.

## Temp and cleanup

- Temp folder: `%TEMP%\bo1-update-<current pid>\` with `update.7z` and
  `stage\`. It is removed on success and on every error, including early
  failures before creation (nothing to remove).
- Install marker paths are `<target>.bo1-update-new` and
  `<target>.bo1-update-old`. Stale markers are cleaned at the start of the next
  update; failed updates restore and remove them before exit.
- On failure the old install files are kept/restored; temp is removed.

## Verification performed

Built with VS 2022 (CMake 4.5.1, MSBuild 17.14) for x64 and x86 Release.
Temporary test harness (in `%TEMP%\opencode\updater-test\`, not committed):
Go local HTTP server (`server.go`) and 7z name patcher (`patch7z.go`),
`run-tests.ps1` driving `updater.exe` from a temp `Documents\BO1Zombies` folder
against temp install folders, with actions and archives made by
`C:\Program Files\7-Zip\7z.exe a -t7z -mx=5`. Both x64 and x86 builds passed
121/121 checks (0 failed):

- success: exit 1, spaces in install path, uppercase manifest sha256,
  root-relative archive URL, game/maps/HTAs/updater replaced, nested files
  present, `frp`/`pluto_t5_full_game`/`run game.bat`/other files preserved,
  no markers/temp left, all progress lines present;
- equal version (forward-slash paths): exit 0, install unchanged, no download;
- sha256 mismatch, size mismatch, corrupted archive bytes, 7z `..` path
  traversal entry (patched uncompressed header), staged version mismatch:
  exit 2, install unchanged, temp cleaned;
- locked `Run game.hta`: exit 2, full rollback of game/maps/HTAs/updater,
  install byte-identical to before, temp cleaned;
- missing/invalid local version: exit 0, no game folder created, install
  untouched; CLI usage errors, missing install, game==install, bad URL scheme:
  exit 2;
- unreachable host, HTTP 404, bad JSON, schema 2, unsupported archive URL
  scheme, redirect loop: exit 2, install unchanged;
- redirects for `/version` and archive URL plus manifest without `commit`
  (tag fallback): exit 1;
- archive without `maps` and without `updater.exe`: maps preserved and existing
  `updater.exe` kept; missing install `updater.exe` gets a copy of the running
  updater;
- slow manifest endpoint: metadata receive timeout fails with WinHTTP 12002
  (exit 2, install unchanged).

Live master manifest was also fetched read-only and matches the parser
assumptions (`schema: 1`, `tag: a48f5b2-release`, `commit: a48f5b2`,
archive name/size/sha256/url).

## Limits / notes

- No relaunch, UI, elevation, or background service; it is a console program
  driven by the HTA.
- Only 7z archives (not zip/tar) and the methods supported by the compiled C
  decoder; encrypted/AES archives are rejected.
- Archive entries are validated strictly before extraction; Windows reserved
  names/trailing dots/spaces are rejected even if a third-party archiver could
  create them.
- Size check is skipped when manifest `size` is `0`; SHA-256 is skipped when
  `sha256` is empty (the staging version check still runs). The release
  pipeline should keep both populated.
- No download resume; a failed download restarts on the next run.
- Updating while the game is running can make the directory swap fail after
  retries (exit 2, rollback); the HTA normally launches the updater before the
  game starts.
- If the updater is started directly from `<installDir>\updater.exe`, it
  cannot replace that running file and leaves it unchanged while updating the
  rest. The HTA copies it to `Documents\BO1Zombies` first, avoiding this.
- Existing install folders named with the `.bo1-update-new`/`.bo1-update-old`
  marker suffixes would be treated as stale transaction leftovers.
- Metadata timeout values are set to 3000 ms via WinHTTP; Windows may take
  slightly longer to surface a timeout error in practice. Manifest/network
  problems still fail closed with exit 2.
- Downloads and extraction are not code-signed; trust comes from HTTPS
  certificate validation plus the manifest's archive sha256 and the staged
  `version.txt` hash check.

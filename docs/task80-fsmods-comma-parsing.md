# Task 80 - `fs_mods`: comma-separated list is the suggested form

**DONE 2026-12-09.** Branch `dedicated-server-configs-parser-fix`. No engine
change, no rebuild, no deployment, no push.

Both `fs_mods "aa bb"` and `fs_mods aa,bb` already parse in `FS_ModStackParse`
(`src/universal/com_files.cpp:2403`, `2412-2417`). This task changed only
launchers, helper scripts and documentation so the unquoted comma list is the
form the project suggests. The quoted space form still parses and is now shown
as an optional fallback. The whole-`+set`-clause quoting bug from `9ebf9da`
(`"+set fs_mods kbcoop task8shots"` leaves a trailing `"` on the last name,
logs `fs_mods: 'task8shots"' skipped` and silently drops `task8shots`) is
called out where the comma form is documented; the comma form avoids quotes
altogether.

## What changed

- Six launchers in `dist/`: `Run game.hta`, `Server Host.hta`,
  `Server Host DEDICATED LAN.hta`, `Server Host DEDICATED INTERNET.hta`,
  `Server Join via IP.hta`, `Join server DEBUG.hta`. Each now has
  `var MODS = "kbcoop,task8shots";` and
  `p.push("fs_mods " + MODS);`, so the generated command contains an unquoted
  comma list.
- `tools/horde_flags.js`: emits `+set fs_mods horde,zinfo` and appends
  `,noperks` instead of a space-separated name.
- `tools/mod-launcher.hta`: the mapkit branch prepends `mapkit,` to horde's
  list; the mapkit-only and vanilla zinfo/noperks branches join with commas;
  `addMod()` appends `,mod`; the `specnote` example is `fs_mods
  mapkit,horde,zinfo`.
- `tools/nightmare_flags.js`: no longer relies on space-separated regexes. It
  reads the existing comma list, inserts `nightmare` directly after `horde`
  when horde is present (otherwise first), and rejoins with commas, so every
  other mod keeps its order.
- Current docs/templates: `docs/server/linux/README.md` (systemd unit and
  caution paragraph), `examples/README.md`, `examples/linux/server/README.md`,
  both example `.service` files and both `dedicated.cfg` comments,
  `dist/README.md`, `dist/COMPILING.md`, `dist/_COMPILE_*.bat`,
  `dist/run game.bat`, `dist/linux/README.txt`, `dist/linux/dedicated.cfg`,
  `CMakeLists.txt` comment, and the current mod READMEs (`mods/README.md`,
  `mods/10-PLAYERS.md`, `mods/{horde,nightmare,spawnrate,zinfo,hitmarker}/README.md`).
- Intentionally **unchanged**: `tools/headless.ps1`, `tools/soak10.ps1`,
  `tools/soak10-headed.ps1`, `tools/damage79.ps1`, `tools/wsl-*.sh`,
  `tools/debian13-docker-test.sh` (verification/soak helpers still use the
  valid optional quoted form), all of `src/`, historical `docs/taskNN-*.md`
  write-ups, `handoff.md`, `PROGRESS.md`, and the reference-only `todos/`.

## Before / after

| where | before | after |
|---|---|---|
| `dist/*.hta` | `var MODS = "kbcoop task8shots";` + `p.push("fs_mods \"" + MODS + "\"");` | `var MODS = "kbcoop,task8shots";` + `p.push("fs_mods " + MODS);` |
| `tools/horde_flags.js` | `+set fs_mods horde zinfo [noperks]` | `+set fs_mods horde,zinfo[,noperks]` |
| `mod-launcher.hta`, mapkit + horde | `+set fs_mods mapkit horde zinfo` | `+set fs_mods mapkit,horde,zinfo` |
| `nightmare_flags.js`, horde case | `+set fs_mods horde nightmare zinfo` | `+set fs_mods horde,nightmare,zinfo` |
| all extras | `... horde nightmare zinfo noperks hitmarker unlimitedpap spawnrate` | `... horde,nightmare,zinfo,noperks,hitmarker,unlimitedpap,spawnrate` |
| Linux systemd unit | `+set fs_mods "kbcoop task8shots"` | `+set fs_mods kbcoop,task8shots` |
| docs fallback | quotes presented as required | comma suggested; quoted value shown only as optional, whole-clause quoting caution kept |

## Validation

1. **Dynamic builders, actually run.** `%TEMP%\opencode\task80\verify-launcher.js`
   loads the real `tools/horde_flags.js` and `tools/nightmare_flags.js` plus
   the inline script from `tools/mod-launcher.hta` into a node `vm` context
   with a small DOM/ActiveX stub, then calls `args()` for 14 configurations.
   Command: `node C:\Users\Ryzen3600\AppData\Local\Temp\opencode\task80\verify-launcher.js`.
   Result: **14/14 PASS**, each emitted `fs_mods` value is comma-joined with
   every mod in the original order:
   `zinfo,noperks`; `noperks`; `zinfo`; `horde,zinfo`;
   `horde,zinfo,noperks`; `mapkit,zinfo,noperks`;
   `mapkit,horde,zinfo,noperks`; `nightmare`; `horde,nightmare,zinfo`;
   `horde,nightmare,zinfo,noperks`;
   `mapkit,horde,nightmare,zinfo,noperks`;
   `mapkit,horde,nightmare,zinfo,noperks,hitmarker,unlimitedpap,spawnrate`;
   `mapkit,hitmarker`; no mods. Evidence:
   `%TEMP%\opencode\task80\validation.txt`, section 1.
2. **Six launchers, static check.** Each `.hta` was checked for both the
   `var MODS = "kbcoop,task8shots";` line and the
   `p.push("fs_mods " + MODS);` line; all six match. Same evidence file,
   section 2.
3. **Repo grep.** `git ls-files` + PowerShell `Select-String` with
   `fs_mods\s+"[A-Za-z]` over all tracked files: no active launcher, helper
   builder, example or current doc emits a quoted literal any more. The
   remaining quoted literals are the intentional optional-form helpers
   (`tools/debian13-docker-test.sh`, `tools/wsl-run-dedicated.sh`,
   `tools/wsl-soak-server.sh`), the deliberately quoted *fallback* sentence in
   `docs/server/linux/README.md:84`, historical task write-ups / logs /
   `todos/`, and `src/` and GSC comments (not touched). Section 3 of
   `validation.txt` has the full list.
4. **Server startup.** Using the existing binaries, no rebuild:

   ```
   powershell -NoProfile -ExecutionPolicy Bypass -File tools\headless.ps1 \
     -BuildDir build-dist\Release \
     -RunDir C:\Users\Ryzen3600\AppData\Local\Temp\opencode\task80\headless-run \
     -Zombies \
     -Commands '+set fs_mods kbcoop,task8shots +devmap zombie_cod5_prototype' \
     -AutoQuitMs 30000 -TimeoutSec 90 \
     -SaveLog C:\Users\Ryzen3600\AppData\Local\Temp\opencode\task80\headless.log
   ```

   Observed `launch: ... +set fs_mods kbcoop,task8shots +devmap
   zombie_cod5_prototype`, `exit code 0x0 (quit normally) after 33 s`, and in
   the saved log:

   - line 7171: `fs_mods "kbcoop,task8shots"` (the dvar dump)
   - line 9226: `Server: zombie_cod5_prototype`
   - line 9804: `fs_mods: hooks of mods/kbcoop`
   - line 9805: `fs_mods: hooks of mods/task8shots`
   - **no** `fs_mods: '...' skipped` and no `Com_ERROR`

   Exact log path:
   `C:\Users\Ryzen3600\AppData\Local\Temp\opencode\task80\headless.log`
   (same content at `...\task80\headless-run\main\console_mp.log`).
   Full harness output: `...\task80\headless-output.txt`.

## Limitations

- This is a short headless dedicated startup to map load (33 s), not a full
  map soak or client join. The two hook lines and the missing `skipped` line
  are the evidence for parsing; no gameplay claim is made.
- Three attempts to start the separate `bo1zombies_dedicated.exe` with the
  same comma list exited 3 during `FS_Startup` (log stopped mid-line after
  listing IWDs, before any `fs_mods: hooks` line). No source was changed and
  nothing was rebuilt, so this task did not try to diagnose that crash; the
  startup evidence above comes from the stock client in headless dedicated
  mode (`bo1_headless 1`, no `-Client`), which is the configured path used by
  earlier tasks. Rebuild/redeploy of the dedicated exe belongs to later
  workers.
- The staged, untracked copies under `dist/game/mods/*.md` still contain the
  old quoted prose; they are build output, not tracked sources.
- GSC header comments under `mods/` and historical reports keep the old form
  as a record of past runs; they are not emitters and were left alone.
- No push, no deployment, no binary rebuild.

## Files / evidence

- Changed files: the paths listed by `git diff --name-only` (six HTAs,
  three tool files, `CMakeLists.txt`, `dev/tasks/README.md`, and the current
  dist/docs/examples/mods prose listed above), plus the new
  `dev/tasks/task80-fsmods-comma-parsing/`, its spec, and this write-up.
- Evidence: `%TEMP%\opencode\task80\validation.txt`,
  `%TEMP%\opencode\task80\headless.log`,
  `%TEMP%\opencode\task80\headless-output.txt`.

# Task 43 - skip the boot "Press Any Key" splash by default

Status: **DONE** (2026-11-28). Spec: `dev/tasks/task43-skip-press-any-key/task43-skip-press-any-key.md`.
Build `BO1 ab3c332-dirty 2026-11-28T05:51:07Z Release Win32`,
`build\Release\BO1Zombies.exe` 11,610,624 B, SHA-256
`CAAB821135FCBC9C423D6E7269277CC946FD73978824746927E6A62650D81D90`.
Branch `main`, commit `task43: ...` (not pushed - same policy as Task 42: the
QUIT acceptance item is still open on the Task 48 `mp_array` path).

## What was wrong

On every launch the SP front end showed the retail "Press Any Key" splash
(`main_lockout`, drawn over the interrogation room). The owner asked for the
real menu (CAMPAIGN / MULTIPLAYER / ZOMBIES / SETTINGS / QUIT) immediately, with
a cfg switch for anyone who wants the splash.

Mechanism (unchanged since `docs/bug-quit-main-menu.md`): the SP front end's
`main.menu` `onOpen` runs `openMenuOnDvar "ui_skipMainLockout" 0 "main_lockout"`
and `openMenuOnDvar "ui_skipMainLockout" 1 "main_text"`. `ui_skipMainLockout` is
registered in `Com_Init` (`src/qcommon/common.cpp:2217`) with
default 0. `Com_SPFrontEndSkipSplash()` set it to 1 only on the level-end paths
(`Com_Shutdown`, `Com_Error` cleanup, `Com_CheckFrontEndAfterError`); boot
deliberately kept 0.

## Fix

Three files, `src/qcommon/common.cpp` only in code (35 lines incl. comments):

1. New dvar `bo1_skip_press_any_key` (bool, default **1**, flags **0** - no
   archive), declared next to `bo1_zombies` (`common.cpp:170`) and registered in
   `Com_InitDvars()` right after `bo1_zombies` (`common.cpp:2391`). That runs
   before `config.cfg` is executed (`Com_StartupConfigs` at `common.cpp:2034`),
   so a `set bo1_skip_press_any_key ...` line in the player config is in effect
   when `Com_Init` registers `ui_skipMainLockout`. `ui_skipMainLockout` itself
   is registered at `:2217`, **after** config.cfg, so it cannot be the cfg knob.
2. In `Com_Init`, immediately after registering `ui_skipMainLockout`
   (`common.cpp:2219-2234`), when `bo1_zombies` is enabled and this is not a
   dedicated server: read `bo1_skip_press_any_key->current.enabled` (null guard)
   and `Dvar_SetBool("ui_skipMainLockout", value)`; then print one permanent
   line:

   ```
   bo1_frontend: boot splash skipped -> main_text (bo1_skip_press_any_key 1, ui_skipMainLockout 1)
   bo1_frontend: boot splash kept -> main_lockout (bo1_skip_press_any_key 0, ui_skipMainLockout 0)
   ```

   It is `Com_Printf(16, ...)`, not developer-gated, so a headless run can assert
   the path.
3. `Com_SPFrontEndSkipSplash()` and its three level-end call sites are
   **unchanged**; only the stale comments were rewritten (`common.cpp:606-612`,
   `docs/bug-quit-main-menu.md` Fix section, `PROGRESS.md` 2026-11-26 entry).

MP (`bo1_zombies 0`), a dedicated server and the boot `+connect` path do not load
the SP front end; the block is gated exactly like `Com_SPFrontEndSkipSplash`, so
they behave as before.

## Validation

All runs are the final build above. Nothing was pressed in the two front-end
runs: focus was automated with `AttachThreadInput`/`SetForegroundWindow`, no
keys were sent, so the screenshots show the state before any key press.

### Headless A/B (log-only, `tools\headless.ps1 -Client`)

| run | command | decisive log lines | result |
|---|---|---|---|
| `build\run\task43-hl-skip` | `-Zombies -Client -Commands "+set developer 1" -AutoQuitMs 35000` | `6241: bo1_frontend: boot splash skipped -> main_text (bo1_skip_press_any_key 1, ui_skipMainLockout 1)` / `12453: Server: frontend` / `24154: dvar set dec20_Enabled 1` / `24155: bo1_openmainmenu: builtin 'main' entnum 0 connected 2` / `24169: bo1_menu: UI_SetActiveMenu(1) = 1, top 'main_text'` | exit 0, no `Com_ERROR`, no assert |
| `build\run\task43-hl-noskip` | same + `+set bo1_skip_press_any_key 0` | `6240: bo1_frontend: boot splash kept -> main_lockout (bo1_skip_press_any_key 0, ui_skipMainLockout 0)` / `12452: Server: frontend` / `24114: dvar set dec20_Enabled 1` / `24115: bo1_openmainmenu: builtin 'main'` / `24121: bo1_menu: UI_SetActiveMenu(1) = 1, top 'main_lockout'` | exit 0, no `Com_ERROR`, no assert |

`main_lockout` appears only in the opt-out run, never in the default run.

### Headed 800x600 (real window, no input)

| case | evidence | result |
|---|---|---|
| default (`+set r_customMode 800x600`, bare launch, no keys) | `docs/shots/task43-default-t22s.jpg`, `-t26s.jpg`, `-t30s.jpg` (run `build\run\task43-headed-default`, log `main\console_mp.log`) | CAMPAIGN / MULTIPLAYER / ZOMBIES / SETTINGS / QUIT on the interrogation-room TV at 22 s and 26 s; the 22 s frame is the camera cut that frames the TV (Task 42's 1025 cut). `bo1_lockedmenu: main_text/...` shows `main_text` is the open menu |
| opt-out `set bo1_skip_press_any_key "0"` appended to the run's `players\config.cfg` | `docs/shots/task43-noskip-t22s.jpg`, `-t26s.jpg`, `-t30s.jpg` (run `build\run\task43-headed-noskip`) | the retail CALL OF DUTY: BLACK OPS "Press Any Key" splash at all three times |

Each capture is the client area (exactly 800x600), JPEG quality 88, and the
sampled-colour check in `%TEMP%\opencode\t43-shots.ps1` rejects a capture with
<12 colours or >=97 % near-white+near-black pixels. The reported counts: default
5584 / 5586 / 3492 colours, opt-out 6886 / 6880 / 6905 colours.

### Regression

| case | run / log | result |
|---|---|---|
| `+devmap zombie_cod5_prototype`, QUIT | `build\run\task43-headed-quit` (headed, automated ESC -> Down x3 -> Enter -> confirm) | exit 0; **known Task 48 issue reproduced unchanged**: `16486: map_rotate...` -> `16583: Server: mp_array` ("CHOOSE A TEAM", `docs/shots/task43-quit-e-after-quit.jpg`), no `Server: frontend`. Not caused by this change (boot-only) and identical to Task 42's evidence `20261128-055228` |
| boot `+connect` | server `build\run\task43-hl-server` (`-Zombies -Commands "+devmap zombie_cod5_prototype"`, port 29060); client `build\run\task43-hl-connect` (`-Client -Commands "+set bo1_pureclient 1 +connect 127.0.0.1:29060"`) | client exit 0; server log `Going from CS_FREE to CS_CONNECTED for (num 1 guid 0)` / `Going from CS_CONNECTED to CS_CLIENTLOADING for CLIENT` and a second `Server: zombie_cod5_prototype`; the client log has **no** `Server: frontend` (the front end is skipped, as before). The headless client then drops on the missing material `net_disconnect` (headless asset limitation, `Error: Waited 4036 msec...`); it is not a `Com_ERROR` and the run exits 0 |
| MP (`bo1_zombies 0`) | `build\run\task43-hl-mpdevmap` (`+devmap mp_array`) | exit 0, `Server: mp_array`, **0** `bo1_frontend` lines |
| dedicated | `build\run\task43-hl-ded` (`-Zombies`, no `-Client`) | exit 0, **0** `bo1_frontend` lines (`dedicated is read only.` in the log) |

A bare headless MP boot without a map (`build\run\task43-hl-mp`, no `-Zombies`)
stalls in fastfile/material loading (`bo1_headless: render thread waits for
material '$levelbriefing'`) and was killed by the harness at 180 s. This happens
before the front end loads, has no `bo1_frontend` line and is independent of this
change (MP path is gated off); the MP case above therefore uses `+devmap`.

### Crash reports

`C:\Users\Ryzen3600\Documents\BO1Zombies\crashdumps` was checked before the first
headed run, once mid-run and ~15 s after the last exit: the newest report is
still `20261128-062012-e3a96be-dirty-client` from the Task 42 session. These runs
created none.

## Opt-out persistence (found while validating)

`bo1_skip_press_any_key` has no archive flag (0x1) as the spec requires, and
`players\config.cfg` is regenerated at exit from archive dvars only
(`Dvar_WriteVariables` -> `Dvar_WriteSingleVariable`, `src/qcommon/dvar_cmds.cpp:482`).
A hand-written `set bo1_skip_press_any_key "0"` line is therefore read at the next
boot (proven above) but is **dropped by that run's exit-time config rewrite**
(the A/B run's config went from 517 lines back to 516). The durable opt-out is
`+set bo1_skip_press_any_key 0` on the command line (e.g. in `Play.bat`), which
works on every launch. If the owner would rather have the config line persist,
the registration flag can be changed to `0x1` (one-line change) - not done here
because the spec says "no archive flag".

## Files

- `src/qcommon/common.cpp` - declaration, registration, the boot block and the
  log line; the `Com_SPFrontEndSkipSplash` comment.
- `docs/bug-quit-main-menu.md`, `PROGRESS.md` - the stale "boot keeps the splash"
  statements.
- `docs/shots/task43-*.jpg` - 800x600 captures (default, opt-out, QUIT).
- Logs: `build\run\task43-hl-{skip,noskip,ded,mp,mpdevmap,server,connect}\main\console_mp.log`,
  `build\run\task43-headed-{default,noskip,quit}\main\console_mp.log`, stdout
  next to each in `headless.out.txt` / `task43-headed-*.out.txt`.
  Helpers `%TEMP%\opencode\t43-shots.ps1`, `t43-quit.ps1`.

## Limitations

- QUIT after a game still lands on `mp_array` (Task 48). The level-end
  `Com_SPFrontEndSkipSplash()` calls are untouched, but this task cannot show
  "quit lands on the menu" until Task 48 fixes the transition.
- The cfg opt-out is one boot only unless used as `+set` (see above).
- The headed front end cuts between three script cameras; the menu is only in
  frame on the 1025 cut, so the two front-end captures are timed 22-26 s after
  launch.

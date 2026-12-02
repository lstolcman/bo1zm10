# Bug — pure client stays on a black screen after a dedicated server disconnect (fixed 2026-12-03)

**Reported:** GitHub issue #4. "When the dedicated server stops or the player quits
from a server, the client shows the 'Server Disconnected' notice. After the notice
is dismissed (Exit/OK), the client shows a black screen instead of the main menu."

**Expected:** the client returns to the main menu (the retail TV menu: CAMPAIGN /
MULTIPLAYER / ZOMBIES / SETTINGS / QUIT).

**Actual (before):** after the notice, the screen is black. A restart was the only
workaround. The owner also reported the same result for `/disconnect` in the console
and for the in-game QUIT.

## Root cause (confirmed)

`Com_LoadFrontEnd()` (`src/qcommon/common.cpp:3450-3467` before the fix) never
queued the SP front-end level while `bo1_pureclient 1` was set:

```cpp
if ( bo1_pureclient && bo1_pureclient->current.enabled )
    Com_Printf(16, "bo1_pureclient: no local server at boot ...");
else if ( Com_IsBootJoinPending() )
    ...
else
    Com_LoadFrontEnd_SP();   // queues "map frontend"
```

That skip is right for one caller only: `Com_Init()` calls the function at
`common.cpp:1807`, while a boot-time `+connect` may still be in flight. A local
front-end listen server shares the process's single UDP socket there and takes the
remote server's `challengeResponse` (see `Com_IsBootJoinPending` and
`docs/bug-headed-join.md`). A pure client was also started on purpose with no local
server.

The same function served every return from a level, so a return queued no level.
`UI_SetActiveMenu(UIMENU_MAIN)` still opened `main` and `main_text`, but the retail
main menu is a 3D UI drawn on the TV in the `frontend` level. Without that level the
screen stays black.

The return path on a client:

1. `CL_DisconnectLocalClient()` raises
   `Com_Error(ERR_DISCONNECT, "PLATFORM_DISCONNECTED_FROM_SERVER")`
   (`src/client_mp/cl_main_mp.cpp:1613-1625`). A server that quits reaches the same
   level-end handling with `EXE_SERVERQUIT`.
2. `Com_ErrorCleanup()` skips `UI_SetActiveMenu` and `Com_SetErrorMessage` for
   `ERR_DISCONNECT` (`common.cpp:1863-1881`). Other codes set the error dvars and
   open the error screen.
3. `Com_Frame()` runs `Com_ErrorCleanup()`, then `Com_StartHunkUsers()`
   (`common.cpp:3611-3622`).
4. `Com_AssetLoadUIWithMsg(NULL)` reaches `Com_AfterLevel_SP(NULL, true)`
   (`common.cpp:3480-3494`). With an error message it opens `UIMENU_MAIN` and sets
   `com_frontEndAfterError`.
5. The notice's Exit action clears `com_errorMessage`; `Com_CheckFrontEndAfterError()`
   (`common.cpp:3498-3506`) then closes the menus and calls `Com_LoadFrontEnd()`.
6. `bo1_pureclient` is still 1, so `Com_LoadFrontEnd_SP()` was skipped. The log had
   a second `bo1_pureclient: no local server at boot` line and no
   `Com_LoadFrontEnd: queueing "map frontend"`, which is the fingerprint.

The issue asked what the popup's Exit does to `com_errorMessage`. The menu dump
(`bo1_menudump`) shows it: `error_popmenu`'s onOpen/onESC/Exit items run
`uiScript clearError ; close self`, and `UI_Project_RunMenuScript("clearError")`
(`src/ui_mp/ui_main_mp.cpp:2335-2391`) clears `com_errorMessage`, `com_isNotice`
and the catcher. So `Com_CheckFrontEndAfterError` does fire. No change was needed
there.

## Fix

`src/qcommon/common.cpp` only:

- `Com_LoadFrontEnd_Internal(bool fromBoot)` holds the old body. The two checks
  (`bo1_pureclient`, `Com_IsBootJoinPending`) apply only when `fromBoot` is true.
- `Com_LoadFrontEnd()` stays the boot entry (`fromBoot = true`), used by `Com_Init`.
- New static `Com_LoadFrontEndFromLevel()` (`fromBoot = false`) is used by the three
  return callers: `Com_AfterLevel_SP`, `Com_CheckFrontEndAfterError` and
  `Com_AssetLoadUIWithMsg`.

`docs/bug-quit-main-menu.md` loses the `bo1_pureclient` limitation. The launchers
are untouched: `bo1_pureclient 1` is still right at boot.

## Validation

Build: `build-t4` Release, `BO1Zombies.exe` 11,398,656 B, banner
`BO1 8d89132-dirty 2026-12-02T23:25:50Z Release Win32`, configured with the
`COMPILING.md` commands.

| run | build | scenario | result |
|---|---|---|---|
| `t4b2` | before fix (`common.cpp` from `HEAD`, 8d89132) | headless `-Client` 800x600, `bo1_pureclient 1`, dedicated server on `zombie_cod5_prototype`, `disconnect` 15 s after `CA_ACTIVE` | `Com_ERROR: PLATFORM_DISCONNECTED_FROM_SERVER`, then the **second** `bo1_pureclient: no local server at boot`; no `map frontend`; shots at 35/50/65 s: `mapname 'zombie_cod5_prototype'`, `sv_running 0`, black frame |
| `t4b1` | fix | same scenario | `bo1_pureclient: no local server at boot` only at boot; `Com_LoadFrontEnd: queueing "map frontend"`, `Server: frontend`; shots: `mapname 'frontend'`, `sv_running 1`, `top menu 'main_text'`, open menus `main` + `main_text` |
| `t4c1` | fix | same, plus `connect` again 25 s after the return, while the front-end listen server runs | shot at 75 s: `connection state 10`, `mapname 'zombie_cod5_prototype'` — a second join from the menu works |
| `t4h1` | fix | **headed** 800x600 window, dedicated server quits (`EXE_SERVERQUIT`) | notice `Server Disconnected - Server quit` stays until Exit; no automatic dismiss (JPG below) |
| `t4h3` | fix | headed, ESC on the notice (same `clearError ; close self` as Exit, sent with `SendInput`) | `dvar set com_errorMessage` (cleared) → `Com_LoadFrontEnd: queueing "map frontend"` → `Server: frontend` → TV menu in the window |

All runs exited cleanly (the two headed runs were stopped by the harness after the
check; no `WerFault`, no `BO1_HEADLESS ASSERT`, no `Com_ERROR` other than the
intentional disconnect). The dedicated server log is unchanged and the game install
was not written.

## Evidence

- `docs/shots/bug-pureclient-disconnect-before.jpg` — headless pure client, `disconnect`,
  20 s later: black screen with only the build banner (run `t4b2`).
- `docs/shots/bug-pureclient-disconnect-after.jpg` — same scenario on the fix: the TV
  main menu (run `t4b1`).
- `docs/shots/bug-pureclient-disconnect-notice.jpg` — headed client, server quit:
  the retail notice with its Exit button (run `t4h1`).
- `docs/shots/bug-pureclient-disconnect-headed-after.jpg` — headed client after the
  notice is dismissed: the TV menu in the window (run `t4h3`).

Logs: `build\run\t4b1-client\main\console_mp.log`,
`build\run\t4b2-client\main\console_mp.log`,
`build\run\t4c1-client\main\console_mp.log`, and the last headed log in
`build\Release\main\console_mp.log`.

## Limitations

- The zombie SP front end only. The MP half (`bo1_zombies 0`) is unchanged: the
  skip lives in the zombie branch, so both variants behaved the same there.
- A pure client keeps `bo1_pureclient 1` after the return. Nothing reads the dvar for
  behavior outside the boot skip (the two other hits are comments in
  `src/client_mp/cl_parse_mp.cpp:489` and `src/cgame_mp/cg_main_mp.cpp:3924`), and the
  `t4c1` re-join covers the local-server risk from `Com_IsBootJoinPending`.
- The notice still needs a click or ESC. The fix does not auto-dismiss it; it makes
  the return behind the notice work.

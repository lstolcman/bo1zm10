# Task 46 — "left the game" must show the current player name

Status: **DONE** (2026-11-28). Spec: `dev/tasks/task46-disconnect-name/task46-disconnect-name.md`.
Build `BO1 43d2c7a-dirty 2026-11-28T07:31:36Z Release Win32`, `build\Release\BO1Zombies.exe`
11,612,160 B, SHA-256 `C03A20A2442F13D271420C4E2090BD3E38621A3D7F80407CFC08F19A9FD4EFAF`.
One code file changed: `src/client_mp/cl_main_mp.cpp` (`CL_Disconnect`). Branch `main`, commit
`task46: flush a pending userinfo before the disconnect` (not pushed — owner-away policy).

## What was wrong

On a client disconnect the server broadcast `EXE_LEFTGAME` (`<name> left the game`) built from
`client_t->name` in `SV_DropClient` (`src/client_mp/sv_client_mp.cpp:1269`, log line `:1344`,
server command `0x65`/`'e'`). When a rename was still pending in the client at the disconnect, the
server built the message from the connect-time name (or the sanitized default), not the name the
player was using.

## Root cause

`CL_CheckUserinfo` (`src/client_mp/cl_main_mp.cpp:3413-3427`) sends the reliable
`userinfo "<Dvar_InfoString(localClientNum, 2)>"` only when `!cl_paused &&
!UI_BO1PlayerName_IsEditing()`. Task 31/34 made `Com_Frame` keep the USERINFO bit
(`dvar_modifiedFlags & 2`) while paused or while the name field is being edited, so a change made
there is deferred. `CL_Disconnect` (`:1328`, reliable block at `:1403-1409`) queued only
`disconnect`, so the pending userinfo was never sent and the server dropped the client with its
stale name.

## Fix

`CL_Disconnect`, inside the existing `connstate >= CA_CONNECTED && reliableSequence -
reliableAcknowledge <= 128` block, **before** the `disconnect` command:

```cpp
if ( (dvar_modifiedFlags & 2) != 0 )
{
    CL_AddReliableCommand(localClientNum, va("userinfo \"%s\"", Dvar_InfoString(localClientNum, 2)));
    dvar_modifiedFlags &= ~2u;
}
CL_AddReliableCommand(localClientNum, "disconnect");
```

Reliable ordering delivers the userinfo before the disconnect. The bit is cleared immediately so
`CL_CheckUserinfo` cannot send the same change again (also on the `quit` path, where
`Com_Quit_f` -> `CL_Shutdown` -> `CL_Disconnect` runs from `Cbuf_Execute`, i.e. before
`CL_Frame`'s `CL_CheckUserinfo` in the same frame).

The `CL_CheckUserinfo` guards stay unchanged. No GSC/fastfile change: all three headless cases and
the headed frame show a **single** message line with the current name, so the GSC emitter
(`GScrSP_reportclientdisconnected`) does not carry a stale name in this setup — the conditional
`SV_DropClient` change from the spec was **not** made.

## Validation

Build log `%TEMP%\opencode\t46-build.log`: 0 errors, only the pre-existing header C4359 / libvpx
LNK4099 warnings. `cl_main_mp.cpp` recompiled; the banner timestamp is newer than the handoff
build (07:22:52Z -> 07:31:36Z).

### Headless (listen host + guest, `tools\headless.ps1 -Client`, `zombie_cod5_prototype`)

All runs: host and guest exit code `0x0 (quit normally)`, no `Com_ERROR`, no assert, no
`EXE_CANNOTUSENAME` (only the `Redundant asset: 'localize','EXE_CANNOTUSENAME'` asset line from
the UI fastfile). The host is a headless listen server at 800x600; its back buffer is captured
around the drop by `+set bo1_shots`.

| case | guest name flow | server log | rendered message |
|---|---|---|---|
| A — connect name, no rename | `+set name "Task46Alpha"` | `2:Task46Alpha EXE_DISCONNECTED` (`build\run\task46-hl-A-host\main\console_mp.log:17586`) | `docs/shots/task46-headless-A.jpg` (`bo1_30000.jpg`): `Task46Alpha left the game` |
| B — rename while paused, quit without unpausing | connect `Task46BravoConn`; `pause` -> `cl_paused "1"`; `set name Task46BravoNew`; `quit` | `2:Task46BravoNew EXE_DISCONNECTED` (`...B3-host...:17623`) | `docs/shots/task46-headless-B-paused.jpg` (`bo1_39000.jpg`): `Task46BravoNew left the game` |
| C — rename, unpause, quit | connect `Task46CharlieConn`; `pause` -> `cl_paused "1"`; `set name Task46CharlieNew`; `pause` -> `cl_paused "0"`; `quit` | `2:Task46CharlieNew EXE_DISCONNECTED` (`...C1-host...:17688`) | `docs/shots/task46-headless-C-unpaused.jpg` (`bo1_43000.jpg`): `Task46CharlieNew left the game` |

Case B is the fix's proof: the guest log records
`bo1_clientCommands: 13001 ms after CA_ACTIVE; pause`,
`"cl_paused" is: "1^7"`, `bo1_clientCommands: 16004 ms after CA_ACTIVE; set name Task46BravoNew`
and `bo1_clientCommands: 22010 ms after CA_ACTIVE; quit` (`...B3-guest...:19320-19330`).
While `cl_paused` is 1, `CL_CheckUserinfo` sends nothing and `Com_Frame` keeps the bit, so the
server can only have the new name through the new flush. Case A shows no extra userinfo is
queued when nothing is pending (the drop name is the connect name), and case C shows the
unpaused path (bit sent and cleared before the later quit) leaves nothing for the flush — its
drop still shows the current name.

Environment note: the zombie autosave script fires while the host's local client is still dead
(`throwing script exception: Attempting to save while dead`, `maps/_autosave.gsc:79`) and
`com_errorMessage` is set. It is pre-existing (same in `build\run\task44-*`), visible behind the
message in the frames, and it does not affect the drop line or the message.

### Headed 800x600 (real window, real SendInput, PrintWindow client capture)

1. **Message frame**: real headed listen host (`+devmap zombie_cod5_prototype`, 800x600) plus a
   headless guest (private desktop, `bo1_clientCommands`) that connects as `Task46FrameConn`,
   pauses (`onlinegame 0` + the real `pause` command -> `cl_paused "1"`), renames to
   `Task46FrameNew` and quits without unpausing. Host log
   `2:Task46FrameNew EXE_DISCONNECTED` (`build\run\task46-f1-host\main\console_mp.log:16508`);
   host frame `docs/shots/task46-f1-host-15.jpg` is the real 800x600 back buffer with
   `Task46FrameNew left the game` top-left. The host exits 0.
2. **Pause-menu rename path**: real headed solo client, 800x600, driven only by SendInput
   (`%TEMP%\opencode\t46-headed-menu.ps1`, a copy of the Task 44 harness with a `TYPE:` step):
   Esc -> SETTINGS -> GAME -> hover SUBTITLES/ENABLE CONSOLE -> Down to PLAYER NAME -> Enter ->
   End + 24x Backspace -> type. Log: `dvar set name task46headednew` and
   `bo1_playername: 'task46headednew' -> 'task46headednew' (unchanged)` (commit) in
   `build\run\t46h-menu\main\console_mp.log:16503-16679`. Frames:
   `task46-t46h-menu-04-game-page.jpg` (row visible), `-08-typed.jpg` (field editing),
   `-09-committed.jpg` (`CLIENT renamed to task46headednew` message), `-12-resumed.jpg`.
   Exit 0 after `WM_CLOSE`.

Each capture is the client area (800x600), JPEG quality 88, and the harness's sampled-colour check
rejected <12 colours or >=97 % near-white+near-black (counts in the run transcripts
`%TEMP%\opencode\t46-headed-*-run.txt`).

### Crash reports

`C:\Users\Ryzen3600\Documents\BO1Zombies\crashdumps` was checked before the first run, once while
running and ~15 s after the last exit. Four new reports, all from diagnostic runs, none from the
accepted evidence runs:

| report | content | classification |
|---|---|---|
| `20261128-083613-43d2c7a-dirty-client` | `cscr_stringlist.cpp(142)` `totalRefCount = 2` at teardown | known, unassigned teardown assert; first headless pentagon host auto-quit after a client drop |
| `20261128-090052-43d2c7a-dirty-client` | `com_constantconfigstrings.cpp(99)` `gametype[0]` (`ls_mapname ARRAY`) | known `gametype[0]` assert path; a headed guest front-end/boot join that failed with `EXE_CONFIGSTRINGMISMATCH` |
| `20261128-091249-43d2c7a-dirty-client` | same `gametype[0]` assert (`cl_ingame 0`) | same failed headed guest join |
| `20261128-092034-43d2c7a-dirty-client` | `cscr_stringlist.cpp(142)` at teardown | known teardown assert on `WM_CLOSE` of the headed solo host |

The three accepted headless runs and the headed frame run ended with exit code 0 and created no
report.

## Files

- `src/client_mp/cl_main_mp.cpp` — the flush block in `CL_Disconnect` (16 lines with comment).
- `docs/shots/task46-headless-A.jpg`, `-B-paused.jpg`, `-C-unpaused.jpg` — headless rendered
  messages (copies of `bo1_30000/39000/43000.jpg` from the run folders).
- `docs/shots/task46-f1-host-15.jpg` — headed 800x600 `Task46FrameNew left the game`.
- `docs/shots/task46-t46h-menu-*.jpg` — headed pause-menu Game-tab rename series (12 frames).
- Logs: `build\run\task46-hl-{A,B3,C1}-{host,guest}\main\console_mp.log`,
  `build\run\task46-f1-host\main\console_mp.log`, `build\run\t46h-menu\main\console_mp.log`;
  stdout next to each in `build\run\task46-hl-*.out.txt`.
- Helpers: `%TEMP%\opencode\t46-hl.ps1` (headless host+guest cases), `t46-headed.ps1`
  (solo/menu diagnostics), `t46-headed-frame.ps1`, `t46-headed-menu.ps1`, `t46-run-menu.ps1`,
  build log `t46-build.log`. Diagnostic frames that were not kept are in
  `%TEMP%\opencode\t46-diagnostic-shots\`.

## Limitations

- A second **headed** client could not join the headed listen host in this build: the boot
  `+connect` is detected as a pending join (`bo1_joinclient`), but the client then fails
  `CCS_ValidateChecksums` with `EXE_CONFIGSTRINGMISMATCH` because it builds the MP default
  `configStrings_pc_mp_array_tdm` table (checksum 685916579) against the zombie server's
  -626359222, and the console `connect`/`onlinegame 0` route also did not complete a join.
  That is a pre-existing headed-join/config-string problem, independent of this change, and it is
  the same `com_constantconfigstrings.cpp(99)` assert already on the known ledger. The headed
  frame therefore uses a headless guest (allowed by the spec); the pause-menu rename itself is
  shown headed in the solo series above.
- The pause-menu rename in the headed **solo** run goes through the onlinegame=1 path, where
  `CL_PauseGame(1)` is skipped: the menu opens but `cl_paused` stays 0, so that run proves the
  UI/commit path, not the deferred bit. The deferred bit is proven headless (case B) with the
  real `pause` command and `cl_paused "1"`.
- The GSC `reportclientdisconnected` emitter does not run on these maps in this setup (one message
  line per drop). If a future map/mod calls it with a script-side stale name, the conditional
  `SV_DropClient` change from the spec would still be needed.
- The `_autosave.gsc` "Attempting to save while dead" script error remains (pre-existing).

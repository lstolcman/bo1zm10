# Task 46 - "left the game" message must show the current player name

Status: **DONE** (2026-11-28). Fix: `CL_Disconnect` flushes a pending USERINFO
(`dvar_modifiedFlags & 2`) before `disconnect`. Full write-up:
`docs/task46-disconnect-name.md`.
Repo: `C:\dev\projects\github\bo1zm10`

Source: extracted from the `PLAN.md` entry 46 during the doc-only task
registry migration (2026-11-28). This file is now the authoritative spec;
`PLAN.md` no longer carries task specs or status.

Implementing agent: read this file, `AGENTS.md`, `COMPILING.md` and the
"Current state" block of `handoff.md` before editing. Do only this task; the
queue and dependency order are in `dev/tasks/README.md`.

**Task 46 - "left the game" message must show the current player name**
(**TO BE STARTED**, 2026-11-28). Owner report: when a player disconnects
the game message reads `Unknown Soldier <n> left the game` instead of the
nickname that player used. It must show the player's current name in both
cases: a name set once at connect (`+set name`, config, Steam persona) and
a name changed during gameplay (pause-menu Player Name row, console
`set name`).

**Where the message comes from:** `SV_DropClient`
(`src/client_mp/sv_client_mp.cpp:1225-1361`) copies
`Com_DisplayName(drop->name, drop->clanAbbrev, 3)` into
`droppedClientName` (`:1269`) and broadcasts `EXE_LEFTGAME` as server
command `0x65`/`'e'` (`:1316-1343`); the client renders it as a game
message (`CG_GameMessage`, `cgame_mp/cg_servercmds_mp.cpp:1086-1091`).
Zombies can also emit the same message from GSC via
`GScrSP_reportclientdisconnected`
(`game_sp/g_scr_sp_players_x1.cpp:744-750`), which takes the name from
script. `client_t->name` is kept in sync with the `name` userinfo by
`SV_UserinfoChanged` (`:2402-2448`), and the Tab board / overhead read the
same userinfo through `ClientUserinfoChanged`
(`client_mp/g_client_mp.cpp:275-327`), so the in-game name and the drop
name normally agree.

**Root cause:** a rename can still be pending at disconnect.
`CL_CheckUserinfo` (`src/client_mp/cl_main_mp.cpp:3413-3427`) only sends
the reliable `userinfo` command when `!cl_paused &&
!UI_BO1PlayerName_IsEditing()`; Task 31/34 made `Com_Frame` hold the
userinfo bit while paused so a commit in Esc > Game is deferred until
unpause. `CL_Disconnect` (`:1328-1409`) queues the reliable `disconnect`
command at `:1405` **without flushing that bit**, so the server drops the
client with its connect-time name (the refused default becomes
`Unknown Soldier <n>` through `SV_ValidateName`) and builds `EXE_LEFTGAME`
from that stale value.

**Fix:** in `CL_Disconnect`, before adding `disconnect`, flush a pending
userinfo change: when `dvar_modifiedFlags & 2` is set, queue
`userinfo "<Dvar_InfoString(localClientNum, 2)>"` and clear the bit, using
the same shape as `CL_CheckUserinfo` (reliable ordering guarantees the
name arrives before the drop). Leave the guards in `CL_CheckUserinfo`
unchanged. No GSC/fastfile change: both emitters read the server name,
which is current once the flush runs. Only if the headless check shows
the GSC emitter still carries a stale name, make `SV_DropClient` prefer
`level.clients[clientNum].sess.cs.name` captured before `SV_FreeClient`
clears it (`:1296`, `g_client_mp.cpp:820`).

**Verification (headless first, then headed):** listen host + guest,
three cases - (A) guest connects with a nick and never renames; (B) guest
renames in the pause menu and quits without unpausing; (C) guest renames,
unpauses, then quits. Assert the server log `N:<name> EXE_DISCONNECTED`
and the in-game game message show the current name in all three, no
duplicate `userinfo`, no `EXE_CANNOTUSENAME`, exit 0, no assert. Headed
800x600: change the name in the Game tab, quit straight to menu, capture
the host's "X left the game" frame. Evidence:
`docs/task46-disconnect-name.md`, `docs/shots/task46-*.jpg` (800x600,
plus `%TEMP%\opencode` copies), logs under `build\run\task46-*`,
`handoff.md` updated; one detailed commit message then push to origin.

---

## Result / detailed summary (fill after implementation)

Status: **DONE** (2026-11-28). See `docs/task46-disconnect-name.md`.

- Fix: in `CL_Disconnect`, before the reliable `disconnect`, queue
  `userinfo "<Dvar_InfoString(localClientNum, 2)>"` and clear `dvar_modifiedFlags & 2`
  when the bit is set. `src/client_mp/cl_main_mp.cpp` only; no GSC/fastfile change and
  no `SV_DropClient` change (one message line per drop in every case).
- Validation: headless listen host + guest, cases A/B/C —
  `2:Task46Alpha`, `2:Task46BravoNew` (renamed while `cl_paused "1"`, quit without
  unpausing) and `2:Task46CharlieNew` (renamed, unpaused, quit) all
  `EXE_DISCONNECTED`, all rendered as `<name> left the game`; exit 0 both sides, no
  assert, no `EXE_CANNOTUSENAME`. Headed 800x600: `Task46FrameNew left the game`
  frame and the real Esc > Settings > Game > PLAYER NAME rename
  (`dvar set name task46headednew`).
- Evidence: `docs/shots/task46-*.jpg`,
  `build\run\task46-hl-{A,B3,C1}-{host,guest}`, `build\run\task46-f1-host`,
  `build\run\t46h-menu`, `%TEMP%\opencode\t46-*`.
- Limitation: a second headed client could not join the headed listen host
  (`EXE_CONFIGSTRINGMISMATCH` on the MP default config-string table, pre-existing and
  unrelated), so the headed frame leg used a headless guest; the pause-menu rename is
  shown in the headed solo series.
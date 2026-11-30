# Task 64 — a headed client joining a zombie listen host must not fail `EXE_CONFIGSTRINGMISMATCH`

**Status: DONE 2026-11-30** (started 2026-11-30)

Sources (reference only, do not edit):

- `docs/task46-disconnect-name.md`, Limitations: the second **headed** client could not
  join the headed listen host in the Task 46 build. `CCS_ValidateChecksums` failed with
  `EXE_CONFIGSTRINGMISMATCH`: the client built the MP default
  `configStrings_pc_mp_array_tdm` table (checksum 685916579) against the server's
  -626359222. Crash reports `20261128-090052-43d2c7a-dirty-client` and
  `20261128-091249-43d2c7a-dirty-client`, both ending on the
  `com_constantconfigstrings.cpp(99)` `gametype[0]` assert after the failed join.
- `todos/findings.md` item 2 (unassigned triage: same mismatch, "needs its own
  triage/decision"). Reference only; this spec is the promotion of that item.

## Goal

A headed client that connects to a zombie listen host (CREATE MATCH, or a dedicated
`+connect`) must:

- load the server's constant config-string table for the server's mapname/gametype
  (or an equivalent correct value set), not the database's default stringtable;
- pass `CCS_ValidateChecksums` (server and client checksums equal);
- reach `CS_ACTIVE`, load the map fastfile and play, with a correct HUD/scoreboard and
  no `gametype[0]` assert / crash folder;
- not change normal dedicated joins, the HTA `Server Host`/`Server Join` routes, or the
  listen host's own local client.

No protocol change unless the evidence requires one. A silent checksum skip is not
acceptable: the client must actually receive/fill the constant config strings.

## Relevant code (current tree)

- `src/universal/com_constantconfigstrings.cpp`
  - `CCS_LoadConstantConfigStrings` (line 101) builds
    `mp/configStrings/configStrings_pc_<mapname>_<gametype>.csv`, calls
    `StringTable_GetAsset`, then `StringTable_Checksum`. Missing assets are replaced by
    the database's default stringtable (`mp/defaultStringTable.csv`), so the function has
    no way to say "the table was not there".
  - `CCS_ValidateChecksums` (line 17) is the `EXE_CONFIGSTRINGMISMATCH` caller.
  - `CCS_GetConfigStringNum` / `CCS_GetConfigStringValue` read rows of the table that is
    currently installed.
- `src/client_mp/cl_parse_mp.cpp:336-411` `CL_ParseGamestate`: reads mapname/gametype and
  the server checksum, then loads the constant table and validates **before** the config
  strings are read. `CL_InitDownloads` at `:526` runs at the end of the same function.
- `src/client_mp/cl_main_mp.cpp:1842-1968` `CL_DownloadsComplete` → `CL_InitCGame`
  (`:1963`). `CL_InitCGame` (`src/client_mp/cl_cgame_mp.cpp:1103-1170`) reads config
  string 0's mapname and calls `Com_LoadLevelFastFiles(mapname)` at `:1131`, i.e. the
  map fastfile is loaded **after** the gamestate table load/validation.
- `src/server_mp/sv_init_mp.cpp:704-709` `SV_SpawnServer` loads the constant table right
  after `Com_LoadLevelFastFiles(server)` (`:649`).
- `src/client_mp/sv_client_mp.cpp:1544-1586` writes mapname/gametype/`CCS_GetChecksum()`
  and omits only the constant config strings that match its own table.

## Working hypothesis to prove or reject

At `CL_ParseGamestate` the joining client has not loaded the server's map fastfile yet,
so `StringTable_GetAsset("mp/configStrings/configStrings_pc_<map>_<gametype>.csv")`
finds nothing and the database substitutes `mp/defaultStringTable.csv`. The resulting
checksum does not match a server whose table load succeeded (the server's table load can
win or lose the same race; the existing "working" joins may be matching only because both
sides fell back to the default table). The fix must make both sides install the real
table before the server writes / the client validates the checksum.

## Control (current exe, before the fix)

- Baseline: HEAD `a062766`, `dist\game\BO1Zombies.exe` SHA-256
  `B21A0ABAFAC85A39DD11D479188CF89808C2F825937F9073E23EB925638D5749`,
  `version.txt` build hash `f384dee...-dirty`.
- A headed listen host at 640x480 (Zombies → Online → CREATE MATCH → Start Match) plus a
  second **headed** client that joins with `+connect 127.0.0.1:3074` (or the console
  `connect` route / `Server Join.hta`).
- `+set developer 1` on both sides records the existing
  `CCS: CCS_LoadConstantConfigStrings <file>: <checksum>` and
  `CCS: CCS_GetChecksum: <checksum>` lines. Expected failure:
  `Could not load stringtable "mp/configStrings/configStrings_pc_<map>_<gametype>.csv"`,
  `Our config string checksum ... doesn't match the server's checksum ...`,
  `Com_ERROR: EXE_CONFIGSTRINGMISMATCH`, plus the `gametype[0]` crash report if the client
  lands back on the menu.
- Also record the Task 46 case (host has rotated to `mp_array`) if the zombie map itself
  only reproduces the table miss but not the mismatch.

## Fixed (rebuilt exe)

- Same join: the client log shows the real `<file>: <checksum>` for the server's map and
  gametype, equality with the server checksum (from the same server log), no
  `EXE_CONFIGSTRINGMISMATCH`, `CL_InitCGame`, `CS_ACTIVE` and a playable world.
- The server log shows the same real table and checksum as the client.
- HUD/scoreboard sane (no `gametype[0]` assert, no new crash folder).

## Acceptance

1. Control reproduces `EXE_CONFIGSTRINGMISMATCH` (or, if the race does not reproduce on
   the zombie map, the Task 46 `mp_array` case is reproduced with the same
   `685916579` vs server checksum lines).
2. Fixed client joins the zombie listen host, reaches `CS_ACTIVE`, the map loads, both
   clients play; server/client constant table checksums are equal and are the real map
   table, not the `mp/defaultStringTable.csv` fallback.
3. Dedicated `+connect` client and the HTA host/join still boot and connect; normal MP
   paths unchanged.
4. No new `Com_ERROR`/assert/crash folder.

## Build / evidence

- Rebuild Release with `dist\_COMPILE_RELEASE.bat` from an x86 VS 2022 developer prompt;
  record the exe SHA-256 and `version.txt`.
- Evidence: control and fixed logs (`%TEMP%\opencode\t64-*`, `build\run\t64-*`), a JPG of
  the joined client in the world, exact mapname/gametype/filename/checksums, crash
  folders checked before/after.

---

## Result / detailed summary

**DONE 2026-11-30.** Full write-up: `docs/task64-configstring-mismatch.md`.

- Control reproduced the Task 46 failure exactly on the Task 63 exe with a headed
  `+devmap mp_array` listen host + headed boot `+connect` client: client table
  lookup missing, fallback checksum 685916579 vs server -626359222,
  `EXE_CONFIGSTRINGMISMATCH` (`build\run\t64-ctl4`). A CREATE MATCH
  `zombie_theater` control joined because the zombie maps' table is empty
  (`rows=0`); the non-empty table is the MP-rotation case.
- Fix: `CL_ParseGamestate` stores the gamestate table request and clears the table;
  `CL_InitCGame` loads the real table after `Com_LoadLevelFastFiles`, validates the
  stored server checksum and refills every omitted constant config string before
  `CG_Init` (`CL_ApplyDeferredGamestateConstantConfigStrings`,
  `src/client_mp/cl_parse_mp.cpp`). Demos keep the immediate path.
- Fixed `dist\game` `36632B24...D2CF`, version `2026-11-30T10:36:09.3Z`
  `a062766-dirty`. `t64-fix6` (mp_array): table `rows=1243 cols=2` -626359222,
  `refilled 775 ... kept 481`, server/client checksums equal, `CS_ACTIVE`,
  `CL_InitCGame 22.76 s`. `t64-fix7` (CREATE MATCH theater): rows=0 -615138843,
  `refilled 0 ... kept 884`, `CS_ACTIVE`, `CL_InitCGame 8.83 s`, world frames
  `docs/shots/task64-fixed-join-theater.jpg` / `-mparray.jpg`.
- HTA dedicated `zombie_pentagon` join: client table -1584606261 (
  `deferred checksums ... -1584606261`), `CL_InitCGame 8.36 s`, no mismatch; the
  known Task 63 HTA `CS_ACTIVE` stall is unchanged.
- No new crash folder from the final build. Two intermediate-build reports
  (`20261130-110346` `cm.mapEnts` from the rejected preload reuse,
  `20261130-111832` `stringData[0]` from the first refill) are kept and explained.
- Limits: the zombie tables are empty, so the visible fix is for non-empty
  (MP/rotation) tables; the mp_array client stops at CHOOSE A TEAM; a mismatch now
  reports after the map load; the HTA stall and the pre-existing material warning
  remain.

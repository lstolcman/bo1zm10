# Task 80 - `fs_mods`: comma-separated list is the suggested form

Status: DONE 2026-12-09

Branch: `dedicated-server-configs-parser-fix` (no engine rebuild or deployment in
this task; those belong to later workers)

## Goal

Make `fs_mods kbcoop,task8shots` the canonical, suggested form everywhere the
project writes or documents mod lists. Both `fs_mods "aa bb"` and
`fs_mods aa,bb` already parse correctly in `FS_ModStackParse`
(`src/universal/com_files.cpp:2403`, `2412-2417`), so this is a launcher,
helper and documentation change only. The quoted space form stays supported as
an optional fallback, but the comma form must be the one shown first, with a
short caution about the 9ebf9da whole-`+set`-clause quoting bug.

## Scope

- Change the six launchers in `dist/` that hold `var MODS = "kbcoop task8shots";`
  and `p.push("fs_mods \"" + MODS + "\"");` so they hold
  `var MODS = "kbcoop,task8shots";` and `p.push("fs_mods " + MODS);`:
  `Run game.hta`, `Server Host.hta`, `Server Host DEDICATED LAN.hta`,
  `Server Host DEDICATED INTERNET.hta`, `Server Join via IP.hta`,
  `Join server DEBUG.hta`.
- Change the dynamic mod-list builders `tools/mod-launcher.hta` (`addMod` and the
  mapkit/horde/zinfo/noperks branches), `tools/horde_flags.js` and
  `tools/nightmare_flags.js` so they emit comma-separated lists. Preserve mod
  order and every flag, including combined cases (mapkit + horde + zinfo +
  noperks + nightmare + hitmarker/spawnrate etc.); adapt regexes as needed.
  Update the `specnote` text that mentions `fs_mods mapkit horde zinfo`.
- Update documentation prose that shows the old quoted form:
  `docs/server/linux/README.md` (systemd unit template, the paragraph around
  lines 80-86 and the verification note around lines 139-147),
  `examples/README.md` and `examples/linux/server/README.md`. Keep all
  placeholders and do not change deployed master keys or private paths.
- Add `docs/task80-fsmods-comma-parsing.md` with before/after examples,
  validation and limitations.

## Method

1. Grep the repo for every `fs_mods` emitter and documentation mention, then
   edit only the listed launchers, helpers and docs. Do not touch `src/`.
2. Verify generated strings: each launcher must contain the literal
   `fs_mods kbcoop,task8shots` with no surrounding quotes; dynamic builders must
   join their mods with commas in the original order. Run a small local harness
   (node) for the combined cases where practical; otherwise record a careful
   code review rather than claiming a run.
3. Start the existing dedicated server (no rebuild) with
   `+set fs_mods kbcoop,task8shots` and inspect `server.log` / `main/console_mp.log`
   for `fs_mods: hooks of mods/kbcoop` and `fs_mods: hooks of mods/task8shots`
   with no `fs_mods: '...' skipped`. Save the exact log path.
4. Grep again for remaining emitters and confirm only the intentional
   optional-form helpers remain (`tools/headless.ps1`, `soak10.ps1`,
   `soak10-headed.ps1`, `damage79.ps1`, `wsl-*.sh`,
   `tools/debian13-docker-test.sh`).
5. Fill the result section below, set the registry row to DONE, and commit only
   the files this task changed with explicit paths. Do not push, build or
   deploy.

## Acceptance

- No `src/` change; no rebuild or deployment.
- All six dist launchers emit an unquoted comma list; the quoted space form is
  documented only as an optional fallback with a comma suggestion and the
  whole-`+set` quoting caution.
- Dynamic builders produce comma-joined lists with every expected mod in the
  original order for combined cases, and their docs/prose use commas.
- Documentation examples use `+set fs_mods kbcoop,task8shots` and keep all
  placeholders.
- Startup evidence shows both mods hooked and no `fs_mods: '...' skipped`, or an
  exact, honest limitation statement if only a short startup was possible.
- Repo-wide grep shows no unintended old quoted-form emitters.
- `docs/task80-fsmods-comma-parsing.md`, the filled result stub and a DONE 2026-12-09
  registry row.

## Out of scope

- Engine/C++ parsing changes (`FS_ModStackParse`) and any binary rebuild or
  redeploy.
- Changing verification/soak helpers (`tools/headless.ps1`, `soak10.ps1`,
  `soak10-headed.ps1`, `damage79.ps1`, `wsl-*.sh`,
  `tools/debian13-docker-test.sh`): they use the still-valid optional quoted
  form and changing them is not part of this task.
- Tasks 77/79, everything under `todos/`, and any parked task.

---

## Result / detailed summary

**DONE 2026-12-09.** No `src/` change, no rebuild, no deploy. The six `dist/`
launchers now emit `fs_mods kbcoop,task8shots` unquoted; `tools/horde_flags.js`,
`tools/mod-launcher.hta` and `tools/nightmare_flags.js` emit comma-joined lists
in the original mod order; current dist/docs/examples/mods prose shows the
comma form with the quoted space form only as an optional fallback and the
9ebf9da whole-`+set` quoting caution retained. Verification/soak helpers were
left unchanged by order.

A node harness ran the real HTA/JS builder code for 14 combined cases: 14/14
PASS, with the all-extras case producing
`mapkit,horde,nightmare,zinfo,noperks,hitmarker,unlimitedpap,spawnrate`. A
short headless dedicated startup (`tools/headless.ps1`, `-Zombies`, stock
`build-dist\Release` client, no rebuild) exited 0 after 33 s and logged both
`fs_mods: hooks of mods/kbcoop` and `fs_mods: hooks of mods/task8shots` with no
`fs_mods: '...' skipped`. Log:
`%TEMP%\opencode\task80\headless.log`. The separate dedicated exe crashed with
exit 3 during `FS_Startup` before hooks in three attempts; that crash was not
diagnosed or rebuilt here. Full write-up `docs/task80-fsmods-comma-parsing.md`.

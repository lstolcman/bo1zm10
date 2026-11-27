# Points persistence, stable player identity and loadout saving (reference)

> **REFERENCE ONLY — DO NOT IMPLEMENT.**
>
> This file records an option that can be added later. It is **not** a task, not a
> bug, and not part of any task set. When running the project task list (`PLAN.md`,
> `PROGRESS.md`, `handoff.md`), skip `todos/`. Do not change
> `mods/kbcoop/maps/kbcoop/_kbcoop.gsc`, the server persistence code, the HWID
> code, the runner configs or the zone layout because of this file.
>
> The current behaviour is a session-only, name-keyed, points-only record; this is
> the design note for a future stable-GUID/HWID points store and, separately, a
> full loadout save.
>
> Promote an item from here into a real task only after an explicit user decision.

Date: 2026-11-26

## Why this exists

The user asked for points to survive a disconnect/rejoin ("some kind of guid
saving ... remember the points ... re-add them when they rejoin", under a cvar).
Task 18 and Task 11b Part B were started but **stopped on 2026-11-26** and are
parked here as a feature. The WIP code and a detailed resumable handoff live on
the separate branch `task18-points-persistence`; `main` keeps only this note (and
the plan entry is marked stopped).

Short answer:

- **Points:** a partial, name-keyed, **in-memory** record already exists and is
  session-only. It is not a real GUID system. A future feature should key it by a
  stable GUID/HWID, write a server-side file, and restore at spawn so points
  survive a disconnect, a duplicate name and a server restart.
- **Stats:** kills/headshots/downs are **not** persisted. The Tab headshot column
  already showed 0 for everyone, which is a separate scoreboard issue.
- **Loadout:** weapons, perks and ammo are **not saved at all**. A rejoining
  player is a new entity and gets the normal zombie spawn loadout (starting
  pistol/knife/grenades), not the weapons/perks they had. Mid-round they usually
  spectate until the round ends, then spawn fresh. Restored points let them
  rebuy, but the gear is gone — the same as a normal zombie death (points kept,
  weapons/perks lost), not a full character save.

## Current behaviour / evidence

### Session-only, name-keyed points record

`mods/kbcoop/maps/kbcoop/_kbcoop.gsc` (Task 18 hook comments around lines
10-18, 121-290):

- `level.kbcoop_saved_points[key]` / `level.kbcoop_has_record[key]` are in-memory
  GSC arrays, created in `kbcoop_points_init()` (around line 144).
- The key is `kbcoop_player_key()` (around lines 192-202):

  ```gsc
  if ( IsDefined( self.guid ) && self.guid != "" )
      return self.guid;
  if ( IsDefined( self.playername ) )
      return self.playername;
  return "" + ( self GetEntityNumber() );
  ```

  `self.guid` is **not exposed to GSC in practice** (the client field table has
  `playername` only; the server keeps `gclient.sess.cs.xuid` but there is no
  script accessor). The fallback is therefore the player name, or the entity
  number.
- `kbcoop_track_points()` (around lines 274-290) saves `self.score` into the
  record **once per second** while connected, until `disconnect`.
- `kbcoop_apply_join_points()` (around lines 215-270) restores the record only
  if the player is **still at 0 points** after the connect; a normal round-1
  grant makes `score > 0`, and then the function leaves the value alone.
- The record is **session-only**: a server restart clears `level.kbcoop_*`; a
  different name misses the key; duplicate names collide (last writer wins); the
  record is not validated or atomic.
- The observed Task 8 10-player run `task8-10a` showed **Player 3 = 0 points**
  after a watchdog restart/rejoin at 114 s, while the other players had the
  initial points. That is the failure this feature is meant to fix. A first-time
  late joiner still gets the captured initial value; that is **not** the feature.
- The captured 10-player `difficulty_init` grant is **3000**, not 3200 (Task 12
  audit: only the 1p-4p `zombie_score_start_*` CSV rows exist; 5p+ falls back to
  3000). The user-specified **3200** is a brand-new-player default and must be
  reconciled in the future implementation; do not hardcode one number.
- The `bo1_late_join_initial_score` cvar (Task 11b Part A) can override the
  first-join grant, but it cannot remember a returning player.
- The Tab headshot column shows 0 for everyone, even players with kills; that is
  a separate finding, not a persistence bug.

### What is not saved

- Kills/headshots/downs: not persisted (and the scoreboard fields are not fully
  trustworthy yet).
- Weapons/perks/ammo: not saved. A rejoin is a new entity with the normal spawn
  loadout. Restored points are the only continuity.
- Normal death/round respawn: the GSC connect path does not run, so points are
  kept and gear is lost as usual. A future implementation must not reset or
  re-grant points on a normal respawn.

## Options

### A. Points only, stable key + server file (recommended first step)

- Stable key: prefer a real GUID/XUID/SteamID when present; otherwise a
  client-computed Windows HWID (SMBIOS baseboard serial + system UUID + system
  disk serial, SHA-256, `bo1hwid:v1:` tag) with `bo1_hwid_override` for tests.
  The HWID is spoofable; treat it as a persistence key, not anti-cheat.
- Server-authoritative file under `fs_homepath` (never the game install), atomic
  temp+rename, load on server start, save on disconnect/round end/shutdown/
  periodic. GSC cannot do file I/O; use a small C++ server store and a GSC
  builtin/accessor for get/set, or implement the restore in the server module.
- Brand-new identity: decide 3200 (user default) vs the captured 3000 and
  document; returning identity: saved points. Keep the first-join/late-join
  behavior intact.
- Cvar(s): `bo1_persist_points` (on/off), `bo1_persist_points_file`,
  `bo1_persist_new_points` (3200), `bo1_hwid_override`, a clear/reset command.
- Tests: same machine rejoin restores points, no double grant; server restart
  restores from file; different override starts at the new-player default;
  6/8/10 headless clients get distinct override keys; corrupt/missing file starts
  empty with a `.bak`; cvar off is exactly the old behavior.

### B. Points + verified stats

Extend the record with kills/headshots/downs **only after** the scoreboard fields
are verified correct. The Tab headshot column is currently 0 for everyone, so
persisting it today would store the wrong value.

### C. Full character/loadout save

Save weapons/perks/ammo and restore them on rejoin. This changes the normal
zombie death/rejoin rules (points kept, gear lost) and needs a deliberate product
decision; it is a separate feature, not part of A/B. A mid-round rejoin usually
spectates until the round ends, so the restore would happen at the next spawn.

## Caveats / what to test

- A client-supplied HWID/GUID is **spoofable** and privacy-sensitive. Log only a
  short hash prefix and the source, never raw serials or full HWIDs. Do not use it
  as identity proof or anti-cheat.
- Do not write to `pluto_t5_full_game` or the install; use `fs_homepath`.
- A server restart must load the file before the first spawn; a corrupt file must
  not crash the server.
- Duplicate names/keys: decide last-write-wins or max-merge and document.
- Do not re-grant points on a normal death/round respawn.
- The first-join/late-join path (`kbcoop_apply_join_points`,
  `bo1_late_join_initial_score`) must keep working for a genuinely new player.
- The 3200 user default vs the captured 3000 must be explicit in the docs and
  tests; do not silently pick one.

## Recommendation

Implement **A** first (stable key + file + points), prove rejoin and server-restart
restore with 6/8/10 distinct override keys, then decide whether **B** is worth it
once the stat fields are trusted. Keep **C** separate; it is a different feature
with different death/rejoin semantics.

## References

- `PLAN.md` Task 18 (stopped 2026-11-26), Task 11b Part B (stopped with it) and the
  Task 12 score-value audit.
- WIP branch `task18-points-persistence` and its
  `docs/task18-points-handoff.md` (resume instructions, exact files/tests).
- `mods/kbcoop/maps/kbcoop/_kbcoop.gsc` — the current session record and the
  Task 18 hook comments.
- `mods/task8shots` — late-join/spawn/timeout evidence; `task8_spawn_timeout`,
  `kbcoop_points` logs.
- `docs/task13-scaling.md` — 10-player rounds, initial points, scoreboard fields.
- `PROGRESS.md` — Task 8 `task8-10a` Player 3 zero-point rejoin evidence and the
  Task 12 audit.

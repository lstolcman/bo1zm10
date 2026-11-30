# Task 53 - SP front-end chair cuffs and seated hands

Status: **ON HOLD / NOT QUEUED** (2026-11-29).
Repo: `C:\dev\projects\github\bo1zm10`

Promoted from `todos/feature/frontend-chair-cuff-hands.md` at the owner's request.
The owner asked for it to be **on hold**, so it is listed in `dev/tasks/README.md`
section C (parked / stopped / moved), not section A. **Do not start it from the
queue.** Only an explicit owner request can move it to `TO BE STARTED`.

Implementing agent (only after the owner un-holds it): read `AGENTS.md`,
`COMPILING.md`, the "Current state" block of `handoff.md`, `dev/tasks/README.md`
and this file before editing. Do only this task.

## Problem

Owner report (2026-11-29, headed front end, looking down at the lap): the leather
chair cuffs and the seated model's hands intersect — the hand comes out through the
side of the cuff. Screenshot: `dev/bugs/handsmainmenu.png` (red circle on the left
wrist and on the right wrist/cuff edge).

Looking down at the cuffed hands is correct and stock: the retail SP main menu
lets the player look down at the restraints and break free. The camera/POV is not
the problem; the mismatch is in how the animated cuff props are played in this
port.

## Context / stock setup

The stock `maps/frontend_anim.gsc` (inside `zone/Common/frontend.ff`) does not
build one rigid chair+hands scene. `setup_idle_animation()`:

- spawns `level.player_hands = Spawn_anim_model("player_body")` (line 478),
  sets `level.player_hands.animname = "player"` (484), links the player with
  `self PlayerLinkToAbsolute(level.player_hands, "tag_origin")` (488), calls
  `self HideViewModel()` (492) and starts the body loop
  `sync_node thread anim_loop_aligned(level.player_hands, "idle_player", "tag_origin", "stoplooping")`
  (502);
- spawns the two cuffs as separate animated props:
  `level._leftstrap = Spawn_anim_model("strap")` (506) and
  `level._rightstrap = Spawn_anim_model("strap")` (510), gives both
  `UseAnimTree(level.scr_animtree["strap"])` (516-517), and starts
  `leftstrap_idle` / `rightstrap_idle` loops aligned to `int_anims_align_struct`
  (519-520).

`init_prop_anims()` (lines 41-57) maps the cuff anims in the `animated_props`
tree: `p_interrogation_leftstrap_idle` / `p_interrogation_rightstrap_idle`, plus
the struggle and breakout anims. The cuff idle loop is what positions the cuff
around the wrist; the body idle loop only controls the hands.

The repo's mod starts those stock threads from
`mods/task10lobby/maps/frontend.gsc:1488-1493`
(`frontend_anim::setup_idle_animation()`, `chair_trigger_setup()`,
`window_ambient_anims()`, `player_camera_movment_tracker()`,
`out_of_chair_idle_control()`).

## Current evidence (`build\Release\main\console_mp.log`)

- The server has the cuff tree:
  `bo1_animtree: inst=0 user=1 index=6 file=animated_props nodes=17 values=0 animcheck=0`.
- The client tree log lists only `multiplayer`, `player` and `generic_human`:
  `bo1_animtree_client: file=multiplayer source=1 tree=8 nodes=809`,
  `file=player source=1 tree=4 nodes=31`,
  `file=generic_human source=1 tree=1 nodes=2554`.
  No `animated_props` retrieval line appears, even though the cuffs use that tree.
- Anim-command replay is still dropping commands:
  `bo1_animcmd_drops: time=450838 read=1051 replay=612 watermark=450150 out_of_order=0 no_dobj=36 no_tree=0 unresolved=445 ...`
  (the count grows with time; the earlier commit measured 48, so this is not a
  single fixed residue).
- A prop tree rejection is logged:
  `bo1_animcmd: anim name hash 553455173 not in this tree (size 7), command skipped`.
- The cuff idle names (`leftstrap_idle` / `rightstrap_idle`) do not appear in the
  current log, while `int_interrogation_chair_idle` does.
- `bo1_animcmd_lowrate: ... ent 142 eType 6 type 4 name int_interrogation_chair_idle weight 1.000 rate 0.0000`
  is **not** proof that the body idle loop is frozen. `int_interrogation_chair_idle`
  is also used by `anim_first_frame` on the hidden drift linker
  (`frontend_anim.gsc:899`; `_anim.gsc:1129` calls
  `SetAnimKnob(animation, 1, 0, 0)` deliberately to hold the first frame). The body
  loop itself is `AnimScripted` (type 3, rate 1). The cuff loop is the part that is
  missing from the log.

## Hypothesis

The client's `animated_props` tree/command resolution for the cuff props is
incomplete, or the cuff entity's `animtreeIndex` is not reaching the client. The
cuff stays in its bind/first-frame pose (open cuff) while the body hands animate,
so the wrist can pass through the cuff. This is the same class of problem Task 23
fixed for the 36 host-only `generic_human` zombie anims: a client tree pruned to
the names the cgame scripts reference. It is not a static "move the cuff" offset.

## Steps

1. **Reproduce headed first.** Front end, press a key, look down at the lap; take
   a frame with both wrists in view. Run with `bo1_animcmd_debug 1` and
   `bo1_measure 1` (plus `bo1_measure_anims 1`,
   `bo1_measure_animscripted_cl 1`) and keep `console_mp.log`.
2. **Probe the two cuff entities.** Add a temporary `bo1_animcmd_debug`-gated
   probe that prints, once per second or on change: entity number, model name,
   `s.animtreeIndex`, client DObj / tree size and tree file, and the applied
   `leftstrap_idle` / `rightstrap_idle` weight/time. On the server, print the
   stored command for the cuff entities (type, name, weight/time/rate) and the
   `animtreeIndex` actually sent.
3. **Classify the failure** before changing anything:
   - client tree missing/pruned -> Option A;
   - tree present but cuff `animtreeIndex` 0 / wrong -> Option B;
   - commands stored but dropped as `unresolved`/`no_dobj` -> Option C;
   - anim applied but cuff still offset -> Option D.
4. **Minimal fix for the confirmed cause.**
   - **A (tree):** seed the cuff anim names into `animated_props` before
     `Scr_PrecacheAnimTrees` on a client (`CGScr_LoadScripts` /
     `cg_main_mp.cpp`), following the Task 23 `bo1_animtree_preload` pattern for
     `generic_human`. `animated_props` is only 17 nodes on the server, so loading
     it complete is also plausible; the 7378-node `generic_human` problem does not
     apply.
   - **B (index):** verify the `ET_MOVER` `animtreeIndex` path in
     `src/qcommon/sv_msg_write.cpp` and `src/cgame_mp/cg_ents_mp.cpp`
     (`spAnimMover` / `CG_GetAnimations`) for props, not only the seated body.
   - **C (commands):** fix the name-hash/tree resolution or DObj build for the
     cuff entities; do not just raise the debug counter.
   - **D (alignment):** inspect the map's `int_anims_align_struct` and the cuff
     model's alignment; do not move the straps by hand.
5. **Verify.** Headed front end looking down: the idle loop shows both wrists
   inside the cuffs; then trigger both struggle anims and the breakout, and check
   them. Return to the menu after QUIT/level end and re-check. Run one zombie map
   load to ensure the anim-command change did not disturb `generic_human` or the
   zombie maps. No `Com_ERROR`, assert, or new crash folder.
6. **Document.** Write `docs/task53-front-end-chair-cuffs.md` with the before/after
   frames, log lines, root cause (`file:line`), fix, validation, files/evidence
   and limitations. Use the detailed commit template from `AGENTS.md`.

## Validation

- Headed 800x600 or desktop resolution, owner launch line
  (`bo1_zombies 1`, `fs_b`/`fs_h`, `fs_cdpath`, `logfile 2`).
- Before/after JPGs of the lap/hands view; idle, left struggle, right struggle,
  breakout.
- `bo1_animcmd_drops` unresolved count for the cuff names goes to 0 (or the
  remaining count is explicitly explained).
- One zombie map load with no new errors; no `Com_ERROR`, assert, device loss, or
  new crash report.

## Files / evidence

- Code (expected): `src/cgame_mp/cg_main_mp.cpp`,
  `src/cgame_mp/cg_anim_commands.cpp`, `src/cgame_mp/cg_ents_mp.cpp`,
  `src/qcommon/sv_msg_write.cpp`, possibly `src/game_sp/g_anim_commands_sp.cpp`.
- Mod: `mods/task10lobby/maps/frontend.gsc` (stock threads, do not change unless
  the probe proves the script is at fault).
- Evidence: `dev/bugs/handsmainmenu.png` (owner frame);
  `build\Release\main\console_mp.log`; new `docs/task53-*` and
  `docs/shots/task53-*`.
- Reference note: `todos/feature/frontend-chair-cuff-hands.md` (REFERENCE ONLY).

## Limitations

- Do not hide the body or the cuffs to "fix" the overlap; keep the stock
  `HideViewModel()` and chair/body link.
- Do not change `bo1_frontend_lookyaw` / `bo1_frontend_lookpitch` for this issue;
  the look clamp is separate and already accepted.
- Do not change the task queue while working on this task.
- The owner screenshot is from a solo front end; a joined client is not covered
  until tested.

---

## Result / detailed summary

**Not run — ON HOLD / NOT QUEUED (2026-11-29).** No implementation, no code
changes. This spec exists so the reference note is promoted without entering the
queue. The result section will be filled only after the owner explicitly un-holds
the task.

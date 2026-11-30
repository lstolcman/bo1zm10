# SP front-end chair cuffs clip through the seated hands (reference)

> **REFERENCE ONLY — DO NOT IMPLEMENT.**
>
> This file records an option that can be added later. It is **not** a task, not a
> bug, and not part of any task set. When running the project task list (`PLAN.md`,
> `PROGRESS.md`, `handoff.md`), skip `todos/`. Do not change the front-end chair
> straps, the seated body model, `frontend_anim.gsc`, the cgame anim-command path or
> the front-end camera because of this file.
>
> This is an extension of the Task 42/50 front-end camera work: the POV is now the
> seated player's head, and the stock animated cuffs are expected to sit around the
> wrists.
>
> Promote an item from here into a real task only after an explicit user decision.

Date: 2026-11-29

**Promoted 2026-11-29:** `dev/tasks/task53-frontend-chair-cuffs/` as
**ON HOLD / NOT QUEUED** (section C of `dev/tasks/README.md`). This file remains
reference-only; the task spec is authoritative if the owner un-holds it.

## Why this exists

Owner report (2026-11-29, headed front end, looking down at the lap): the leather
chair cuffs and the seated model's hands intersect — the hand comes out through the
side of the cuff. Screenshot: `dev/bugs/handsmainmenu.png` (red circle on the left
wrist and on the right wrist/cuff edge).

Looking down at the cuffed hands is correct and stock: the retail SP main menu
lets the player look down at the restraints and break free. The camera/POV is not
the problem; the mismatch is in how the animated cuff props are played in this
port.

## Current behavior / evidence

### Stock setup (extracted from `zone/Common/frontend.ff`, `maps/frontend_anim.gsc`)

`setup_idle_animation()` does not build one rigid chair+hands scene. It spawns
separate animated models and links the player to the body:

- `level.player_hands = Spawn_anim_model("player_body")` (line 478);
  `level.player_hands.animname = "player"` (484);
  `self PlayerLinkToAbsolute(level.player_hands, "tag_origin")` (488);
  `self HideViewModel()` (492);
  `sync_node thread anim_loop_aligned(level.player_hands, "idle_player", "tag_origin", "stoplooping")`
  (502).
- `level._leftstrap = Spawn_anim_model("strap")` (506) and
  `level._rightstrap = Spawn_anim_model("strap")` (510).
- `level._leftstrap UseAnimTree(level.scr_animtree["strap"])` / right (516-517).
- `align_struct thread anim_loop_aligned(level._leftstrap, "leftstrap_idle", undefined, "stoplooping")`
  and the right cuff (519-520).

`init_prop_anims()` (lines 41-57) maps the cuff anims in the `animated_props`
tree: `p_interrogation_leftstrap_idle` / `p_interrogation_rightstrap_idle`, plus
the struggle and breakout anims. The cuff idle loop is what closes/positions the
cuff around the wrist; the body idle loop only controls the hands.

The repo's mod starts those stock threads from
`mods/task10lobby/maps/frontend.gsc:1488-1493`
(`frontend_anim::setup_idle_animation()`, `chair_trigger_setup()`,
`window_ambient_anims()`, `player_camera_movment_tracker()`,
`out_of_chair_idle_control()`).

### Current build evidence (`build\Release\main\console_mp.log`)

- Server tree exists:
  `bo1_animtree: inst=0 user=1 index=6 file=animated_props nodes=17 values=0 animcheck=0`.
- Client tree log lists only `multiplayer`, `player` and `generic_human`:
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

### Hypothesis

The client's `animated_props` tree/command resolution for the cuff props is
incomplete or the cuff entity's `animtreeIndex` is not reaching the client. The
cuff stays in its bind/first-frame pose (open cuff) while the body hands animate, so
the wrist can pass through the cuff. This is the same class of problem Task 23 fixed
for the 36 host-only `generic_human` zombie anims: a client tree pruned to the names
the cgame scripts reference. It is not a static "move the cuff" offset.

## Options

### A. Probe first (recommended)

Add a temporary client probe for the two cuff entities and print, once per second:

- entity number, model name, `s.animtreeIndex`;
- client DObj / tree size and tree file;
- applied anim names and weights/times for `leftstrap_idle` /
  `rightstrap_idle` and the body's `int_interrogation_chair_idle`;
- whether `bo1_animcmd` stored/sent the cuff commands (server side).

This tells us whether the tree is missing, the tree is wrong, or the commands are
dropped. Do not change the pose/offsets before this.

### B. Seed / complete the client `animated_props` tree

If the client tree is pruned or missing the cuff names, seed the cuff anim names
into `animated_props` before `Scr_PrecacheAnimTrees` on a client
(`CGScr_LoadScripts` / `cg_main_mp.cpp`), following the Task 23
`bo1_animtree_preload` pattern for `generic_human`. `animated_props` is only 17
nodes on the server, so loading it complete is also plausible; the 7378-node
`generic_human` problem does not apply here.

### C. Fix the mover `animtreeIndex` path

If the cuff entity's `animtreeIndex` is not sent or not used by
`CG_GetAnimations`' `ET_MOVER` branch, check `src/qcommon/sv_msg_write.cpp`
(mover table field on any SP level) and `src/cgame_mp/cg_ents_mp.cpp`
(`spAnimMover` / `CG_GetAnimations`). This path was changed by the recent
front-end anim work and should be verified for props, not only for the seated
body.

### D. Only then adjust alignment

If the cuff anim plays but the cuff is still offset, inspect the map's
`int_anims_align_struct` and the cuff model's alignment. Do not move the straps
by hand; the stock script derives the placement from the alignment struct and the
cuff animation.

## Caveats / what to test

- Keep `HideViewModel()` and the stock chair/body link; do not hide the body or
  the cuffs to "fix" the overlap.
- Re-check the idle, both struggle anims (`rightstrap_struggle_*`,
  `leftstrap_struggle_*`) and the breakout (`*strap_breakout`) after the fix.
- Re-check the front end after QUIT/return to menu, not only on first boot.
- Re-check one zombie map load for the anim-command path; the change must not
  disturb `generic_human` or the zombie maps.
- No code change from this file. It stays reference-only until promoted.

## Recommendation

Probe the two cuff entities first. If the `animated_props` client tree is missing or
pruned, seed/complete that tree (Option B), then verify a headed front end looking
down at the lap shows both wrists inside the leather cuffs while the idle loop is
playing.

## References

- Screenshot: `dev/bugs/handsmainmenu.png`.
- Stock script: `maps/frontend_anim.gsc` in `zone/Common/frontend.ff`
  (`setup_idle_animation` lines 467-520; `init_prop_anims` lines 41-57); extracted
  copy for this session in
  `%TEMP%\opencode\frontend-extract\maps\frontend_anim.gsc`.
- Helper: `maps/_anim.gsc` in `zone/Common/code_post_gfx.ff`
  (`anim_loop_aligned` line 339, `anim_first_frame_on_guy` line 1103,
  `SetAnimKnob(animation, 1, 0, 0)` line 1129); extracted copy in
  `%TEMP%\opencode\common-extract\maps\_anim.gsc`.
- Repo mod: `mods/task10lobby/maps/frontend.gsc:1488-1493`.
- Log: `build\Release\main\console_mp.log` (the run that produced the screenshot;
  `bo1_animcmd_drops`, `bo1_animcmd: anim name hash 553455173 ... size 7`,
  `bo1_animtree: ... animated_props nodes=17`).
- Precedent: `docs/bug-client-zombie-anims.md` §"Follow-up (Task 23): the 36
  host-only zombie anims on a pure client"; `src/cgame_mp/cg_main_mp.cpp`
  `bo1_animtree_preload`.
- Related front-end work: commit `4ade347` (SP front-end animation, POV and chair
  look clamp), commit `3494ea4` (drop the task42 script camera).

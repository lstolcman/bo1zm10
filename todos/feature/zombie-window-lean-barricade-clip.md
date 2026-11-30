# Zombie window lean / barricade clip (reference)

> **REFERENCE ONLY — DO NOT IMPLEMENT.**
>
> This file records an option that can be added later. It is **not** a task, not a
> bug, and not part of any task set. When running the project task list (`PLAN.md`,
> `PROGRESS.md`, `handoff.md`), skip `todos/`. Do not change zombie window/lean
> animations, zombie collision, barricade models or the anim-command path because of
> this file.
>
> This is an extension of the zombie window/board work (Task 23 and
> `docs/bug-client-zombie-anims.md`): the board-tear pose and the client anim tree
> were fixed, but the window lean and its clipping were left open.
>
> Promote an item from here into a real task only after an explicit user decision.

Date: 2026-11-29

## Why this exists

Owner report (2026-11-29, in-game): a zombie breaching a wall/barricade during its
animation visibly collides with the barricade model; the torso and legs pass through
the wooden boards. Screenshot: `dev/bugs/zombiebarrier.png` (red outline around the
zombie/barricade intersection; yellow stone wall on the left, horizontal wooden
boards around the zombie).

No `todos/` entry existed for this before this file. The issue was already recorded
only in `docs/bug-client-zombie-anims.md` ("Limitations / open issues") and in
`handoff.md`; this note adds the new screenshot/report and the host-vs-client
question. It is not a new Task 23 regression and not caused by the front-end camera
work.

## Current behavior / evidence

- `docs/bug-client-zombie-anims.md:99-102`:
  > Open: the client's window *lean* (the `window_melee` /
  > `ai_zombie_window_attack_arm_*_out` reach-through, not the tear) still looks
  > wrong on the client while the host is right. The small "shift back"/clipping
  > during the lean exists on both builds (including the package build), so it
  > predates this fix and was left for later.
- `docs/bug-client-zombie-anims.md:109-112` repeats the same under
  "Limitations / open issues": the client window lean is still wrong; the
  tear/plank animation and walking are correct on both.
- `handoff.md:862-867` repeats it: the client tree now has the 36 host-only anims,
  but the client window lean is wrong and the small shift/clipping exists on both
  builds and predates the animation fixes.
- The barricade is a separate prop/model, and the zombie's collision capsule is not
  adjusted to the lean/climb animation. Some overlap is therefore stock-like in
  zombies; a large torso-through-boards clip is the port's known lean offset, not
  proof of a new regression.
- `docs/bug-client-zombie-anims.md` §"Follow-up (Task 23)" records that the client
  tree is now 860 nodes and includes `ai_zombie_traverse_v1..v7`; the board-tear
  pose and walking work on both. The window lean is explicitly separate from the
  tear and was not fixed by Task 23.
- The front-end commits `4ade347` and `3494ea4` did not touch the zombie window,
  lean, barricade or collision code. `4ade347` changed the SP gate to
  `Com_IsSPLevel()` (zombie maps already satisfied the old `zombiemode` gate) and
  moved the replay watermark from per batch to per frame; the watermark is the only
  shared anim-path change. If the clip is new after `4ade347`, compare against a
  pre-`4ade347` build; otherwise treat it as the known pre-existing issue.
- The front-end run's `unresolved=445` log count is a front-end prop/anim-command
  count, not a zombie-map measurement; do not apply it to this clip.

## What is still unknown

The screenshot alone cannot distinguish these cases:

1. **Solo/host:** the known "clipping during the lean exists on both builds" case.
2. **Joined client:** the additional known bug where the client's `window_melee` /
   `ai_zombie_window_attack_arm_*_out` lean is wrong while the host is right.
3. **Traverse/climb instead of lean:** if the active anim is
   `ai_zombie_traverse_*`, the Task 23 tree work should cover it; the clip would be
   the barricade prop overlap, not the lean.
4. **Map/prop-specific placement:** a particular window/barricade model or node
   places the boards in the zombie's path.

The report also does not say which map, round, or whether the run was solo, host or
a joined client.

## Options

### A. Capture host vs client first (recommended)

Reproduce the same window on a solo/host run and on a joined client with:

- `bo1_animcmd_debug 1`;
- `bo1_measure 1`, `bo1_measure_anims 1`,
  `bo1_measure_animscripted_cl 1`;
- the zombie entity number, origin, active anim names/weights/times, and the
  barricade model/entity it overlaps;
- a screenshot at the same pose on host and client.

Then classify the case as 1-4 above. Do not change collision or offsets before this.

### B. Client-only lean

If the host is right and the joined client is wrong, fix the client window lean
(the `window_melee` / `ai_zombie_window_attack_arm_*_out` path). This is a separate
zombie animation task; it is the remaining open item from
`docs/bug-client-zombie-anims.md`, not front-end work.

### C. Both host and client

If both builds clip, the lean/climb origin or the barricade collision needs a
targeted adjustment. Keep it to the window phase; do not change global zombie
collision or capsule size without a regression sweep (spawn, pathing, window
entry/exit, death, ragdoll).

### D. Map/prop-specific

If only one map/window clips, fix the map's barricade placement or the window
node/script rather than the global AI. Record the map and entity names.

## Caveats / what to test

- Do not attribute this to `4ade347`/`3494ea4` without a pre-change build
  comparison; the front-end work did not edit zombie window code.
- Preserve the Task 23 results: the client tree must stay at 860 nodes, the
  board-tear pose and walking must still work on host and client.
- Re-check the board-tear, traverse, lean and death poses, not only the single
  screenshot frame.
- Re-check solo/host and a joined client with the same map and window.
- No code change from this file. It stays reference-only until promoted.

## Recommendation

Capture host vs joined client with the active anim name first. If it is the known
client window lean, promote a separate zombie animation task. If it is the
both-builds "shift back" clip, decide whether a small lean-origin/collision
adjustment is worth it or document it as a stock-like limitation.

## References

- Screenshot: `dev/bugs/zombiebarrier.png`.
- `docs/bug-client-zombie-anims.md` — window lean and clipping open issues
  (lines 99-102, 109-112), Task 23 tree results, board-tear history.
- `handoff.md:862-867` — same limitations in the current-state log.
- `docs/bug-client-zombie-anims.md` §"Follow-up (Task 23)" — client tree 860
  nodes, `ai_zombie_traverse_*` and the 34 AI-only leaves.
- `src/cgame_mp/cg_anim_commands.cpp`, `src/cgame_mp/cg_ents_mp.cpp`,
  `src/game/actor_scripted.cpp` — zombie anim command/tree path used by the
  `bo1_measure` probes.
- Front-end commits for the non-cause check: `4ade347`, `3494ea4`
  (`frontend-anim-pov`).

# Task 88 - Ray Gun impact and explosive barrel explosion effects are missing

Status: DONE 2026-12-20

Branch: create from `main` when starting (for example
`task88-missing-explosion-fx`)

GitHub issue: none

## Goal

Fix the missing explosion visuals reported by players:

- When a player gets the Ray Gun ("laser gun") from the mystery box and
  shoots, the impact explosion ("boom") is not visible.
- Explosive barrels explode mechanically/visually oddly but look like there
  is no explosion effect.

The damage, sounds, projectiles and other visuals (muzzle flash, Ray Gun
trail, impacts) still work. The missing part is the explosion effect itself.
Both reports may share one client FX spawn/update/draw cause; confirm before
patching.

Focus is zombie maps only. Do not change multiplayer maps.

## Context and initial leads

Investigated while planning (verify in-game before editing):

- Ray Gun weapon asset `weapons/sp/ray_gun_zm` in `main/iw_00.iwd` defines
  `projExplosionType none`, `projExplosionEffect misc/fx_exp_raygun_impact`,
  `projImpactExplode 1`. The server emits `EV_CUSTOM_EXPLODE` /
  `EV_CUSTOM_EXPLODE_NOMARKS` from `src/game/g_missile.cpp`; the client handles
  it in `src/cgame/cg_event.cpp` (`EV_CUSTOM_EXPLODE`) and calls
  `FX_PlayOrientedEffect`.
- Explosive barrels use the map effect `destructibles/fx_barrelexp` (present
  in `zombie_cod5_prototype.ff`; also used by other zombie maps). On the
  script path it goes through `playfx` -> `EV_PLAY_FX` -> `CG_PlayFx` ->
  `FX_PlayOrientedEffect`; maps using destructibles may instead play a
  destructible break FX. Confirm which path the reported map uses.
- Both paths end in `FX_PlayOrientedEffect` / the FX system. Explosion effects
  contain particle-cloud elements (`particle_cloud_add` appears next to
  `fx_barrelexp` in the map zone). Other visible effects (muzzle flashes,
  Ray Gun trail, impacts) are sprites/trails, not clouds.
- Concrete suspect: `src/gfx_d3d/rb_tess.cpp` `R_TessParticleCloudList`
  (around lines 850-867). For Gaussian clouds the declared `args.vertexCount`
  is `4 * count + 4096`, while `baseIndex` uses `6 * (offset + 1024)` and
  the Gaussian index values reach `4096 + 4 * (offset + count)`. The `offset`
  part is missing from the declared vertex range. Non-Gaussian clouds use the
  full `4096`, so only Gaussian clouds have this mismatch. Depending on the
  D3D9 runtime/driver this can make Gaussian cloud draws fail or reference
  vertices outside the declared range.
- Also verify whether the effect is actually spawned on the client (event /
  configstring / destructible break FX lookup) and whether `fx_cull_*`
  rejects its elements before assuming the cloud draw range is the root cause.

Existing opt-in diagnostics: client `bo1_visuals 1` logs `BO1_VISUAL`
lines, including `event_fx` from `CG_PlayFx` and `play_fx`; use it and extend
it for this task if needed.

## Scope

- Reproduce first with a headed Windows client and screenshots/logs under
  `%TEMP%\opencode\task88\`.
- Confirm the client-side path for both effects:
  - Ray Gun: `EV_CUSTOM_EXPLODE` / `EV_CUSTOM_EXPLODE_NOMARKS` handling,
    `weaponDef->projExplosionEffect`, `FX_PlayOrientedEffect` return handle.
  - Barrel: which map script/asset path plays `destructibles/fx_barrelexp`
    (`playfx` event vs destructible break FX) and whether the client receives
    it with a valid FX definition/fx id.
- Add opt-in `bo1_visuals` diagnostics as needed to log:
  - explosion event weapon name, FX definition name, origin and returned
    effect handle;
  - `CG_PlayFx` fx id, definition name, origin and returned handle;
  - FX element spawn counts by element type for the affected effects;
  - particle-cloud draw path: material name, `gaussian`, `offset`, `count`,
    whether `R_AddParticleCloudDrawSurf` accepted the cloud and the
    `R_TessParticleCloudList` draw arguments.
- A/B with `fx_cull_elem_spawn 0`, `fx_cull_elem_draw 0`,
  `fx_cull_effect_spawn 0` and `fx_drawClouds 0/1` where useful to separate
  spawn culling from draw-range failure.
- Fix the confirmed root cause only. If it is the Gaussian particle-cloud
  vertex range, correct the declared range in `R_TessParticleCloudList` so
  Gaussian clouds cover all referenced indices (and keep non-Gaussian clouds
  unchanged). If the effect never reaches the client or has no valid FX
  definition, fix that reference/path instead.
- Keep changes scoped to zombie explosion FX behavior; no unrelated visual or
  gameplay changes.
- Record before/after screenshots and logs.
- Write `docs/task88-missing-explosion-fx.md` with what happened, conditions,
  root cause, fix, validation, files/evidence, and limitations.
- Fill the result section below, mark the Task 88 row in `dev/tasks/README.md`
  DONE, and update the top `Current state` block of `handoff.md`.
- Commit only this task's files with the detailed AGENTS.md commit format. Do
  not push.

## Validation

Owner validation rules:

- Zombie maps only; no multiplayer maps.
- Use ONLY full `BO1Zombies.exe` natively on Windows (client and
  `+set dedicated 1` server) and under Wine 10 on Debian 13 LXC
  `root@192.168.100.113` (SSH keys configured) if a server is needed.
- Do NOT use WSL, native Linux ELF, or `bo1zombies_dedicated.exe`.
- Always prefix command lines sent to game/server with `/` (for example
  `/rcon ...`, `/disconnect`) because unprefixed lines become player chat.
- Headed Windows clients for visual verification, with screenshots and logs
  under `%TEMP%\opencode\task88\`.
- The LXC has ~3.5 GB RAM temporarily; the production Wine server on UDP
  29000 must stay untouched. Use own test run directories/ports and stop only
  own test processes.
- Do not use `bo1_testclient_*` or `bo1_clientCommands` on the playable headed
  host.

Test plan:

- Rebuild the affected target per `COMPILING.md` if engine/client code changes.
- Reproduce before and after with a headed Windows client: get the Ray Gun
  (mystery box or `/give` on a local test), shoot a wall/zombie and record the
  impact frame; shoot an explosive barrel and record the explosion frame.
- Log the FX spawn/draw evidence for `misc/fx_exp_raygun_impact` and
  `destructibles/fx_barrelexp` (or the actual barrel FX name on that map).
- Check other particle-cloud effects (smoke, dust, ambient clouds) still
  render and have no new assert/`Com_ERROR`.
- Run at least one quick dedicated-server smoke if server/shared code changes.
- Record exact PASS/FAIL results in the write-up. Do not claim a run you did
  not observe.

## Acceptance

- Ray Gun impact explosion and explosive barrel explosion effects are
  visibly rendered on zombie maps.
- Root cause and evidence are recorded with before/after screenshots and
  client logs; no new `Com_ERROR`/asserts.
- `docs/task88-missing-explosion-fx.md`, filled result section, DONE registry
  row, and `handoff.md` state update are present.
- Working tree contains no unrelated changes; `bugs/` stays untouched and
  untracked.

## Out of scope

- Multiplayer maps.
- Unrelated FX, weapon balance, damage, sounds, or HUD changes.
- Task 84 ADS focus blur, Task 85 game-over camera, Task 86 ammo HUD, Task 87
  single-exe cleanup.
- `todos/` files, parked tasks, pushing, or rewriting history.

---

## Result / detailed summary

DONE 2026-12-20 on branch `task88-missing-explosion-fx` from `main` `c3071f7`
(start commit `428fcda`). Full write-up: `docs/task88-missing-explosion-fx.md`.

- Reproduced on headed Windows solo `zombie_cod5_prototype` (800x600, RTX 3090
  driver 32.0.16.1088). `EV_CUSTOM_EXPLODE` for `ray_gun_zm` reached the client and
  spawned `misc/fx_exp_raygun_impact` (`EV_CUSTOM_EXPLODE`/`NOMARKS` handler,
  `projExplosionEffect`, `FX_PlayOrientedEffect` with valid handle), but only the
  non-soft-particle sparks/light/trail drew. The barrel path was confirmed with an
  actual `explodable_barrel` (`global_explosive_barrel_japanese`) on
  `zombie_cod5_prototype`: `playfx` event `fxid=106`, `destructibles/fx_barrelexp`,
  `CG_PlayFx` -> `FX_PlayOrientedEffect` valid handle; its smoke/fire/flash art was
  invisible while debris/sparks drew. Culling A/B (`fx_cull_elem_spawn 0`,
  `fx_cull_elem_draw 0`, `fx_cull_effect_spawn 0`) did not fix the missing visuals.
- Root cause 1: soft-particle `effect_zfeather*` shaders for both explosions sample
  `FLOATZ` (the single-sample INTZ texture). With `dx.supportsIntZ=1` the generic
  `R_ResolveIntZ_PC` point draws never filled the INTZ texture on the modern driver
  (and 4x MSAA scene depth is a separate D24S8 surface), so zero depth made the
  feather/alpha factor zero and the sprites invisible. Fix in
  `src/gfx_d3d/r_rendertarget.cpp`: disable INTZ when MSAA is active (R32F float-Z
  fallback), and for single-sample runs install the INTZ texture surface as the live
  scene depth-stencil for the framebuffer/scene/shared targets; skip the old resolve
  in `src/gfx_d3d/rb_backend.cpp` `R_ResolveIntZ_PC`. No change to non-zfeather
  materials.
- Root cause 2 (latent, confirmed in logs): Gaussian particle-cloud range in
  `R_TessParticleCloudList` (`src/gfx_d3d/rb_tess.cpp`) declared
  `vertexCount=4*count+4096` while Gaussian indices reach `4096+4*(offset+count)`.
  Fixed to `4*(offset+count)` for Gaussian clouds; non-Gaussian clouds stay `4096`
  (confirmed `vertexCount=4096` on ambient clouds).
- Opt-in `bo1_visuals` diagnostics added: `explode_event`/`explode_fx` weapon, FX,
  origin, handle; `event_fx` fxid and handle; `fx_elems` spawn counts by element
  type; `cloud_elem`/`cloud_add`/`cloud_tess`/`cloud_draw` material, gaussian,
  offset, count, accepted, draw args.
- Validation: Release build `build-dist\Release\BO1Zombies.exe` 11,856,384 B,
  SHA-256 `F4049DC3AE800663C23B7C5D7938F36D653905CC37A461DBF14DFD9ECA76EA64`,
  banner `BO1 428fcda-dirty 2026-12-20T03:40:07Z Release Win32`, 0 warnings.
  Headed after runs all PASS, 0 `Com_ERROR`: Ray Gun impact visible with default
  4x AA (float-Z fallback) and `r_aaSamples 1` (INTZ live depth); actual barrel
  explosion flash/fireball/smoke visible in both modes; Gaussian cloud draw
  `offset=1025 count=250 baseIndex=6150 vertexCount=5100` covers max index 5099;
  non-Gaussian ambient clouds still `vertexCount=4096`; quick full-exe
  `+set dedicated 1` smoke on port 29288 loaded `zombie_cod5_prototype`,
  `sv_running 1`, `bo1_autoquit` exit 0, 0 `Com_ERROR`.
- Evidence `%TEMP%\opencode\task88\` and `docs/shots/task88-*.jpg` (before/after
  Ray Gun and barrel); harness `run88.ps1`; temporary barrel-teleport mod stayed in
  the run's temp `client1\mods`, not in the repo. Limitation: INTZ is now only used
  for single-sample output (`r_aaSamples 1`, used by HTA presets); MSAA runs use the
  R32F float-Z fallback and lose the Task 51 INTZ FPS gain. No Wine/LXC or MP run
  was needed (no server/shared behavior change).

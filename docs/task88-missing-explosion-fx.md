# Task 88 - Ray Gun impact and explosive barrel explosion effects are missing

Status: **DONE** (2026-12-20). Spec: `dev/tasks/task88-missing-explosion-fx/task88-missing-explosion-fx.md`.
Branch `task88-missing-explosion-fx` from `main` `c3071f7`; start commit `428fcda`
(`task88: add task spec and queue entry`). Zombie maps only.

## What happened

Headed Windows solo client on `zombie_cod5_prototype` (800x600, RTX 3090 driver
32.0.16.1088, default 4x AA config, `+set bo1_visuals 1`, `sv_cheats 1`, `/god`,
`/give ray_gun_zm`):

- Ray Gun shots logged the expected event and spawned the effect:
  `BO1_VISUAL explode_fx ... weapon=ray_gun_zm fx=misc/fx_exp_raygun_impact ... handle=...`
  followed by `BO1_VISUAL fx_elems ... counts=35,0,0,0,7,0,0,0,1,0,1,...` (billboard
  sprites, lines, a light, a sound; no particle cloud in this effect). The screenshot
  showed only the green impact light and a few yellow-green spark dots; the smoke/fire
  cloud, fire flash and debris clump that make up the "boom" were invisible.
- The barrel path was confirmed on the same map by teleporting the player in front of an
  actual `explodable_barrel` (`global_explosive_barrel_japanese`) and shooting it. The
  client received `BO1_VISUAL explode_fx ... fx=misc/fx_exp_raygun_impact` for the hit
  and then `BO1_VISUAL event_fx ... fxid=106 fx=destructibles/fx_barrelexp ... handle=...`
  (`CG_PlayFx` -> `FX_PlayOrientedEffect`). Before the fix, a direct `PlayFX` of the same
  effect showed only the black debris chunks and non-soft spark dots; the smoke, fire and
  flash art was missing.
- A/B with `fx_cull_elem_spawn 0`, `fx_cull_elem_draw 0` and
  `fx_cull_effect_spawn 0` did not bring either explosion back. `fx_cull_elem_spawn 0`
  did reveal the map's ambient clouds, all non-Gaussian (`gaussian=0, offset=0,
  count=1024, baseIndex=0, vertexCount=4096`).
- For the barrel's Gaussian cloud (`gfx_fxt_spark_pcloud_01`, `gaussian=1`) the trace
  showed the expected range mismatch: `offset=219` became `1243`, `baseIndex=7458`,
  `count=269`, declared `vertexCount=5172`, while the Gaussian indices reach
  `4096 + 4*(219+269-1)+3 = 6047`.

## Root cause

There were two renderer defects behind the reports.

1. **Missing soft-particle ("zfeather") depth (main cause).** The explosion smoke/fire/
   flash/debris sprites use `effect_zfeather*` techniques (`gfx_fxt_smk_gen`,
   `gfx_fxt_smk_light_old`, `gfx_fxt_exp_fire`, `gfx_fxt_light_glow`,
   `gfx_fxt_smk_def_*`, `gfx_fxt_fire_anim_flicker_1*`, ...). Their pixel shaders sample the
   code texture `FLOATZ`. On this machine `dx.supportsIntZ` is 1, so `FLOATZ` points at the
   single-sample `FOURCC_INTZ` texture from `R_InitIntZRenderTarget_PC`, not at a rendered
   R32F float-Z target. The generic `R_ResolveIntZ_PC` point-size draws never populated
   that INTZ texture on the modern driver, and the scene's default 4x MSAA depth
   (`D24S8`) is a different surface anyway. The shader therefore read zero scene depth,
   computed a zero feather factor and wrote fully transparent pixels. Non-zfeather
   materials (`effect`, `effect_add_nofog` sparks, particle clouds) were unaffected, which
   is why the explosion's sparks/trail/light still drew while the boom itself vanished.
   This is in the INTZ path enabled by Task 51; Task 84 had already seen the same invalid
   INTZ depth when it worked around the blurring INTZ DOF shader.
2. **Gaussian particle-cloud declared vertex range (latent in `R_TessParticleCloudList`).**
   For Gaussian clouds the code adds `1024` to `offset` and sets `baseIndex = 6*offset`,
   and `R_CreateParticleCloudBuffer` gives Gaussian indices values
   `4096 + 4*(particleId)` with `particleId` from `offset` upwards. The declared
   `args.vertexCount = 4*count + 4096` omitted the `4*offset` part, so indices above
   `4*count + 4095` fell outside the declared vertex range. Non-Gaussian clouds use the
   full `4096` vertex range and were correct.

## Fix

- `src/gfx_d3d/r_rendertarget.cpp` (`R_InitIntZRenderTarget_PC`):
  - When `dx.multiSampleType != D3DMULTISAMPLE_NONE`, disable INTZ and return before
    creating the INTZ target, so `R_InitRenderTargets_PC` allocates the R32F float-Z target
    and the normal float-Z depth prepass runs. A single-sample INTZ texture cannot be a
    valid depth-stencil for an MSAA scene color buffer.
  - When single-sample INTZ is created, install the INTZ texture surface
    (`Image_GetSurface`) as the live scene depth-stencil: assign it to
    `R_RENDERTARGET_FLOAT_Z.surface.depthStencil`, replace every render target that shares
    the old `FRAME_BUFFER` depth surface (frame buffer, scene, resolved scene, etc.) and
    update the cached `dx.singleSampleDepthStencilSurface`, releasing the old D24S8
    references. Rendering into the INTZ surface directly keeps live depth in the sampled
    texture.
- `src/gfx_d3d/rb_backend.cpp` (`R_ResolveIntZ_PC`): return early when the INTZ surface is
  already the scene depth-stencil, so the stale point-draw resolve does not touch the
  live depth texture.
- `src/gfx_d3d/rb_tess.cpp` (`R_TessParticleCloudList`): for Gaussian clouds set
  `args.vertexCount = 4 * (offset + count)` (where `offset` already includes the `1024`
  bias, so this equals `4096 + 4*(originalOffset + count)`); non-Gaussian clouds keep
  `4096`.
- Opt-in `bo1_visuals` diagnostics only (no behavior change when the dvar is off):
  - `src/cgame/cg_event.cpp`: `explode_event` / `explode_fx` with weapon name, FX name,
    origin and returned handle; `event_fx` extended with `fxid` and handle; matching
    screenshot hooks (`bo1_visuals_shots`).
  - `src/EffectsCore/fx_update.cpp`: `fx_elems` counts of spawned elements by FX element
    type for explosion/barrel/raygun effect names.
  - `src/EffectsCore/fx_draw.cpp`: `cloud_elem` with material, `gaussian`, `offset`,
    `count`, whether `R_AddParticleCloudDrawSurf` accepted the cloud, and origin.
  - `src/gfx_d3d/r_drawsurf.cpp`: `cloud_add` with material and accepted flag.
  - `src/gfx_d3d/rb_tess.cpp`: `cloud_tess` and `cloud_draw` with material, `gaussian`,
    `offset`, `count`, `baseIndex`, `vertexCount`, `triCount`.

## Validation

Build (Windows, x86 VS 2022 developer prompt, `UseEnv=true`, `-DDXSDK_DIR` as in
`COMPILING.md`): `build-dist` reconfigured against this branch and Release built with no
warnings/errors; `build-dist\Release\BO1Zombies.exe` is 11,856,384 bytes, SHA-256
`F4049DC3AE800663C23B7C5D7938F36D653905CC37A461DBF14DFD9ECA76EA64`, banner
`BO1 428fcda-dirty 2026-12-20T03:40:07Z Release Win32` (`%TEMP%\opencode\task88\build-final.log`).

All headed runs used full `BO1Zombies.exe` natively on Windows, 800x600, solo
`+devmap zombie_cod5_prototype`, `/god` and `/give ray_gun_zm` via console, logs and
screenshots under `%TEMP%\opencode\task88\`. A temporary test mod in the run's
`client1\mods\t88probe` only teleported the player in front of an existing barrel; it is
not in the repo.

| Check | Result | Evidence |
|---|---|---|
| Before Ray Gun (4x AA, pre-fix exe) | Missing smoke/fire/flash; only green light + sparks | `before-raygun8\bo1_fx0_13861.jpg`, `console_mp.log`; copied `docs/shots/task88-before-raygun-impact.jpg` |
| Before barrel effect (direct `PlayFX destructibles/fx_barrelexp`, 4x AA, pre-fix exe) | Only debris chunks/sparks; no smoke/fire/flash | `probe15\bo1_fx1_5915.jpg`, `console_mp.log`; copied `docs/shots/task88-before-barrel-fx.jpg` |
| Before cull A/B (`fx_cull_elem_spawn/draw/effect_spawn 0`) | Ray Gun explosion still missing; ambient non-Gaussian clouds draw normally | `before-raygun-nocull\console_mp.log` |
| After Ray Gun, default 4x AA (float-Z fallback) | Green smoke cloud/flash visibly rendered; `bo1_intz: disabled because 4x MSAA is enabled; using the R32F float-Z fallback`; 0 `Com_ERROR` | `final-raygun-aa4\bo1_fx0_13827.jpg` .. `bo1_fx3_16166.jpg`, `console_mp.log`; copied `docs/shots/task88-after-raygun-impact-aa4.jpg` |
| After Ray Gun, `r_aaSamples 1` (INTZ live-depth path) | Green smoke cloud/flash visibly rendered; `bo1_intz: INTZ surface installed as scene depth-stencil (replaced 3 targets)`; 0 `Com_ERROR` | `final-raygun-aa1\bo1_fx0_13925.jpg` .. `bo1_fx3_16272.jpg`, `console_mp.log`; copied `docs/shots/task88-after-raygun-impact-aa1.jpg` |
| After actual barrel shot, default 4x AA | `event_fx ... fxid=106 fx=destructibles/fx_barrelexp ... handle=7602178`; flash/fireball/smoke visible; 0 `Com_ERROR` | `final-barrel-aa4\bo1_fx0_12675.jpg` .. `bo1_fx3_13467.jpg`, `console_mp.log`; copied `docs/shots/task88-after-barrel-explosion-aa4.jpg` |
| After actual barrel shot, `r_aaSamples 1` | Same visible explosion on INTZ live-depth path; 0 `Com_ERROR` | `final-barrel-aa1\bo1_fx0_12478.jpg` .. `bo1_fx3_13107.jpg`, `console_mp.log`; copied `docs/shots/task88-after-barrel-explosion-aa1.jpg` |
| Gaussian cloud draw arguments (after) | `cloud_draw ... gaussian=1 offset=1025 count=250 baseIndex=6150 vertexCount=5100 triCount=500`: max referenced index is `4096+4*(1+250-1)+3 = 5099`, covered by `vertexCount=5100`; `fx_elems` counts the cloud (`type 6 = 1`) | `final-barrel-aa1\console_mp.log`, `probe28\console_mp.log` |
| Non-Gaussian clouds unchanged | `final-clouds-ab`: `cloud_draw ... gaussian=0 offset=0 count=1024 baseIndex=0 vertexCount=4096 triCount=2048`; accepted by `cloud_add`; 0 `Com_ERROR` | `final-clouds-ab\console_mp.log` |
| Other effects | Ray Gun muzzle flash, trail, impact sparks and light; barrel debris, sparks, cloud; all logged and visible; no new asserts/`Com_ERROR` in any final log | final run logs |
| Quick dedicated smoke (no server/shared behavior change, full exe `+set dedicated 1`) | `zombie_cod5_prototype` loaded, `sv_running 1`, `bo1_autoquit` exit 0, 0 `Com_ERROR` (port 29288, own temp home) | `%TEMP%\opencode\task88\dedicated-smoke\console_mp.log` |

## Files / evidence

- Source: `src/gfx_d3d/r_rendertarget.cpp`, `src/gfx_d3d/rb_backend.cpp`,
  `src/gfx_d3d/rb_tess.cpp`, `src/gfx_d3d/r_drawsurf.cpp`, `src/EffectsCore/fx_update.cpp`,
  `src/EffectsCore/fx_draw.cpp`, `src/cgame/cg_event.cpp`.
- Docs / registry: this file, `dev/tasks/task88-missing-explosion-fx/task88-missing-explosion-fx.md`
  (Result filled), `dev/tasks/README.md` Task 88 row DONE, `handoff.md` Current state.
- Screenshots: `docs/shots/task88-*.jpg` (6 files) and full logs/screenshots under
  `%TEMP%\opencode\task88\` (`before-raygun8`, `probe15`, `before-raygun-nocull`,
  `after-raygun-aa4`, `after-raygun-aa1`, `probe28`, `final-raygun-aa4`,
  `final-raygun-aa1`, `final-barrel-aa4`, `final-barrel-aa1`, `final-clouds-ab`,
  `dedicated-smoke`, plus harness `run88.ps1` and build logs).

## Limitations

- INTZ is now used only for single-sample output (`r_aaSamples 1`, which the HTA presets
  use). With `r_aaSamples > 1` (the raw config default is 4) the renderer uses the R32F
  float-Z fallback; that keeps the explosions correct at the cost of the Task 51 INTZ
  performance gain for multi-sample runs. A proper MSAA depth resolve to INTZ was not
  added.
- The live-INTZ path was validated visually on the NVIDIA RTX 3090 in this machine's
  driver; it relies on sampling the INTZ surface that is also the scene depth-stencil.
- Barrel testing used a temporary test mod to teleport the player in front of an existing
  `explodable_barrel`; the barrel's own damage/explosion script was not modified.
- One LXC/Wine server and multiplayer maps were not run; only the Windows client and a
  short Windows full-exe dedicated smoke were run (no server/shared behavior changed).

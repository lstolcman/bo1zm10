# Task 51 — INTZ depth buffer on modern GPUs + headed FPS A/B

Status: **DONE** (2026-11-30). Spec:
`dev/tasks/task51-intz-modern-gpu/task51-intz-modern-gpu.md`.
Branch `task51-intz-modern-gpu` off `main` (`db02b7a`), one commit, not merged.

## What happened

`dx.supportsIntZ` was 0 on this machine (NVIDIA GeForce RTX 3090, driver
32.0.16.1088), so `R_InitRenderTargets_PC` allocated the R32F float-Z target
(`src/gfx_d3d/r_rendertarget.cpp:128-135`), `RB_StandardDrawCommands` ran the
float-Z prepass (`src/gfx_d3d/rb_draw3d.cpp:789`) and every material without a
`TECHNIQUE_BUILD_FLOAT_Z` variant logged
`<material> is missing TECHNIQUE_BUILD_FLOAT_Z(1), using TECHNIQUE_NONE(255)`
(`src/gfx_d3d/r_warn.cpp:60`).

The retail generic detection in `R_InitIntZRenderTarget_PC()` required **both**

- `CheckDeviceFormat(FOURCC_INTZ, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_TEXTURE)` and
- `CheckDeviceFormat(FOURCC_RESZ, D3DUSAGE_RENDERTARGET, D3DRTYPE_SURFACE)`

to succeed before it created the INTZ depth texture. RESZ is a legacy NVIDIA
resolve format that the generic `R_ResolveIntZ_PC` (`src/gfx_d3d/rb_backend.cpp:714`,
point-size draws) never uses, and a modern driver no longer reports it.

## Diagnosis (temporary logging, removed before the commit)

Temporary `bo1_intz-tmp:` lines in `R_InitIntZRenderTarget_PC()` logged the
adapter identity, both `CheckDeviceFormat` HRESULTs, the
`CreateTexture(FOURCC_INTZ, D3DUSAGE_DEPTHSTENCIL, ...)` HRESULT, and a
`GetSurfaceLevel` / `CheckDepthStencilMatch` / `SetDepthStencilSurface`
usability probe (device state restored, texture released). A headless client run
(`build\run\task51-diag-headless`, log `%TEMP%\opencode\intz-ab\diag-headless.log`
lines 6136-6138) recorded:

```
bo1_intz-tmp: vendor=0x10DE device=0x2204 driver=32.0.16.1088 name='NVIDIA GeForce RTX 3090'
              size=1280x720 intz_check=0x00000000 resz_check=0x8876086A create=0x00000000
bo1_intz-tmp: surface level=0x00000000 depthstencilmatch=0x00000000 setdepthstencil=0x00000000
bo1_intz-tmp: decision old-gates=FAIL supportsIntZ=0
```

| step | call | HRESULT | meaning |
|---|---|---|---|
| INTZ format | `CheckDeviceFormat(FOURCC_INTZ, 2, D3DRTYPE_TEXTURE)` | `0x00000000` | supported |
| RESZ format | `CheckDeviceFormat(FOURCC_RESZ, 1, D3DRTYPE_SURFACE)` | `0x8876086A` | `D3DERR_NOTAVAILABLE` |
| depth texture | `CreateTexture(INTZ, D3DUSAGE_DEPTHSTENCIL, ...)` | `0x00000000` | created |
| usability | `GetSurfaceLevel(0)` / `CheckDepthStencilMatch` / `SetDepthStencilSurface` | `0x00000000` | usable as depth-stencil |

**Only the RESZ check fails.** A headed 800x600 run reproduced the same values at
800x600, so the failure is neither resolution nor window-mode dependent.

## Root cause

`r_rendertarget.cpp:1080-1081` ANDed the RESZ `CheckDeviceFormat` with the INTZ
one. RESZ is only needed by the NVAPI `NvAPI_D3D9_StretchRect` resolve
(compile-time out under `BO1_NVAPI_INTZ`), not by the generic point-draw resolve,
so on every modern driver the AND short-circuited INTZ detection and forced the
R32F float-Z fallback.

## Fix

`src/gfx_d3d/r_rendertarget.cpp` is the only source change
(`git diff main..HEAD -- src/`):

- The generic gate is now `CheckDeviceFormat(FOURCC_INTZ, ...)` **and** a
  successful `CreateTexture(FOURCC_INTZ, D3DUSAGE_DEPTHSTENCIL, ...)`; the RESZ
  check is still queried but no longer required (diagnostic only).
- One permanent support line, `bo1_intz:`, records vendor, device, driver, both
  format HRESULTs, the create HRESULT, the decision and the texture size:
  `bo1_intz: vendor=0x10DE device=0x2204 driver=32.0.16.1088 intz_format=0x00000000 resz_format=0x8876086A create=0x00000000 supportsIntZ=1 path=INTZ size=800x600`,
  and for the control arm
  `bo1_intz: disabled by r_allow_intz 0; using the R32F float-Z fallback`.
- The float-Z fallback (`r_rendertarget.cpp:128-135`), `r_floatz` and
  `r_allow_intz` (default 1) are unchanged. No consumer file
  (`rb_draw3d.cpp`, `rb_postfx.cpp`, `r_draw_material.cpp`, `r_scene.cpp`) was
  edited and no NVAPI route was added.

Build: fresh `build-t51` (x86 VS 2022, `UseEnv=true`, `-DDXSDK_DIR`,
`-DBO1_GIT_EXECUTABLE`), Release; banner
`BO1 db02b7a-dirty 2026-11-30T14:14:49Z Release Win32`; exe 11,398,144 B,
SHA-256 `BEDBE9D3C889F8441A0DD3BF1F84C2D01B7134FD48D3A9DA464740AA14D8D9FD`.
The five `C4101`/`C4102` warnings in this file are pre-existing (identical in
the pre-fix build).

## Smoke verification

Headed 800x600, `zombie_temple`, `+devmap`, `sv_cheats 1`, three Task mods,
`com_maxfps 0`, `/god` typed with the leading slash, 70 s idle
(`build\run\task51-smoke5-800x600-intz`, log
`%TEMP%\opencode\intz-ab\runs\t51-smoke5-800x600-intz-console.log`):

| check | INTZ arm (`r_allow_intz 1`) | control (`r_allow_intz 0`) |
|---|---|---|
| `INTZ format supported` | 1 | 0 |
| `bo1_intz:` line | `supportsIntZ=1 path=INTZ size=800x600` | `disabled by r_allow_intz 0; using the R32F float-Z fallback` |
| `missing TECHNIQUE_BUILD_FLOAT_Z` | 0 | 18 |
| `missing TECHNIQUE_DEPTH_PREPASS` | 18 | 0 |
| `Com_ERROR` / assert / device loss | 0 | 0 |
| `/god` echo + health | `]/god`, probe `h=100 al=1 ss=playing` | same |
| exit code | 0 | 0 |

The 18 missing-technique lines are the same four materials in both arms
(`techrope_global_black`, `mc/ztem_jun_ter_vines_leaves_blend`,
`wc/ztem_jun_ter_vines_leaves_blend`); they lack the prepass technique in *both*
modes, so this is a content limitation, not an INTZ regression. Screenshots
`docs/shots/task51-smoke5-800x600-intz-60s.jpg` (INTZ) and
`docs/shots/task51-smoke6-800x600-floatz-60s.jpg` (control) show the same
Shangri-La spawn with correct shadows, foliage, weapon and HUD.

4K smoke (`build\run\task51-smoke7-4k-intz`, borderless): the engine's own line
`borderless: created: ... client (0,0) 3840x2160 monitor (0,0) 3840x2160 back buffer 3840x2160 match 1 ... DPI aware process 1`
confirms an exact 3840x2160 client; `bo1_intz: ... path=INTZ size=3840x2160`;
no errors, exit 0.

Asset pools (`/listassetpool 36`, `/listassetpool 8` in headed 800x600 runs
`build\run\task51-pool-temple` / `-pool-coast`): `zombie_temple` 844 rawfiles +
3426 images, `zombie_coast` 1153 rawfiles + 3613 images. Both zones are the
asset-heavy normal zombie maps the spec chose; no listen-host hang occurred on
either.

## Headed performance A/B

Same fixed exe for both arms, one run per cell, single player `+devmap`,
`sv_cheats 1`, `fs_mods "kbcoop task8shots task10lobby"`, `com_maxfps 0`,
`r_vsync 0` (the default `r_vsync 1` pins both arms to 60 fps and hides the
difference), `g_knockback 0`, `sv_pausable 0` (an unattended run must not pause
on focus loss), `+set bo1_frameperf 50`, `cg_drawFPS 1`, `/god` after the waiting
panel hides, 300 s idle, JPGs at 30/90/180/300 s.
Arm A `+set r_allow_intz 0` (float Z), arm B `+set r_allow_intz 1` (INTZ).

Resolution: 3840x2160 borderless (the engine makes itself per-monitor DPI aware;
`client (0,0) 3840x2160 monitor (0,0) 3840x2160 back buffer 3840x2160 match 1`);
1920x1080 windowed with `__COMPAT_LAYER=HIGHDPIAWARE` (without it this 150%
desktop gives a 1.5x physical client and a DWM-stretched back buffer), client
`1920x1080` confirmed by every capture. Screenshots are DPI-aware client-area
copies of the window, not `screenshotJpeg`: the in-game path reads the front
buffer and rejects a window that is not fully on screen, which a 3840x2160
window cannot be.

| map | resolution | arm | idle windows | frames | FPS mean | first-60s FPS | frame ms p50 | p95 | p99 | max | GPU ms p50 | GPU ms p99 | hitches |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| zombie_temple | 3840x2160 | A float Z | 61 | 72776 | 238.5 | 244.1 | 4.17 | 4.87 | 5.43 | 28.6 | 3.30 | 4.28 | 0 |
| zombie_temple | 3840x2160 | B INTZ | 62 | 85264 | **275.0** | 274.4 | 3.61 | 4.25 | 4.83 | 32.1 | 2.72 | 3.61 | 0 |
| zombie_temple | 1920x1080 | A float Z | 62 | 72728 | 234.5 | 241.5 | 4.25 | 4.92 | 5.50 | 36.5 | 3.02 | 3.99 | 0 |
| zombie_temple | 1920x1080 | B INTZ | 62 | 81240 | **262.0** | 266.6 | 3.80 | 4.43 | 4.97 | 26.6 | 2.55 | 3.40 | 0 |
| zombie_coast | 3840x2160 | A float Z | 62 | 65428 | 210.9 | 218.2 | 4.70 | 5.53 | 6.21 | 54.6 | 3.67 | 4.86 | 1 |
| zombie_coast | 3840x2160 | B INTZ | 62 | 76042 | **245.2** | 250.6 | 4.06 | 4.74 | 5.31 | 51.2 | 2.95 | 4.18 | 1 |
| zombie_coast | 1920x1080 | A float Z | 62 | 63623 | 205.1 | 213.5 | 4.85 | 5.59 | 6.27 | 53.9 | 3.53 | 4.87 | 1 |
| zombie_coast | 1920x1080 | B INTZ | 62 | 92274 | 297.6* | 254.6 | 3.05* | 6.29 | 8.08 | 122.7 | 1.62* | 4.00 | 5 |

Arm B vs arm A: `zombie_temple` **+15.3%** at 3840x2160 and **+11.7%** at
1920x1080, `zombie_coast` **+16.3%** at 3840x2160 (GPU p50 −17.6%, −15.6%,
−19.6%). That matches the source note's "~10%" and is consistent across both
maps and both resolutions.

`*` `zombie_coast` 1920x1080 arm B is **not a like-for-like cell**: the player
was pushed away from the spawn and about half of its idle windows show a much
lighter view (GPU p50 0.6-0.9 ms) than the other runs, which inflates the
300 s mean. Its first-60 s value (+19% over arm A) is closer to the rest, but the
coast 1080p cell is reported as noisy rather than as evidence.

Notes on the columns: `idle windows` are the `BO1_FRAMEPERF` lines after the
`]/god` echo (5 s each); FPS is the mean of those window rates; frame ms p50/p95/p99
come from the last `BO1_FRAMERUN` (cumulative over the run after the map-load
window, ~94% of it the idle period); GPU ms columns are the median of the
per-window `gpu_ms_p50` / `gpu_ms_p99`; `hitches` sums the per-window counts at
the 50 ms `bo1_frameperf` threshold. The machine was busy with unrelated work
during the whole session (`sys busy` 27-32%, process share 23-26% in both arms),
which is why the absolute rates are lower than a clean desktop would give.

### Runs that were discarded

- Round 1 (15:39-16:20): `r_vsync` was left at its default 1, so every run was
  pinned to 60 fps; restarted with `r_vsync 0`.
- Round 2 (16:26-16:55): no `g_knockback 0`; the god-mode player was pushed up
  the spawn stairs by zombie collision (probe origin moved 100+ units), so the
  two arms rendered different views; restarted with `g_knockback 0` and
  `sv_pausable 0`.
- Coast first pass (16:56-17:20): the desktop had fallen back to 1152x864
  (borderless monitor rect) and the windowed runs fell back to the engine's
  1024x768 default; the 4 cells were rerun after `ChangeDisplaySettings`
  restored 3840x2160 (17:32-17:56). One 4K coast run also paused on focus loss
  (28 of 64 windows with `gpu_ms_p50` 0.00); the rerun has 0 such windows.

Logs: `build\run\t51ab4\task51-<arm>-*-<res>\run.log` (temple),
`build\run\t51ab5\...` (coast), and the copies
`%TEMP%\opencode\intz-ab\runs-ab\t51-<arm>-*-<res>-console.log`; JPGs
`docs/shots/task51-<arm>-*-<res>-{30,90,180,300}s.jpg` (plus the
`%TEMP%\opencode\intz-ab\shots\` copies).

## Files / evidence

- `src/gfx_d3d/r_rendertarget.cpp` — the only source change.
- `docs/task51-intz-modern-gpu.md` — this write-up.
- `docs/shots/task51-smoke5-800x600-intz-60s.jpg`,
  `docs/shots/task51-smoke6-800x600-floatz-60s.jpg`,
  `docs/shots/task51-smoke7-4k-intz-30s.jpg`,
  `docs/shots/task51-<arm>-*-<res>-180s.jpg` (one per A/B cell).
- Logs `build\run\task51-*`, `build\run\t51ab4\*`, `build\run\t51ab5\*`,
  `%TEMP%\opencode\intz-ab\*` (diagnosis `diag-headless.log`, A/B `runs-ab\`,
  CSV `ab-final.csv`, harness `intz-run.ps1`, `intz-input.ps1`,
  `intz-shot.ps1`, `intz-parse.ps1`).

## Limitations

- INTZ is only enabled on the generic `CheckDeviceFormat` + `CreateTexture`
  route; the compile-time NVAPI route stays off (`BO1_NVAPI_INTZ` undefined).
- The A/B is one run per cell (8 runs), not a repeated benchmark, and the scene
  evolves during the 5 minutes (round progress, zombie count); the machine load
  is reported so the numbers can be judged. The coast 1080p INTZ cell is
  explicitly not like-for-like.
- 3840x2160 uses `r_borderless`, so `r_customMode` is ignored and the monitor
  rect defines the back buffer; 1920x1080 is a windowed client and needs the
  compatibility-layer DPI awareness described above. During the optionally
  idle session the desktop fell back to 1152x864 once; the final cells were run
  on the restored 3840x2160 desktop and each run's back buffer/client size is in
  its log.
- `BO1_FRAMERUN` percentiles are cumulative from the first post-load window, so
  they include the ~15 s before `/god`; the per-window FPS and GPU medians are
  idle-window only.
- The four prepass-less materials above render without a prepass entry in both
  modes (they lack both `TECHNIQUE_DEPTH_PREPASS` and
  `TECHNIQUE_BUILD_FLOAT_Z`); their DOF/occlusion behaviour is unchanged by this
  task.
- `/god` is proven by the `]/god` echo, `sv_cheats 1` and 300 s of
  `h=100 al=1 ss=playing` probes, not by a dedicated log line (none exists).
- Screenshots are desktop client-area copies; a screenshot taken while another
  window covers the game would show that window (none did: every capture was
  taken with the game foreground after `SetForegroundWindow`).

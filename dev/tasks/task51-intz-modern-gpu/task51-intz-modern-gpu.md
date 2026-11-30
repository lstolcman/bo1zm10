# Task 51 - enable INTZ depth buffer on modern GPUs + headed FPS A/B

Status: **DONE** (2026-11-30).
Repo: `C:\dev\projects\github\bo1zm10`

Source: extracted from the `PLAN.md` entry 51 during the doc-only task
registry migration (2026-11-28). This file is now the authoritative spec;
`PLAN.md` no longer carries task specs or status.

Implementing agent: read this file, `AGENTS.md`, `COMPILING.md` and the
"Current state" block of `handoff.md` before editing. Do only this task; the
queue and dependency order are in `dev/tasks/README.md`.

**Task 51 - enable INTZ depth buffer on modern GPUs + headed FPS A/B**
(**TO BE STARTED**, 2026-11-28). Owner confirmed this plan on 2026-11-28.
Branch `task51-intz-modern-gpu` off `main` (`f45a03b`): all diagnostics, the
fix, builds and commits stay on it; `main` and the queued Task 37/40-50 work
are untouched. (Task 50 is a parked plan entry on another branch, hence 51.)

Symptom: on this machine (NVIDIA GeForce RTX 3090, driver 32.0.16.1088)
`dx.supportsIntZ` is always 0. The renderer therefore allocates the R32F
float-Z target (`src/gfx_d3d/r_rendertarget.cpp:125-135`), takes the float-Z
prepass in `RB_StandardDrawCommands` (`rb_draw3d.cpp:789`) and logs
`<material> is missing TECHNIQUE_BUILD_FLOAT_Z(1), using TECHNIQUE_NONE(255)`
(`r_warn.cpp:60`). The source note at `r_rendertarget.cpp:1040-1041` claims
roughly 10% performance once INTZ works. Root-cause suspect: the generic
detection at `r_rendertarget.cpp:1080-1093` requires **both**
`CheckDeviceFormat(FOURCC_INTZ, D3DUSAGE_DEPTHSTENCIL, D3DRTYPE_TEXTURE)`
and `CheckDeviceFormat(FOURCC_RESZ, D3DUSAGE_RENDERTARGET, D3DRTYPE_SURFACE)`
to succeed; RESZ is a legacy NVIDIA resolve format that modern drivers need
not report. The NVAPI block (`:1042-1078`) is compile-time out
(`BO1_NVAPI_INTZ` undefined), although `src/nvapi`/`nvapi.lib` are present
and `dx.nvInitialized` is set for NVIDIA (`r_init.cpp:1369-1375`).

Steps:
1. Build the branch unmodified, copy the pre-fix exe to
   `%TEMP%\opencode\intz-ab\baseline\`. Add **temporary** logging in
   `R_InitIntZRenderTarget_PC()` for both `CheckDeviceFormat` HRESULTs, the
   `CreateTexture` HRESULT, vendor ID and driver version. Headless first,
   then a short headed 800x600 run, to identify which of the three steps
   fails. Remove the temporary lines afterwards.
2. Fix by the evidence, not by force: if only the RESZ check fails, drop
   that requirement and keep INTZ `CheckDeviceFormat` + `CreateTexture`
   (generic `R_ResolveIntZ_PC`, `rb_backend.cpp:714`, does not use RESZ).
   If INTZ `CheckDeviceFormat` also fails but `CreateTexture` succeeds, drop
   that gate and rely on a successful `CreateTexture(FOURCC_INTZ,
   D3DUSAGE_DEPTHSTENCIL, ...)` plus a small validity check (texture usable
   as a depth-stencil surface). **If `CreateTexture` fails too, stop: do not
   force-enable INTZ and do not add the NVAPI route**; document the exact
   HRESULTs and leave the float-Z fallback in place. Keep the fallback at
   `r_rendertarget.cpp:128-135` and `r_allow_intz` (default 1); add one
   permanent `bo1_intz:` diagnostic line. No consumer-file edits
   (`rb_draw3d.cpp`, `rb_postfx.cpp`, `r_draw_material.cpp`, `r_scene.cpp`)
   unless a failure there is observed.
3. Smoke verification headless first, then headed 800x600: log contains
   `INTZ format supported`, the `TECHNIQUE_BUILD_FLOAT_Z` warning is gone,
   no `Com_ERROR`/assert/device loss, exit 0, and depth-dependent effects
   (decals, DOF) look correct in a screenshot. `+set r_allow_intz 0` on the
   fixed build must reproduce the old float-Z path: it is the A/B control.
4. Headed performance A/B, 8 runs (2 maps x 2 resolutions x 2 arms), about
   40 min plus loads. Same fixed exe for both arms; arm A
   `+set r_allow_intz 0` (float Z, "without fix"), arm B `+set r_allow_intz 1`
   (INTZ). Optional single sanity run of the copied pre-fix exe. Resolutions
   3840x2160 and 1920x1080, borderless/fullscreen so the client rect is
   exact (verify via log and screenshot dimensions). Maps chosen as the two
   asset-heaviest normal zombie zones: `zombie_temple` (Shangri-La, 54.29 MB)
   and `zombie_coast` (Call of the Dead, 51.05 MB); `zombie_cod5_sumpf`
   (51.43 MB) is excluded because its listen-server host hangs at
   `LOADING... game media` (Task 9), and `zombietron` (87.49 MB) is Dead Ops
   Arcade, not a normal zombie map. Confirm with `listassetpool 36` /
   `listassetpool 8` during the smoke runs.
5. Each run: single-player `+devmap <zone>`, `sv_cheats 1`,
   `fs_mods "kbcoop task8shots task10lobby"`, `com_maxfps 0` (uncapped and
   identical in both arms), `+set bo1_frameperf 50`, `cg_drawFPS 1`. Wait
   for `bo1_waitnames: hidden` + 2 s, then type **exactly `/god`** with the
   leading slash via SendInput (unattended; no `bo1_testclient_*` on the
   playable headed host); confirm the `]/god` echo and health 100. Idle
   **5 minutes**, JPGs at ~30/90/180/300 s. Parse `BO1_FRAMEPERF` /
   `BO1_FRAMERUN` (every 5 s, also emitted in a real window per
   `win_main.cpp:2560`) into FPS, p50/p95/p99 frame ms, GPU p50/p99 and
   hitch counts; one table per map/resolution/arm. Do not use
   `cg_drawFPS 2` (pre-existing `r_image.cpp(225)` assert).

If the generic path cannot be enabled, stop and document: no code merge,
no NVAPI workaround. Evidence: `docs/task51-intz-modern-gpu.md`, JPGs
`docs/shots/task51-*.jpg` (plus `%TEMP%\opencode` copies), logs under
`build\run\task51-*`, `handoff.md` and `PROGRESS.md` updated; one detailed
commit message then push to origin. No merge to `main` unless asked.

---

## Result / detailed summary (fill after implementation)

Status: **DONE** (2026-11-30). Branch `task51-intz-modern-gpu` off `main`
(`db02b7a`), one commit, not merged. Full write-up
`docs/task51-intz-modern-gpu.md`; the pre-fix exe and raw logs are under
`%TEMP%\opencode\intz-ab\`.

- **Diagnosis** (temporary logging, headless at 1280x720 then headed 800x600):
  RTX 3090, vendor 0x10DE, device 0x2204, driver 32.0.16.1088;
  `CheckDeviceFormat(FOURCC_INTZ)` `0x00000000`,
  `CheckDeviceFormat(FOURCC_RESZ)` `0x8876086A` (D3DERR_NOTAVAILABLE),
  `CreateTexture(INTZ, D3DUSAGE_DEPTHSTENCIL)` `0x00000000`, and the texture is
  usable as a depth-stencil surface (`GetSurfaceLevel`,
  `CheckDepthStencilMatch`, `SetDepthStencilSurface` all 0). Only the RESZ gate
  failed; the temporary lines were removed.
- **Root cause/fix:** `r_rendertarget.cpp:1080-1081` required RESZ, which the
  generic `R_ResolveIntZ_PC` never uses. The gate is now INTZ
  `CheckDeviceFormat` + a successful `CreateTexture`; RESZ stays diagnostic
  only. One permanent `bo1_intz:` line records vendor/device/driver, both format
  HRESULTs, the create HRESULT, the path and the size (plus a
  `disabled by r_allow_intz 0` line for the control arm). Float-Z fallback,
  `r_floatz` and `r_allow_intz` unchanged; no consumer edits; no NVAPI.
- **Smoke:** headed 800x600 `zombie_temple`, `/god` echo + `h=100`,
  `INTZ format supported`, **0** missing `TECHNIQUE_BUILD_FLOAT_Z`, 0
  `Com_ERROR`/assert/device loss, exit 0; `r_allow_intz 0` on the same build
  reproduces the float-Z path (18 missing `TECHNIQUE_BUILD_FLOAT_Z`, marker
  line). 4K borderless smoke: `client (0,0) 3840x2160 ... match 1`, INTZ texture
  3840x2160, exit 0. Pools: temple 844 rawfiles/3426 images, coast 1153/3613.
- **A/B** (same exe, 300 s idle, `com_maxfps 0`, `r_vsync 0`, `g_knockback 0`,
  `sv_pausable 0`): INTZ vs float Z **+15.3%** (temple 3840x2160), **+11.7%**
  (temple 1920x1080), **+16.3%** (coast 3840x2160); GPU p50 −15.6%…−19.6%.
  The coast 1920x1080 INTZ run is reported as noisy (scene drift), not as
  evidence. Three earlier A/B passes were discarded (vsync cap, knockback view
  drift, a desktop fallback to 1152x864); see the write-up.
- **Limitations:** one run per cell; NVAPI route untouched; the four
  prepass-less materials lack the technique in both modes; screenshots are
  client-area desktop captures.
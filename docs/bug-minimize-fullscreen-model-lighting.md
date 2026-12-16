# Bug — crash when minimizing a fullscreen client (`R_AllocModelLighting`)

Report: `bugs/2026-12-15_20261215-224337-84c7c80-client/` (build
`BO1 84c7c80 2026-12-15T21:26:27Z Release Win32`, branch
`feat/console-warning-cleanup`, client on `zombie_cod5_prototype`).

## Symptom

`0xC0000005 EXCEPTION_ACCESS_VIOLATION` at `0x008ECC8D`
(`BO1Zombies.exe+0x4ECC8D`, RVA `0x4ECC8D`), a **read at `0x00000020`** on
thread 22396. The saved stack is on a job-queue worker:

```
fault  R_AllocModelLighting
frame1 R_AddAllSceneEntSurfacesCamera
frame2 r_add_sceneentCallback
frame3 jqWorkerLoop
frame4 jqWorkerThread
```

The player reported that this happened when minimizing the fullscreen game
(command line pins `r_fullscreen 1`, `r_mode 3840x2160`). The report shows
players 0 and level time 0, i.e. the join/load window.

## Conditions

- Headed full-screen exclusive D3D9 client (4K), focus loss / minimize.
- Map `zombie_cod5_prototype`, client role, `fs_mods kbcoop,task8shots`.
- Race requires a frontend `r_add_sceneent` batch still reaching a worker
  after the backend has released the model-lighting atlas for a lost device.

## Root cause

Symbolization with the build's PDB and disassembly of the faulting address:

```
8ecc87: 8b 0d 2c 4a 97 02   mov  ecx, [0x02974a2c]   ; modelLightGlob.image
8ecc8d: 8b 49 20             mov  ecx, [ecx+0x20]     ; GfxImage::pixels -> fault
```

The crash context has `ECX=0`, so `modelLightGlob.image` was NULL.
`GfxImage::pixels` is at offset `0x20` (`r_material.h:292-318`), which matches
the reported fault address exactly.

`R_ReleaseLostDeviceAssets2()` (`r_init.cpp:2298`) first waits for queued
frontend worker commands, then the backend calls
`R_ReleaseForShutdownOrReset()` (`rb_backend.cpp:5375/5385`), whose
`R_ShutdownModelLightingImage()` (`r_model_lighting.cpp:1077`) releases the
atlas and sets `modelLightGlob.image = 0`. While the device stays lost,
`Sys_WaitRenderer()` returns without waiting
(`threads.cpp:518`: `while (Sys_QueryD3DDeviceOKEvent() && ...)`), so the main
thread can hand off a new frontend frame; its `r_add_sceneent` batch reaches a
worker that reads `image->pixels` from the cleared global. The atlas is only
recreated on recovery via `R_CreateForInitOrReset()` →
`R_InitModelLightingImage()`.

## Fix

`src/gfx_d3d/r_model_lighting.cpp`:

- `R_AllocModelLighting()` snapshots `modelLightGlob.image` at entry; a NULL
  snapshot returns 0 through a new counted helper
  `R_ModelLightingNoAtlas()` (one warning, then every 1024 skips). Zero is the
  existing "allocation failed" result and callers such as
  `FinishDobjLighting()` already skip the entity on it, so the frame is drawn
  without that model's lighting until the atlas is recreated.
- `cmd.pixels` now uses the snapshot, so a worker cannot re-read the global
  after the backend clears it. `Image_AllocProg()` returns a static
  `g_imageProgs[]` entry and `Image_Release()` does not free the struct or its
  `pixels`, so the snapshot stays valid across release/reinit.

## Validation

- Release/Win32 build (`cmake --build build --config Release --target BO1Zombies`)
  succeeds with the fix; no new warnings.
- Disassembly of the rebuilt `R_AllocModelLighting` shows the guard at entry
  (`test eax,eax; je <return-zero>`) and the dereference through the snapshot
  (`mov ecx,-0x14(%ebp); mov ecx,0x20(%ecx)`), not the global.
- `tools/headless.ps1 -Client -Zombies` with `bo1_testlostdevice 1500` on
  `zombie_cod5_prototype`: device lost → recovered, exit code 0, no crash, no
  `WerFault` (log `%TEMP%\opencode\minimize-crash\after\console_mp.log`).
  The same switch on the unfixed `dist\game` build also completed without a
  crash in this run: the synthetic loss lands during early load, before any
  scene-entity lighting job is queued, so it does not reproduce the race.

## Limitations

- The user's fullscreen race was not reproduced deterministically in headless
  mode; the pre-fix crash report is the before evidence, and the disassembly
  plus register dump locate the exact fault.
- The fix covers the model-lighting atlas dereference in the reported stack.
  Other globals cleared on device loss (for example `rgp.world`) still have
  their existing assumptions; no change was made to the lost-device lifecycle
  or worker-queue synchronization.
- No headed fullscreen 4K minimize/restore run was performed after the fix.

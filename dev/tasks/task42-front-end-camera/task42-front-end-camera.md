# Task 42 - restore the front-end seated-player camera

Status: **TO BE STARTED** (2026-11-28).
Repo: `C:\dev\projects\github\bo1zm10`

Source: extracted from the `PLAN.md` entry 42 during the doc-only task
registry migration (2026-11-28). This file is now the authoritative spec;
`PLAN.md` no longer carries task specs or status.

Implementing agent: read this file, `AGENTS.md`, `COMPILING.md` and the
"Current state" block of `handoff.md` before editing. Do only this task; the
queue and dependency order are in `dev/tasks/README.md`.

**Task 42 - restore the front-end seated-player camera (camera inside the model)**
(**TO BE STARTED**, 2026-11-28). Owner report: the headed command
`.\BO1Zombies.exe +set fs_b "...\build\Release2" +set fs_h "...\build\Release2"
+set fs_cdpath "...\pluto_t5_full_game"` loads, the splash takes a key and the
main menu opens, but the view is **inside the seated player model** — looking
down shows the feet/body sitting on the chair and the model does not move.
Expected: the third-person interrogation-room view of the model sitting on the
chair with its hands moving, the TV in front showing
`ZOMBIES / SETTINGS / QUIT`, and keydown/keyup navigating those items. The
report is identical with and without
`+set fs_mods "kbcoop task8shots task10lobby"`, so treat this as an engine-side
camera regression, not a mod/GSC problem.

**Latest known-good commit: `1ed1e7f-dirty`** (Task 35 build,
2026-11-27T17:10:15Z; the front-end frame
`docs/shots/task35-solo-frontend.jpg` is the newest captured working view of
that room and TV menu). An earlier good frame is
`docs/shots/bug-frontend-black-screen-after.jpg` (`3179c0b`). The owner
confirms the feature worked before but could not bisect the exact commit;
`1ed1e7f` is the newest commit with direct front-end evidence. The broken exe
used for the report is banner `BO1 806c6ac 2026-11-27T22:43:58Z Release Win32`
in `build\Release2`.

Leading hypothesis: the script camera entity set by `isextracam` from
`clientscripts/frontend.csc` (`CScr_IsExtraCam`,
`src/cgame/cg_scr_sp_client.cpp:1135`) is ignored because four sites in
`src/cgame/cg_camera.cpp` gate it behind `zombiemode` while the SP front end
runs with `zombiemode 0`: `CG_UpdateExtraCamMode` (:693-713),
`CG_ExtraCam_GetViewOrigin` (:3034-3058), `CG_ExtraCamIsActive` (:3073-3095)
and `CG_CalcFov_ExtraCam` (:2989-3012). Alternatives to rule out first: the
idle-anim threads in `maps/frontend_anim.gsc` never start because
`frontend_top_menu_start()` waits on `first_interstitial_go`
(`mods/task10lobby/maps/frontend.gsc:1482`), or the chair-link path aborts at
`g_utils_mp.cpp(982): FL_SUPPORTS_LINKTO`.

Steps:
1. **A/B, not a manual bisect.** Run the identical reported command against
   the archived exes `build\run\t35-solo\BO1Zombies.exe` (`1ed1e7f`),
   `build\run\t36a-solo\`, `build\run\t39f-client\` / `t39f-host\`, and
   `build\Release2\BO1Zombies.exe` (`806c6ac`). Press the key at the splash,
   take `screenshotJpeg` on each, and log `dec20_Enabled 1`,
   `bo1_openmainmenu: builtin 'main'`, view angles and `zombiemode` to place
   the break without guessing.
2. Add a temporary `bo1_extracam:` probe (headless first) printing
   `extraCamEntity`, `zombiemode`, `CG_ExtraCamViewActive`,
   `CG_ExtraCamIsActive`, the returned `CameraMode`, view origin and FOV.
   Confirm whether the script camera is set but ignored or never set. Only
   then change code: if ignored, make the non-zombie branch honour
   `extraCamEntity != 1023` and `cameraData.extraCamFov` in the four
   `cg_camera.cpp` functions, preserving missile/MP-style-cam precedence and
   leaving the zombie-map branch intact; if never set, fix the front-end
   client-script/flag path; if an anim thread is dead, fix that path; if the
   chair-link assert fires, replace only the unsafe link.
3. Verify headless/log-only first, then headed 800x600 with before/after JPGs:
   the default view must show the seated model from outside with hands
   animating and the TV menu in front, keyboard navigation still works, and
   looking down still shows the feet/body on the chair. Regression-check one
   zombie map load and QUIT -> main menu; no `Com_ERROR`, assert, device loss,
   exit 0.
4. Evidence: `docs/task42-front-end-camera.md`,
   `docs/shots/task42-*.jpg` (800x600, plus `%TEMP%\opencode` copies), logs
   under `build\run\task42-*`, `handoff.md` updated; one detailed commit
   message then push to origin.

---

## Result / detailed summary (fill after implementation)

Status: **DONE for the camera** (2026-11-28), `main`, build `BO1 e3a96be-dirty 2026-11-28T05:16:37Z
Release Win32`. Full write-up: `docs/task42-front-end-camera.md`.

- **A/B:** t35-solo (`1ed1e7f`), t36a-solo (`91722e2`), Release2 (`806c6ac`) and the pre-fix main
  build all show the same head camera (`dec20_Enabled 1`, `zombiemode 0`,
  `bo1_openmainmenu: builtin 'main'`): no archived build renders the third-person view, so there is
  no break commit. t39f-client/host hold no exe. The "known-good" Task 35 frame is that same head
  camera.
- **Probe:** the client script sets the script camera (`isextracam`, `extraCamEntity` 1024/1025/1026,
  three fixed client-side cameras cut every ~10 s) but the main view ignored it: `camMode 1
  (CAM_LINKED)`, `updateExtraCamMode 0`, `isActive 0`, view at `origin + 60` (the eyes). The four
  `cg_camera.cpp` sites are zombiemode-gated and `CG_CalcViewValues` (`cg_view_mp.cpp`) had no
  `CAM_EXTRACAM_ENTITY` case at all.
- **Fix:** non-zombie branches of `CG_UpdateExtraCamMode`, `CG_ExtraCam_GetViewOrigin`,
  `CG_ExtraCamIsActive`, `CG_CalcFov_ExtraCam` honour `extraCamEntity != 1023` /
  `cameraData.extraCamFov` (MP-style cam and missile keep precedence, zombie maps unchanged), and
  `CG_CalcViewValues` uses `CG_CalcExtraCamEntityViewValues` for the entity camera in `CAM_NORMAL`
  / `CAM_LINKED` (skipping the first-person offset).
- **Validation:** headed 800x600 owner's launch line, real SendInput: the seated model is seen from
  outside with the hands on the chair and the TV menu in front
  (`docs/shots/task42-frontend-3p-seated.jpg`), the hands move between two engine shots 2 s apart,
  Down/Up move the TV highlight (`task42-frontend-nav-{zombies,campaign}.jpg`); zombie map load is
  unchanged (`task42-ingame.jpg`); no `Com_ERROR`/assert/device loss on the map load. The temporary
  `bo1_extracam_probe` was removed before the final build.
- **Not passing:** QUIT after the map starts `Server: mp_array` instead of the front end (the known
  Task 48 `exitlevel -> map_rotate` issue, not caused here); the forced close then exits with the
  known `cscr_stringlist.cpp(142)` teardown assert. `main` was therefore **not pushed**
  (commit only), decision left to the coordinator.

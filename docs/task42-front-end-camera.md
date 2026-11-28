# Task 42 - restore the front-end seated-player camera (camera inside the model)

Status: **DONE for the camera** (2026-11-28). Build `BO1 e3a96be-dirty 2026-11-28T05:16:37Z Release Win32`,
`build\Release\BO1Zombies.exe` 11,610,624 B, SHA-256
`1549CB132D783F54F52263E5D26FC9486F84649C9125CC1FCFD5A20729ECCD8C` (committed as the Task 42 commit;
the `-dirty` banner is this commit's working tree before it was made).

Spec: `dev/tasks/task42-front-end-camera/task42-front-end-camera.md`.

## 1. Symptom

On the headed front end the camera sat at the seated player's head: the room was seen from the
chair (looking down showed the body/feet), the seated model itself was never in frame, and the
main menu (drawn on the interrogation-room TV through a UI3D window) was the only menu in view.
The expected front-end view is the SP script camera: the model sitting on the chair seen from
outside, hands moving, the TV in front.

## 2. Conditions

- Windows 11 x64, MSVC 19.44.35230 x86, Release Win32, windowed 800x600, no Steam client.
- Owner's launch line: `BO1Zombies.exe +set fs_b "<dir>" +set fs_h "<dir>" +set fs_cdpath
  "<pluto_t5_full_game>"` + `logfile 2`, no `fs_mods`; also reproduced with
  `fs_mods "kbcoop task8shots task10lobby"`.
- The SP front end is a level (`Server: frontend`, `zombiemode 0`, `dec20_Enabled 1`,
  `bo1_openmainmenu: builtin 'main'`).
- Input: real SendInput only (Enter at the splash, console through `/`-prefixed lines,
  Down/Up for the menu).

## 3. A/B against the archived exes (spec step 1)

Each exe was run with its own folder as `fs_b`, a fresh `fs_h` under `build\run\task42-*`,
`fs_cdpath` at the install, 800x600 windowed, the splash dismissed with Enter, and a console
`screenshotJpeg` + `dec20_Enabled`/`zombiemode` print. Harness `%TEMP%\opencode\t42-ab.ps1`.

| exe | banner | dec20_Enabled | zombiemode | `bo1_openmainmenu` | view |
|---|---|---|---|---|---|
| `build\run\t35-solo` | `1ed1e7f-dirty` | 1 | 0 | yes | camera at the seated head (no model) |
| `build\run\t36a-solo` | `91722e2-dirty` | 1 | 0 | yes | camera at the seated head (no model) |
| `build\Release2` (owner's reported exe) | `806c6ac` | 1 | 0 | yes | camera at the seated head (no model) |
| `build\Release` (main, before the fix) | `e3a96be-dirty` | 1 | 0 | yes | camera at the seated head (no model) |
| `build\run\t39f-client` / `t39f-host` | - | - | - | - | **no archived exe** (these folders hold only `main\` and `players\`; the Task 39 runs used `build\Release` at that time) |

**No archived build shows the third-person view.** The Task 35 frame quoted as the known-good
reference (`docs/shots/task35-solo-frontend.jpg`) is the same head camera as the reported bug; its
bottom-edge arm shapes are the TV's reflection, not the seated model. So there is no A/B break
commit: the script camera entity has been ignored on every public build of this port. The keyboard
navigation of the on-TV menu did work in every run.

## 4. Probe (spec step 2)

Temporary `bo1_extracam_probe` log (removed before the final build, see section 7) printed
`extraCamEntity`, `zombiemode`, `extraCamActive/Static`, `CG_ExtraCamViewActive`,
`CG_ExtraCamIsActive`, `CG_UpdateExtraCamMode`, the returned `CameraMode`, `renderingThirdPerson`,
`pm_type`, the player origin, the view origin/angles/fov, the entity pose and the `scriptCam` state.
It ran at the end of `CG_CalcViewValues`, after `CG_ScrCamCalcView`, and just before
`CL_RenderScene`.

Measured on the front end (`build\run\task42-draw-probe2`, `t42-series3`, headless `task42-probe1`
identical):

```
camMode=1 (CAM_LINKED)  updateExtraCamMode=0  extraCamEntity=1026|1025|1024  zombiemode=0
extraCamActive=0 extraCamStatic=0 weapFlags=0x80 viewActive=0 isActive=0
tp=0 pmt=1  org=50.90,459.50,2.00  vieworg=50.90,459.50,62.00
va=0.00,-60.00,0.00  fov=65.00  axis0=0.500,-0.866,0.000
scriptCam: scrActive=0 scrFlags=0x0
poseOrg/poseAng: 243.50,478.30,105.80 / 15.00,180.00  (ent 1026)
                 69.20,584.00,112.00 / 35.60,270.00  (ent 1025)
                 199.00,236.00,88.00 / 0.00,118.20   (ent 1024)
```

- `va=-60` is the **yaw** (angles are pitch,yaw,roll): the camera is level, 60 degrees to the side -
  the chair's eye camera, not a look-down. `vieworg` is `origin + viewHeightCurrent (60)`.
- The client script **does set** the script camera (`isextracam`: `extraCamEntity` 1024/1025/1026,
  three fixed client-side camera entities it cuts between every ~10 s); `CG_ExtraCam*` ignored it
  because the port's MP-based main view never asked for it.
- `scriptCam` (the other, unrelated script-camera struct) is never active.

So the lead is confirmed: **set but ignored**. Two independent reasons:
1. The four `src/cgame/cg_camera.cpp` sites gate the entity on `zombiemode`, and the SP front end
   runs with `zombiemode 0` (`CG_UpdateExtraCamMode`, `CG_ExtraCam_GetViewOrigin`,
   `CG_ExtraCamIsActive`, `CG_CalcFov_ExtraCam`).
2. The port's main view (`CG_CalcViewValues` in `src/cgame_mp/cg_view_mp.cpp`, the MP-side
   function this build renders with) has no `CAM_EXTRACAM_ENTITY` case at all; SP's
   `CG_UpdateExtraCamMode`/mode 8 path is only used by `CG_CalcViewValues_ExtraCam`.

## 5. Fix

`src/cgame/cg_camera.cpp`, non-zombie branches only (the zombie-map branch is unchanged):

- `CG_UpdateExtraCamMode`: MP-style cam (`extraCamActive` + weapon flag) keeps precedence, then
  `extraCamEntity != 1023` returns `CAM_EXTRACAM_ENTITY`; missile still returns `CAM_MISSILE`.
- `CG_ExtraCam_GetViewOrigin`: after missile and the MP-style cam, a set entity returns its pose
  origin instead of leaving `out` untouched.
- `CG_ExtraCamIsActive`: a set entity returns 1 (after the `cameraMode == 1` demo guard and the
  MP-style cam), so the extra-cam render target/LOD origin follow it as in SP.
- `CG_CalcFov_ExtraCam`: a set entity with `cameraData.extraCamFov > 0` uses that fov on the
  non-zombie path too (0 means `setextracamfov` never ran, so `cg_fovExtraCam` is kept).

`src/cgame_mp/cg_view_mp.cpp`, `CG_CalcViewValues` (the main view):

- new `scriptCameraEntity` condition: not a zombie map, `camMode` is `CAM_NORMAL` or `CAM_LINKED`
  (the front-end chair link makes it `CAM_LINKED`), `cameraMode != 1` (movie cam), not a demo,
  no missile POV, `extraCamEntity != 1023`.
- when true it calls `CG_CalcExtraCamEntityViewValues` after the camera-mode switch, skips
  `CG_OffsetFirstPersonView` (which would add the eye height/bob back) and skips the
  `viewHeightCurrent` add. Missile, MP-style extra cam, vehicles, turret, top-down, radiant and
  the killcam/demo branches keep their precedence; `zombiemode 1` maps keep the old path.

Rejected alternatives: honouring only the four `cg_camera.cpp` sites (they drive the extra-cam
render target, not the main refdef - measured: `isActive` became 1 but the screen did not change);
and forcing `cameraMode`/`renderingThirdPerson` (would re-enter the third-person offset code and
change the MP paths).

## 6. Validation

Build: x86 VS 2022, `UseEnv=true`, `cmake --build build --config Release -- /p:UseEnv=true`
(`%TEMP%\opencode\t42-build-final.log`); only pre-existing warnings (`C4359` in headers,
`LNK4099` libvpx), none on a changed line. Banner `BO1 e3a96be-dirty 2026-11-28T05:16:37Z`.

Headless probe first (`tools\headless.ps1 -Client -Zombies`, `build\run\task42-probe1`,
`%TEMP%\opencode\t42-probe1.log`): same camera state as headed, script camera set and ignored;
no crash.

Headed 800x600, owner's launch line, real SendInput (`%TEMP%\opencode\t42-accept.ps1`,
`build\run\task42-accept5`):

- Default view, 11 s after the splash: camera cut 1026 shows the interrogation room; the next cut
  (1025) is the required view - **the seated model from outside, hands on the chair, the TV with
  CAMPAIGN/MULTIPLAYER/ZOMBIES/SETTINGS/QUIT in front**
  (`docs/shots/task42-frontend-3p-seated.jpg`, engine `screenshotJpeg`).
- Hands animating: two engine shots 2 s apart show the left arm move between them
  (`docs/shots/task42-frontend-3p-hands-2s.jpg` vs `...-seated.jpg`).
- Keyboard navigation: Down x2 moved the TV highlight bar from CAMPAIGN to ZOMBIES
  (`docs/shots/task42-frontend-nav-zombies.jpg`), Up x2 moved it back to CAMPAIGN
  (`docs/shots/task42-frontend-nav-campaign.jpg`); the front-end menus still respond.
- Looking down: with the script camera the view is fixed (no free look), and the seated body/legs
  are always on screen; the old head camera is shown for comparison in
  `docs/shots/task42-frontend-prefix-eye.jpg` and `docs/shots/task42-frontend-before.jpg`.
- Zombie map regression: `devmap zombie_cod5_prototype` loads and draws the normal first-person
  game with the HUD (`docs/shots/task42-ingame.jpg`, 500 points), no camera change
  (`extraCamEntity 1023`), no `Com_ERROR`, no assert, no device loss.
- QUIT: `ESC -> Down x3 -> Enter` opens the "Leave Game" popup; confirming YES ends the game but
  the engine then starts `Server: mp_array` (the port's `exitlevel() -> map_rotate` path), **not**
  the front end. This is the known Task 48 issue listed in `handoff.md`, reproduced with only
  camera changes in the tree; it is not caused by this task. The process was closed with
  `WM_CLOSE` and exited with code 3 after the pre-existing `cscr_stringlist.cpp(142)` teardown
  assert (`crashdumps\20261128-055228-e3a96be-dirty-client`, the known ledger signature).
- Every run's window stayed up, no blank/white capture (sampled-colour check in the harness:
  >900 distinct colours per 800x600 frame).

## 7. Temporary probe removed

Removed before the final build: `CG_BO1ExtraCamProbe` in `src/cgame/cg_camera.cpp`, its
declaration in `cg_camera.h`, its three calls and the `cg_camera.h` include in
`src/cgame_mp/cg_view_mp.cpp` (`main`, `scrcam`), its call and include in
`src/cgame_mp/cg_draw_mp.cpp` (`draw`), and the `bo1_extracam_probe` dvar. `git status` after the
removal shows only the two fix files. The probe logs are kept as evidence
(`build\run\task42-draw-probe2`, `task42-series3`, `%TEMP%\opencode\t42-probe-*.log`).

## 8. Files / evidence

- Code: `src/cgame/cg_camera.cpp`, `src/cgame_mp/cg_view_mp.cpp`.
- Screenshots (`docs\shots\`, 800x600 JPG, copies in `%TEMP%\opencode`):
  `task42-frontend-3p-seated.jpg`, `task42-frontend-3p-hands-2s.jpg`,
  `task42-frontend-3p-cinematic.jpg`, `task42-frontend-nav-zombies.jpg`,
  `task42-frontend-nav-campaign.jpg`, `task42-ingame.jpg`, `task42-frontend-prefix-eye.jpg`,
  `task42-frontend-before.jpg`.
- Logs: `build\run\task42-accept5\main\console_mp.log` (final run),
  `build\run\task42-draw-probe2`, `build\run\task42-series3`, `build\run\task42-fix3`,
  `build\run\task42-probe1`, and `%TEMP%\opencode\t42-probe-*.log`.
- Harnesses (temp only): `%TEMP%\opencode\t42-ab.ps1`, `t42-accept.ps1`, `t42-build.bat`.
- Crash ledger: one new report, `20261128-055228-e3a96be-dirty-client`, the known
  `cscr_stringlist.cpp(142)` teardown assert from the forced close after `mp_array`.

## 9. Limitations / follow-ups

- No archived exe ever rendered the third-person view, so the "worked before" part of the report
  could not be reduced to a commit; the fix restores the SP script-camera path the code documents.
- The front-end client script cuts between three fixed client-side cameras (1024/1025/1026) every
  ~10 s and did not clear the entity within 60 s of unattended play, so the camera moves between
  cinematic angles; the seated-player+TV framing is the 1025 cut (11-20 s after the splash).
  Whether the retail script stops the camera after the intro was not verified.
- The extra cam being "active" now also runs `CG_DrawExtraCamFrame` every frame on the front end
  (an extra scene render into the extra-cam target), as SP does; GPU cost was not measured.
- The QUIT -> main menu regression step fails for the pre-existing `mp_array` reason (Task 48).
- `main` was not pushed: the "QUIT -> main menu" acceptance item does not pass, so the decision
  is left to the coordinator (the camera and map-load acceptance items do pass).

# Task 86 - bottom-right HUD bullet count and available bullets must not disappear

**DONE 2026-12-17.** Branch `fix/ammo-hud`, rebased onto `main` `23fe782`
(PR #48). Fix commit: `task86: keep zombie ammo HUD visible while idle` (see
`git log` for the exact SHA). The always-visible zombie ammo HUD behavior is
controlled by the client boolean dvar `bo1_ammo_hud_always_visible` (default
`1` = enabled); setting it to `0` restores the stock finite zombie ammo HUD
fade. Zombie maps only; multiplayer code path unchanged.

Build (dvar version): `build-dist\Release\BO1Zombies.exe`, 11,840,512 B,
SHA-256 `11DEC5C84B74A35D19212D579D075F8614BC74520B0977B224F0A95F4916EEE8`,
banner `BO1 0aaf479 2026-12-17T21:04:17Z Release Win32`
(`%TEMP%\opencode\task86-toggle\build.log`), copied to
`dist\game\BO1Zombies.exe` (same SHA-256, untracked).
Earlier pre-dvar fix build: 11,836,928 B, SHA-256
`EFCADE49EB273F96CD9F165F912DBFEE1B3B798D02618545B0FBFA6041E85D84`,
banner `BO1 c664142-dirty 2026-12-17T15:28:13Z Release Win32`
(`%TEMP%\opencode\task86\build-fix.log`).
Before baseline: `build\Release\BO1Zombies.exe`, 11,837,440 B, SHA-256
`6008EA2E3C24648BB51F164BB0C5F7344E397A24C9EDF5964CA8BCABEE3080AF`,
banner `BO1 d3dcd46-dirty 2026-12-17T13:46:17Z Release Win32`.

## What happened

Owner report (2026-12-17): during zombie gameplay the bottom-right HUD
magazine count and reserve ammo disappear, although the points counter (`500`)
stays on screen. Reproduced first with headed Windows clients: the whole
bottom-right weapon/ammo cluster (`weaponinfo_zombie`: weapon/ammo backdrop,
magazine/reserve numbers, dust icon; `dpad_zombie`: slot frames/arrows/binds)
fades out after about 8 seconds without a new HUD refresh, and returns for
about 8 seconds after firing or reloading, then vanishes again.

Before screenshots (headed Windows, `zombie_cod5_prototype`, 800x600,
baseline exe, `%TEMP%\opencode\task86\probe1-baseline\`):

- `hud-visible-initial.png` - `8 / 24` and the full weapon HUD visible.
- `hud-idle.png` - after 12 s idle the ammo count, reserve, dust and weapon HUD
  backdrop are gone; only the separate `500` points display remains.
- `hud-after-fire.png` - one shot: `7 / 24` visible again.
- `hud-after-fire-idle.png` - 12 s later: `7 / 24` gone again.

Before run `before-states-prototype` (headed solo, `+devmap zombie_cod5_prototype`,
800x600, `hud_fade_ammodisplay 8`, `sv_cheats 1`, `/god` to keep the idle
client alive) recorded 9 PASS / 9 FAIL: every idle checkpoint failed
(`bright=0` in the bottom-right HUD region) while active fire/reload/low-ammo
checkpoints passed. The 8 failed HUD lines are:

```
FAIL: hud check 02-idle-after-spawn - shot=02-idle-after-spawn.png bright=0 expectVisible=True after idle
FAIL: hud check 04-after-fire-idle - shot=04-after-fire-idle.png bright=0 expectVisible=True idle after shot
FAIL: hud check 06-reload-idle - shot=06-reload-idle.png bright=0 expectVisible=True idle after reload
FAIL: hud check 07-ads-held - shot=07-ads-held.png bright=0 expectVisible=True ADS held
FAIL: hud check 08-ads-idle - shot=08-ads-idle.png bright=0 expectVisible=True idle after ADS
FAIL: hud check 12-reload-from-low-idle - shot=12-reload-from-low-idle.png bright=0 expectVisible=True idle after reload from low
FAIL: hud check 14-weapon-swap-m14-idle - shot=14-weapon-swap-m14-idle.png bright=0 expectVisible=True idle after swap to m14
FAIL: hud check 16-weapon-swap-back-idle - shot=16-weapon-swap-back-idle.png bright=0 expectVisible=True idle after swap back
```

(The ninth baseline FAIL is the harness's old log-line probe for `bo1_weapsel`,
which is not written to the headed client log; the weapon swap itself is
verified in the screenshots. The fixed harness checks the echoed console
commands plus screenshots instead.) Low-ammo idle checkpoints 09/10 PASSED on
the baseline because low ammo continuously refreshes the display while active.

The second map/resolution baseline run `before-sumpf-720`
(`zombie_cod5_sumpf`, 1280x720, `hud_fade_ammodisplay 8`) shows the same
sequence: `hud-visible-initial.png` `8 / 24`, `hud-idle.png` after 10 s without
ammo/reserve, `hud-after-fire.png` `7 / 24`, `hud-after-fire-idle.png` gone.

## Conditions

- Zombie maps only; reproduced on `zombie_cod5_prototype` (800x600) and
  `zombie_cod5_sumpf` (1280x720, also HTA-style launch with
  `bo1_mod_sharedconfig 1` and `bo1_mod_quickrestart 1`).
- Trigger: any idle stretch of about 8 s without firing/reloading/weapon
  selection, with enough ammo that the low-ammo refresh does not run. It also
  happens in ADS, after reload, after a weapon swap, after a round/restart
  transition, and in dedicated-server multiplayer (3 headed clients).
- Low clip/reserve is the exception: `CG_CheckHudAmmoDisplay` calls
  `CG_MenuShowNotify(1)` every frame while low on ammo/clip, which repeatedly
  resets `ammoFadeTime`, so the counter stays visible there even before the fix.
- `hud_fade_ammodisplay` defaults to 8.0 in zombie mode
  (`BG_ZombieFloatDefault("hud_fade_ammodisplay", 0.0f, 8.0f)` in
  `src/cgame_mp/cg_newDraw_mp.cpp`); the owner config also has
  `hud_fade_ammodisplay "8"`.

## Root cause

The stock zombie HUD menu is `weaponinfo_zombie` (plus `dpad_zombie`), as
dumped by a headless `+set bo1_menudump "*"` run
(`%TEMP%\opencode\task86\menudump-all.log`). Its visible expression only tests
`ammoCounterHide`, `hud_missionFailed`, `ui_active`, `zombiemode`, `zombietron`
and `splitscreen`; its ammo items use owner draws 120 (`CG_DrawPlayerWeaponAmmoClip`),
122 (`CG_DrawPlayerWeaponAmmoStock`), 116 (`CG_DrawPlayerWeaponBackground`) and
121/123, and the equipment menu uses `CG_DrawPlayerActionSlot*`. Every one of
those draw functions multiplied its alpha by `AmmoCounterFadeAlpha` or by
`CG_FadeHudMenu(..., hud_fade_ammodisplay, cgameGlob->ammoFadeTime, 8 s)`:

- `src/cgame/cg_ammocounter.cpp:300` `AmmoCounterFadeAlpha`
- `src/cgame/cg_ammocounter.cpp:387` `CG_DrawPlayerWeaponAmmoClip`
- `src/cgame/cg_ammocounter.cpp:176` `CG_DrawPlayerWeaponAmmoStock`
- `src/cgame/cg_ammocounter.cpp:1320` `CG_DrawPlayerWeaponBackground`
- `src/cgame/cg_ammocounter.cpp:1359` `CG_DrawPlayerWeaponAmmoClipGraphic`
- `src/cgame/cg_ammocounter.cpp:1818` `CG_DrawPlayerWeaponIcon`
- `src/cgame/cg_ammocounter.cpp:824` `CG_DrawPlayerActionSlot` and arrow/bind helpers
- `src/cgame_mp/cg_newDraw_mp.cpp:873` `CG_DrawPlayerAmmoBackdrop`
- `src/cgame_mp/cg_newDraw_mp.cpp:4272` `CG_DrawPlayerAmmoValue`

`ammoFadeTime` is only updated by input (fire/reload/weapon selection) and the
GSC `refreshhudammocounter`/`J 1` server command. No event refreshes it while
the player simply stands or aims. After 8 s `CG_FadeColor` returns null, so
`AmmoCounterFadeAlpha` becomes 0.0 and all ammo HUD draws take the
`alpha == 0` skip path. The points counter `500` is a separate HUD element and
therefore stayed visible. This is the MP campaign weapon-info fade timer applied
to the persistent zombie gameplay HUD; multiplayer itself defaults
`hud_fade_ammodisplay` to 0.0.

Observation: the code strings `weaponinfozombies`/`weaponinfo_lowdef` in
`CG_MenuShowNotify`/`CG_CheckHudAmmoDisplay` do not match the stock
`weaponinfo_zombie` menu, but they did not hide the menu (it remains visible
through its `visibleExp`); the disappearing pixels were the alpha fade, not the
menu being hidden. The menu names were left unchanged to keep this fix scoped.

## Fix

Added `CG_AmmoHudFadeAlpha(localClientNum, displayStartTime)` in
`src/cgame/cg_ammocounter.cpp` (declared in `cg_ammocounter.h`):

- When `zombiemode` is enabled, return `1.0` while `hud_enable` and
  `CG_ShouldDrawHud` still allow the HUD, otherwise `0.0`. This keeps the
  zombie weapon/ammo HUD at full alpha for the whole life of the level; the
  existing menu visibility checks (`ammoCounterHide`, `hud_missionFailed`,
  `ui_active`, `zombiemode`, `zombietron`, `splitscreen`, `cg_drawHUD`,
  `hud_drawHUD`, `hud_enable`) still apply.
- Outside zombie mode it calls the stock `CG_FadeHudMenu` with the same
  `hud_fade_ammodisplay`, `displayStartTime` and duration as before, so the MP
  path is unchanged.

`AmmoCounterFadeAlpha` keeps the `weapFlags & 0x80` zero return and calls the
helper. Replaced the direct `CG_FadeHudMenu(hud_fade_ammodisplay, ammoFadeTime)`
calls in `CG_DrawPlayerActionSlotArrow`, `CG_DrawPlayerActionSlotBind`,
`CG_DrawPlayerWeaponBackground`, `CG_DrawPlayerAmmoBackdrop` and
`CG_DrawPlayerAmmoValue` with `CG_AmmoHudFadeAlpha`. The separate weapon-name
display (`CG_DrawPlayerWeaponName`/`CG_DrawPlayerWeaponNameBack`, owner draw
81/82) and all non-ammo HUDs were left untouched.

The always-visible zombie behavior is gated by the client boolean dvar
`bo1_ammo_hud_always_visible`, registered in `CG_AmmoCounterRegisterDvars`
(`src/cgame/cg_ammocounter.cpp`) with default `1`, flags `0` and description
`Zombies: keep the weapon/ammo HUD visible while idle (1 = always visible,
0 = stock fade after hud_fade_ammodisplay)`:

- `1` (default or unset): zombie mode keeps fade alpha at `1.0` while
  `hud_enable` and `CG_ShouldDrawHud` still gate the HUD (original Task 86
  behavior unchanged).
- `0`: zombie mode falls through to the original
  `CG_FadeHudMenu(localClientNum, hud_fade_ammodisplay, displayStartTime, ...)`
  call with the exact stock arguments, restoring the finite 8 s fade refreshed
  by fire/reload/weapon select/low ammo/GSC `refreshhudammocounter`.
- Multiplayer is unchanged in both states (the dvar is only read inside the
  `zombiemode` branch).

The dvar is read live from `current.enabled` every frame, so
`+set bo1_ammo_hud_always_visible 0`, an entry in
`players\config.cfg`, the in-game console, or a mod's GSC
`setclientdvar("bo1_ammo_hud_always_visible", "0")` take effect without a
restart. Mods/hardcore configs can set it to `0` to disable the always-visible
ammo HUD.

Files changed:

- `src/cgame/cg_ammocounter.cpp` - dvar registration/access, new helper and
  zombie-aware fade calls (lines 300-331, 818, 1311, 1343).
- `src/cgame/cg_ammocounter.h` - helper declaration.
- `src/cgame_mp/cg_newDraw_mp.cpp` - ammo backdrop/value use helper (lines 885,
  4300).
- `dist/README.md` - dvar documented for launches/config/mods.
- `docs/task86-ammo-hud-disappear.md` - this report.
- `dev/tasks/task86-ammo-hud-disappear/task86-ammo-hud-disappear.md` - Result
  filled, status DONE.
- `dev/tasks/README.md` - Task 86 row DONE.
- `handoff.md` - new top Current state block.

Build command (`COMPILING.md`, x86 VS 2022 developer prompt):

```
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\VsDevCmd.bat" -arch=x86
set UseEnv=true
cmake --build build-dist --config Release --target BO1Zombies
```

Only `cg_ammocounter.cpp` and `cg_newDraw_mp.cpp` were recompiled; output
`build-dist\Release\BO1Zombies.exe` (log `%TEMP%\opencode\task86\build-fix.log`).
The dvar build used the same full Release `BO1Zombies` target (`exit 0`, no
warnings, log `%TEMP%\opencode\task86-toggle\build.log`).

## Validation

Harness: `%TEMP%\opencode\task86\86.ps1` (adapted from the Task 85 headed
client/server helpers). Every run writes `harness.log`, `PASS-FAIL.txt`,
client logs under `clients\`, and PNG screenshots (`PrintWindow`) under its run
folder. The HUD visibility metric counts neutral bright pixels in the
bottom-right HUD region (`0.76..0.94` x `0.82..0.95` of the window); baseline
idle shots measure 0, visible HUD shots measure ~112-386 on dark maps. All
game/server console commands were slash-prefixed; `/god` and `/give`/`/weapnext`
were sent as `/god`, `/give m14_zm`, `/weapnext`; `/bo1_gameover_force` was sent
as `/rcon bo1_gameover_force` from the client console.

### Before vs after (headed Windows, solo normal launch)

`before-states-prototype` (baseline exe, `zombie_cod5_prototype`, 800x600,
`hud_fade_ammodisplay 8`, `sv_cheats 1`): **9 PASS, 9 FAIL** - the failing
HUD checks are the idle checkpoints 02, 04, 06, 07, 08, 12, 14, 16 quoted
above; low-ammo 09/10 passed because low ammo refreshes the fade timer.

`final-solo-prototype` (fixed exe, same command): **18 PASS, 0 FAIL**.
Exact PASS lines (`%TEMP%\opencode\task86\final-solo-prototype\PASS-FAIL.txt`):

```
PASS: hud check 01-initial - shot=01-initial.png bright=238 expectVisible=True spawn pistol 8/24
PASS: hud check 02-idle-after-spawn - shot=02-idle-after-spawn.png bright=238 expectVisible=True after idle
PASS: hud check 03-after-fire - shot=03-after-fire.png bright=198 expectVisible=True one shot fired
PASS: hud check 04-after-fire-idle - shot=04-after-fire-idle.png bright=198 expectVisible=True idle after shot
PASS: hud check 05-reload - shot=05-reload.png bright=237 expectVisible=True after reload
PASS: hud check 06-reload-idle - shot=06-reload-idle.png bright=245 expectVisible=True idle after reload
PASS: hud check 07-ads-held - shot=07-ads-held.png bright=245 expectVisible=True ADS held
PASS: hud check 08-ads-idle - shot=08-ads-idle.png bright=245 expectVisible=True idle after ADS
PASS: hud check 09-low-ammo - shot=09-low-ammo.png bright=133 expectVisible=True low clip 2/24 and warning
PASS: hud check 10-low-ammo-idle - shot=10-low-ammo-idle.png bright=160 expectVisible=True idle at low clip
PASS: hud check 11-reload-from-low - shot=11-reload-from-low.png bright=212 expectVisible=True reload from low clip
PASS: hud check 12-reload-from-low-idle - shot=12-reload-from-low-idle.png bright=214 expectVisible=True idle after reload from low
PASS: hud check 13-weapon-swap-1 - shot=13-weapon-swap-1.png bright=214 expectVisible=True after /give m14_zm and /weapnext
PASS: hud check 14-weapon-swap-1-idle - shot=14-weapon-swap-1-idle.png bright=212 expectVisible=True idle after weapon swap 1
PASS: hud check 15-weapon-swap-2 - shot=15-weapon-swap-2.png bright=112 expectVisible=True after second /weapnext
PASS: hud check 16-weapon-swap-2-idle - shot=16-weapon-swap-2-idle.png bright=112 expectVisible=True idle after weapon swap 2
PASS: client no Com_ERROR
PASS: weapon swap console commands accepted - give m14_zm and weapnext echoed in client console log; weapon count verified in screenshots
```

Visual review of the full screenshots (`final-solo-prototype\`): 01/02 show
`8 / 24` (spawn and after 12 s idle); 03/04 show `7 / 24` (after one shot and
after idle); 05/06 show `8 / 23` after reload and after idle (reload took one
round from the 24 reserve); 07 (`07-ads-held.png`) shows ADS held with `8 / 23`
visible; 09/10 show `2 / 23` with the `R Reload` low-ammo warning, visible
after 10 s idle; 11/12 show `8 / 17` after reloading from low ammo and after
idle; 13/14 still show `M1911 8 / 17`; after the second `/weapnext`, 15/16
show the swapped M14 rifle with its own reserve and low-reserve color
(`8 / 14` in this run), visible after idle. No `Com_ERROR` in the client log.

`before-sumpf-720` (baseline, `zombie_cod5_sumpf`, 1280x720): `PASS: solo
client ran on zombie map`, `PASS: solo client no Com_ERROR`; screenshots
`hud-visible-initial.png` (`8 / 24`), `hud-idle.png` (counter gone),
`hud-after-fire.png` (`7 / 24`), `hud-after-fire-idle.png` (gone).

`final-hta-sumpf-720` (fixed, `zombie_cod5_sumpf`, 1280x720, HTA-style
`bo1_mod_sharedconfig 1` + `bo1_mod_quickrestart 1`, `hud_fade_ammodisplay 8`):
**18 PASS, 0 FAIL** (`final-hta-sumpf-720\PASS-FAIL.txt`). Key screenshots:
`02-idle-after-spawn.png` `8 / 24` after 12 s idle, `04-after-fire-idle.png`
`7 / 24` after idle, `12-reload-from-low-idle.png` `8 / 17` after idle,
`16-weapon-swap-2-idle.png` swapped M14 `8 / 96` after idle. All 16 HUD
checkpoints passed; 0 `Com_ERROR`.

### Dedicated stock server, 3 headed Windows clients

`final-dedicated-sumpf` (`-ServerType win -Scenario huddedicated`, native
Windows stock full `BO1Zombies.exe +set dedicated 1` on port 29371,
`zombie_cod5_sumpf`, 3 headed 640x480 clients, client console commands
`/rcon bo1_gameover_force`, `/rcon login task85rcon`, and real `R` key):
**24 PASS, 0 FAIL** (`final-dedicated-sumpf\PASS-FAIL.txt`):

- All 3 clients show `8 / 24` at spawn and after 12 s idle
  (`ded-init-c1..3.png`, `ded-idle-c1..3.png`; `bright` 142/140 for c1/c2,
  c3's metric is 1280 because its window is partly off the desktop and
  includes a white right strip, visually confirmed `8 / 24`).
- Client 1 fire: `7 / 24` visible (`ded-fire-c1.png`) and visible after 12 s
  idle (`ded-fire-idle-c1.png`, bright 122).
- `/rcon bo1_gameover_force` entered game over on all 3 clients
  (`ded-gameover-c1..3.png`); R forwarded from client 1, server restarted
  `zombie_cod5_sumpf` with fast_restart, all 3 clients played fresh round 1.
- After restart every client shows `8 / 24` (`ded-restart-c1..3.png`) and
  remains visible after 12 s idle (`ded-restart-idle-c1..3.png`).
- 0 server `Com_ERROR`, 0 client `Com_ERROR`; server log has no
  `bo1_quickrestart: the game is not over`. Server was stopped by the harness
  (own pid 22064); no asserts in any log.

`probe2-fixed` (`zombie_cod5_prototype`, 800x600, fixed exe) additionally
confirmed the simple scatter: `hud-visible-initial.png` `8 / 24`,
`hud-idle.png` still `8 / 24`, `hud-after-fire.png` `7 / 24`,
`hud-after-fire-idle.png` still `7 / 24`.

### Dvar toggle validation (2026-12-17, dvar build)

Headed Windows solo runs on `zombie_cod5_prototype` (800x600, `+set sv_cheats 1
+set hud_fade_ammodisplay 8`, slash-prefixed client console commands, harness
copy `%TEMP%\opencode\task86-toggle\86-toggle.ps1`, all runs under
`%TEMP%\opencode\task86-toggle\`):

- `toggle-default3` (no dvar set; console echo
  `"bo1_ammo_hud_always_visible" is: "1^7" default: "1^7"`): **11 PASS, 0 FAIL**.
  Spawn `bright=228`; idle >8 s `222`; fire `183`; idle >8 s after fire `183`;
  reload `229`; idle >8 s after reload `229`; low clip `209`; low-ammo idle
  `119`; no `Com_ERROR`.
- `toggle-disabled2` (`+set bo1_ammo_hud_always_visible 0`; echo current `0`,
  default `1`): **11 PASS, 0 FAIL**. Spawn visible `bright=228`, then idle >8 s
  `0` (stock fade gone); fire `183`; idle >8 s after fire `0`; reload `233`;
  idle >8 s after reload `0`; low clip `115`; low-ammo idle `205` (stock
  low-ammo refresh exception); no `Com_ERROR`.
- `toggle-runtime` (default at spawn, then console
  `/bo1_ammo_hud_always_visible 0` and later `1`): **8 PASS, 0 FAIL**.
  Default spawn `230`; set 0 + idle 10 s `0`; fire `185`; idle after fire `0`;
  set 1 again `184`; idle >8 s still `185`; console commands echoed; no
  `Com_ERROR`. This also covers the live dvar setter path used by a mod's
  `setclientdvar`.

Each run saved `PASS-FAIL.txt`, `harness.log`, PNG screenshots
(`01-initial.png`..`08-low-ammo-idle.png`), and
`clients\client1-console_mp.log`.

## Files / evidence

- Code: `src/cgame/cg_ammocounter.cpp`, `src/cgame/cg_ammocounter.h`,
  `src/cgame_mp/cg_newDraw_mp.cpp`.
- Build logs: `%TEMP%\opencode\task86\build-fix.log`,
  `%TEMP%\opencode\task86-toggle\build.log`; current exe
  `C:\dev\projects\github\bo1zm10\build-dist\Release\BO1Zombies.exe` SHA-256
  `11DEC5C84B74A35D19212D579D075F8614BC74520B0977B224F0A95F4916EEE8`
  (also copied to `dist\game\BO1Zombies.exe`, untracked).
- Harness: `%TEMP%\opencode\task86\86.ps1`,
  `%TEMP%\opencode\task86-toggle\86-toggle.ps1`; menu dump:
  `%TEMP%\opencode\task86\menudump-all.log`.
- Dvar toggle runs: `%TEMP%\opencode\task86-toggle\toggle-default3\`,
  `toggle-disabled2\`, `toggle-runtime\`.
- Before: `%TEMP%\opencode\task86\probe1-baseline\`,
  `%TEMP%\opencode\task86\before-states-prototype\`,
  `%TEMP%\opencode\task86\before-sumpf-720\`.
- After: `%TEMP%\opencode\task86\probe2-fixed\`,
  `%TEMP%\opencode\task86\final-solo-prototype\`,
  `%TEMP%\opencode\task86\final-hta-sumpf-720\`,
  `%TEMP%\opencode\task86\final-dedicated-sumpf\`.
- Each run folder has `harness.log`, `PASS-FAIL.txt`, screenshots, and
  `clients\clientN-console_mp.log` (and `server-home\main\console_mp.log` for
  dedicated).

## Limitations

- Validation was on Windows stock only (solo normal launch and native Windows
  `+set dedicated 1`); no Wine/LXC run was needed because the change is local
  cgame HUD drawing and the Windows results were clean. The LXC and the
  production Wine server PID 88 on UDP 29000 were not touched.
- Game-over validation used `/rcon bo1_gameover_force` rather than waiting for
  natural zombie deaths; natural round-2 zombie kill transitions were not
  driven (round 1 / game-over / R fast_restart and new-level HUD restore were
  tested). The branch is rebased onto `main` `23fe782` (includes Tasks 81-85);
  Task 84 ADS blur and Task 85 game-over camera changes are out of scope here.
- Dvar toggle validation used `zombie_cod5_prototype` solo with `/god`
  (`sv_cheats 1`) and `hud_fade_ammodisplay 8`; the disabled path was not
  re-run on dedicated/Wine because it calls the same original
  `CG_FadeHudMenu` arguments on the cgame side. MP maps were not run per the
  zombie-only rule; the MP path is not affected by the dvar.
- The prototype/sumpf ADS screenshots show the pre-existing right-click blur
  from the Task 84 branch/area; ADS blur is out of scope for Task 86.
- In the prototype state run the first `/weapnext` command left the HUD on
  the M1911 in the screenshot and the second `/weapnext` showed the M14
  (`final-solo-prototype\13..16`); the HTA sumpf run shows the same
  give/swap sequence landed on the M14 in 15/16. Both active and idle
  checkpoints were captured either way and stayed visible.
- The wrong menu-name strings (`weaponinfozombies`/`weaponinfo_lowdef`) were
  left as-is; they do not hide `weaponinfo_zombie`, and changing them is
  unrelated to the disappearing alpha. Multiplayer maps were not run per the
  zombie-only validation rule; the helper's non-zombie branch calls the
  original `CG_FadeHudMenu` with identical arguments.

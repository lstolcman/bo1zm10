# Task 86 - bottom-right HUD bullet count and available bullets must not disappear

Status: DONE 2026-12-17 (branch `fix/ammo-hud`, PR #48, rebased onto `main` `23fe782`)

Branch: `fix/ammo-hud` from `main`

GitHub issue: none yet (optional note)

## Goal

Keep the bottom-right HUD current magazine bullet count and available reserve
ammo visible and correct during zombie gameplay; it must not vanish.

Focus is zombie maps only. Do not change multiplayer maps.

## Context

Owner report (2026-12-17): the bottom-right HUD ammo/bullet counter (current
magazine bullets / available reserve ammo) disappears and should stay visible.

Reproduce the disappearing ammo/bullets HUD element and find the exact cause.
Check relevant game states such as reload, ADS/focus, weapon swap, low ammo,
round transitions, and spectate/game over if relevant.

## Scope

- Reproduce first with headed Windows clients and screenshots/logs under
  `%TEMP%\opencode\task86\`.
- Investigate HUD drawing, cgame logic, config, dvars, and assets that control
  the bottom-right ammo counter.
- Fix the disappearing counter so the current magazine bullet count and
  available reserve ammo stay visible and correct.
- Keep changes scoped to zombie maps only; no multiplayer maps.
- Record before/after screenshots and logs.
- Write `docs/task86-ammo-hud-disappear.md` with what happened, conditions,
  root cause, fix, validation, files/evidence, and limitations.
- Fill the result section below, mark the Task 86 row in `dev/tasks/README.md`
  DONE, and update the top `Current state` block of `handoff.md`.
- Commit only this task's files with the detailed AGENTS.md commit format. Do
  not push.

## Validation

Owner validation rules (these override older spec wording):

- Zombie maps only; no multiplayer maps.
- Use ONLY full `BO1Zombies.exe +set dedicated 1` natively on Windows stock
  and under Wine 10 on Debian 13 LXC `root@192.168.100.113` (SSH keys
  configured) if a server is needed.
- Do NOT use WSL, native Linux ELF, or `bo1zombies_dedicated.exe`.
- Always prefix command lines sent to game/server with `/` (e.g.
  `/rcon ...`, `/disconnect`) because unprefixed lines become player chat.
- Headed Windows clients for visual verification, with screenshots and logs
  under `%TEMP%\opencode\task86\`.
- The LXC has ~3.5 GB RAM temporarily; the production Wine server on UDP
  29000 must stay untouched. Use own test run directories/ports and stop only
  own test processes.

Test plan:

- Rebuild the affected target per `COMPILING.md` if engine/client code changes.
- Reproduce before and after with headed Windows clients, covering the states
  where the bottom-right bullet count / available bullets disappear.
- Record exact PASS/FAIL results in the write-up. Do not claim a run you did
  not observe.

## Acceptance

- The bottom-right HUD current magazine bullet count and available reserve
  ammo stay visible and correct during zombie gameplay and no longer vanish.
- Validation passes on zombie maps with headed Windows clients, screenshots
  and logs recorded.
- `docs/task86-ammo-hud-disappear.md`, filled result section, DONE registry
  row, and `handoff.md` state update are present.
- Working tree contains no unrelated changes; `bugs/` stays untouched and
  untracked.

## Out of scope

- Multiplayer maps.
- Unrelated HUD or visual changes outside the bottom-right ammo/bullet
  counter.
- Task 84 ADS focus blur.
- Task 85 game-over camera background.
- `todos/` files, parked tasks, pushing, or rewriting history.

---

## Result / detailed summary

DONE 2026-12-17 on branch `fix/ammo-hud` (PR #48), rebased onto `main`
`23fe782`; commit `task86: keep zombie ammo HUD visible while idle`. Full
write-up: `docs/task86-ammo-hud-disappear.md`.

What happened: the bottom-right zombie weapon/ammo HUD (`weaponinfo_zombie` /
`dpad_zombie`: magazine/reserve numbers, dust, backdrop, slot frames) faded
out after ~8 s idle while the separate points counter stayed, then returned
for ~8 s after firing/reloading. Reproduced with headed Windows clients on
`zombie_cod5_prototype` 800x600 (`%TEMP%\opencode\task86\probe1-baseline\`,
`before-states-prototype` 9 PASS / 9 FAIL with all idle checkpoints bright=0)
and `zombie_cod5_sumpf` 1280x720 (`before-sumpf-720`). Low ammo stayed visible
because low-ammo state refreshes `ammoFadeTime` every frame.

Root cause: `hud_fade_ammodisplay` defaults to 8.0 s in zombie mode
(`BG_ZombieFloatDefault` in `cg_newDraw_mp.cpp`); `ammoFadeTime` is only
refreshed by fire/reload/weapon selection/GSC `refreshhudammocounter`; after
8 s `CG_FadeColor` returns null, `AmmoCounterFadeAlpha` returns 0, and every
ammo HUD draw (`CG_DrawPlayerWeaponAmmoClip/Stock`, background/icon/clip
graphic/action slots/ammo backdrop/value) hits the alpha==0 skip. The stock
zombie menu's `visibleExp` only checks `ammoCounterHide`/`hud_missionFailed`/
`zombiemode`/`zombietron`/`splitscreen`; the fade was the cause (the existing
`weaponinfozombies`/`weaponinfo_lowdef` names are not the stock menu and were
left unchanged).

Fix: new `CG_AmmoHudFadeAlpha(localClientNum, displayStartTime)` in
`src/cgame/cg_ammocounter.cpp`/`.h`; in zombie mode returns 1.0 while
`hud_enable` and `CG_ShouldDrawHud` allow the HUD, else 0.0; non-zombie path
calls the original `CG_FadeHudMenu` unchanged. `AmmoCounterFadeAlpha` keeps
the `weapFlags & 0x80` zero and calls the helper; direct `CG_FadeHudMenu(...,
hud_fade_ammodisplay, ammoFadeTime, ...)` calls in
`CG_DrawPlayerActionSlotArrow/Bind`, `CG_DrawPlayerWeaponBackground`,
`CG_DrawPlayerAmmoBackdrop` and `CG_DrawPlayerAmmoValue` use the helper.
Weapon-name fade and all non-ammo HUDs untouched.

Owner request: make the always-visible zombie ammo HUD switchable (enabled by
default; future mods/hardcore configs can disable it). New client boolean dvar
`bo1_ammo_hud_always_visible` (registered in `CG_AmmoCounterRegisterDvars`,
default `1`, flags `0`): `1`/unset keeps the Task 86 always-visible zombie HUD;
`0` falls through to the original stock `CG_FadeHudMenu(hud_fade_ammodisplay,
displayStartTime, 8 s)` call with identical arguments, restoring the finite
fade (fire/reload/weapon select/low ammo refresh as before); MP unchanged.
Mods can set it with GSC `setclientdvar("bo1_ammo_hud_always_visible", "0")`;
players/hardcore configs can use `players\config.cfg` or
`+set bo1_ammo_hud_always_visible 0`; the value is read live each frame.

Build (dvar version): `build-dist\Release\BO1Zombies.exe`, 11,840,512 B,
SHA-256 `11DEC5C84B74A35D19212D579D075F8614BC74520B0977B224F0A95F4916EEE8`,
banner `BO1 0aaf479 2026-12-17T21:04:17Z Release Win32`
(`%TEMP%\opencode\task86-toggle\build.log`, copied to
`dist\game\BO1Zombies.exe`, untracked). Earlier pre-dvar build: 11,836,928 B,
SHA-256 `EFCADE49EB273F96CD9F165F912DBFEE1B3B798D02618545B0FBFA6041E85D84`,
banner `BO1 c664142-dirty 2026-12-17T15:28:13Z Release Win32`.

Validation (headed Windows clients, zombie maps only, slash-prefixed console
commands): after fix `final-solo-prototype` 18/18 PASS (spawn 8/24 idle stays,
fire 7/24 idle stays, reload 8/23 idle stays, ADS held/idle, low clip 2/23 +
`R Reload` and idle, reload 8/17 idle stays, weapon swap M14 clip/reserve
idle stays); `final-hta-sumpf-720` (sumpf, 1280x720, HTA-style shared config +
quickrestart) 18/18 PASS; `final-dedicated-sumpf` (native Windows stock full
`BO1Zombies.exe +set dedicated 1`, 3 headed 640x480 clients, `/rcon
bo1_gameover_force`, real R fast_restart) 24/24 PASS with 0 server/client
`Com_ERROR` and fresh round 1 HUD visible/idle on all 3 clients. Before
baseline screenshots show the counter gone after idle on both maps/resolutions.
Evidence under `%TEMP%\opencode\task86\` (`probe1-baseline`, `probe2-fixed`,
`before-states-prototype`, `before-sumpf-720`, `final-solo-prototype`,
`final-hta-sumpf-720`, `final-dedicated-sumpf`, harness `86.ps1`, menu dump
`menudump-all.log`, build log `build-fix.log`).

Dvar toggle validation (headed Windows solo, `zombie_cod5_prototype` 800x600,
`sv_cheats 1`, `hud_fade_ammodisplay 8`, slash-prefixed console commands,
harness `%TEMP%\opencode\task86-toggle\86-toggle.ps1`): default `toggle-default3`
11/11 PASS (echo current `1` default `1`; idle >8 s visible `bright=222`);
disabled `toggle-disabled2` (`+set bo1_ammo_hud_always_visible 0`) 11/11 PASS
(echo current `0`; spawn `228`, idle >8 s `0`, fire `183`, fire-idle `0`,
reload `233`, reload-idle `0`, low-ammo + low-idle visible as stock exception);
runtime `toggle-runtime` 8/8 PASS (console set 0 -> idle hidden, fire visible,
fire-idle hidden, set 1 again -> visible and stays visible >8 s); 0
`Com_ERROR`. Screenshots/logs under `%TEMP%\opencode\task86-toggle\`.

Limitations: Windows stock only (no Wine/LXC needed; production Wine PID 88 and
UDP 29000 untouched); game over was forced via rcon and R restart rather than
natural zombie-kill round 2; ADS blur visible in prototype is the separate
Task 84 issue; in the prototype run the first `/weapnext` left M1911 in the
screenshot and the second showed M14 (both active+idle captured; sumpf run
showed M14 in 15/16). Multiplayer maps not run per zombie-only rule; the MP
code path is the unchanged stock `CG_FadeHudMenu` call. Dvar toggle validation
was solo prototype only (disabled path calls the stock `CG_FadeHudMenu`
arguments); Task 84/85 changes from main are out of scope.

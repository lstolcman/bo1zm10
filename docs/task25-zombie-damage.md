# Task 25 - zombie melee damage: unchanged (60 per swipe), no revert

**Verdict: VERIFIED-UNCHANGED.** One zombie melee swipe removes **60 health** on
round 1, on the host and on a pure client, in the current build (`f0c6730`) and in
the pre-change package build (`ff61107-dirty`, package
`2026-11-26-16-43-48-0b329ed`). The engine's damage-scaling inputs are identical
too (`player_meleeDamageMultiplier 0.4`, input ~100 -> scaled 40, then the retail
`player_damage_override` applies 60). No damage value or damage edit was found to
revert; the tree's two damage files are byte-identical to the package build.

## What was measured

Every run: `zombie_cod5_prototype` (Nacht der Untoten), round 1, default
distribution mod set (`fs_mods kbcoop task8shots task10lobby`), `bo1_measure 1`,
`developer 1`. A small measurement-only mod (`build\Release\mods\task25probe`,
inert unless `task25_probe 1`) placed the measured player at a window/approach so
one real zombie swipe lands; it applies no damage itself. The table uses the
engine's own `bo1_damagescale` / `bo1_playerdamage` lines and the retail script
notify.

| # | Build | Exe / identity | Role | Players | Health before | after | Delta | meansofdeath | Engine input -> scaled | Final |
|---|---|---|---|---|---|---|---|---|---|---|
| 1 | current `f0c6730` | 11,574,784 B, 2026-11-27 05:33, `BO1 f0c6730 2026-11-27T04:33:21Z Release Win32` | host (listen-server local player) | 1 | 100 | 40 | **60** | `MOD_MELEE` (7) | 101 -> 40 (x `player_meleeDamageMultiplier` 0.4) | 60 |
| 2 | current `f0c6730`, default mods only (no probe) | same | host | 1 | 100 | 40 | **60** | `MOD_MELEE` (7) | 101 -> 40 | 60 |
| 3 | current `f0c6730` | same | host | 2 | 100 | 40 | **60** | `MOD_MELEE` (7) | 101 -> 40 | 60 |
| 4 | current `f0c6730` | same | pure client (headless) | 2 | 100 | 40 | **60** | `MOD_MELEE` (7) | 102 -> 40 | 60 |
| 5 | current `f0c6730` | same | pure client (headed 800x600) | 2 | 100 | 40 | **60** | `MOD_MELEE` (7) | 100 -> 40 | 60 |
| 6 | package `ff61107-dirty` | 11,571,200 B, 2026-11-27 03:13, `BO1 ff61107-dirty 2026-11-27T02:13:01Z Release Win32` | host | 1 | 100 | 40 | **60** | `MOD_MELEE` (7) | 104 -> 41 (x 0.4) | 60 |
| 7 | retail reference | BO1 Zombies rules | player | - | 100 / 250 (Jugg) | 2 hits down / 4 survive + 5th down | d in (50, 62.5] | `MOD_MELEE` | - | **60 fits** |

The second swipe goes down: e.g. current client, `t=90150 input 100 -> scaled 40`,
health 40 -> last stand (`player1downs 1`); package host `t=99900 input 104 ->
scaled 41`, down. That is the retail 2-hit rule at 100 health.

## Exact log lines

Current build, host, default mod set (run 2):

```
bo1_damagescale: time 76200 target 0 attacker 337 mod 7 flags 0 input 101 scaled 40 radius 1
bo1_playerdamage: time 76200 damage 60 mod 7 attacker 337 health 40 laststand 0 maxhealth 100 player_damageMultiplier 0.322581 player_meleeDamageMultiplier 0.4
dvar set task8_hurt t=76300 hurt Player e=0 h 100 -> 40 alive=1 ss=playing
```

Current build, pure client, 2 players (run 4):

```
bo1_damagescale: time 88550 target 1 attacker 343 mod 7 flags 0 input 102 scaled 40 radius 1
bo1_playerdamage: time 88550 damage 60 mod 7 attacker 343 health 40 ... player_meleeDamageMultiplier 0.4
dvar set task25_last_hit t=90150 player=Player before=61 after=1 amount=60 mod=MOD_MELEE attacker=343 alive=1
```

Current build, headed client (run 5, server log of the headless host):

```
bo1_damagescale: time 93500 target 1 attacker 341 mod 7 flags 0 input 100 scaled 40 radius 1
bo1_playerdamage: time 93500 damage 60 mod 7 attacker 341 health 40 ... player_meleeDamageMultiplier 0.4
dvar set task25_health t=96650 player=Player before=100 after=40 delta=60
dvar set task8_hurt t=96800 hurt Player e=1 h 100 -> 40 alive=1 ss=playing
```

Package build, host (run 6):

```
bo1_buildinfo: BO1 ff61107-dirty 2026-11-27T02:13:01Z Release Win32
bo1_damagescale: time 98850 target 0 attacker 340 mod 7 flags 0 input 104 scaled 41 radius 1
bo1_playerdamage: time 98850 damage 60 mod 7 attacker 340 health 40 laststand 0 maxhealth 100 player_damageMultiplier 0.322581 player_meleeDamageMultiplier 0.4
```

`player_damageMultiplier` varied between runs (0.322581 = 100/310 in some,
0.358423 = 100/279 in the two-player headed run). That is the **general** incoming
damage scale; `MOD_MELEE` (7) selects `player_meleeDamageMultiplier` (0.4,
`g_sp_levelstart.cpp:580-581`), so the swipe is 100*0.4 = 40 and the retail
`player_damage_override` returns 60 in every run. The changed general multiplier
does not move zombie melee damage.

## Why the source did not change

- `src/game_mp/g_combat_mp.cpp` and `src/game_sp/g_sp_levelstart.cpp` (the damage
  scaling and the `player_*DamageMultiplier` registration) are **unchanged**
  between the package commit `0b329ed` and `HEAD` (`git diff --stat` empty).
- `git log 0b329ed..HEAD -- src/game_mp/g_combat_mp.cpp
  src/game_sp/g_sp_levelstart.cpp src/game/actor_script_cmd.cpp mods/kbcoop
  mods/task8shots` shows only the quit-menu fix (`7630ce8`, front-end/quit only).
- Task 23's animation commits touch anim command storage/wire and cgame only;
  the antistack/fail-safe path (`zombie_damage_failsafe`, 1100 input, MOD_RIFLE
  damage) is a different meansofdeath (2) and was explicitly excluded.
- `mods/task8shots` invulnerability is off by default (`task8_invuln 0`, needs
  `task8_final 1`) and `EnableInvulnerability` returns before any damage, so it
  did not mask the measurement; the runs above used the default set and no
  `task8_final`/`task8_invuln`.
- `mods/kbcoop`, `mods/task8shots` and `_stack` are byte-identical to the package
  copies. Only `mods/task10lobby` differs (front-end lobby script), which is not
  a damage file.

The one visible difference since the package is Task 23: the old build could
assert in the client animation path (`xanim.cpp(4395): animIndex != rootIndex`)
and in one run crashed at 90 s / another at 124 s before a client measurement
could finish. The current build guards that command (`bo1_animcmd_root`), so the
headed client check above is stable. That is the animation fix, not damage.

## Verification order (headless, then headed)

1. **Headless first** (`tools\headless.ps1 -Client`, private desktop, hidden):
   host solo, host+headless client, default mod set with and without the probe.
   All measured 60. Exit 0, no Com_ERROR.
2. **Headed** (visible 800x600 window, `tools\headed.ps1`): a headed pure client
   joined a headless listen host and took the swipe; the host log shows
   `before=100 after=40 delta=60` at `t=96650`, and the client JPG shows the
   low-health HUD/blood overlay. WM_CLOSE exit 0, no Com_ERROR.
   JPGs: `docs/shots/task25-headed-client-hit.jpg` (800x600 client area) and
   `docs/shots/task25-headed-client-window.jpg` (window incl. the Task 24 build
   title `BO1Zombies Build 2026-11-27 05:33:21 (f0c6730)`).

## Evidence paths

- Logs (all in `%TEMP%\opencode\`): `task25-cur-default.log` (current, default
  mods), `task25-cur-place.log`, `task25-pkg-place.log` (package),
  `task25-cur-host2p-b.log` / `task25-cur-client2p-b.log` (host+client),
  `task25-headed-host2.log` (headed client server log),
  `task25-headed/task25hc-transcript.log`.
- Harnesses: `%TEMP%\opencode\task25-headed.ps1` (headed host),
  `%TEMP%\opencode\task25-headed-client.ps1` (headed pure client).
- Probe: `build\Release\mods\task25probe` (test-only, git-ignored, inert unless
  `task25_probe 1`). It is not part of the shipped distribution.

## Limitations

- Round 1 only. Zombie melee uses the same MOD_MELEE path at every round (the
  round scaling applies to zombie health and scripted explosion damage, not to
  the swipe); a higher-round swipe was not separately measured.
- The package build's pure client could not be measured: it asserts in the
  pre-Task-23 client animation path. The package **host** measurement (60) plus
  the identical engine file diff and multipliers cover the pre-change side.
- One package run hit the retail `zombie_damage_failsafe` (input 1100, MOD_RIFLE)
  after the probe teleported the player near a zombie; that hit was excluded.

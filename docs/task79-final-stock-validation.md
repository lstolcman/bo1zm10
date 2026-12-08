# Task 79 — final stock-Windows validation

Status: **stock-Windows scope complete and green; dedicated matrix and the 10p
god dog cells remain HELD by the owner.** Zombietron is skipped. No push.

Last updated: 2026-12-08, HEAD `f9205cb` (mod fix), engine source `f79fc52`.

## Builds

| artifact | hash | notes |
|---|---|---|
| `build-dist\Release\BO1Zombies.exe` | `BA4B957BCCE2E5E4A6369F83BB3BF74AEDB91B71E9D8E13E04929F06AA280467` | stock server/client, banner `2026-12-08 20:32:26`, 11,804,672 bytes |
| `bo1zombies_dedicated.exe` | `F4AED8ACF1C80531ABCCE150B43602B815FBC7ADD73849256B56021D908F6CA7` | built 20:32:39; held, not run in this sample |
| four-map 8-min window gate | `DBDC0FCC…` | Nacht / Verrückt / SNN / Der Riese, before the client/move/monkey work |
| final-build SNN smoke | `BA4B957B…` | 2 min, PASS, `windowpass=PASS` |

The four-map 8-minute gate was not re-run as one binary on `BA4B957B`. Its
evidence is on `DBDC0FCC`, and the final build has the SNN window smoke plus the
four-cell sample below. The engine diff since `DBDC0FCC` is the client
anim-command/pose fix and the Moon move unstick; neither changes the window
loop, breach lock, spawn, dogs or per-zombie targeting.

## What is in the build

- Narrow breach lock (`AnimScriptSpecific` / scripted-safe states) with
  per-zombie acquire/release, `fav_invalid` release and a 60 s progress-aware
  stall timeout; no global retarget and no group changes.
- Dog fix: no livelock, no space jump, no wall, no assert; death animation before
  despawn.
- Cosmodrome spawn fix: `Unlink()` + ground settle after the four-player lander
  intro; 10/10 on the floor at 3/3/2/2.
- Moon move unstick: `bo1_moveunstick` after 2.2 s of `script=move` with no
  progress, ground-traced clear enemy spot or local sidestep.
- Client pose fix: root-aware anim hash (`553455173 = FNV-1a("root")`),
  persistent actor tree, pending command append/replay.
- Test probes: forced dogs, `task8_zdist`, window player, `bo1_actorsnap`
  `ad/ap`, forced Ascension monkeys (cosmodrome-only file).
- Damage diagnostic `20c5c66`: log-only `ad/ap`; 3252 samples showed 0 `ad=0`;
  no behaviour change (unkillable report unconfirmed).

## Final-build four-cell sample

Stock Windows `BO1Zombies.exe` server (`-StockServer`), 10 headed `/god`
clients, task8shots mod synced per cell, sequential.

| cell | in-world | players | deaths | Com_ERROR | asserts | crashes | client `bo1_animcmd_stall` | unresolved | server `animstalls` | audit |
|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|---|
| Kino `zombie_theater` | 3 min | 10/10 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | PASS, pathfail 24, tree 946/946 |
| Pentagon `zombie_pentagon` | 3 min | 10/10 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | PASS, pathfail 0, tree 928/928 |
| Coast `zombie_coast` | 3 min | 10/10 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | PASS, pathfail 0, tree 957/957 |
| Shi No Numa `zombie_cod5_sumpf` | 2 min | 10/10 | 0 | 0 | 0 | 0 | 0 | 0 | 0 | PASS, `windowpass=PASS`, tree 879/879 |

Pre-fix client stall baselines (8-min Phase 2 cells): Kino 615, Pentagon 331,
Coast 468. The final cells are **0**.

### SNN window smoke (final build)

```
windowpass=PASS
windowfav03flips=0
windowfavchanges_strict=0
windowfavchanges_raw=11
windowloops=0
traversestalls=0
pathspread_script=0
animstalls=0
animtree 879/879
windowplayer_dz=0 windowplayer_ok=1 windowyaw_snapped=1
boardtear_yaw_ok=1 traverse_inward=1 windowwatch_records=24
release_timeout=0 breachlock_timeouts=0 breachlock_mode=1
```

### Coast boss timeout

Coast produced one `bo1_breachlock: e=653 release reason=timeout` (acquired
`phase=unsafe` at t=182.25 s, released at t=297.55 s). e=653 is
`c_zom_george_romero_light_fb`, the map boss, in its scripted emerge state, not a
normal-zombie window breach. The audit's `windowpass=FAIL` column is that timeout;
the audit verdict is PASS and no window/stall/path counters are nonzero. The
timeout is the intended safety release, not a new lock violation.

## Phase 2 stock cells (earlier, same stock scope)

All six PASS with 10 headed `/god` clients and the anim/path/stall audits:
Kino, Pentagon, Cosmodrome, Coast, Temple, Moon. Details:

- Cosmodrome: `ed481f1` spawn settle; 10/10 on the floor, no `above_z`/free-fall.
- Moon: `d1a1814` move unstick; 8-min final cell, one wedge unstuck at 2.2 s,
  0 stationary `script=move` >2 s, `pathfail=0`.
- Temple/Moon client pose: `f79fc52`; 3-min cells went from 98/425 stalls to 0.
- Ascension monkeys: `b10e67b` forced pack, 6/6 `c_zom_monkey_01`, real
  `generic_human` tree 962 on both realms, live run/idle/attack/groundpound/
  taunt, 0 stalls/unresolved. Death/sprint/perk not exercised under `/god`.

## Monkey probe compile regression and fix

`b10e67b` put `task8_force_monkeys_watch()` in `_shots.gsc`. Because GSC
resolves `maps\_zombiemode_ai_monkey::…` at compile time for the whole file,
every non-cosmodrome map failed server script compile:

```
Error: Could not load rawfile "maps/_zombiemode_ai_monkey.gsc".
Com_ERROR: Server script compile error Could not find script
'maps/_zombiemode_ai_monkey' maps/task8shots/_shots.gsc(1358):
maps\_zombiemode_ai_monkey::monkey_round_start();
```

Fix `f9205cb`: the probe lives in the cosmodrome-only
`mods/task8shots/maps/task8shots/_monkeys.gsc`; `_shots.gsc` has no reference to
the monkey script. Both files are UTF-8 without BOM. The probe is started only
from a cosmodrome-only mod/zone hook.

## Evidence

- Final four-cell root:
  `%TEMP%\opencode\t79\finalbuild4-20261208-205250\{a-kino-retry1,b-pentagon,c-coast,d-snn}`
- Per-cell `result.txt`, `audit-result.txt`, `harness-out.txt`,
  `clients\clientNN\console_mp.log`.
- Phase 2 root: `%TEMP%\opencode\t79\phase2-20261208T151426Z\<map>`.
- Four-map gate root: `%TEMP%\opencode\t79\` (see
  `docs/task79-nacht-der-untoten.md`, `docs/task79-verruckt.md`,
  `docs/task79-shi-no-numa.md`).

## Open / held

- **HELD:** Windows dedicated 11-map matrix, Linux dedicated 11-map matrix;
  owner has not enabled dedicated testing.
- **HELD:** 10p god dog cells; owner is doing the manual player spread.
- **SKIPPED:** Zombietron completely (structural DOA score gate; arena clean
  98 s, 842/842).
- **OPEN distribution:** Verrückt/SNN/Der Riese; Pentagon p5/p8/p9/p10;
  Cosmodrome p4/p8/p10; Coast p7/p10; Temple p6/p8/p9/p10. Moon targeted all 10.
- Verrückt 8-min `pathfail=25,699` is the closed-power-door plus deliberate
  script-goal-skip test artifact (diagnostic 1,660/2 min, no stuck actor), not a
  window/stall failure.
- Coast task-72 `_zombiemode.csc` crash window (~733 s) is not reached by the
  3-min or 8-min cells; prior 20-min Coast retests passed.
- Unkillable zombies: unconfirmed; owner HTA single-player Verrückt was killable
  on `a9f124d` and `9314bdf`, `ad/ap` samples had 0 `ad=0`; no behaviour change.
- Monkey death/sprint/perk evidence is not covered (no damage under `/god`,
  forced pack bypasses the perk round); the names are present and resolve.
- Exact `fav_invalid old=1` release was not observed; behaviour is covered by
  `predicate_end`, `fav_invalid old=-1`, and re-acquire.

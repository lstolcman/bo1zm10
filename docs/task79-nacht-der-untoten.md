# Task 79 - Nacht der Untoten (`zombie_cod5_prototype`): soaks, unattended anim-stall sampler, missing-anim audit

Status: DONE (map subagent; stock, Windows dedicated and Linux all PASS with the
unattended sampler active and 0 detected stalls on Nacht).

Scope was rescoped by the owner: **soaks + missing-animation audit only**. Knife/gun
damage, non-god damage and manual weapon tests are out of scope; the owner confirmed
knife and hip-fire work (the earlier report was an open console / lost focus in the
headless-client window). The headed clients in this harness are normal full
`BO1Zombies.exe` windows, not `bo1_headless_client`; the test uses keyboard `/god`
and no right-mouse ADS.

## Method

- Existing harness `tools/soak10-headed.ps1`: 10 headed visible clients, `/god` per
  player, strict round gate, `-Minutes 6`, `-SampleSec 60`.
- Three configs sequential:
  - stock Windows `build-dist\Release\BO1Zombies.exe +set dedicated 1`
  - Windows dedicated `build-dist\Release\bo1zombies_dedicated.exe`
  - Linux dedicated (WSL) `dist/linux/bo1zombies_dedicated` (clients to the WSL IP)
- Evidence under `%TEMP%\opencode\t79\zombie_cod5_prototype\<stock|windows|linux>\`:
  server log, `harness.log`, `samples.txt`, per-client `console_mp.log`/`bo1_emergency.log`,
  `result.txt`, the audit `missing-anims.txt`/`audit-result.txt`, periodic `shots\`.
- Audit helper `tools\t79-anim-audit.ps1`: status pings (score >= 500 rows), 999 count,
  client "Connection interrupted", `Could not load xanim/model/rawfile` sets per realm,
  animtree node counts, `bo1_animcmd_store` attack/death names, `bo1_animstall` counts.
- Supporting screenshots `tools\t79-shots.ps1` (PrintWindow of the visible clients).

## Unattended animation-stall sampler

`src/game_sp/g_sp_animstall.cpp` (server side, TEST dvar, off by default), called from
`G_RunFrame` after the actor pass (`g_main_mp.cpp:3651` area) and registered at game
init:

- `bo1_animstall_ms` (default 0 = off; the harness sets 500 after the map is ready).
- `bo1_animstall_hold_ms` (default 2000).
- `bo1_animstall_dead` (default 1).

Every interval it reads the dominant weighted leaf of each live actor's server anim
tree (the tree whose commands are replicated to clients) and prints

```
bo1_animstall: e=<num> model=<xmodel> script=<move|combat|stop> anim=<name> t=<time> held=<ms> alive=1 state=.. species=.. vel=.. origin=..
```

when the same anim time has not advanced for the hold time. `AIS_SCRIPTEDANIM` holds
are skipped (intentional). Dead actors are sampled too:

```
bo1_animstall: e=.. model=.. script=.. anim=.. t=.. len=.. held=.. alive=0 dead_for=.. state=.. g=.. fell=.. tr=.. origin=..
```

A death anim that does not advance to its length, or a body whose origin has not
dropped, is the unattended replacement for the `bo1_deadactor` test-client probe
(not emitted in a pure 10-player soak). Cost when off: one dvar check per frame.

## Results

Each cell: 10 headed clients, `/god`, 6 in-world minutes, `-SampleSec 60`, the
`bo1_animstall_ms 500` sampler. The audit line is `audit-result.txt`; the harness
stability line is `result.txt`.

| config | soak | in-world | players | ping min/mean/max ms | 999 rows | "Connection interrupted" | log MB/min | missing server/client/both | `generic_human` server/client | anim-stalls | Com_ERROR/assert/crash | exit |
|---|---|---|---:|---|---:|---:|---:|---|---|---|---:|---|
| stock Windows `BO1Zombies.exe +set dedicated 1` | PASS | 6 min | 10/10 | 26 / 31.1 / 38 | 0 / 80 | 0 | 0.50 | 649 / 699 / 647 (server-only 2, client-only 52) | 861 / 861 | **0** | 0 / 0 / 0 | 0 |
| Windows dedicated `bo1zombies_dedicated.exe` | PASS | 6 min | 10/10 | 21 / 33.5 / 69 | 0 / 80 | 0 | 0.46 | 649 / 699 / 647 (server-only 2, client-only 52) | 861 / 861 | **0** | 0 / 0 / 0 | 0 |
| Linux dedicated (WSL) | PASS | 6 min | 10/10 | 26 / 30.9 / 42 | 0 / 80 | 0 | 0.37 | 649 / 699 / 647 (server-only 2, client-only 52) | 861 / 861 | **0** | 0 / 0 / 0 | 0 |

The stock and dedicated runs had 19 live actors in round 1, lobby 119-120 s, RSS
461.4-463.4 MB (stock), 390.1-392.5 MB (dedicated) and 386.6-388.0 MB (Linux), and no
dead actors (the `/god` players do not fire; `deadactors=0`). The sampler's live scan
covered all 19 zombies per sample; it found no stall on any config.

One Linux in-world sample (the last one, t=360.1 s) printed an empty `status` table
(`players=0`) during what looks like a short server hitch; the final `status` three
seconds later answered with all 10 rows, `max_players=10`, `client_god=10`, the client
logs have 0 "Connection interrupted", and the run PASSed with exit 0. The ping rows
(80) are from the complete tables.

**Sampler false-positive fix (recorded):** the first sampler version followed only the
dominant weighted leaf and reported 8 "stalls" of `c_ger_honorguard_body2 |
ai_zombie_idle_base t=1.00` while the walk/aim leaves were playing. `ai_zombie_idle_base`
is a static blend base by design. The committed version hashes **every** weighted leaf
(name/time/weight), so those lines disappeared; the final stock run has 0 stalls. This
is the reason the sampler tracks the whole weighted set, not a single leaf.

Supporting screenshots: `shots\shot-*.png` (PrintWindow of the visible clients, every
40 s; 32-47 frames per config). The sampler is the detector.

## Missing-animation audit - Nacht der Untoten

- Human zombies: `generic_human` animtree **861** nodes on server and client (task 76
  baseline); attack anims stored and played on the server:
  `ai_zombie_attack_v1` (134), `ai_zombie_attack_forward_v1` (144),
  `ai_zombie_attack_forward_v2` (138), `ai_zombie_attack_v2` (136),
  `ai_zombie_attack_v4` (135), `ai_zombie_attack_v6` (157); death
  `ch_dazed_a_death` (12), `ch_dazed_b_death` (7), `ch_dazed_c_death` (10),
  `ch_dazed_d_death` (4). The client `generic_human` is the same 861 and its
  `bo1_animcmd_drops` logs `unresolved=0`; the attack/death names are on both realms.
- **Missing on both realms**: `zd_attack_player_late` and
  `german_shepherd_attack_player_miss` / `..._miss_turnL` / `..._miss_turnR`
  (server count x1, client x10). These are the dog attack-miss names the earlier
  report saw. Nicht on a live path **on Nacht**: no dog actor can spawn here.
- **Server-only missing (8)**: `zombie_dog_pain_hit_back/front/left/right`,
  `zombie_dog_run_flashbang`, `zombie_dog_run_pain`, `zombie_dog_run_pain_front`
  (present on the client, missing on the server).
- **Client-only missing (48)**: the `german_shep*` set (idle/walk/run/pain/death/
  attack-look/traverse; present on the server, missing on the client), including
  `german_shepherd_attack_player_miss*` is both, the rest client-only.
- **Both realms missing (647)** include the `ai_contextual_melee_*` SP contextual
  melee set (e.g. `ai_contextual_melee_headpunch_quick` x1 server / x10 client).
  The zombie melee path uses `ai_zombie_*`/`ch_dazed_*`, not those names.
- The dog/monkey animtrees are precached by the shared scripts on Nacht
  (`dog` nodes=2, `zombie_dog` nodes=62, `zombie_cymbal_monkey` nodes=2), but
  **no Hellhound/dog round and no cymbal monkey can spawn on this map**. The
  dog/monkey columns are therefore N/A for Nacht; the maps that own those AI
  (Verrückt/Shi No Numa/Der Riese for dogs) are audited by their own subagents.
- Server-only missing names are otherwise only `maps/gametypes/tdm.gsc` and
  `scriptdebugger/help.txt`; client-only also has `vision/creek_1_water.vision`,
  `exposure/zombie_cod5_prototype.xpo`, `exposure/default.xpo`,
  `clientscripts/_destructible.csc`, all data gaps that are not on the zombie
  attack path.

## Limitations

- No dog or monkey can be spawned on Nacht; that part of the AI audit is N/A here.
- The sampler covers server actor anim times; the client plays the same replicated
  commands, and its `bo1_animcmd_drops` counters are used as the client-side check.
- `bo1_deadactor` is a test-client probe; a pure soak has no test client, so the
  sampler's `alive=0` lines are the dead-actor evidence. No test client is used in
  the matrix cells (owner rescope: no damage/weapon testing).
- The screenshots are supporting evidence only; the sampler is the detector.

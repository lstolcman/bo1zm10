# Debugging zombie animation stalls

Use this file when a player reports that one or all zombies stopped animating,
froze in a pose, slid without walking, stood up after death, or lost their
animations after a join or reconnect. It is written so a future agent can follow
the evidence without guessing.

## Quick checklist for an agent

1. Record the build (`bo1_version`, the release `version.txt`, or the server and
   client log banners). Both sides must run the same build and mods.
2. Ask which map, player count, server type (listen host, Windows dedicated,
   Wine dedicated, Linux dedicated), and what happened before the freeze
   (join, reconnect, map change, minimize or lost device, window/traverse,
   round transition, dog round).
3. Collect the server log and the affected client log, then enable diagnostics
   if they were off:
   - client: `developer 1` and `bo1_animcmd_debug 1`
   - server: `bo1_animcmd_debug 1` and `bo1_animstall_ms 500`
4. Compare the server and client animation trees first, then compare the server
   `bo1_animcmd_store` lines with the client `bo1_animcmd_stall`,
   `bo1_animcmd_drop` and `bo1_animcmd_drops` lines for the same entity and
   timestamps.
5. Read the triage section below before changing code. Most of the old failures
   in this area have a known log signature.

## Where the logs are

- Client, headed Windows launcher: `fs_h\main\console_mp.log`. The common
  default is `%USERPROFILE%\Documents\BO1Zombies\main\console_mp.log`.
- Windows server: `fs_h\main\console_mp.log` for the server home folder used by
  the launcher or by `+set fs_h`.
- Wine server: the service stdout log, normally
  `/var/log/bo1zm-wine-server/server.log`,
  `/var/log/bo1zm-wine-server2/server.log` or
  `/var/log/bo1zm-wine-server3/server.log` depending on the instance.
- Linux dedicated: the redirected service log or the server console log.
- Remote clients can join the public Wine servers; use the server log on the
  Wine host and the client log on the player machine. Do not restart the live
  servers unless the owner asks. Runtime rcon diagnostics are enough for the
  first pass.

## How to turn on diagnostics

### Client

The client console accepts commands with a leading slash. In the game press
the grave key (the key above Tab) and run:

```text
/developer 1
/bo1_animcmd_debug 1
```

You can also add these before the map or connect command in the launcher
argument box:

```text
+set developer 1 +set bo1_animcmd_debug 1
```

For deeper tree checks add:

```text
+set bo1_animtree_check 1
+set bo1_animtree_dump 1
```

`bo1_animtree_check 2` dumps every tree node name. Use that only for a focused
run because the output is large. `bo1_measure 1` adds `bo1_animcmd_hit` and
related traces; it is noisy and optional.

Leave `bo1_animtree_preload` at its default `1`.

Turn client diagnostics off after the run:

```text
/bo1_animcmd_debug 0
/developer 0
```

### Server

Add these to the server launch arguments when starting a dedicated or listen
server:

```text
+set bo1_animcmd_debug 1 +set bo1_animstall_ms 500 +set bo1_animstall_hold_ms 2000
```

On a running Wine server, login with rcon and set the same dvars at runtime:

```text
/rcon login <rcon-password>
/rcon bo1_animcmd_debug 1
/rcon bo1_animstall_ms 500
/rcon bo1_animstall_hold_ms 2000
```

`bo1_animstall_dead` defaults to `1` and also samples dead actors. Set
`bo1_animstall_dead 0` if death-state noise is not wanted. Set
`bo1_actorsnap_ms 500` only when you need a periodic snapshot of every live
actor's state, script, dominant animation, velocity and origin.

Turn the server diagnostics off after the run:

```text
/rcon bo1_animcmd_debug 0
/rcon bo1_animstall_ms 0
/rcon bo1_actorsnap_ms 0
```

`bo1_animcmd_debug 1` stores a log line for every stored actor command and can
produce a large log over a long session. Do not leave it on permanently.

## Log lines and what they mean

### Animation tree lines

At map load, compare these on the server and client:

```text
bo1_animtree: inst=0 user=1 index=1 file=generic_human nodes=928 values=1 animcheck=0
bo1_animtree_client: file=generic_human source=0 tree=1 nodes=928
bo1_animtree_preload: seeded 0 of 35 AI-only anim names into generic_human
```

The server and pure client `generic_human` node counts must match for the map.
Known examples are `861` on `zombie_cod5_prototype`, `946` on `zombie_theater`
and `928` on `zombie_pentagon`; the important check is that both sides agree for
the exact map and mod set.

When `bo1_animtree_check 1` is enabled, the client also logs:

```text
bo1_animtree_check: size=928 pureclient=1
bo1_animtree_check: resolved=38/38
```

A `MISSING name=... (no node)` or `(no parts)` line means the client actor tree
cannot play that leaf. A count mismatch between server and client points to
the animtree preload/seed class, not to the network animation command path.

### Server animation command lines

All of these require `bo1_animcmd_debug 1`:

| Line | Meaning |
|---|---|
| `bo1_animcmd_store: time T ent E type N anim A name NAME root R rootname ROOT stored ...` | The server stored an actor animation command. This is the authoritative record of what the server asked the client to play. |
| `bo1_animcmd_pool: time T records 1024 used U protected P free F deferred D cursor C` | Pool headroom every 5 s of level time. `deferred` should be 0 in a clean active session. `used` near 1024 or `bo1_animcmd_fail` means the server is running out of command records. |
| `bo1_animcmd_fail: time T ent E eType N type N anim A name NAME used U protected P deferred D` | `G_StoreAnimCommand` found no free slot. This is the server T-pose condition. |
| `bo1_animcmd_late: client C ent E type N name NAME cmdtime OLD now NOW lag LAG` | A command deferred while the entity was outside that client's snapshot is sent later with its original start time. Short lags can happen when an actor enters view; a large lag, especially after a slot disconnect/reconnect, is the stale-deferral class fixed by issue #54. |
| `bo1_animcmd_lowrate: time T ent E eType N type N name NAME weight W rate R` | A goal-weight rate the wire encoding would quantize to zero. A zero-rate node freezes on the client. |
| `bo1_animcmd_svstall: t=T ent=E frozen=Nms moved=N origin X Y Z anims NAME:WEIGHT:TIME,...` | The server actor tree itself stopped advancing while the actor moved. Followed by `bo1_animcmd_stallleaf` and `bo1_animcmd_chain` lines for the server tree. |

### Server stall sampler lines

These come from the Task 79 sampler and require `bo1_animstall_ms > 0`:

```text
bo1_animstall: e=857 model=zombie_... script=move anim=ai_zombie_walk_v3 t=0.42 held=3200 alive=1 state=1 sub=4 species=2 vel=47.0 leaves=2 origin=...
bo1_traversestall: e=853 model=... script=specific anim=ai_zombie_traverse_v2 t=1.00 held=2100 alive=1 ...
bo1_animstall: e=857 model=... script=stop anim=ch_dazed_b_death t=0.35 len=1.20 held=2100 alive=0 dead_for=4100 ...
```

`bo1_animstall` means no weighted leaf time, weight or name changed for
`bo1_animstall_hold_ms`. A `bo1_traversestall` is a scripted traverse/window
animation held at its last frame; this is a map script or window traversal issue
rather than the generic walk/attack animation path.

`bo1_actorsnap` (with `bo1_actorsnap_ms > 0`) is not a stall by itself. It is a
periodic state snapshot useful when a scripted state skips the normal stall
sampler.

### Client animation command lines

All of these require `bo1_animcmd_debug 1`:

| Line | Meaning |
|---|---|
| `bo1_animcmd_drops: time T read R replay P watermark W out_of_order=N no_dobj=N no_tree=N unresolved=N root=N nonleaf=N range=N` | Counters every 10 s. Read `read` as parsed commands including re-sent windows, and `replay` as applied commands. |
| `bo1_animcmd_drop: t=T ent=E reason=REASON type=N anim=A name=NAME cmdtime=C watermark=W` | The first 40 commands dropped for each reason. |
| `bo1_animcmd_stall: t=T ent=E eType=N frozen=Nms moved=N origin X Y Z anims ... effanims ... pose ... unapplied=N lastcmds ...` | A client actor tree whose effective weighted leaves did not advance for at least 1 second. `lastcmds` is the client parse ring for that entity. |
| `bo1_animcmd_stalltree`, `bo1_animcmd_stallleaf`, `bo1_animcmd_chain` | The stalled tree dump: leaf, effective weight, own weight, time, goal weight/time/rate, parent chain and flags. |
| `bo1_animcmd_stallserver` | On a listen host, the same actor's server tree at the stall time. Use it to tell a client replay failure from a server-held pose. |
| `bo1_animcmd_lost: t=T ent=E cmdtime=C dropped=Nms origin X Y Z anims ...` | An `out_of_order` drop for an entity that had never applied any command and received no later command within 2 s. |
| `bo1_animcmd_watch: t=T actors=N weighted=N drops ooo=N unresolved=N` | 30 s heartbeat. If this line is missing, the detector is off or not running. `actors=0` means no sampled actor had a client DObj tree at that moment. |
| `bo1_animcmd_rate0: t=T ent=E type=N anim=A name=NAME weight=W rate=R cmdtime=C` | A goal-weight command was applied with a wire rate of exactly 0. The node will not advance. |
| `bo1_animcmd_expire: t=T ent=E type=N cmdtime=C waited=N` | Issue #54: a pending command that stayed in retry (`no_dobj`/`no_tree`) for about 2 s was expired instead of being retried forever. This is expected for stale pre-session history; a large number of these means the client received commands for entities it never had DObjs for. |
| `bo1_animcmd: anim name hash H not in this tree (size N), command skipped` | The client tree does not contain the name hash. The first few distinct hashes are printed once. This is a tree/asset mismatch or a non-zombie prop tree, not a dropped network packet. |

Drop reasons:

- `unresolved`: the name hash is not in this client tree. Check server/client
  `bo1_animtree` node counts, the map, the script set, and the missing-asset
  lines. Known non-zombie prop/script-model hashes can also appear here.
- `out_of_order`: the command is older than this entity's replay watermark.
  Normal for re-sent snapshot windows. It is suspicious when combined with a
  frozen pose, `bo1_animcmd_lost`, or old deferred commands arriving after a
  reconnect or device loss.
- `no_dobj` / `no_tree`: the client has no DObj or no anim tree for the entity
  yet, or the entity never gets one. The client retries briefly and then logs
  `bo1_animcmd_expire`. If this happens for a visible live zombie, inspect the
  client entity/DObj creation path, not the server store path.
- `root_equals_anim`: a type-5 KnobAll command named its own root. Task 47b saw
  a batch of `body/body` drops when command hashes were paired incorrectly; a
  few isolated root drops without a stall can be script/animation noise.
- `index_nonleaf` / `index_range`: the wire fell back to an index-encoded
  command that does not fit this tree. This indicates a tree layout mismatch
  or a malformed command; it should be rare.
- `rate0` / `lowrate`: the wire rate became zero. The leaf's time stops moving
  even though the command was applied.

`bo1_animcmd_expire` is a count of expired pending entries, not a server
packet. Before issue #54 the same `no_dobj`/`no_tree` entries were retried every
frame and produced millions of counter increments plus a crowded pending list.

## Triage by symptom

### 1. One zombie slides or moves with a frozen pose

1. Enable `bo1_animcmd_debug 1` on server and client and
   `bo1_animstall_ms 500` on the server.
2. Find the entity number from `bo1_animcmd_stall` or `bo1_animstall`.
3. In the server log, read the last `bo1_animcmd_store` and `bo1_animcmd_pool`
   lines for that entity. In the client log, read the matching
   `bo1_animcmd_stall`, `bo1_animcmd_stalltree`, `bo1_animcmd_stallleaf` and
   `bo1_animcmd_chain` lines.
4. If the server also logs `bo1_animcmd_svstall` for the same entity, the
   server tree is stalled. Check scripts, animation names and the server-side
   tree.
5. If the server tree is moving but the client tree is frozen, look at the
   client `lastcmds` and `bo1_animcmd_drop` lines for that entity, then check
   `bo1_animcmd_drops` for `unresolved`, `out_of_order`, `root_equals_anim`,
   `index_nonleaf` and `index_range`.
6. Check whether a newer command family is visible in `lastcmds` while the old
   pose is still shown (`unapplied=1`). This was the Task 79 stale-attack class;
   compare with `docs/task79-animcmd-stale-pose.md`.

### 2. All zombies lose animations after a join, reconnect or slot reuse

1. Confirm the build includes issue #54 (PR #55). On an older build look for
   `bo1_animcmd_late` with very large lags after a client slot was freed and
   reused, and client `no_dobj`/`no_tree` counters in the millions.
2. On a current build, check the server `bo1_animcmd_pool` `deferred` value and
   `bo1_animcmd_late` lines. A freed/reused slot should not carry another
   session's deferral history.
3. Check client `bo1_animcmd_expire` lines and `bo1_animcmd_drops` for
   `out_of_order`, `no_dobj` and `no_tree`. A short burst of expirations after
   joining is expected for old history; current zombie commands should still
   replay.
4. Check `bo1_animcmd_watch` heartbeat and `bo1_animtree`/`bo1_animtree_client`
   counts. If there are no live client actor trees, inspect the client join /
   snapshot / DObj path.
5. Note whether the client minimized or lost the device before the failure
   (`R_Cinematic_BeginLostDevice`, `Delta parseEntitiesNum too old`). Device
   loss can add a snapshot burst and old command history; distinguish that from
   normal network loss.

### 3. One map or one animation name is wrong or missing

1. Compare server `bo1_animtree: ... file=generic_human nodes=N` with client
   `bo1_animtree_client: ... nodes=N`.
2. Run the client with `bo1_animtree_check 1` and look for
   `bo1_animtree_check: MISSING name=...` and `resolved=N/N`.
3. Search the client log for
   `bo1_animcmd: anim name hash ... not in this tree`.
4. Compare game data and mod copies on server and client. A pure client builds
   its tree from the client script set; the 35 AI-only actor names must be
   seeded on both realms.
5. Read `docs/bug-client-zombie-anims.md`,
   `docs/bug-client-animtree-map-scripts.md` and
   `docs/task76-dead-zombie-animtree.md` before changing anything. This class
   was fixed by name-hash wire commands and equal animtree seeding.

### 4. Server reports `bo1_animcmd_fail` or `T-Pose potential`

This is pool exhaustion, not a network drop. Check `bo1_animcmd_pool` `used`
near `1024`, `protected` and `deferred` counts, and whether commands for dead
entities are being freed. Do not raise pool sizes blindly; Task 47 measured a
peak of only 47 of 1024 in normal play and kept the pool diagnostic for later
higher zombie counts.

### 5. Dead zombies stand, death anim does not finish, or bodies float

1. Leave `bo1_animstall_dead 1` on the server and use `bo1_animstall_ms 500`.
2. Look for `bo1_animstall: ... alive=0 ...` lines: the death leaf time,
   `len`, `held`, `dead_for`, gravity `g`, `fell`, `tr` and origin show whether
   the animation or the ragdoll/body fell.
3. Compare server and client `bo1_animcmd_store`/`bo1_animcmd_stalltree` for
   `ch_dazed_*_death` and check the map's actor animtree node count.
4. The older dead-zombie stand class is documented in
   `docs/task76-dead-zombie-animtree.md`.

### 6. Zombie sticks at a window or in a traverse animation

1. Use the server `bo1_traversestall` line and `bo1_animcmd_svstall`.
2. On the client check `bo1_traverseapply`, `bo1_animcmd_drop` and
   `bo1_animcmd_stall`.
3. Compare with `docs/task79-shi-no-numa.md` and the window/breach notes in
   `dev/tasks/task79-damage-base-maps/` before changing animation code. Some
   window failures are path/orientation/script issues even when the animation
   command was applied.

## Reproducing locally with headless tools

`tools\headless.ps1` runs a windowless or private-desktop process with its own
`fs_h` run folder. Use `-RunDir` to keep evidence separate and `-BuildDir
build-dist\Release` to test the dist build instead of `build\Release`.

Listen host with debug lines:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File tools\headless.ps1 `
  -Zombies -Client -ClientMode 800x600 -ClientMaxFps 30 `
  -RunDir build\run\anim-host `
  -BuildDir build-dist\Release `
  -FsMods "kbcoop,task8shots" `
  -Commands "+set developer 1 +set bo1_animcmd_debug 1 +set bo1_animstall_ms 500 +devmap zombie_pentagon" `
  -AutoQuitMs 180000
```

A pure client can join a running host or dedicated server with `-PureClient`
and `+connect 127.0.0.1:<port>`. Check the host log for the chosen `net_port`
when using multiple headless slots. Remember that a listen host and a pure
client each have their own `console_mp.log` under their `-RunDir`.

For a 10-player soak audit, `tools\soak10-headed.ps1` records the evidence tree
and `tools\t79-anim-audit.ps1 -EvidenceRoot <dir> -Map <map>` summarizes
animtree counts, missing animation assets, client drop counters and server
stalls. The audit is a summary; always keep the raw logs for the affected
client.

## What to give an agent

Provide these facts in one message:

- Build hash and banner for server and client, and whether they match.
- Map, number of players, server type (listen, Windows dedicated, Wine
  dedicated, Linux dedicated), and whether this was a fresh join, reconnect or
  map change.
- The last 100 lines around the failure from server and client logs, including
  any `bo1_animcmd_*`, `bo1_animstall`, `bo1_traversestall`,
  `bo1_animtree*` and `bo1_animcmd_expire` lines.
- Whether the client was minimized or lost its device, and whether the server
  has just freed or reused a client slot.
- A screenshot or short video if the pose looks wrong even when the logs look
  clean.
- Which fixes are already in the build (at minimum issue #54 / PR #55, and the
  Task 47 / 47b / 76 / 79 animation fixes).

## Related files and history

- `docs/task47-zombie-anim-still.md` - per-entity replay watermark and the
  first diagnostics.
- `docs/task47b-zombie-anim-hash-pairing.md` - sorted anim command/hash pairs.
- `docs/task79-animcmd-stale-pose.md` - root hash resolve, persistent actor
  tree, cumulative pending replay and effective-weight stall detection.
- `docs/task76-dead-zombie-animtree.md` - server/client animtree equality
  and dead zombie poses.
- `docs/bug-client-zombie-anims.md` and
  `docs/bug-client-animtree-map-scripts.md` - pure-client tree and map script
  preload fixes.
- GitHub issue #54 / PR #55 - stale deferred animation commands across client
  slot reuse and client pending retry expiry.

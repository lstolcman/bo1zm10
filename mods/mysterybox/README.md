# mysterybox - faster Mystery Box reveal and configurable gun despawn (NOT part of the original game)

A mod folder, kept apart from the base game. Retail rules on every zombie map (the box pool/weights, teddy moves,
fire sale, wall buys, prices); the only changes: the Mystery Box reveal is sped up and the time the gun stays in the
box before it sinks back is configurable.

- `mysteryboxspeed_mult` (default 6) - reveal speed multiplier, 1 to 10. 1 = full retail timing. Read on the server
  when the box is used; the server also pushes it to every client with `SetClientDvars` for the client float-up.
- `mysteryboxspeed_despawn` (default 4 when `mysteryboxspeed_mult` is above 1, otherwise 12) - seconds the gun stays
  in the box, 2 to 12. Independent of the multiplier: it drives both the grab-window timeout and the gun sink-back
  animation. At the retail 1x speed (and with the mod not loaded) the retail 12 s applies.

| Part | Retail | With `mysteryboxspeed_mult` = N | Default (6x) |
|---|---:|---|---:|
| Lid open | 0.5 s | 0.5 / N s | 0.083 s |
| Weapon spawn cycle | 3.9 s | 3.9 / N s | 0.65 s |
| Client float-up loop | 3.9 s | 3.9 / N s | 0.65 s |
| Client rise (`moveto`) | 3 s | 3 / N s | 0.5 s |
| Lid close | 0.5 s | 0.5 / N s | 0.083 s |
| Wait after lid close (re-enable trigger) | 3 s | 3 / N s | 0.5 s |
| Gun despawn / grab-window timeout | 12 s | `mysteryboxspeed_despawn` s | 4 s |

At 1x the launchers omit `mysterybox` from `fs_mods` and pass neither dvar, so the game uses the full retail timing
including the 12 s despawn. Loading the mod directly with `+set fs_game mods/mysterybox` (or `fs_mods mysterybox`)
uses the script defaults 6x and 4 s unless the dvars are set.

## Files

- `maps/_zombiemode_weapons.gsc` - patched copy of the retail file from the loaded `common_zombie_patch` fastfile
  (each changed line is marked `MYSTERYBOX`). Changes:
  - `treasure_chest_lid_open` / `treasure_chest_lid_close`: open/close time `0.5 / N`.
  - `treasure_chest_weapon_spawn`: each wait in the 40-cycle loop is divided by `N` (`3.9 / N` total).
  - `treasure_chest_think`: the wait after lid close (re-enable) is `3 / N`.
  - `treasure_chest_timeout`: waits `mysteryboxspeed_despawn()` instead of 12 s.
  - `timer_til_despawn`: sink-back `MoveTo` and wait use `mysteryboxspeed_despawn()` instead of 12 s.
  - `init` starts `mysteryboxspeed_sync`, which logs `mysterybox: speed <N>x despawn <D>s` when the values change
    and sends `mysteryboxspeed_mult` and `mysteryboxspeed_despawn` to every player with `SetClientDvars` (and to a
    player who joins later).
- `clientscripts/_zombiemode_weapons.csc` - patched copy of the retail client script (same fastfile source, changed
  lines marked `MYSTERYBOX`). `weapon_floats_up` reads `mysteryboxspeed_mult` from the client dvar table and divides
  every wait in its 39-cycle loop and the 3 s `moveto` rise by it. A missing dvar (a 1x host that does not load the
  mod) reads as 1x retail timing, so the client override never speeds up a retail server.

## Loading

- `+set fs_game mods/mysterybox` or `+set fs_mods ...,mysterybox` (stacks with other mods). The launchers use
  `fs_mods`.
- **Host launchers** (`dist\Run game.hta`, `dist\Server Host DEDICATED LAN.hta`,
  `dist\Server Host DEDICATED INTERNET.hta`) have integer sliders: **Mystery Box speed** 1-10x (default 6x) and
  **Mystery Box gun despawn** 2-12 s (default 4 s). Above 1x they append `mysterybox` to `fs_mods` and pass
  `+set mysteryboxspeed_mult <N>` and `+set mysteryboxspeed_despawn <D>`. At 1x they omit `mysterybox` and both
  dvars (the despawn slider is ignored and labelled stock 12 s).
- **Join launchers** (`dist\Server Join via IP.hta`, `dist\Join server DEBUG.hta`) always append `mysterybox` to
  `fs_mods` so the client runs the patched float-up script. They have no sliders and pass no dvars: the server's
  values arrive with the `SetClientDvars` push. Against a 1x or unmodded server the absent dvar means retail timing.

## Not covered

- Wall-buy weapon show timing, teddy moves and fire-sale behavior, box models/animations and supply-drop timing are
  unchanged.
- Only the speed/despawn dvars are added here; the all-loaded-guns box pool is a separate follow-up in this same
  mod.

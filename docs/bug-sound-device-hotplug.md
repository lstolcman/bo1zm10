# Bug: Options > Sound does not list audio devices connected after launch

Status: **FIXED** (2026-12-03, GitHub issue #1, branch `1-sound-device-hotplug`).

## Symptom

A render endpoint that Windows adds after the game starts does not appear in
ESC > Settings > SOUND. With headphones selected, plugging the cable in makes
Windows create a new output device, but the SOUND DEVICE row keeps the list that
existed at launch. Restarting the game, or running `snd_restart`, makes the new
endpoint appear.

Conditions: SP zombies build, any map and player count. Reported on Windows 10
with Realtek, GO:PODCAST and NVIDIA endpoints.

## Root cause

`SD_XAudio2EnumerateDevices()` (`src/sound/snd_driver_xaudio2.cpp`) builds the
`sd_xa2_device_name` / `sd_xa2_device_guid` / `ui_sd_xa2_device_name` enum lists.
Its only caller was `SD_XAudio2Init`, which runs at boot and on every
`snd_restart`. The Options > Sound row (`options_sound/123`) is a type 11 dvar
enum on `ui_sd_xa2_device_name`, so it can only show entries in that domain.
Nothing refreshed the domain while the game ran, and the existing per-frame hook
`CL_BO1ObserveSoundUI()` (`src/client_mp/cl_main_mp.cpp`) only checked a pending
choice. It never enumerated devices.

## Fix

- `SD_XAudio2EnumerateDevices()` became a one-line wrapper around a new
  `SD_XAudio2ScanDevices(bool quiet)`. `quiet = false` keeps the boot and
  `snd_restart` behavior exactly: a temporary `IXAudio2`, a test mastering voice
  per device, the same per-device log lines and the same three-dvar collapse.
- `quiet = true` reuses the live `g_sd.xa2`. It calls no `CoInitializeEx`, no
  `XAudio2Create`, no `SD_XAudio2CheckDevice` and no `SD_SwitchDevice`. It keeps
  the previous list, count and dvar domains when the scan sees zero devices or
  `GetDeviceCount` fails, and caps the list at 16 as before.
- Before the arrays are overwritten, the scan captures each dvar's own GUID text
  (and name as a fallback). A pure `SD_BO1ResolveDeviceIndex()` remaps the
  engine GUID dvar, the engine name dvar and the UI dvar independently. The name
  is only a fallback when the GUID text is empty, and each dvar passes its own
  identity, so one dvar never inherits another's device through the name chain.
  The UI fallback is the resolved engine index, so a pending menu choice is not
  reset by a scan.
- Only `domain.enumeration.stringCount` is written. The `strings` pointer aliases
  `domain.integer.max` and is never reassigned.
- `CL_BO1ObserveSoundUI()` now runs the scan on the menu-open edge and every 2 s
  while `options_sound` stays open, before the pending and differs checks. A
  closed menu does no work.
- `bo1_snd_devscan_trace 1` adds one `bo1_snd: menu rescan: N device(s)` line per
  scan for cadence evidence. With it off, a quiet scan logs only a changed list
  or a moved selection.
- `bo1_snd_remap_selftest` runs the resolver over synthetic tables (add, remove,
  reorder, duplicate names, truncated names, empty list) without hardware.

Apply, `snd_restart`, the level-load apply path and the snd_ subsystem behavior
are unchanged. The fix does not switch game output when a new endpoint becomes
the Windows default; the saved device keeps playing.

## Verification

Build (x86 VS 2022 prompt, `set UseEnv=true`, `-DDXSDK_DIR` per `COMPILING.md`):
Release Win32, exit 0, no `warning C` / `error C` / `LNK` lines. Exe
`BO1Zombies.exe` 11,405,312 B, SHA-256
`3B0A0F4BBA36094114BACB4C50BAE5905D0C78BABC8FBD31007C44721A4B7D70`, banner
`BO1 b2cba54-dirty 2026-12-03T02:38:13Z Release Win32`.

Selftest (headless client with sound; see the deviation note below):

```
bo1_clientCommands: 1020 ms after CA_ACTIVE; bo1_snd_remap_selftest
bo1_snd_selftest: PASS unchanged list keeps the selection
bo1_snd_selftest: PASS inserted device remaps by GUID
bo1_snd_selftest: PASS removed device before the selection
bo1_snd_selftest: PASS selected device removed falls back
bo1_snd_selftest: PASS engine and UI on different devices both remap
bo1_snd_selftest: PASS duplicate names are decided by GUID
bo1_snd_selftest: PASS truncated name without GUID uses the prefix
bo1_snd_selftest: PASS empty new list has no index
bo1_snd_selftest: 8/8 pass
```

Baseline, menu never opened (`tools\headless.ps1 -Zombies -Client -ClientSound`,
`zombie_cod5_prototype`, 30 s): the boot list is unchanged
(`bo1_snd: XAudio2 reports 3 device(s)`, `active device 0/3 ...`) and the log
has **0** `menu rescan` lines.

Cadence (`bo1_snd_devscan_trace 1`, `bo1_openmenu options_sound` at 5000 ms):
one scan on the open edge, then roughly one every 2 s; 14 `menu rescan: 3
device(s)` lines in 15 s of menu time.

Pending choice (open, one `bo1_itemkey options_sound 123 157`, then read the
dvars, then Apply + popup confirm):

```
bo1_itemkey: options_sound item 123 key 157 handled 1 dvar 'ui_sd_xa2_device_name' '28E850 (NVIDIA High Definition Audio)' -> 'Glosniki (Steam Streaming Speakers)'
bo1_snd: Options -> Audio device changed to 1 'Glosniki (Steam Streaming Speakers)'; applies on snd_restart or the next level load
"sd_xa2_device_name" is: "28E850 (NVIDIA High Definition Audio)^7"
"ui_sd_xa2_device_name" is: "Glosniki (Steam Streaming Speakers)^7"
bo1_menuaction: snd_restart_popmenu item 6
bo1_snd: snd_restart: device 1 'Glosniki (Steam Streaming Speakers)'; restarting SND
bo1_snd: device list rescanned: 3 device(s)
bo1_snd: mastering voice ready on XAudio2 index 1 'Glosniki (Steam Streaming Speakers)' guid {39e4408b-a9b9-419a-9099-9e082c562104}
```

The engine index stayed 0 and the UI index stayed 1 across the scans, so a
pending choice is not reset. There is no `not a valid value for dvar`
sd_xa2/ui_sd line and no `Com_ERROR` in any run.

Headed run (800x600, `zombie_cod5_prototype`, window on the user's desktop,
real SendInput keys and mouse): ESC > SETTINGS > SOUND, the SOUND DEVICE row
shows `28E850 (NVIDIA High Definition Audio)`. A click on the value changes it
to `Glosniki (Steam Streaming Speakers)` and makes APPLY visible. The headed log
shows 7 `menu rescan: 3 device(s)` lines and the same
`Options -> Audio device changed to 1 ...` line. JPGs:

- `docs/shots/bug1-sound-device-before.jpg` (value `28E850 ...`)
- `docs/shots/bug1-sound-device-after-change.jpg` (value `Glosniki (Steam ...)`, APPLY visible)

Failure gates: no `Com_ERROR`, no `BO1_HEADLESS ASSERT`, no WerFault, no
`is not a valid value for dvar` for `sd_xa2_*`/`ui_sd_xa2_*`, and the boot device
list is the same in every run.

### Deviations from the plan

- The plan's selftest command (`tools\headless.ps1` without `-Client`) reaches a
  dedicated server, where `SND_Init` never runs and `SND_DebugInit` is not called,
  so `bo1_snd_remap_selftest` is an unknown command. It was run from a headless
  client with sound via `bo1_clientCommands` instead.
- `bo1_uikey 27` does not close `options_sound` in the headless standalone stack
  (the log still shows `top menu 'options_sound'`), so the "no scans after close"
  case is proven by the baseline run (menu never opened, zero scans), not by a
  close edge.
- The APPLY widget is a type 3 button whose dumped rect is
  `1 193.5 10 20` in menu space; at 800x600 its scaled 10 px wide hit area did not
  react to synthetic mouse clicks or to a key bound to `bo1_menuaction
  options_sound 128`. The headed run therefore proves the menu row, the live
  value change and the rescans; the Apply + `snd_restart` proof comes from the
  headless pending run above. No physical hotplug was available.

## Files

- `src/sound/snd_driver_xaudio2.cpp`, `.h`
- `src/client_mp/cl_main_mp.cpp`
- `src/sound/snd_debug.cpp`
- `docs/task22-sound-device-guid.md` (limitation pointer)

## Limitations

- No physical hotplug was exercised (no USB device was attached or removed). The
  add/remove/reorder remap is covered by the selftest and by the pending run; the
  enumeration itself is the same call the boot and `snd_restart` paths use.
- A quiet scan does not switch game output when a new endpoint becomes the
  Windows default. The saved device keeps playing. That matches the issue's
  out-of-scope note.
- If the selected endpoint disappears, the engine and UI fall back to the current
  Windows default, but the active mastering voice keeps playing on the dead
  endpoint until Apply, `snd_restart`, or the next level load. This is deliberate:
  a silent audio cut from a menu hook would be worse.
- Duplicate display names still collapse on config load because an enum dvar is
  saved as its string; the GUID dvar is authoritative for the open path. This is a
  pre-existing limitation.
- The headed APPLY click limitation is described under verification; Apply and
  `snd_restart` were verified headless with the same menu actions.

# Task 15 — Options -> Audio must change the output device

Status: **DONE (2026-11-26)**. Engine fix + menu-path fix, verified through the
retail menu scripts and the engine's active-device log. The user was off, so
there is **no listening confirmation**; the proof is the XAudio2 device name/GUID
the engine opens. Task 20 (full build) and Task 21 (packaging) were not touched
and remain ON HOLD.

## Symptom

Selecting the GO:PODCAST headphones in **Options -> Audio** did not change the
output: the game kept playing on the EA271U (NVIDIA HDMI) monitor. `snd_restart`
and a level load did not apply the selection either. The Task 8 launcher worked
around it with `+set sd_xa2_device_guid {1ba12087-1817-4504-83c6-928622013f90}`.

## The menu path (retail data, read-only)

The SP front-end fastfile (`zone/Common/frontend.ff`) contains the menu
`options_sound`. `OpenAssetTools Unlinker --list` lists it; `bo1_menudump` prints
its items and event scripts. The device row is:

| menu/item | field | value |
|---|---|---|
| `options_sound` onOpen | `exec` | `setfromdvar ui_sd_xa2_device_name sd_xa2_device_name` |
| `options_sound/123` (`options_sound_31`) | type 11 (dvar enum) | `dvar ui_sd_xa2_device_name` |
| `options_sound/123` action | `exec` | `setLocalVarBool ui_showApply 1` |
| `options_sound/128` (Apply, visible with `ui_showApply`) | action | `open snd_restart_popmenu` |
| `snd_restart_popmenu/6` (confirm) | action | `setfromdvar sd_xa2_device_name ui_sd_xa2_device_name; close ...; exec "snd_restart"` |

There is **no `ui_sd_xa2_device_guid`** item in the menu. The dropdown is an
enum whose value list is the engine `sd_xa2_device_name` list (the XAudio2
devices); `Item_DvarEnum_HandleKey` writes the selected index into
`ui_sd_xa2_device_name`.

## Root cause

`sd_xa2_device_name` and `sd_xa2_device_guid` are registered by
`SD_XAudio2EnumerateDevices` (`src/sound/snd_driver_xaudio2.cpp`), but the port
never registered the menu's **`ui_sd_xa2_device_name`**. A normal game had no
such dvar (`bo1_dvardump` listed `sd_xa2_device_name`/`_guid` but no `ui_`
entry), so:

* `onOpen`'s `setfromdvar ui_sd_xa2_device_name sd_xa2_device_name` could not
  store the current device in the UI dvar;
* the dropdown's `Dvar_SetFromStringByName("ui_sd_xa2_device_name", ...)` went
  nowhere;
* the Apply script had nothing to copy back, and `snd_restart` copied the
  unchanged `sd_xa2_device_name` -> `sd_xa2_device_guid`.

The engine apply path itself was fine: `CL_Snd_Restart_f`
(`src/client_mp/cl_main_mp.cpp`) sets `sd_xa2_device_guid` from
`sd_xa2_device_name`, shuts SND/Voice down and re-inits them. The previous
Task 8 fix already allowed it in the SP front end (a running "frontend" level).

## Fix

All in `bo1zm10`; the install's fastfiles were only read, never edited.

1. **Register the menu dvar** (`src/sound/snd_driver_xaudio2.cpp`,
   `SD_XAudio2EnumerateDevices`):
   `ui_sd_xa2_device_name = _Dvar_RegisterEnum("ui_sd_xa2_device_name",
   sd_xa2_devices_value_list, sd_xa2_device_guid->current.integer, 0, ...)`.
   It is the same enum list as the engine dvar, so the retail onOpen/Apply
   scripts and the type-11 dropdown work unchanged.
2. **Honour a UI-only change in the engine** (`SD_BO1SyncDeviceFromUI` in the
   sound driver, called from `CL_Snd_Restart_f`): if the UI dvar holds a valid
   device and the engine dvar is different, copy it before the name->GUID copy
   and the restart. Invalid values keep the current device and are logged.
3. **Do not let the UI default override a manual engine selection.** A small
   `CL_Frame` observer (`CL_BO1ObserveSoundUI`) only marks the UI value pending
   while `options_sound` is open and its value differs from the engine dvar. A
   manual `set sd_xa2_device_name N; snd_restart` with the menu never opened is
   still authoritative (verified).
4. **Level load** (`CL_BO1LevelLoadSoundDevice`, called at the end of
   `CL_InitCGame` in `src/client_mp/cl_cgame_mp.cpp`): a pending menu selection
   is written to the engine dvars, and `CL_Frame` restarts SND once at
   `CA_ACTIVE`. This makes "change it, press Back, load the map" work without an
   app restart.
5. **In-game listen host** (`CL_Snd_Restart_f`): a connected local client may
   restart its own SND/Voice even when `com_sv_running` is 1, so the pause
   menu's Options -> Audio is not a no-op. A dedicated server still refuses
   (there is no local client).
6. **Safe selection and logging** (`SD_SwitchDevice`, `SND_InitMasterVoice`):
   bounds-check the enum index, fall back to the first usable XAudio2 device and
   log it, fix the cinematic GUID to use the selected device's list index, retry
   the default XAudio2 device if `CreateMasteringVoice` fails, and log every
   enumerated device plus the active name/GUID/index. The device name was
   converted with `WideCharToMultiByte(CP_ACP)` (ACP 1250 here) but the retail
   fonts are ASCII-only, so `R_GetCharacterGlyph` drew every byte above `0x7F` as
   glyph 14 (`.`): the menu really showed `S.uchawki (2 . GO:PODCAST)` and the
   console printed the same CP1250 bytes as `S?uchawki (2 ? GO:PODCAST)`. This was
   **not** only a log artifact; Task 33 fixed it with the UTF-8 + ASCII fold in
   `docs/task33-sound-device-names.md`.

## Verification

Final build: Win32 Release `build\Release\BO1Zombies.exe` 11,492,352 B,
`%TEMP%\opencode\t15-build-5.log` (`UCRTContentRoot=C:\Program Files (x86)\Windows Kits\10\`).
The evidence runs are a headed 800x600 front end (real window, back-buffer
screenshots) and windowless headless clients with **sound enabled**
(`tools\headless.ps1 -Client -ClientSound`, mastering voice volume 0).

Device list (same order as `sd_xa2_device_name`/`sd_xa2_device_guid`):

| index | device | GUID |
|---|---|---|
| 0 | 28E850 (NVIDIA High Definition Audio) | `{568cfb27-0deb-46e7-8e09-2ee92dc8b6fc}` |
| 1 | Głośniki (Steam Streaming Speakers) | `{39e4408b-a9b9-419a-9099-9e082c562104}` |
| 2 | **Słuchawki (2 – GO:PODCAST)** | `{1ba12087-1817-4504-83c6-928622013f90}` |
| 3 | Głośniki (Nahimic mirroring device) | `{600b6832-7c3e-4c19-9a98-0ad8728c272e}` |
| 4 | Głośniki (Realtek(R) Audio) | `{bd589536-230a-4487-b5cd-37cdf818dc9e}` |

### A. Menu-driven switch NVIDIA -> GO:PODCAST (headed 800x600)

`%TEMP%\opencode\t15-final-host.log`. The run starts on the workaround GUID for
NVIDIA, opens `options_sound`, moves the real dropdown twice (NVIDIA -> Steam ->
GO) through `Item_DvarHandleKey`, then clicks Apply and the popup confirm; the
retail script copies the UI dvar and runs `snd_restart`:

```
bo1_snd: active device 0/5 '28E850 (NVIDIA High Definition Audio)' XAudio2 index 0 guid {568cfb27-...}
bo1_itemkey: options_sound item 123 key 157 handled 1 dvar 'ui_sd_xa2_device_name' '28E850 (NVIDIA High Definition Audio)' -> 'G?o?niki (Steam Streaming Speakers)'
bo1_snd: Options -> Audio device changed to 1 'G?o?niki (Steam Streaming Speakers)'; applies on snd_restart or the next level load
bo1_itemkey: options_sound item 123 key 157 handled 1 dvar 'ui_sd_xa2_device_name' 'G?o?niki (Steam Streaming Speakers)' -> 'S?uchawki (2 ? GO:PODCAST)'
bo1_menuaction: options_sound item 128
bo1_menuaction: snd_restart_popmenu item 6
bo1_snd: snd_restart: device 2 'S?uchawki (2 ? GO:PODCAST)'; restarting SND
bo1_snd: active device 2/5 'S?uchawki (2 ? GO:PODCAST)' XAudio2 index 2 guid {1ba12087-1817-4504-83c6-928622013f90}
bo1_snd: mastering voice ready on device 2 'S?uchawki (2 ? GO:PODCAST)' guid {1ba12087-...}
```

The menu was reopened after the switch and the committed JPG was taken from the
game's back buffer (`bo1_backbuffer: back buffer 800x600 saved ...`):

* `docs/shots/task15-audio-device.jpg` — **800x600, 113,651 B**, Settings ->
  SOUND, `SOUND DEVICE` row shows the broken pre-Task-33 name
  `S.uchawki (2 . GO:PODCAST)` (each CP1250 byte above `0x7F` is drawn as `.`).
  The Task 33 screenshot `docs/shots/task33-sound-device-ascii.jpg` shows the
  folded names instead.

### B. Menu change, Back, next level load

`%TEMP%\opencode\t15-lvl3-host.log`: starts on GO, opens the menu, moves the
dropdown twice to Realtek, **closes the menu without Apply**, then runs
`devmap zombie_cod5_prototype`:

```
bo1_snd: Options -> Audio device changed to 3 'G?o?niki (Nahimic mirroring device)'; ...
bo1_snd: UI selected device 4 'G?o?niki (Realtek(R) Audio)' (engine had 2 'S?uchawki (2 ? GO:PODCAST)')
bo1_snd: level load picked up UI device 4 'G?o?niki (Realtek(R) Audio)'; restarting sound at CA_ACTIVE
bo1_snd: snd_restart: device 4 'G?o?niki (Realtek(R) Audio)'; restarting SND
bo1_snd: active device 4/5 'G?o?niki (Realtek(R) Audio)' XAudio2 index 4 guid {bd589536-...}
```

### C. In-game pause-menu apply on a listen host

`%TEMP%\opencode\t15-game1-host.log`, `+devmap zombie_cod5_prototype`, sound
enabled: the menu apply reaches `snd_restart` and switches GO -> Nahimic with no
`Listen server cannot sound restart.` line; the game keeps running
(`bo1_autoquit: 30030 ms after init; sv_running 1, ... level.time 27850`) and
there is no assert/Com_ERROR.

### D. Regression: manual engine choice

`%TEMP%\opencode\t15-man2-host.log`: menu never opened,
`set sd_xa2_device_name 0; snd_restart` -> `active device 0/5 '28E850 (NVIDIA
High Definition Audio)'`. The UI default does not override it.

### E. Regression: default device and the GUID workaround

* `%TEMP%\opencode\t15-def1-host.log`: invalid GUID
  `{00000000-...}` -> `'{00000000-...}' is not a valid value for dvar
  'sd_xa2_device_guid'`, then `active device 0/5 '28E850 (NVIDIA ...)'`
  (the XAudio2 `GlobalDefaultDevice`).
* All runs that pass `+set sd_xa2_device_guid {1ba12087-...}` start on
  `active device 2/5 'S?uchawki (2 ? GO:PODCAST)'`; the config was left on the
  GO GUID after testing.

No `Com_ERROR`, `BO1_HEADLESS ASSERT`, script compile error or WerFault in any
of the Task 15 runs (only the usual benign `Redundant asset ...` lines).

## Limitations

* **No listening test**: the user was off. The engine log proves the active
  XAudio2 device name/GUID/index and the mastering voice that was created; an
  audible check on the GO:PODCAST headphones is still worth doing.
* The device list was enumerated once at the first `SND_Init` (retail behavior).
  A device unplugged later was detected by the bounds/details fallback, but newly
  plugged devices needed a game restart before they appeared in the menu. **Task
  22 removed this limitation** (`docs/task22-sound-device-guid.md`): the list is
  rescanned on every `snd_restart` and the selected endpoint is resolved by GUID
  at open time. The 2026-11-26 report (Realtek hidden, GO selection playing on
  Realtek) showed why the cached positional index was unsafe.
* A sound restart while an in-game listen host is active briefly stops audio
  (same operation as the menu Apply); it was tested to keep the game running,
  but the retail "Listen server cannot sound restart" guard is intentionally
  relaxed only for a connected local client.
* The pre-Task-33 console/menu wrote the Polish device name as CP1250 bytes and
  the ASCII-only retail fonts drew them as `.` (see the corrected root-cause
  section); Task 33 folds the UTF-8 name to ASCII, so the menu and the log now
  read `Sluchawki (2 - GO:PODCAST)`.
* Task 20 (full build) and Task 21 (packaging) remain ON HOLD; Task 11b Part B
  still waits for Task 18. Task 16b is plan-only.

## Files

* `src/sound/snd_driver_xaudio2.cpp` / `.h`: UI dvar registration, UI sync,
  device bounds/fallback and device logging, mastering-voice fallback.
* `src/client_mp/cl_main_mp.cpp` / `.h`: `CL_Snd_Restart_f` bridge and in-game
  listen-host allow, pending menu observer, level-load apply, restart helper.
* `src/client_mp/cl_cgame_mp.cpp`: `CL_BO1LevelLoadSoundDevice` call.
* `src/win32/win_main.cpp`: `bo1_openmenu` evidence command; the existing
  `bo1_menuaction`/`bo1_itemkey`/`bo1_menusweep` commands are registered in
  normal runs too (they only act when called).

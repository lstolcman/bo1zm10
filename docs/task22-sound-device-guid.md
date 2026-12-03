# Task 22 — sound device resolution by GUID + device rescan

Status: **DONE (2026-11-26)**. The fix is in `src/sound/snd_driver_xaudio2.cpp`;
the final Win32 Release build and the index-shift test are below.

## Symptom

The user reported: "Głośniki Realtek is missing from the list. However I selected
the GO:PODCAST and sound goes to Głośniki Realtek." Windows showed five render
endpoints, but the game's Options -> SOUND list had only four in that session.

## Timeline and evidence

Windows event log `Microsoft-Windows-Audio/Operational`, event 65, for the Realtek
render endpoint `{bd589536-230a-4487-b5cd-37cdf818dc9e}`:

- **2026-11-26 15:31:21** — state **8** (unplugged / not present)
- **2026-11-26 20:57:20** — state **1** (active)

The game session at ~20:57 started **before** that state change. Its log has four
devices and `active device 0/4 'GO:PODCAST'`:

```
GO:PODCAST 0, Steam 1, Nahimic 2, EA271U 3     (Realtek not enumerated)
```

When Realtek became active, XAudio2 2.7 reordered its live list to:

```
Realtek 0, Steam 1, Nahimic 2, EA271U 3, GO 4
```

The game still had GO at its **cached index 0**. Selecting GO and pressing Apply
(`snd_restart`) called `CreateMasteringVoice` with index 0, which was now Realtek.
The log printed the cached list name/GUID (`GO:PODCAST`), so the misroute was not
visible. The later 21:06 restart rebuilt the list with all five devices and opened
GO at index 4; that is why a restart appeared to fix the list.

## Root cause

In the old `src/sound/snd_driver_xaudio2.cpp`:

1. `SD_XAudio2EnumerateDevices()` built the list **once** at the first `SND_Init`
   and stored positional XAudio2 indices:
   `sd_xa2_device_indices[n] = deviceIndex`.
2. `SD_SwitchDevice()` and `SND_InitMasterVoice()` opened that cached index.
   XAudio2's list is live: it reorders when the default endpoint changes or when
   an endpoint appears/disappears, so a cached index can point at a different
   physical device.
3. `SD_XAudio2CheckDevice()` silently dropped a device whose test
   `CreateMasteringVoice` failed, with no log and no retry.
4. The list was never rescanned, so a device plugged in after startup could not
   appear until the game restarted.

## Fix

All in `src/sound/snd_driver_xaudio2.cpp`:

- **`SD_XAudio2FindDeviceIndex`** resolves the saved endpoint GUID against the
  live `GetDeviceCount`/`GetDeviceDetails` list at every open. The GUID comes
  from the XAudio2 `DeviceID` string (`{0.0.0.00000000}.{guid}`).
- **`SD_SwitchDevice`** opens the live index, logs
  `XAudio2 list moved: '<name>' is now index N (cached M); using the live index`
  when it differs, falls back to the live Windows default (or first live device)
  if the selected GUID is gone, and records the **actual** endpoint GUID for
  `R_CinematicInitSound`. The `active device` line now prints the actual live
  index/name/GUID.
- **`SND_InitMasterVoice`** retries the live XAudio2 device 0 by its real details
  and GUID, not by a cached list entry; `mastering voice ready` prints the actual
  device index/name/GUID.
- **`SD_XAudio2EnumerateDevices`** rescans on every `SD_Init` (i.e. every
  `snd_restart`). The dvar and list are registered only once; later scans update
  the existing enum domains in place (`stringCount`) and remap the selected
  device by GUID, then by (possibly truncated) name, then the default.
- **`SD_XAudio2CheckDevice`** logs the raw XAudio2 count, per-device role/name/GUID,
  `GetDeviceDetails` failures, and both test-voice HRESULTs. A failed test no
  longer removes the device from the list; the open path validates and falls
  back. The test retries at the endpoint's native sample rate.
- An empty scan keeps the previous list for the menu and leaves sound off for
  that restart instead of destroying the list data.

## Validation

Final build: Win32 Release `build\Release\BO1Zombies.exe` **11,562,496 B**,
2026-11-26 21:41:18; `%TEMP%\opencode\task22-build-3.log` exit 0.

### Baseline, final exe (`t22-final`)

Headless `-Client -ClientSound` on `zombie_cod5_prototype`, with
`bo1_clientCommands "8000:snd_restart"`:

```
bo1_snd: XAudio2 reports 5 device(s)
bo1_snd: XAudio2 device 0 role=0xb 'Głośniki (Realtek(R) Audio)' guid {bd589536-...}
bo1_snd: XAudio2 device 4 role=0x4 'Słuchawki (2 – GO:PODCAST)' guid {1ba12087-...}
bo1_snd: active device 1/5 'Głośniki (Steam Streaming Speakers)' XAudio2 index 1 ...
bo1_clientCommands: 8001 ms after CA_ACTIVE; snd_restart
bo1_snd: device list rescanned: 5 device(s)
bo1_snd: active device 1/5 'Głośniki (Steam Streaming Speakers)' XAudio2 index 1 ...
```

The run's `players` config selected Steam; the rescan reopened the same GUID at
index 1. No `Com_ERROR`, assert, Application Error, or Steam install write.

### Index-shift test (the reported bug)

Headless client selected GO (`sd_xa2_device_guid {1ba12087-...}`), which was
**index 4** in the initial list. While it was loaded, the test helper
`setdefault.exe` (temporary, `IPolicyConfig::SetDefaultEndpoint`, console +
multimedia) made GO the default. XAudio2 reordered to GO first, Realtek last:

```
bo1_snd: XAudio2 device 0 role=0xf 'Słuchawki (2 – GO:PODCAST)' guid {1ba12087-...}
bo1_snd: XAudio2 device 4 role=0x0 'Głośniki (Realtek(R) Audio)' guid {bd589536-...}
```

The scheduled `snd_restart` then showed:

```
bo1_snd: device list rescanned: 'Słuchawki (2 – GO:PODCAST)' is now index 0 (was 4)
bo1_snd: active device 0/5 'Słuchawki (2 – GO:PODCAST)' XAudio2 index 0 'Słuchawki (2 – GO:PODCAST)' guid {1ba12087-...}
bo1_snd: mastering voice ready on XAudio2 index 0 'Słuchawki (2 – GO:PODCAST)' guid {1ba12087-...}
```

Without the fix, index 4 (now Realtek) would have been opened while the cached
name still said GO. The default was restored to Realtek (console + multimedia)
after the test; the XAudio2 probe then showed Realtek `role=0xb` first and GO
`role=0x4` last again. Log: `%TEMP%\opencode\t22repo\run-shift2.log`.

Helpers (not committed): `%TEMP%\opencode\xa2probe\xa2probe.exe` (raw XAudio2
enumeration) and `%TEMP%\opencode\xa2probe\setdefault.exe` (default endpoint).

## Follow-up — initial default follows the Windows multimedia role (Task 22b)

**Why:** the first scan only treated a device as the Windows default when its
XAudio2 role was `GlobalDefaultDevice` (`0xF`). Realtek is `0xB`
(console + multimedia + game) and GO:PODCAST is `0x4` (communications), so no
device had `0xF`; `defaultDevice` stayed at list index 0 and the game picked the
first XAudio2 entry. It matched Windows only because XAudio2 happened to list the
default first. A saved in-game `sd_xa2_device_guid` also overrode Windows
silently.

**Change (`src/sound/snd_driver_xaudio2.cpp`, `SD_XAudio2EnumerateDevices`):**

- Track the role bits of every enumerated device and pick the initial default in
  this order: `DefaultMultimediaDevice` (`0x2`, the Windows Settings "Default"),
  `DefaultConsoleDevice` (`0x1`), `GlobalDefaultDevice` (`0xF`),
  `DefaultGameDevice` (`0x8`), then the first device.
- Log the choice with its role, e.g.
  `bo1_snd: Windows default device (multimedia role 0xb): list 0 'Głośniki (Realtek(R) Audio)'`.
- Keep the Windows-default list index and log when a saved in-game selection
  differs: `using saved device 1 'Steam...'; Windows default is 0 'Realtek...'`
  (and the rescan equivalent). The saved selection still wins; this is not the
  "System Default" menu entry from option B.

**Validation (final build `BO1Zombies.exe` 11,564,032 B, 2026-11-26 22:34:45):**

- **Clean profile** (`players\` empty, no `sd_xa2_device_guid`):
  ```
  bo1_snd: Windows default device (multimedia role 0xb): list 0 'Głośniki (Realtek(R) Audio)'
  bo1_snd: active device 0/5 'Głośniki (Realtek(R) Audio)' XAudio2 index 0 ...
  ```
  No `using saved device` line.
- **Saved Steam profile**:
  ```
  bo1_snd: Windows default device (multimedia role 0xb): list 0 'Głośniki (Realtek(R) Audio)'
  bo1_snd: using saved device 1 'Głośniki (Steam Streaming Speakers)'; Windows default is 0 'Głośniki (Realtek(R) Audio)'
  bo1_snd: snd_restart: device 1 'Głośniki (Steam Streaming Speakers)'; restarting SND
  bo1_snd: device list rescanned: 5 device(s)
  bo1_snd: saved device 'Głośniki (Steam Streaming Speakers)' (list 1) overrides the Windows default 'Głośniki (Realtek(R) Audio)' (list 0)
  ```
  `t22b-final` exit 0, no `Com_ERROR`/assert/Application Error, Steam install
  untouched.

The repo's `players\config.cfg` still has the Steam GUID saved; the packaged
copy has the Realtek GUID. Selecting Realtek once in Options -> Sound (or
clearing the saved dvar) makes the repo build use Realtek. A "System Default"
menu entry that follows Windows changes remains option B and is not implemented.

## Limitations

- The menu list refreshes on `snd_restart`, not on a timer. A device plugged in
  while playing appears after the next `snd_restart` (or the level-load apply
  path if a UI change is pending). Issue #1 adds a quiet rescan while
  Options > Sound is open; see `docs/bug-sound-device-hotplug.md`.
- If a scan returns zero devices, the previous list is kept for the menu and
  sound stays off for that restart; the next restart rescan recovers.
- No listening test: the runs are headless with mastering volume 0. The engine's
  actual XAudio2 index/name/GUID and the created mastering voice are the evidence.
- The list is still capped at 16 devices, and the menu still selects by list
  index; only the audio open path is GUID-based.

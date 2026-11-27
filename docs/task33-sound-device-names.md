# Task 33 — Settings > Sound: Unicode device names folded to ASCII

Status: **DONE (2026-11-27)**. A portable, compiled-in Unicode -> ASCII fold is in
`src/qcommon/`; the Windows XAudio2 driver converts `WCHAR` device names to UTF-8
and folds them before they reach the menu. Headless and headed 800x600 runs are
below. No fastfile, font, `SEH_DecodeLetter` or `R_GetCharacterGlyph` change.

## Symptom and root cause

Settings > SOUND showed `S.uchawki (2 . GO:PODCAST)` instead of
`Sluchawki (2 - GO:PODCAST)` (the committed Task 15 screenshot
`docs/shots/task15-audio-device.jpg` shows the dots). On this Polish-locale
machine (`ACP=1250`):

* `SD_XAudio2EnumerateDevices` converted `XAUDIO2_DEVICE_DETAILS.DisplayName` with
  `WideCharToMultiByte(CP_ACP, ...)` (`src/sound/snd_driver_xaudio2.cpp:821` before
  the fix) and `SD_XAudio2DeviceNameA` (`:641`) did the same for every `bo1_snd:`
  log line.
* CP1250 kept `ł` = `0xB3`, `ś` = `0x9C`, `–` = `0x96`, but the retail fonts carry
  ASCII glyphs only. `R_GetCharacterGlyph` (`src/gfx_d3d/r_font.cpp:94-108`)
  binary-searches the glyph list and returns glyph 14 (`.` / letter 46) for any
  letter outside `0x20..0x7F`.
* The text pipeline is not UTF-8: `SEH_DecodeLetter`
  (`src/stringed/stringed_hooks.cpp:649-687`) returns one byte per character for
  non-Asian languages. Feeding UTF-8 straight to the menu would draw two or three
  dots per letter, so the fold has to happen before the menu.

`docs/task15-audio.md` had claimed the dots were only a console-log encoding
artifact. That sentence is corrected in the Task 15 write-up.

## Implementation

All in `bo1zm10`; the install's fastfiles were read-only throughout.

| path | role |
|---|---|
| `tools/gen_str_fold_table.py` | generator + self-test, run once; output committed |
| `src/qcommon/str_fold_table.inc` | generated table, 681 entries, sorted by code point, ASCII comments |
| `src/qcommon/str_fold.h` | `void Str_FoldToAscii(const char *utf8, char *out, int outSize);` |
| `src/qcommon/str_fold.cpp` | UTF-8 decoder + binary search; `?` fallback; always NUL-terminated |
| `cmake_files.cmake:2399-2400` | `qcommon/str_fold.cpp` / `.h` in `SRC_QCOMMON` |
| `src/sound/snd_driver_xaudio2.cpp:14` | `#include <qcommon/str_fold.h>` |
| `src/sound/snd_driver_xaudio2.cpp:636-650` | `SD_XAudio2DeviceNameA`: `CP_UTF8` into a 1024-byte buffer, then fold |
| `src/sound/snd_driver_xaudio2.cpp:827` | enumeration stores the folded name in `sd_xa2_device_names` |

The name path is unchanged otherwise: `SD_XAudio2GetDeviceGUID`, the list order,
`sd_xa2_device_name` / `sd_xa2_device_guid`, `SD_FindListIndexByName`, the menu
Apply copy and the `snd_restart` rescan all still use the same strings. The folded
name is deterministic on every scan, so the saved selection resolves by name.
The table is compiled into the exe: no runtime file, no ICU, no `normaliz.lib`,
no extra import.

### Generator run

`py -3 tools\gen_str_fold_table.py` on 2026-11-27:

* Python **3.15.2** (free-threading build, MSC v.1951, 64-bit), `unicodedata`
  **Unicode 17.0.0**;
* the script self-tests the vectors and exits 1 on a mismatch;
* 681 entries, sorted by code point, unique, zero bytes above `0x7F` in the
  generated file (ASCII-only comments, no MSVC codepage warning, no `/utf-8`).

Self-test result (all pass):

```
Głosniki -> Glosniki
čćđšž ČĆĐŠŽ -> ccdsz CCDSZ
Kopfhörer -> Kopfhorer
Straße -> Strasse
ếộữ -> eou
Ærø -> AEro
Ștefan -> Stefan
Наушники -> ????????
```

A separate throw-away test (`%TEMP%\opencode\t33-foldtest\test.cpp`, compiled with
`cl /W4` against the committed `str_fold.cpp` and `.inc`) also checks the exact
five device strings from Task 15: all 13 cases pass, plus the truncation
(`outSize` includes the NUL) and malformed-UTF-8 (`a\xFFb` -> `a?b`) cases.

## Before / after mapping

The five endpoints on this machine when Task 15 ran (before the fix, Win32
`WideCharToMultiByte(CP_ACP)` + glyph 14, and after the fold):

| index | before (screen) | after (screen) |
|---|---|---|
| 0 | `28E850 (NVIDIA High Definition Audio)` | `28E850 (NVIDIA High Definition Audio)` |
| 1 | `G.o.niki (Steam Streaming Speakers)` | `Glosniki (Steam Streaming Speakers)` |
| 2 | `S.uchawki (2 . GO:PODCAST)` | `Sluchawki (2 - GO:PODCAST)` |
| 3 | `G.o.niki (Nahimic mirroring device)` | `Glosniki (Nahimic mirroring device)` |
| 4 | `G.o.niki (Realtek(R) Audio)` | `Glosniki (Realtek(R) Audio)` |

(`.` is glyph 14; the "before" column is what the retail font draws for the CP1250
bytes, not the `?` the ANSI console prints. `–` U+2013 becomes ASCII `-`.)

At the 2026-11-27 verification time only **three** endpoints were present:
`EA271U (NVIDIA High Definition Audio)` `{6f5a5272-859a-4fe3-8b41-915ed5f53788}`,
`Glosniki (Nahimic mirroring device)` `{600b6832-...}` and
`Glosniki (Steam Streaming Speakers)` `{39e4408b-...}`. The GO:PODCAST headset and
the Realtek endpoint are unplugged/not present (`Get-PnpDevice` `Present=False`),
so the headed screenshot could not show their rows. Their exact translations are
covered by the compiled helper test above and by the Task 15 mapping.

## Headless verification (`tools\headless.ps1 -Client -ClientSound`)

Build: Win32 Release `build\Release\BO1Zombies.exe` **11,607,552 B**,
2026-11-27 14:39:36, banner `BO1 9c35d85-dirty ... Release Win32`;
`%TEMP%\opencode\t33-build-1.log` exit 0, `str_fold.cpp` compiled, no new
compiler warning (only the pre-existing C4359/C4369/C4005/LNK4099 lines).

`%TEMP%\opencode\t33-headless1.log` (boot + `snd_restart`), all `bo1_snd:` device
lines are ASCII-only (0 lines with a byte above `0x7F`):

```
bo1_snd: XAudio2 reports 3 device(s)
bo1_snd: XAudio2 device 0 role=0xf 'EA271U (NVIDIA High Definition Audio)' guid {6f5a5272-...}
bo1_snd: XAudio2 device 1 role=0x0 'Glosniki (Nahimic mirroring device)' guid {600b6832-...}
bo1_snd: XAudio2 device 2 role=0x0 'Glosniki (Steam Streaming Speakers)' guid {39e4408b-...}
bo1_snd: active device 0/3 'EA271U (NVIDIA High Definition Audio)' ...
bo1_snd: device list rescanned: 3 device(s)
bo1_snd: active device 0/3 'EA271U (NVIDIA High Definition Audio)' ...
```

`t33-headless3.log` repeats the Task 15 menu path on the new build
(`bo1_openmenu options_sound`, two `bo1_itemkey ... 123 157`, Apply + popup
confirm) and then a second `snd_restart`:

```
bo1_itemkey: options_sound item 123 key 157 handled 1 dvar 'ui_sd_xa2_device_name'
  'EA271U (NVIDIA High Definition Audio)' -> 'Glosniki (Nahimic mirroring device)'
bo1_itemkey: ... -> 'Glosniki (Steam Streaming Speakers)'
bo1_snd: snd_restart: device 2 'Glosniki (Steam Streaming Speakers)'; restarting SND
bo1_snd: device list rescanned: 3 device(s)
bo1_snd: saved device 'Glosniki (Steam Streaming Speakers)' (list 2) overrides the Windows default ...
bo1_snd: active device 2/3 'Glosniki (Steam Streaming Speakers)' XAudio2 index 2 ... guid {39e4408b-...}
bo1_snd: mastering voice ready on XAudio2 index 2 'Glosniki (Steam Streaming Speakers)' guid {39e4408b-...}
```

Both runs exit 0, no real `Com_ERROR`, no `BO1_HEADLESS ASSERT`, no Application
Error/WerFault; the only matching lines are the six harmless
`snd_assert_on_{enqueue,play,stop} ""` dvar dump lines. The Steam install was not
written.

## Headed 800x600

Reused `%TEMP%\opencode\t31-headed.ps1` (real window on the user's desktop,
SendInput, `PrintWindow`). Steps:
`ESC;DOWN;ENTER;DOWN;DOWN;ENTER` (pause -> Settings -> SOUND), 14 x `DOWN` to the
`SOUND DEVICE` row, then `ENTER` twice to cycle EA271U -> Nahimic -> Steam. Run
`build\run\t33-h4`, banner `BO1Zombies Build 2026-11-27 14:39:22 (9c35d85-dirty)`.

* `docs/shots/task33-sound-device-ascii.jpg` (800x600, 54,318 B; copy in
  `%TEMP%\opencode\t33-sound-device-ascii.jpg`): the SOUND list with
  `SOUND DEVICE` focused and the value **`Glosniki (Steam Streaming Speakers)`** —
  no dots. The Apply button appears because the enum changed.
* Before image: `docs/shots/task15-audio-device.jpg` (unchanged, copy
  `%TEMP%\opencode\t33-before-task15-audio-device.jpg`) shows
  `S.uchawki (2 . GO:PODCAST)`.
* The enum change is exactly the menu path the user takes (`Item_DvarEnum_HandleKey`
  key 157), then ESC discarded it, so the next run started on the saved EA271U
  device again. No `Com_ERROR`/assert; WM_CLOSE exit 0.
* The GO:PODCAST row itself could not be photographed at this time: the headset
  and the Realtek endpoint were not present in Windows/XAudio2 (only three
  devices enumerated). The three visible "after" names and the compiled test of
  all five names cover the fold.

## GUID / rescan result

The saved selection still resolves by name and by GUID after the display strings
changed:

* menu Apply on Steam: name `Glosniki (Steam Streaming Speakers)`, list index 2,
  GUID `{39e4408b-a9b9-419a-9099-9e082c562104}`; the mastering voice was created
  on that same live XAudio2 index 2;
* a second `snd_restart` rescanned the list (`device list rescanned: 3`) and
  reopened the same GUID at the same index; `saved device ... (list 2) overrides
  the Windows default` still appears, so `sd_xa2_device_name` / `Apply` /
  `SD_FindListIndexByName` semantics are unchanged;
* `sd_xa2_device_guid` and `SD_XAudio2GetDeviceGUID` were not modified.

## Alternatives (already measured, not re-litigated)

`WideCharToMultiByte(20127)` best-fit was rejected: Polish/Croatian/Czech/
French/Spanish/Portuguese/Turkish were OK, but `Straße` -> `Stra?e`,
`Ștefan` -> `?tefan`, Vietnamese `ế` -> `?`, `Ærø` -> `Aro`, and the Windows
best-fit tables are approximate and may change between versions.
`NormalizeString(NormalizationKD)` + `normaliz.lib` is Windows-only and would need
a second implementation on Linux. ICU / `iconv//TRANSLIT` is heavy and
non-deterministic across libc. The chosen helper is pure C++, has no OS headers,
and a future Linux sound driver can pass its UTF-8 sink description straight in.

## Limitations

* Non-Latin scripts (Cyrillic, Greek, CJK) still become `?` because the retail
  fonts have no glyphs for them; this is the documented fallback, not a
  regression.
* The fold maps one code point at a time; Unicode letters that only lose
  diacritics under NFKD are covered by the generated table plus the explicit
  entries (Æ, Ø, ł, đ, ...). Letters outside the generated ranges and explicit
  list become `?`.
* The current machine exposed only three endpoints, so the GO:PODCAST and
  Realtek rows are evidenced by the compiled helper test rather than a new
  screenshot.
* The device list is still capped at 16 entries; the menu still selects by list
  index and the audio open path remains GUID-based (Task 22).
* No listening test: the headless runs use mastering volume 0 and the headed run
  only inspected the menu.

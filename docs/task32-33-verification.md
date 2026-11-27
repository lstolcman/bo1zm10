# Task 32 + Task 33 — joint verification on one build

**Status: PASS (2026-11-27).** The player-name row (Task 32) and the ASCII sound-device
names (Task 33) coexist on the current `main` HEAD. No code change was needed and no
task was reopened. One fresh Win32 Release build of `921d4eb`, one headless sound+UI
run, and one headed 800x600 run produced every check below.

## Build facts

| item | value |
|---|---|
| repo / branch | `C:\dev\projects\github\bo1zm10`, `main`, HEAD `921d4eb` = `origin/main` |
| build | `VsDevCmd.bat -arch=x86` (VS 2022 BuildTools), `cmake --build build --config Release -- /p:UseEnv=true` |
| build log | `%TEMP%\opencode\t3233-build-1.log`, exit 0, no errors (only the pre-existing `LNK4099` libvpx PDB warnings) |
| exe | `build\Release\BO1Zombies.exe` **11,607,552 B**, 2026-11-27 14:56:29 |
| SHA-256 | `1AF101A0549E40C6D36963E201BCA76E6B481F4F704DAD56617A915E3AB350A9` |
| banner | `BO1 921d4eb-dirty 2026-11-27T13:56:16Z Release Win32` |
| window title | `BO1Zombies Build 2026-11-27 14:56:16 (921d4eb-dirty)` |

The tree's pre-existing `M COMPILING.md` / `M README.md` (another session) and the
untracked 0-byte `task8*` artifacts were neither modified nor staged.

## Per-check results

| # | check | result | evidence |
|---|---|---|---|
| 1 | build current HEAD | **PASS** | build log exit 0, exe facts above |
| 2 | headless `bo1_snd:` device lines ASCII-only | **PASS** | 18 `bo1_snd:` lines, **0** with a byte > `0x7F` (`t3233-headless1.log`) |
| 3 | headless `bo1_playername` items register | **PASS** | dump lists bar/label/value at `-77`; focus reaches `bo1_player_name` |
| 4 | headed GAME tab: `ENABLE CONSOLE YES` + `PLAYER NAME Player1`, same bar/columns | **PASS** | `docs/shots/task32-33-game-menu.jpg`; label right 505 vs 504, value 544 vs 543, bar 306..518 |
| 5 | headed SOUND tab: ASCII names, no dots | **PASS** | `docs/shots/task32-33-sound.jpg` (`Glosniki (Steam Streaming Speakers)`), plus Nahimic and `Sluchawki (2 - GO:PODCAST)` |
| 6 | no `Com_ERROR` / focus assert / `Application Error`; WM_CLOSE exit 0 | **PASS** | 0 `Com_ERROR:` / 0 `BO1_HEADLESS ASSERT`; 0 Application Error events; harness logged `exitcode=0` |

## Headless first

Harness `%TEMP%\opencode\t3233-headless1.ps1` (Task 33's `t33-headless1.ps1` plus
`+set bo1_playername_dump 1`), run folder `build\run\t3233-headless1`, 800x600,
`fs_mods "kbcoop task8shots task10lobby"`, `bo1_expectedplayers 1`,
`+devmap zombie_cod5_prototype`, `snd_restart` at 8 s, `bo1_openmenu options_game` at
15 s, `bo1_playername_focus` at 17 s, autoquit 45 s.

Log `%TEMP%\opencode\t3233-headless1.log` (895,403 B), exit 0. Device list:

```
bo1_snd: XAudio2 reports 4 device(s)
bo1_snd: XAudio2 device 0 role=0xb 'EA271U (NVIDIA High Definition Audio)' guid {6f5a5272-...}
bo1_snd: XAudio2 device 1 role=0x0 'Glosniki (Steam Streaming Speakers)' guid {39e4408b-...}
bo1_snd: XAudio2 device 2 role=0x0 'Glosniki (Nahimic mirroring device)' guid {600b6832-...}
bo1_snd: XAudio2 device 3 role=0x4 'Sluchawki (2 - GO:PODCAST)' guid {1ba12087-...}
```

The GO:PODCAST endpoint is present again (it was unplugged during Task 33), and its
name also arrives folded. `snd_restart` rescanned to the same four names. The
`bo1_playername_dump` block is unchanged from Task 32:

```
bo1_playername: menu 'options_game' after 'Enable Console' (item 82 dvar 'monkeytoy' y -96):
  inserted 3 items at 83, row y -77 (3 items: bar, label, value)
bo1_playername: 2 'bo1_player_name_label' ... text 'PLAYER NAME' ... right 84.5336
bo1_playername: 3 'bo1_player_name' type 5 dvar 'name' ... alignx 179 mode 8 column 190
bo1_playername_focus: anchor 'options_game_23' next 'bo1_player_name' itemVisible 1
  windowVisible 1 ... dyn 0x10006
```

`Com_ERROR:` 0, `BO1_HEADLESS ASSERT` 0, no Application Error event, Steam install
untouched.

## Headed 800x600 (single run)

Harness `%TEMP%\opencode\t3233-headed.ps1` = the Task 31/32 harness (`t31-headed.ps1`)
with one added line that logs the process exit code after `WM_CLOSE`. Run folder
`build\run\t3233-h6`, real window, real `SendInput` keys, `+set name Player1`.

Steps (all automated): `ESC; DOWN; ENTER; DOWN x4; ENTER` → GAME capture;
`ESC; UP; UP; ENTER` → SOUND capture; `DOWN x14` → `SOUND DEVICE`; `ENTER` three times
to cycle `EA271U` → `Glosniki (Steam Streaming Speakers)` → `Glosniki (Nahimic
mirroring device)` → `Sluchawki (2 - GO:PODCAST)`. Then `WM_CLOSE`.

Frames (`%TEMP%\opencode\t31-frames-t3233-h6\`):

- `t3233-h6_07-08-game.jpg` — copied to `docs/shots/task32-33-game-menu.jpg`
- `t3233-h6_13-14-dev1.jpg` — copied to `docs/shots/task32-33-sound.jpg`
- `t3233-h6_15-16-dev3.jpg` — copied to `docs/shots/task32-33-sound-podcast.jpg`

Ink measured on the committed GAME JPG (same scan bands as Task 32):

| row | label ink | value ink |
|---|---|---|
| stock `ENABLE CONSOLE` | 395..504 | 543..565 (`YES`) |
| new `PLAYER NAME` | 419..505 | 544..586 (`Player1`) |

The value starts one pixel right of `YES`, the label's right edge is one pixel past the
stock label, and the bar ink is 306..518 (Task 32 reported 306..517; JPEG edge). Both
rows share the same bar geometry and column.

The SOUND captures show `Glosniki (Steam Streaming Speakers)`,
`Glosniki (Nahimic mirroring device)` and `Sluchawki (2 - GO:PODCAST)` with no dots and
the Apply button visible after the enum changes.

Run outcome: `console_mp.log` has 0 `Com_ERROR:` and 0 `BO1_HEADLESS ASSERT`; 0
Application Error events in the last 45 minutes; harness logged `exitcode=0`.

## Evidence paths

- JPGs (committed): `docs/shots/task32-33-game-menu.jpg` (36,624 B),
  `docs/shots/task32-33-sound.jpg` (54,331 B),
  `docs/shots/task32-33-sound-podcast.jpg` (53,816 B).
- JPG copies: `%TEMP%\opencode\task32-33-game-menu.jpg`,
  `task32-33-sound.jpg`, `task32-33-sound-podcast.jpg`.
- Logs: `%TEMP%\opencode\t3233-headless1.log`,
  `%TEMP%\opencode\t3233-headless1.out.txt`, `%TEMP%\opencode\t3233-h6.out.txt`,
  `build\run\t3233-h6\main\console_mp.log`.
- Harnesses (temp-only): `%TEMP%\opencode\t3233-headless1.ps1`,
  `%TEMP%\opencode\t3233-headed.ps1`.

## Limitations

- The SOUND tab shows the currently selected device rather than a drop-down list; the
  three ENTER steps cycle through every enumerable endpoint, so each stored name is
  photographed, and the headless log prints all four at once.
- Navigation to the GAME tab and then back to SOUND needed a probe run first
  (`t3233-h1..h4`); only the final `t3233-h6` run is evidence. Those probe runs are
  temp-only and their findings are reflected in the steps above.
- The harmless `snd_assert_on_{enqueue,play,stop} ""` dvar dump lines match the
  harness's generic `ASSERT` regex; they are dvar dumps, not asserts (same as Task 33).
- Device endpoints are machine-dependent; this run saw four, and the Realtek endpoint
  was still not present, so that row's fold remains covered by the Task 33 compiled
  test rather than by a new screenshot.

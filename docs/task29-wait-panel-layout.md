# Task 29 — the "waiting for players to load" header overlaps the panel corner

Status: **DONE (2026-11-27)**. Reported by the user:

> the "waiting for players to load" text overlaps the box corner … the header text sits too
> close to the top border of the panel.

The header now has its own band above the rows: its ink starts **6.5–7.3 virtual units** below the
1.5-unit top border (was **2.1–2.3 units *inside* it**), and the rows are centred in their 16-unit
rows below it. The panel grows from `34 + 16n` to `35 + 16n` virtual units. Name list, Task 28
show/hide logic and the `bo1_waitnames:` list diagnostics are unchanged.

## Root cause

`SCR_DrawWaitNames` (`src/client_mp/cl_scrn_mp.cpp`) drew the header with

```c
UI_DrawText(&scrPlaceView[0], header, ..., -0.5f * headerWidth, top + 15.0f, 2, 2, 0.40f, accent, 3);
```

`UI_DrawText` / `ScrPlace_ApplyRect` map `y` to the *bottom* of the text cell: `DrawText2D`
starts each glyph at `ya + glyph->y0 * yScale` where `ya = y - 0.5*yScale`, i.e. the glyphs are
drawn **upwards** from `y`. The 640x480 virtual font cell is `48 * scale` tall (19.2 vu at 0.40)
and the ink fills `~37 * scale` of it (`~15` vu). So `y = top + 15` put the header's ink at
`[top - 0.8, top + 13.6]` — its top edge 0.8 vu *above* the panel's top edge, 2.3 vu inside the
1.5-unit border. That is the overlap in the screenshots.

The old row placement had the same wrong assumption about the sign (`y = top + 34 + 16i + 8` is a
cell bottom, not a centre), which left a 15.2-vu gap between the header and the first row while
there was no gap above the header.

## Old and new geometry (virtual 640x480 units, `scrPlaceView[0]`)

`panelW = 320`, `rowH = 16`, `n = ` names, `top = -panelH/2` (the panel is centred), `innerW =
panelW - 28 = 292` (unchanged shrink-to-fit width for long names and for the header).

| item | before | after |
|---|---|---|
| panel height `panelH` | `34 + 16n` | `padTop(5) + headerCell(19) + headerGap(5) + 16n + padBottom(6)` = `35 + 16n` |
| header text `y` | `top + 15` | `top + padTop + headerCellH` = `top + 24` |
| header ink band | `[top - 0.8, top + 13.6]` (measured) | `[top + 8.0, top + 22.4]` (measured; 6.5 vu clear under the 1.5-unit border) |
| row `i` text `y` | `top + 34 + 16i + 8` | `rowsTop + 16i + (16 + rowCellH)/2`, `rowsTop = top + 29` → `top + 29 + 16i + 15.5` |
| row `i` ink band | `[top + 28.8 + 16i, top + 37.6 + 16i]` | `[top + 32.4 + 16i, top + 41.4 + 16i]` (centred: 3.4 vu into the row, 3.6 vu above its end) |
| gap header ink → first row ink | 15.2 vu | 9.6 vu |
| last row ink → bottom border | 11.2 vu | 9.6 vu |

Both `headerCellH` and `rowCellH` come from `UI_TextHeight` (`48 * scale`, i.e. 19 and 15), so the
band is a real text cell, not a magic pixel constant; `headerScale` still shrinks to `innerW` for a
longer header (not reached with the current English string).

Pixel effect: at 800x600 (1 vu = 1.25 px) the header ink top is 10 px below the border row instead
of 1 px above it; at 1024x768 (1 vu = 1.6 px) it is 13–14 px below instead of 1 px above.

## Validation

Build: Win32 Release from a `VsDevCmd -arch=x86` prompt,
`cmake --build build --config Release -- /p:UseEnv=true`, exit 0 (logs
`%TEMP%\opencode\task29-build-1.log`, `-3.log`, `-4.log`); `build\Release\BO1Zombies.exe` =
**11,584,512 bytes**, `BO1 6b18cd6-dirty 2026-11-27T…Z Release Win32`.

Every measurement below is a scan of the frame (border rows/columns, yellow header ink, white row
ink) converted to virtual units by the frame's own scale (`width/640`), so 800x600 and 1024x768 are
directly comparable. "clear" = header ink top minus the border top minus the 1.5-unit border;
"bottom" = last row ink bottom to the panel's bottom border.

### Headless first (private desktops, back-buffer `screenshotJpeg` via `bo1_shots`)

The panel is held for the whole run by `bo1_expectedplayers = clients + 1` (the round waits, no
player spawns), which is the Task 14b hold without the removed `bo1_join_freeze_ms` dvar.

| build | list | res | panel h | border top | header ink | **clear** | last row ink | **bottom** |
|---|---|---|---|---|---|---|---|---|
| before | 1 | 800x600 | 49.60 | 215.20 | 214.40–228.80 | **-2.30** | 252.80 | 11.20 |
| before | 2 | 800x600 | 65.60 | 207.20 | 206.40–220.80 | **-2.30** | 260.80 | 11.20 |
| before | 2 | 1024x768 | 66.25 | 206.88 | 206.25–220.63 | **-2.13** | 261.25 | 11.25 |
| before | 10 | 800x600 | 193.60 | 143.20 | 142.40–156.80 | **-2.30** | 324.80 | 11.20 |
| before | 10 | 1024x768 | 193.75 | 143.13 | 142.50–156.88 | **-2.13** | 325.00 | 11.25 |
| after | 1 | 800x600 | 51.20 | 214.40 | 222.40–236.80 | **6.50** | 255.20 | 9.60 |
| after | 2 | 800x600 | 67.20 | 206.40 | 214.40–228.80 | **6.50** | 263.20 | 9.60 |
| after | 2 | 1024x768 | 67.50 | 206.25 | 215.00–229.38 | **7.25** | 263.13 | 10.00 |
| after | 10 | 800x600 | 195.20 | 142.40 | 150.40–164.80 | **6.50** | 327.20 | 9.60 |
| after | 10 | 1024x768 | 195.00 | 142.50 | 150.63–165.00 | **6.63** | 327.50 | 9.38 |

All rows are inside the panel in every case; the header never touches the border after the fix.
The panel height matches `35 + 16n` (51/67/195) within the 1.5-unit border rounding.

Headless runs (all processes exit 0 except where noted; no `Com_ERROR:`/`BO1_HEADLESS ASSERT` in
the 1p/2p runs):

| run | what | logs |
|---|---|---|
| `task29-b1p` | before: dedicated host + 1 client at 800x600 | `%TEMP%\opencode\task29-b1p-{host,c1}.log` |
| `task29-b2p` | before: dedicated host + clients at 800x600 and 1024x768 | `task29-b2p-*` |
| `task29-b10p` | before: dedicated host + 10 clients (800/1024/640) | `task29-b10p-*`; the 800x600 client hung in its fastfile load and was killed (`0xDEAD`), the host logged `Timing out client #0` |
| `task29-b10p800` | before: 10-name list, 9 fillers then the 800x600 capture client alone | `task29-b10p800-*` |
| `task29-a1p` | after: 1 client at 800x600 | `task29-a1p-*` |
| `task29-a2p` | after: 2 clients at 800x600 and 1024x768 | `task29-a2p-*` |
| `task29-a10p800` / `-a10p1024` | after: 10-name list, 9 fillers + one capture client per resolution | `task29-a10p*` |
| `task29-smoke` | final committed build, 1 client at 800x600: `layout panel=320.0x51.0 …` and the old Task 28 hide (`shown fade=1.00` → `hidden hud=1 fade=0.00`) | `task29-smoke-*` |

### Headed (real visible 800x600 and 1024x768 windows, `PrintWindow` bursts)

"Before" is a rebuild of the exact old draw calls (`panelH = 34 + 16n`, header `top + 15`, rows
`top + 34 + 16i + 8`) made for this run; its measured frames match the Task 28 headed JPGs
(`task28-after-client-panel-black.jpg`: header ink top 1 px above the border row). The 10p headed
runs use a real listen host window and 9 headless clients, with the burst starting as soon as the
host's list reaches 10 names.

| build | list | res | role | panel h | header ink | **clear** | last row ink | **bottom** | frame |
|---|---|---|---|---|---|---|---|---|---|
| before | 2 | 800x600 | host | 65.60 | 206.40–220.80 | **-2.30** | 260.80 | 11.20 | `host_0019` |
| before | 2 | 800x600 | client | 65.60 | 206.40–220.80 | **-2.30** | 260.80 | 11.20 | `c1_0019` |
| before | 2 | 1024x768 | host | 66.25 | 206.25–220.63 | **-2.13** | 261.25 | 11.25 | `host_0018` |
| before | 2 | 1024x768 | client | 66.25 | 206.25–220.63 | **-2.13** | 261.25 | 11.25 | `c1_0018` |
| after | 1 | 800x600 | host | 51.20 | 222.40–236.80 | **6.50** | 255.20 | 9.60 | `host_0027` |
| after | 1 | 1024x768 | host | 51.25 | 223.13–237.50 | **7.25** | 255.00 | 10.00 | `host_0026` |
| after | 2 | 800x600 | host | 67.20 | 214.40–228.80 | **6.50** | 263.20 | 9.60 | `host_0018` |
| after | 2 | 800x600 | client | 67.20 | 214.40–228.80 | **6.50** | 263.20 | 9.60 | `c1_0018` |
| after | 2 | 1024x768 | host | 67.50 | 215.00–229.38 | **7.25** | 263.13 | 10.00 | `host_0018` |
| after | 2 | 1024x768 | client | 67.50 | 215.00–229.38 | **7.25** | 263.13 | 10.00 | `c1_0018` |
| after | 10 | 800x600 | host | 195.20 | 150.40–164.80 | **6.50** | 327.20 | 9.60 | `host_0026` |
| after | 10 | 1024x768 | host | 195.00 | 150.63–165.00 | **6.63** | 327.50 | 9.38 | `host_0024` |

Headed runs: `task29-bh2p800`, `task29-bh2p1024` (before, host + visible client), `task29-a1h800`,
`task29-a1h1024`, `task29-ah2p800`, `task29-a2h1024` (after, host + visible client),
`task29-a10h800`, `task29-b10h1024` (after, host + 9 headless clients). Every visible window was
closed with `WM_CLOSE`; the game exited normally. The 1p/2p logs have no `Com_ERROR:`. In the 10p
runs the server logged `EXE_ERR_SERVER_TIMEOUT` for several of the 9 headless clients **after** the
burst (10 concurrent renderers on one GPU; the same load flakiness as Task 28's 10p) — the captured
frames are before that and show all 10 rows.

Committed JPGs (`docs/shots/`):

| file | what |
|---|---|
| `task29-before-1p-800x600.jpg` | before, 1 name, 800x600 (headless back buffer): header ink on the border |
| `task29-before-2p-800x600.jpg` | before, 2 names, 800x600 (headed host window) |
| `task29-before-2p-1024x768.jpg` | before, 2 names, 1024x768 (headed host window) |
| `task29-before-10p-800x600.jpg` | before, 10 names, 800x600 (headless) |
| `task29-before-10p-1024x768.jpg` | before, 10 names, 1024x768 (headless) |
| `task29-after-1p-800x600.jpg` | after, 1 name, 800x600 (headed host window) |
| `task29-after-1p-1024x768.jpg` | after, 1 name, 1024x768 (headed host window) |
| `task29-after-2p-800x600.jpg` | after, 2 names, 800x600 (headed host window) |
| `task29-after-2p-800x600-client.jpg` | after, 2 names, 800x600 (headed client window; byte-identical to the host frame) |
| `task29-after-2p-1024x768.jpg` | after, 2 names, 1024x768 (headed host window) |
| `task29-after-10p-800x600.jpg` | after, 10 names, 800x600 (headed host window) |
| `task29-after-10p-1024x768.jpg` | after, 10 names, 1024x768 (headed host window) |

## Diagnostics

One new line per show / list change (not per frame), next to the existing `shown` line:

```
bo1_waitnames: layout panel=320.0x51.0 top=-25.5 headerY=-1.5 headerH=19.0 rowsTop=3.5 rowStep=16.0 rows=1
```

`top`, `headerY` and `rowsTop` are virtual units relative to the centre of `scrPlaceView[0]`;
`headerY` is the bottom of the header text cell. The `bo1_waitnames:` list, `shown`/`hidden`,
`sv=`, `host`/`client` and `fade=` output from Tasks 14b/28 is unchanged.

## Limitations

* The header string is English and fixed (`waiting for players to load:`); a longer string still
  shrinks to `innerW` but the band is sized from the unscaled 0.40 height, whose `UI_TextHeight` is
  `48 * scale` regardless of the glyphs.
* The rows' text is vertically centred by the nominal text cell (`UI_TextHeight`), not by the ink:
  `Player N` has no descenders, so its ink sits 3.4 vu below the row top and 3.6 vu above the row
  bottom. A name with descenders (`y`, `p`, `g`) uses 1–2 vu of that lower margin; it still stays
  inside the row.
* The panel is 320 vu wide regardless of resolution (unchanged); the clear space scales with the
  resolution (6.5 vu = 8 px at 800x600, 10 px at 1024x768).
* 10 concurrent clients are heavy for one GPU: the 10p headless/headed runs can time out individual
  clients after the capture (documented above); the layout evidence itself is complete at 1/2/10.
* Task 28's hide timing, the name list content and the list diagnostics are untouched; no new dvar
  was added for the screenshots.

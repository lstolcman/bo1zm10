# Windows shows "(Not responding)" during a headed client map load

Status: fixed. The headed client keeps its normal title and the static loading art for the whole map
load; the Windows ghost copy with the "(Not responding)" suffix no longer appears. Issue #11 follow-up
(the load itself no longer wedges; this was the remaining visible message).

## Symptom

During a headed client join the loading screen stays up for ~13 s. For the last ~7 s of the load
Windows replaces the game window with a ghost copy whose title is the normal build title plus
`(Not responding)`, and the close button becomes the "End now" red button. The load then finishes
normally. The window is not actually dead: the main thread is in `CL_InitCGame`, the same ~13 s
blocking load that issue #11 fixed.

Reproduced on this machine with one client joining a dedicated `zombie_cod5_prototype` server
(640x480 windowed, fixed issue #11 switches `bo1_defer_stream2 1`, `bo1_remote_render 0`,
`bo1_loading_video 0`) on the previous build `A8AD33B9` (`b2cba54-dirty 2026-12-03T13:28:00Z`):

- process `Responding` turns `False` at t≈9.0 s;
- a top-level window of class `Ghost`, visible, titled
  `BO1Zombies Build 2026-12-03 13:28:00 (b2cba54-dirty) (Not responding)`, appears at t≈14.5 s;
- the ghost disappears and `Responding` returns `True` at t≈22.0-22.2 s when `CL_InitCGame`
  completes;
- screenshot: `%TEMP%\opencode\t11\ghost-before-5\hung-0.png`.

The probe polled every ~200 ms with `EnumWindows`, `GetWindowText`, `GetClassName`,
`IsWindowVisible`, `IsHungAppWindow` and `GetWindowThreadProcessId`.

## Investigation

This is not the issue #11 driver wait and not a new game lock. The map load intentionally blocks the
window thread while it creates the map resources; the client does not pump the window message queue
during that stretch (`Win_GetEvent` only pumps for a dedicated server, and with `bo1_remote_render 0`
the render thread no longer calls `SCR_UpdateScreen` either). Windows Vista+ considers a foreground
window that has not serviced messages for ~5 s as hung and, after another few seconds, replaces it with
a ghost window so the user can move or close it. The load is healthy, so the message is wrong for this
case.

This is a documented Windows feature: the process can turn it off with
`DisableProcessWindowsGhosting`. Pumping `WM_ACTIVATE`/`WM_SIZE`/`WM_PAINT`/input while the renderer
and cgame are mid-initialization risks re-entrancy and deadlocks, so the fix disables process ghosting
instead.

## Fix

`src/win32/win_main.cpp`, new `Sys_DisableWindowsGhosting()`:

```cpp
HMODULE user32 = GetModuleHandleA("user32.dll");
if ( !user32 )
    user32 = LoadLibraryA("user32.dll");
typedef VOID (WINAPI *DisableProcessWindowsGhosting_t)(VOID);
DisableProcessWindowsGhosting_t disable =
    (DisableProcessWindowsGhosting_t)(void *)GetProcAddress(user32, "DisableProcessWindowsGhosting");
if ( disable )
    disable();
```

`WinMain` calls it once for every non-headless launch, before the game window exists:

```cpp
const bool windowsGhostingDisabled = !s_headless && Sys_DisableWindowsGhosting();
```

and logs the result after `Com_Init`:

```
bo1_ghosting: DisableProcessWindowsGhosting ok (a map load keeps the window instead of the ghost
'not responding' copy)
```

The entry point is resolved dynamically so the executable still starts on systems without it (it is
Vista+). The switch is process-wide and cannot be re-enabled at runtime. It does not change the load
time, rendering or game state; it only stops Windows from replacing the window with the ghost copy.

## Validation

Build `build-dist` Release (x86 VS 2022, `UseEnv=true`, DXSDK), incremental after the source edit, **0
warnings, 0 errors**. `BO1Zombies.exe` 11,400,192 B, SHA-256
`F5FD462A5EFEC4752FC1AC9D4E2F3534D94B7897023E7ACE3FC5D7B7A1F49365`, banner
`e3cc61e-dirty 2026-12-03T14:36:29Z` (the dirty flag is the owner's `.gitignore` plus untracked
`todos/`/`dev/bugs/`, not this fix).

Ghost probe, one headed client, same dedicated server and command line, 3 after-fix runs plus 4
control runs (`ghost-before`, `-2`, `-3`, `-5`; `ghost-before-4` was accidentally staged with the new
build and is discarded):

| build | runs | `Ghost` window | window title during load | load end | log line |
| --- | --- | --- | --- | --- | --- |
| `A8AD33B9` (before) | `ghost-before`, `-2`, `-3`, `-5` | appeared 4/4 | `... (b2cba54-dirty) (Not responding)` from t≈14.5 s | t≈22.0-22.2 s | no `bo1_ghosting` line |
| `F5FD462A` (after) | `ghost-after-1..3` | **0/3** | normal title for the entire load | t≈22.1-22.3 s | `bo1_ghosting: DisableProcessWindowsGhosting ok` |

`IsHungAppWindow` still returns `TRUE` during the load on both builds (the window thread really is
busy); only the visible ghost window is gone. After screenshots:
`%TEMP%\opencode\t11\ghost-after-1\hung-0.png` (normal title, loading art visible);
before: `%TEMP%\opencode\t11\ghost-before-5\hung-0.png` (title plus the not-responding suffix).

Two-client headed regression check on the same build (`t11-g1..g3`, fixed issue #11 switches, 60 s
hold): 3/3 `both=loaded hold=60s ok`, both clients `Responding = True` after the hold, no real
`EXE_TIMEDOUT`, `CL_InitCGame` 12.81-13.02 s, and every one of the six client logs has the
`bo1_ghosting: ... ok` line.

Headless smoke on the same build: `-Client` run `t11-ghost-h2` exit 0x0 after 30 s,
`CL_InitCGame` 6.4 s, 106.8 KB world shot; dedicated run `t11-ghost-d2` exit 0x0 after 14 s,
`Server: zombie_cod5_prototype` (ghosting is skipped for headless, as intended).

## Limitations

- The game window is still busy for ~13 s and the process still reports `Responding = False` during
  the load; the fix suppresses the Windows ghost UI, it does not make the load asynchronous.
- Because ghosting is disabled, a genuinely hung process no longer offers the ghost window's
  "End now" prompt; Task Manager still works. This is the cost of the process-wide switch.
- The switch is process-wide and one-shot; there is no dvar to restore the old behavior.
- The probe checks the top-level window title/class and takes a window screenshot. It does not inspect
  the taskbar thumbnail tooltip; the visible title-bar message and the End Now ghost are gone.

## Files/evidence

- Code: `src/win32/win_main.cpp`.
- Doc: this file.
- Probe outputs: `%TEMP%\opencode\t11\ghost-before*.out`, `ghost-after-*.out`,
  `ghost-twoclient.out`, `ghost-h2.out.txt`, `ghost-d2.out.txt`.
- Screenshots: `%TEMP%\opencode\t11\ghost-before-5\hung-0.png`,
  `%TEMP%\opencode\t11\ghost-after-1\hung-0.png`.
- Two-client logs: `%TEMP%\opencode\t6-run\t11-g1..g3`.

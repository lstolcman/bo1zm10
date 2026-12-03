# Issue #11: headed client load wedges inside nvd3dum

Status: fixed game-side. The live loading screen is no longer drawn/presented during a map load, so the
render thread cannot enter the NVIDIA user-mode-driver wait that froze the join. The loading screen stays on
the last art frame. The driver wait itself is not fixed; a report to NVIDIA remains.

## Symptom

A headed client joins a dedicated `zombie_cod5_prototype` server, the window shows "Not responding", and the
client log stops around the map load. The server drops the client with `Timing out client #N(...), state was
4` / `EXE_TIMEDOUT`. The other client keeps rendering.

Reproduced on this machine with the existing two-client harness (`%TEMP%\opencode\t6-hang.ps1`, dedicated
server, `bo1_roundminplayers 2`, late join, 640x480, one client loaded first):

| run | attempt | result | last client log lines |
| --- | --- | --- | --- |
| `t11-q1` | 1 | client2 stalled | `Error: Could not load material "headicon_american"` |
| `t11-r1` | 2 | both loaded | (control) |
| `t11-r2` | 3 | client2 stalled | `vertex stream 2: needs 150620 bytes`, `Unlock_Bink_textures2: LockRect skipped ...` |
| `t11-r3` | 4 | client1 stalled | same `vertex stream 2: needs 150620 bytes` ending |
| `t11-r4` | 5 | client2 stalled | `Error: Could not load material "headicon_american"` |

4 stalls in 5 loads. The log froze (818,032 B in `t11-q1`, 814,830 B in the fix2 run below) and the process
answered `Responding = False`. This is the same window the issue documented at 1 stall in 2-4 loads.

## What the stack actually is

Commit `b2cba54` (#6) removed three game-side lock cycles around the load. The remaining stall is not a game
lock. Frida (REA `instrument_with_frida`, accurate backtrace, `BO1Zombies.exe` RVAs resolved with
`llvm-symbolizer` against the matching PDB) on a stalled client of the fixed build with the *old* switches
(`bo1_remote_render 1`, `bo1_loading_video 1`, `bo1_defer_stream2 1`, run `t11-fix2`, PID 29584):

```
render thread  (PC ntdll!NtWaitForSingleObject)
  RB_SwapBuffers              <- Present
  RB_EndFrame
  R_IssueRenderCommands
  SCR_UpdateFrame
  SCR_UpdateScreen
  RB_RenderThread
  Sys_ThreadMain
main thread
  RB_Resource_Flush           <- waits for the render thread to process the resource queue
  DB_EnumXAssets
  CG_Init
  CL_InitCGame
worker thread
  RB_Resource_Flush
  R_Cinematic_Advance
  R_Cinematic_UpdateFrame_Core
  jqWorkerLoop
```

The render thread waits in `Present` (`RB_SwapBuffers`) and the loading thread waits in
`RB_Resource_Flush`; ten `nvd3dum` helper threads sit in `nvd3dum+0x14fb102`, `+0x14d0a59` and `+0x16123d4`.
The GPU queue is empty and no game critical section is involved. That matches the GPUView reading in the
issue: the UMD stopped submitting and never signalled its own waiters.

So deferring only the stream2 create is not enough. `bo1_defer_stream2 1` alone (fix2) moved the stream2
create to the render thread and the client still wedged later in `Present`.

## Fix

Four changes:

1. `bo1_remote_render` default `1 -> 0` (`src/qcommon/common.cpp`). During a map load the render thread no
   longer calls `SCR_UpdateScreen` in the remote update loop, so it never enters `Present`/`RB_SwapBuffers`
   while the loading thread creates device resources. The last presented frame is the loading art; it stays
   on screen (verified with a screenshot during a load: the comic loading art and tip are visible, not
   black). `1` is the old live loading screen and still reproduces the stall (fix2 above).
2. `bo1_loading_video` default `1 -> 0`. The Bink decode/upload path (`R_Cinematic_Advance`,
   `Unlock_Bink_textures2`) was in the same driver wait (issue stack) and would keep touching the device
   invisibly while no present happens. `0` keeps the still loading art. `1` restores the video.
3. `bo1_defer_stream2` (new, default 1, `src/gfx_d3d/r_vertexstream2.cpp` + `rb_resource.cpp`). A
   `R_VertexStream2_Init` call from a non-render thread parks the requested size and returns; the render
   thread creates and zero-fills the buffer in `R_VertexStream2_ProcessPending()`, called at the top of
   `RB_Resource_Update_Internal` before the resource lock. `0` is the old loading-thread
   `CreateVertexBuffer` + `Lock` and is the A/B control. Logs:
   `bo1_stream2: defer create size=150620 (allocated=0, the render thread creates it)` and
   `bo1_stream2: deferred create size=150620 on the render thread`.
4. `sys_cmdline` 1024 -> 8192 bytes (`src/win32/win_main.cpp`). Found while reproducing: the headed harness
   line is 1155 characters, `I_strncpyz(sys_cmdline, lpCmdLine, 1024)` cut the tail, and the cut fell on
   `+wait 300 +connect 127.0.0.1:3191`. The client then looped on `Updating dvars from profile 0` /
   `Profile 0 not initialized yet` for 180 s with `0` `getchallenge` on the server; it was not the driver
   stall. With the full line, `127.0.0.1:3191 resolved to 127.0.0.1:3191` and `sm_enable 0` (the last
   quality `+set`) both appear. `tools/headless.ps1` keeps its conservative 900-character guard and its
   comment now names 8192.

## Verification

Build: `build-dist` Release (x86 VS 2022, `UseEnv=true`, DXSDK), incremental after the source edits.
`BO1Zombies.exe` 11,399,680 B, SHA-256
`A8AD33B96001ABABF139C46AB8FBFB823DB04C9CECE656399AFE271C0F1B2C56`, banner
`BO1 b2cba54-dirty 2026-12-03T12:28:00Z Release Win32`. The `-dirty` flag is the owner's modified
`.gitignore` plus the untracked `todos/`/`dev/bugs/` files; `git diff` of the source is this fix only.

Headed, two-client dedicated loads, the fixed switches `-DeferStream2 -NoRemoteRender -NoLoadVideo`
(`bo1_defer_stream2 1`, `bo1_remote_render 0`, `bo1_loading_video 0`), full quality command line:
runs `t11-f1` .. `t11-f10`, **10/10** `both=loaded hold=60s ok`, both clients `Responding = True` after
the 60 s hold, no `Timing out client`/`EXE_TIMEDOUT` (the single `EXE_TIMEDOUT` line in each server log is
`Redundant asset: 'localize','EXE_TIMEDOUT'`, not a timeout). `CL_InitCGame` 12.8-13.2 s; every client log
has both `bo1_stream2` lines. The 10 runs follow the 4 pre-fix stalls above on the same machine/driver.

Headed control on the same fixed build with the old switches (fix2): still stalled in `Present` (stack
above). So the 10/10 is the `bo1_remote_render 0` behavior, not a build artifact.

Headless (`tools/headless.ps1 -Zombies -Client -ClientMode 640x480`, 30 s autoquit, back-buffer shot at
25 s, `-ThreadDumpMs 20000`):

| runs | switches | result |
| --- | --- | --- |
| `build\run\t11-h1`, `t11-fix-h2`, `t11-fix-h3` | defer 1, remote 0, video 0 | exit 0, `CL_InitCGame` 6.57-6.58 s, defer+process lines, shots 106,586-106,894 B, 0 `nvd3dum` lines in the 20 s thread dump |
| `build\run\t11-ctl-h1`..`h3` | defer 0, remote 1, video 1 | exit 0, `CL_InitCGame` 6.58 s, no defer lines, shots 106,623-106,776 B, 0 stalls |

The headless client path does not present, so it does not reproduce the stall (as the issue said); the
headless runs prove the deferral path works and the map still renders (shot
`build\run\t11-h1\main\screenshots\bo1_25000.jpg` is the Nacht starting room, sampled mean RGB 51.6).

Dedicated headless (no renderer, deferral correctly skipped because `dx.device` is null):
`build\run\t11-d1`..`d3`, `+devmap zombie_cod5_prototype`, `bo1_autoquit 20000`: 3/3 exit 0,
`Server: zombie_cod5_prototype`, 22 s each.

## Limitations

- The loading screen during a load is now a **static** frame (art + tip + `MENU_INTEL`/`LOADING...`); the
  Bink video and the animated loading screen are gone by default. `bo1_remote_render 1` +
  `bo1_loading_video 1` restore them, but the stall returns (fix2).
- The root cause is the NVIDIA UMD wait; the game only avoids the call pattern. A driver report with the
  ETL/stack is still the real fix. `nvidia-smi` here is still 610.88; the "new driver" test in the issue
  was not possible.
- The external confirmations from the issue (NVIDIA Control Panel threaded optimization off, DXVK
  `d3d9.dll`) were not run; the game-side fix makes them unnecessary for the join path, but they remain
  useful evidence for the driver report.
- The stall is intermittent. 10/10 after 4/5 before is strong evidence but not a proof of zero
  probability. The headed 60 s watch checks process responsiveness and log growth; it does not take a
  per-thread stack (WinDbg's single MCP instance is attached to the previous dead PID and secure mode
  blocks `.attach`/`.detach`). The headless 20 s `-ThreadDumpMs` dumps are stack-level and show no
  `nvd3dum` waiter after the fix.
- `bo1_remote_render 0` freezes the last frame for any load, including a mid-game map change. The last
  frame there is the previous view or the game-over screen, not black, but it is static.

## Evidence and files

- Code: `src/qcommon/common.cpp`, `src/gfx_d3d/r_vertexstream2.cpp`, `src/gfx_d3d/r_vertexstream2.h`,
  `src/gfx_d3d/rb_resource.cpp`, `src/win32/win_main.cpp`, `tools/headless.ps1`.
- Repro/result records: `%TEMP%\opencode\t11\repro-headed-*.txt`, `fix-headed-1..10.txt`,
  `repro-loop.out`, `fix-loop.out`, `headless-loop.out`, `dedicated-1..3.out.txt`, `h1.out.txt`,
  `fix-h2/h3.out.txt`, `ctl-h1..h3.out.txt`.
- Client/server logs: `%TEMP%\opencode\t6-run\t11-*`; headless logs and screenshots
  `build\run\t11-{h1,fix-h2,fix-h3,ctl-h1..h3,d1..d3}`.
- Frida observation: REA evidence `ev_460838001f2e9082ead53c51bd1fa77048a3c17a87a0c6e7b8d4aa7d8b7e828b`
  (session `30398de0-5c10-435c-8b92-9c589f72ef27`), PID 29584.

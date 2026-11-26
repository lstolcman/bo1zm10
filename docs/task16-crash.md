# Task 16 — client-load `0xC0000005` crash (Bink texture unlock)

Status: **DONE (2026-11-26)**. The `0xC0000005` root cause and fix are in sections 1-7. The
remaining headless pure-client flake (`Timing out client ... state was 4`) was a
D3D9Ex **Present/device-lock stall** on the headless client's private desktop,
not the VCRUNTIME crash; its root cause and fix are in section 8. Post-fix
acceptance: **10 consecutive 10-player loads, 10/10 every time, zero
`Timing out client`/crash/assert**, plus clean 6- and 8-player runs and a late
join.

## 1. Crash signature

The exact old log line (`%TEMP%\opencode\task8-dry6-222425-c4.log:18286`):

```
vertex stream 2: vertex buffer allocate ok
BO1_HEADLESS CRASH: exception 0xC0000005 at 0x6AA7ECE3 (VCRUNTIME140.dll+0xECE3), thread 10536
```

`build\Release\vcruntime140.dll` is the local **32-bit** CRT (91,216 bytes), not the
64-bit `System32` copy. `rz-bin` reports `memcpy` at RVA `0xE860`, size 1,396 bytes,
so `+0xECE3` is inside `memcpy` and disassembles to:

```
0x1000ECE3   movdqa xmmword [edi], xmm0        ; store to [EDI]
```

The Windows Error Reporting dump records `EXCEPTION_ACCESS_VIOLATION`,
`ExceptionInformation = [1, 0]`. The first parameter is `1` = **write**, the second is
the fault address `0`. This is a **write to NULL**, not a read from a NULL source.

Crash-time registers (from dump `BO1Zombies.exe.16428.dmp`):

```
EAX=00000000 EBX=00000500 ECX=00000000 EDX=0000000A
ESI=40490000 EDI=00000000 EIP=6A9DECE3 ESP=0FF2FE38 EBP=0FF2FE78
```

`EBX=0x500` (1280, Y-plane width), `EDX=0x0A` (uninitialised `lr.pBits`),
`ECX=0` (uninitialised `lr.Pitch`), `ESI=0x40490000` (the valid Y-plane source).
The `cinematicGlob.binkTextureSet` at `0x028C4D30` was valid at dump time:
`TotalFrames=2`, Y 1280x720, `FrameNum=1`,
`Frames[1].YPlane.Buffer=0x40490000`, `tex_draw.Ytexture=0x3D0D06E0`. The source
was valid; the **destination** was the uninitialised stack value.

## 2. Crash-filter fix (Step 1)

`src/win32/win_main.cpp` (`Sys_HeadlessExceptionFilter`, normal launches call it
through `Sys_LoggingExceptionFilter`):

- The old stack scan was gated by `module == GetModuleHandleA(NULL)`, so a fault in
  `VCRUNTIME140.dll` produced **no** `BO1_HEADLESS STACK`/`FRAMES` lines.
- It now always scans the **exe** module range (`GetModuleHandleA(NULL)`,
  `base .. base + SizeOfImage`) while the crash line still names the real faulting
  module and offset. `Esp` scan (`IsBadReadPtr`, 2,048 dwords, 40 exe returns) and
  the `Ebp` chain are unchanged.
- A `static volatile LONG s_inExceptionFilter` guard makes a fault inside the filter
  return `EXCEPTION_CONTINUE_SEARCH` instead of re-entering it. No allocation, no
  new dereference; the filter still returns `EXCEPTION_CONTINUE_SEARCH` so WER
  records Application Error 1000.

`tools\headless.ps1` already symbolizes `STACK`/`FRAMES` with
`llvm-symbolizer --relative-address`. No new crash occurred after this change, so the
new lines were validated offline against the old WER dumps (same `Esp`/`Ebp` values
the filter reads); the stack below is that reconstruction.

## 3. Symbolized stack / caller of the memcpy

The newest matching dump (`BO1Zombies.exe.16428.dmp`, 2026-11-26 12:17:49,
`build\run\t13-t19-10p-b-c3`, exe 11,490,816 B 12:16:55) has the exact same signature.
Its EBP chain, symbolized with that run's PDB, is:

```
+0x49A843  Unlock_Bink_textures2(IDirect3DDevice9 *, BINKTEXTURESET *)
+0x49A9FB  Unlock_Bink_textures_Callback(void)
+0x5466B2  RB_Resource_Update(int)
+0x52E39E  RB_RenderThread(unsigned int)
+0x64A7C7  Sys_ThreadMain(void *)
```

The return address next to the faulting `memcpy` is `+0x49A843`, the instruction after
the **strided Y-plane copy** in `Unlock_Bink_textures2` (`src/gfx_d3d/r_cinematic.cpp`,
pre-fix lines 165-177):

```cpp
set_textures->tex_draw.Ytexture->LockRect(0, &lr, 0, 0x2000u);   // 165: HRESULT ignored
...
if (lr.Pitch == srcWidth) { ... }
else
    for (i = 0; i < srcHeight; ++i)
        memcpy(&dstBits[lr.Pitch * i], &srcBits[srcWidth * i], srcWidth); // 177
```

The disassembly confirms the arguments at the call: destination in EAX
(`EDX + i*ECX`), source in EDI (`Frames[FrameNum].YPlane.Buffer`), size in EBX
(1280). With `lr.Pitch=0` the code takes the strided path, and `EDX=0x0A` makes the
first 16-byte store land at a near-null address. The Release PDB carries public
function names only (`??:0:0`), so the source line numbers above are from the source,
not the symbolizer.

## 4. Root cause

`Unlock_Bink_textures2` uses `_D3DLOCKED_RECT lr;` **uninitialised** and ignores the
`IDirect3DTexture9::LockRect` return value. When the lock fails (the D3D device is
lost/resetting during a map load), `lr.pBits`/`lr.Pitch` keep whatever was on the
stack (in the dumps: `0`, `5` or `0xA`, pitch `0`). The strided plane copy then writes
through that garbage pointer and the process dies in the CRT `memcpy`. The copy is
queued by `R_Cinematic_Advance` (`r_cinematic.cpp:823`) and run on the render thread
by `RB_Resource_Update_Internal` (`rb_resource.cpp:345-346`); the callback is the
`Unlock_Bink_textures_Callback` thunk (`r_cinematic.cpp:230-233`).

Six WER dumps show the same crash in six different runs/builds (all write-to-0 in the
local `VCRUNTIME140.dll+0xECE3`):

| dump | crash time | run folder | EBX (plane width) |
|---|---|---|---|
| `BO1Zombies.exe.20308.dmp` | 2026-11-25 23:53:33 | `build\run\t8c3` | 0x500 |
| `BO1Zombies.exe.14636.dmp` | 2026-11-26 01:24:16 | `build\run\t9c3` | 0x500 |
| `BO1Zombies.exe.2520.dmp`  | 2026-11-26 01:38:15 | `build\run\t9c7` | 0x500 |
| `BO1Zombies.exe.18576.dmp` | 2026-11-26 04:20:46 | `build\run\t11-t11-late-d-c6` | 0x500 |
| `BO1Zombies.exe.16716.dmp` | 2026-11-26 06:06:05 | `build\run\t11b-ten-060536-c1` | 0x280 |
| `BO1Zombies.exe.16428.dmp` | 2026-11-26 12:17:49 | `build\run\t13-t19-10p-b-c3` | 0x500 |

The other dumps in `%LOCALAPPDATA%\CrashDumps` are a different failure: one
`xaudio2_7.dll+0x3DA72` shutdown crash and three `EXCEPTION_BREAKPOINT` dumps
(asserts). They are not this task.

## 5. Fix

`src/gfx_d3d/r_cinematic.cpp:143-190`: a small helper now guards every Bink plane:

```cpp
static void R_Cinematic_UnlockBinkPlane(IDirect3DTexture9 *texture, const BINKPLANE *plane,
                                        int width, int height)
{
    _D3DLOCKED_RECT lr;
    HRESULT hr;
    if (!texture || !plane || !plane->Buffer || width <= 0 || height <= 0) return;
    memset(&lr, 0, sizeof(lr));
    hr = texture->LockRect(0, &lr, 0, 0x2000u);
    if (hr < 0 || !lr.pBits) {
        /* one Com_PrintWarning(8, "Unlock_Bink_textures2: LockRect failed (0x%08X); skipping ...") */
        return;
    }
    ... copy (contiguous or strided) ...
    texture->UnlockRect(0);       // only after a successful lock
}
```

All four planes (Y, cR, cB, optional A) use it. The one-time warning is deliberate:
it proves the lost-lock path was taken without flooding the log. When the locks
succeed, the copy is byte-for-byte the old path.

`src/win32/win_main.cpp:240-300` carries the filter change above (the diagnostic is
kept for Task 16b).

Build: incremental Win32 Release, exit 0 (`%TEMP%\opencode\t16-build-2.log`);
`build\Release\BO1Zombies.exe` **11,490,304 B**, 2026-11-26 13:50:53.

## 6. Verification

Pre-fix: six Bink crash dumps (above) plus `task8-dry6-222425-c4.log`; the crash
was intermittent at 6/8/10 players. Post-fix stress (all sequential, no parallel
game runs):

| run | players | result | `Timing out client` | `0xC0000005` |
|---|---|---|---|---|
| `t16-10p-fix-a` | 10 | 9/10, Player 8 headless asset wait | 1 | 0 |
| `t16-10p-dump-a` | 10 | 9/10, Player 8, watchdog restart | 1 | 0 |
| `t16-10p-dump-b` | 10 | **10/10 clean** | 0 | 0 |
| `t16-10p-dump-c` | 10 | 9/10, Player 5 headless asset wait | 1 | 0 |
| `t16-6p-a` | 6 | 6/6 clean | 0 | 0 |
| `t16-6p-b` | 6 | 5/6, Player 5 headless asset wait | 1 | 0 |
| `t16-6p-c` | 6 | 6/6 clean | 0 | 0 |
| `t16-6p-d` | 6 | 6/6 clean | 0 | 0 |
| `t16-8p-a` | 8 | **8/8 clean** | 0 | 0 |

That is 72 post-fix client loads (40 at 10p + 24 at 6p + 8 at 8p), **zero
`BO1_HEADLESS CRASH`, zero `0xC0000005`, zero Application Error 1000, zero
`BO1_HEADLESS ASSERT`, zero `Com_ERROR:`** in the clients. Four runs lost one
client to the known headless asset wait; the server
timed that client out and continued with the rest (no server deadlock). The stalled
client's thread dump (`build\run\t13-t16-10p-dump-c-c5\main\bo1_threads.log`) shows
the main thread in `DB_FindXAssetHeader`/`CG_Init` with
`bo1_headless: main thread waits ... remote screen update -1`, the render thread in
`RB_SwapBuffers`, and the cinematic worker in `RB_Resource_Flush`: the headless
asset-wait artifact called out in the task, not the VCRUNTIME crash.

Clean evidence: `docs/shots/task16-10p-clean-load.jpg` — **800x600, 130,900 B**,
from `t16-10p-dump-b`; all ten rows Player 1..Player 10, 3000 points, pings
22/12/29/42/16/11/41/12/10/11.

## 7. Limitations / what remains

- **Resolved 2026-11-26 by section 8:** the literal acceptance is met (10
  consecutive 10-player loads, 10/10 every time, zero timeouts). The "remaining
  flake" described here was a headless D3D9Ex Present/device-lock stall, not the
  asset wait it looked like; section 8 has the measured root cause and the fix.
- The remaining flake was **headless-harness specific**: a pure client blocked in
  the asset wait while the server was already in round 1; a headed/real client
  does not use that `remote screen update` path. It was not the `0xC0000005`
  crash. Section 8.2 shows the actual blocker was `Present` on the headless
  9Ex swap chain, which the main thread then waited on through DBHASH or the D3D
  device lock.
- The crash fix is defensive: if `LockRect` fails for any reason (lost/reset device,
  invalid texture), the plane upload is skipped. It does not reset the device or
  change the lost-device loop; a client whose device stays lost can still stall.
- The Release PDB has no line information (`??:0:0`); function names come from the
  PDB, line numbers from the source. The matching dump exe/PDB are preserved in
  `build\run\t13-t19-10p-b-c3`.
- WER LocalDumps was already active (`%LOCALAPPDATA%\CrashDumps`); no registry key
  was created or changed by this task. The old `task8-dry6-222425-c4.log` predates
  the filter change and has no stack lines.
- The separate `xaudio2_7.dll+0x3DA72` shutdown crash and the `__debugbreak` assert
  dumps are out of scope (Task 16b/other).

## 8. Remaining flake — headless D3D9Ex `Present` device stall (fixed 2026-11-26)

Task 16 is **DONE**. The crash in sections 1-7 stayed fixed (no `0xC0000005`
after `78bef4b`), but the headless pure-client load still lost one client now and
then with `Timing out client #N(Player X), state was 4` (or 5). It looked like the
headless asset wait because the main thread was in `DB_FindXAssetHeader` and the
database thread was idle, but the measured blocker was the **headless client's
Direct3D 9Ex `Present`** on its private desktop: it blocked inside the driver, and
the client's own main thread then blocked behind it.

### 8.1 Symptom and conditions

- Dedicated host + pure clients (`+set bo1_pureclient 1`), map
  `zombie_cod5_prototype`, 6/8/10 players, loopback.
- One client stops during its map load; its last log lines are around
  `LOADING... game media` (`CG_Init`) or `vertex stream 2: needs 150620 bytes`
  (`R_LoadWorld`). The process stays alive, never reaches `CA_ACTIVE`, and the
  server later logs `Timing out client` / `EXE_TIMEDOUT`.
- Intermittent: reproduced on Players 1, 2, 5, 6 and 10 in different runs; the
  same build and harness pass most runs. Load times vary (the map zone 6-10 s).
- It is headless-only in practice: a headed/real client keeps a visible window and
  does not use the private-desktop 9Ex swap chain.

### 8.2 Measured root cause

Headless clients run on the private desktop `WinSta0\bo1_headless` with a
Direct3D 9Ex device (`R_PreCreateWindow`, `src/gfx_d3d/r_init.cpp`). `Present`
there can block inside `nvwgf2um`/ntdll instead of returning
`S_PRESENT_OCCLUDED`. The render thread is inside the remote-screen-update branch
of `RB_RenderThread`, which holds `CRITSECT_DBHASH` while it calls
`SCR_UpdateScreen` (`src/gfx_d3d/rb_backend.cpp:5875-5914`). While `Present`
blocks, everything behind it stops:

- The main thread can be in `DB_FindXAssetHeader` waiting for `CRITSECT_DBHASH`
  (the thread dump shows `dbhash owner <render tid>(Backend) rec 1`).
- Or the main thread is in `R_LoadWorld` -> `R_VertexStream2_Init` ->
  `IDirect3DDevice9::CreateVertexBuffer`, waiting for the same device lock.
- Or the main thread holds `CRITSECT_DBHASH` in `DB_EnumXAssets` and waits for
  the resource queue lock (`RB_Resource_CallbackParam`) that the render thread
  holds while its Bink plane `LockRect` is stuck in the same device.

Measured thread dumps (headless, `bo1_threaddump 45000`, two dumps per client):

| run | failing client | main thread | render thread | `dbhash` owner |
|---|---|---|---|---|
| `t13-t16-10p-dump-c-c5` | Player 5 | `DB_FindXAssetHeader` -> `EnterCriticalSection` | `RB_SwapBuffers` | (not measured; old build) |
| `t13-t16-diag-p-c6` | Player 6 | `R_AllocDynamicVertexBuffer` <- `R_LoadWorld` <- `CG_Init` | `Unlock_Bink_textures2` -> `LockRect` (holds resource lock) | Main (rec 1) |
| `t13-t16-fix-a-c2` | Player 2 | `R_AllocDynamicVertexBuffer` <- `R_LoadWorld` | `RB_SwapBuffers` (Present) | 0 |
| `t13-t16-fix-b-c10` | Player 10 | `R_VertexStream2_Init` -> `CreateVertexBuffer` | `RB_SwapBuffers` (Present, inside `SCR_UpdateScreen`) | Backend (rec 1) |

The frames above come from `llvm-symbolizer` on the matching build's PDB; the full
raw dumps are in `build\run\t13-t16-diag-p-c6\main\bo1_threads.log`,
`...\t13-t16-fix-a-c2\main\bo1_threads.log` and
`...\t13-t16-fix-b-c10\main\bo1_threads.log` (the `BO1_HEADLESS LOCKS` line was
added for this diagnosis and is kept).

The old `0xC0000005` crash was the same device stress seen from the Bink side: the
failed `LockRect` left `_D3DLOCKED_RECT` uninitialised. The guard in section 5
fixed the crash, not the block.

### 8.3 What did not fix it (kept as evidence)

- **Polling `TryEnterCriticalSection` for the main thread's DBHASH wait** made 11
  consecutive runs clean (`t16-diag-a..k`) but is not a root-cause fix and was
  reverted; it only hides a lock convoy.
- **`D3DLOCK_DONOTWAIT` for the Bink plane locks alone** (`t16-fix-a`, Player 2)
  still timed out: the block was in `Present`, not in the plane lock.
- **Skipping the loading video on headless clients alone** (`t16-fix-b`, Player
  10) still timed out: `Present` still blocked. The video is still skipped for
  headless clients because it is invisible and is the original Bink crash path,
  but it was not the fix.

### 8.4 Fix (all changes are headless-only; headed clients keep retail behaviour)

1. **Do not `Present` on a headless client** — `RB_SwapBuffers`,
   `src/gfx_d3d/rb_backend.cpp:5243-5256`. A headless client has no window that
   can show a frame, and its screenshots read the back buffer directly
   (`r_screenshot.cpp`: `GetBackBuffer`/`GetRenderTargetData`). Skipping
   `Present` removes the blocking driver call; the frame is still rendered and
   the back buffer still holds it. This is **the fix**: with it, the 10-player
   series passed 10/10 ten times in a row.
2. **No loading video on a headless client** — `Com_StartMapLoadCinematic`,
   `src/qcommon/common.cpp:2956-2975`. Headless keeps the still loading art. The
   video is invisible and its Bink plane uploads are the path that produced the
   original `0xC0000005`; this is defence in depth, not the Present fix.
3. **Non-blocking Bink plane lock on headless** — `R_Cinematic_UnlockBinkPlane`,
   `src/gfx_d3d/r_cinematic.cpp:151-183`: `D3DLOCK_DISCARD |
   D3DLOCK_DONOTWAIT`; a failed/would-block lock skips the plane and logs one
   `bo1_headless: Bink plane LockRect skipped after ...` line. Headed keeps
   `D3DLOCK_DISCARD` only.
4. **Headless diagnostics** (kept, low noise):
   - `DB_FindXAssetHeader`: `Sys_IsDatabaseReady/2`, loading/zone counts,
     DB-reorder init, `g_databaseStopServer`, the DB thread phase and zone, the
     server phase, the four thread ids and the `CRITSECT_DBHASH` owner/recursion,
     once a wait exceeds **10 s** and then every 10 s (`db_registry.cpp:1329-1350,
     1470-1481`).
   - `Sys_DatabaseCompleted`: a timed wait that says every 2 s if the database
     thread is still waiting for `serverCompletedEvent` (`threads.cpp:593-614`).
   - The thread-dump header now prints `BO1_HEADLESS LOCKS dbhash owner ...`
     (`win_main.cpp:433-450`), so a blocked `EnterCriticalSection` is identifiable
     even before the main thread reaches its own wait log.
   - DB/server thread phase globals (`db_registry.cpp:4122,4195`;
     `sv_main_mp.cpp:1247-1252`) and read-only critical-section owner accessors
     (`win_common.cpp:381-405`).

### 8.5 Validation (final build)

Build: incremental Win32 Release, MSVC 19.44.35230.0, exit 0
(`%TEMP%\opencode\t16-final-build-2.log`). Fix commit **`e559c71`**.
`build\Release\BO1Zombies.exe`
**11,556,864 B**, 2026-11-26 19:55:12, SHA-256
`4BFD2F5BC0BE4EF97238524D882AF1933B574AD3AF7FF653CD5656B899894FC4`; PDB
13,692,928 B. The exe reports `BO1 5b1f80d-dirty ...` because the fix was still
uncommitted when it was built.

**10 consecutive 10-player loads** (same build and harness, `t16-accept-1..10`,
100 s host, per-slot `fs_h`, thread dumps at 45 s):

| run | round 1 | CA_ACTIVE | `Timing out client` | Com_ERROR/assert/0xC0000005 | wait >10 s |
|---|---|---|---|---|---|
| `t16-accept-1` | 10 | yes | 0 | 0 | 0 |
| `t16-accept-2` | 10 | yes | 0 | 0 | 0 |
| `t16-accept-3` | 10 | yes | 0 | 0 | 0 |
| `t16-accept-4` | 10 | yes | 0 | 0 | 0 |
| `t16-accept-5` | 10 | yes | 0 | 0 | 0 |
| `t16-accept-6` | 10 | yes | 0 | 0 | 0 |
| `t16-accept-7` | 10 | yes | 0 | 0 | 0 |
| `t16-accept-8` | 10 | yes | 0 | 0 | 0 |
| `t16-accept-9` | 10 | yes | 0 | 0 | 0 |
| `t16-accept-10` | 10 | yes | 0 | 0 | 0 |

Every run: host exit 0, `task8_spawn n=10`, `start_of_round rn=1 n=10`, all ten
clients log `connection state 10`, and the Player 1 Tab shot is produced. Zero
`asset wait`/`db thread waits` lines (nothing waited 10 s). The 6- and 8-player
runs are clean too: `t16-accept-6p-a/b` 6/6 and `t16-accept-8p-a/b` 8/8, round 1
n=6/8, no timeout/error.

**Before the fix** (same diagnostics build, original `Present`): `t16-diag-p`
9/10 (Player 6), `t16-fix-a` 9/10 (Player 2) and `t16-fix-b` 9/10 (Player 10);
`t16-10p-dump-c` (Player 5) and Task 21's `t21-10p-d` (Player 1) are the earlier
occurrences. The two intermediate builds that only added `DONOTWAIT` or the video
skip still failed, which is why they are not the fix.

**Deliberately killed client / lobby.** `t16-kill-a` and `t16-kl-b` killed a
client's `BO1Zombies.exe` mid-run. The server freed the slot
(`Timing out client #2(Player 3)`, `CS_ZOMBIE` -> `CS_FREE`), the round continued
(`start_of_round n=6`), the host exited 0, and no thread deadlocked
(`dbhash owner 0`, no asset-wait line). The harness's own `Watch-Clients` did not
restart an **in-game** client that exited (it treats an in-game exit with code 0
as the normal host-autoquit case; `Get-HelperExit` also overflows on
`0xFFFFFFFF`), so an automatic client restart was **not** demonstrated. A
separately launched replacement on the same slot (`t16-kl-b`) stayed at
`Not connected to a server` in its own startup, so it is not counted. What was
demonstrated is the engine side: no lobby deadlock, slot freed, round continues.

**Late join.** `t16-late-c`: a 6-player run, a fresh Player 7 launched at ~70 s
with `+wait 60 +connect 127.0.0.1:3074`; the client loaded (`CL_InitCGame: 7.62
seconds`) and the host shows `n=7 rn=3`, Player 7 `ss=spectator`, 3000 points,
while the lobby kept running; no Com_ERROR/assert.

### 8.6 Evidence

- JPG `docs/shots/task16-asset-wait-fix.jpg` — **800x600, 132,088 B**, from the
  clean `t16-accept-10` run (headless Player 1, `bo1_clientCommands` ->
  `screenshotJpeg`): ten Tab rows `Player 1`..`Player 10`, Points 3000,
  Kills/Headshots 0, Ping 11-46. The older `task16-10p-clean-load.jpg` stays.
- Logs: `%TEMP%\opencode\t16-accept-1..10-{host,c1..c10}.log` (the final series),
  `t16-kl-b-*`, `t16-late-c-*`; the failing dumps above are preserved under
  `build\run\`.
- `docs/shots/task16-asset-wait-fix.jpg` is copied from
  `%TEMP%\opencode\t16-10p-scoreboard.jpg`.

### 8.7 Side effects / limitations

- All three behaviour changes are gated on `Sys_IsHeadless()` /
  `Sys_IsHeadlessClient()`: a headed client still plays the loading video and
  still calls `Present`, and a non-headless `LockRect` keeps the old flags.
- A headless client no longer presents, so `r_vsync` and GPU present timing are
  irrelevant there; `mjpeg`/back-buffer screenshots still work (all final runs
  produced their JPG).
- The fix was validated on loopback with 6/8/10 pure clients; no WAN/LAN run and
  no headed-load stress were part of this task.
- The Task 21 distribution `2026-11-26-16-43-48-0b329ed` was built from
  `0b329ed` **before** this fix; it does **not** contain it and must be
  repackaged. The `build_verification` tree is untouched by this task.
- The harness's in-game restart gap (above) is a test-harness limitation; the
  pre-game hang watchdog behaviour from Task 8/13 is unchanged.

# Task 16 — client-load `0xC0000005` crash (Bink texture unlock)

Status: **root cause found and fixed**, but Task 16 stays **IN PROGRESS / WIP** because
the headless asset-wait flake still prevents the plan's literal "10 consecutive
10-player loads with zero `Timing out client`" acceptance. The crash itself did not
recur after the fix (64 post-fix client loads); the remaining timeouts are the known
headless asset-wait artifact, not `0xC0000005`.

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

- **Not DONE:** the literal acceptance is 10 consecutive 10-player loads with zero
  timeouts. The best clean 10p run is 10/10, but 3 of 4 10p attempts lost one client
  to the headless asset wait (`remote screen update -1`), so Task 16 is WIP.
- The remaining flake is **headless-harness specific**: a pure client blocks in the
  asset wait while the server is already in round 1; a headed/real client does not
  use that `remote screen update` path. It is not the `0xC0000005` crash.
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

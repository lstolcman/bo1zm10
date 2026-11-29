# Task 47b - zombie animation freeze after the owner's 2026-11-29 report

Status: **DONE** 2026-11-29.

## Problem

The owner reported a zombie whose animation does not play (it looks stuck) while the
entity keeps moving, with image `dev/bugs/zombieanim.png`. This is the same visible
freeze Task 47 only fixed two command-loss defects for; Task 47's exact stall did not
reproduce on demand.

## What to do

1. Reproduce a frozen zombie with the Task 47 diagnostics (`bo1_animcmd_debug 1`) using
   a headless listen-host `bo1_testclient_fight` soak.
2. On a freeze, compare the client's received command fields with the server's stored
   command fields and with both anim trees.
3. Fix the transport or replay defect that makes the client apply a different state
   from the server, without changing the save format or the MP path.
4. Re-run the A/B soaks longer than the control until the freeze is gone, and record
   the evidence.

---

## Result / detailed summary

Root cause: `SV_SP_WriteAnimCommands` sorted `AnimCommand list[]` but not the parallel
`listHashes[]`; each command was written with another command's animation name hash.
The client then drove the wrong animation leaf and left the real walk chain under a
0-weight parent group.

Fixed in `src/game_sp/g_anim_commands_sp.cpp` by sorting `{command, hash}` pairs
together. The reproduction, chain evidence, diagnostic additions, validation and
limitations are in `docs/task47b-zombie-anim-hash-pairing.md`.

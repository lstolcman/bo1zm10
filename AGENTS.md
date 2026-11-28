# bo1zm10 — project rules for agents

Applies to **every** subagent and session working in this repo, not only the main
one. Read this before you edit files or commit.

## Read first

1. This file and `C:\Users\Ryzen3600\.config\opencode\AGENTS.md` — global rules
   (deletion safety, no deleting through computed variables, confirmation before
   other destructive actions, repo boundaries). They apply here as well and are
   not repeated below.
2. `COMPILING.md` — configure/build steps.
3. `dev/tasks/README.md` — the authoritative task registry and queue. Section A
   is the only work queue; sections B and C are completed or parked tasks.
4. The **one** task spec named in the prompt: `dev/tasks/taskNN-short-name/`.
   Read that file, not the whole registry, and do only that task.
5. The "Current state" block at the top of `handoff.md` — HEAD, build, open
   issues and uncommitted owner files. The rest of `handoff.md` and all of
   `PROGRESS.md` are chronological logs; read them only when the task needs
   history.

`PLAN.md` holds only the goal, scope, project layout, toolchain and rules; it no
longer carries task status or task specs. Full write-ups live in `docs/taskNN-*.md`.

A subagent starts from a compact handoff: a fresh prompt is already compact, and a
reused session is compacted by the spawning agent before handoff (see "Subagent
bootstrap" below). Then it reads this file, its one task spec and the current-state
block of `handoff.md` before any work.

## Task registry is authoritative

`dev/tasks/README.md` is the single source of truth for task status and order.
Only `TO BE STARTED` rows in section A are work to do. Section B (DONE) and
section C (parked/stopped/moved) are not work items. Files under `todos/` are
reference-only and must never be implemented. One numbered task = one fresh
subagent; do not combine tasks or let a child start the next one.

## Subagent bootstrap: compact only when there is history

Compaction is for reused or continued subagent sessions, not fresh ones.

- **Fresh subagent** — a compact handoff prompt is already the compaction. Do not
  force a pre-work compact call: it adds a turn and can summarize the task prompt
  itself. Fresh subagents are explicitly exempt.
- **Reused or continued subagent session with meaningful history** — the
  spawning/main agent compacts that session before sending the follow-up; that is the
  preferred, deterministic path. Only if the spawning agent did not do it, the
  subagent compacts itself once before starting.
- Work must not start until the compaction is confirmed: the API returns a
  `type:"compaction"` message. If the compact call fails or the API is unavailable,
  STOP and report; do not work uncompacted.
- Do not hardcode the CLI version — resolve it dynamically, or use `opencode` when it
  is on PATH:

  ```powershell
  $cli = (Get-Command opencode-cli -ErrorAction SilentlyContinue).Source
  if (-not $cli) { $cli = Get-ChildItem "$env:APPDATA\ai.opencode.desktop\cli" -Recurse -Filter opencode-cli.exe | Sort-Object FullName -Descending | Select-Object -First 1 -ExpandProperty FullName }
  & $cli api post "/api/session/$env:OPENCODE_SESSION_ID/compact" --data '{}'
  ```
- **Auto-compaction threshold: keep the default.** Do not lower it for this rule;
  frequent summaries cost tokens and lose exact logs/numbers in this debugging-heavy
  project. A modest ~70% is acceptable only if context overflows are actually
  observed. Compact at task boundaries and keep durable state in `PROGRESS.md` /
  `handoff.md`.

## 450k context notice (user instruction 2026-11-26)

When the current session context exceeds **450,000 tokens** (the token-tracker
sidebar / the session's current prompt size; if only the cumulative "sent total" is
visible, use it as the trigger — the intent is an early warning), post a short notice
to the user, e.g. `context >450k tokens; I'll compact at the next task boundary`, and
request compaction at the next safe boundary.

- Do not interrupt an atomic fix/test/commit. First persist durable state to
  `PROGRESS.md` / `handoff.md`, then compact.
- This is a notice, not a threshold change: keep `compaction.buffer`, `compaction.keep`
  and the default auto-compaction behavior as they are. The notice fires earlier than
  auto-compaction.
- Applies to main sessions and subagents. A subagent that crosses 450k reports it in
  its result/notice; the spawning/main agent decides when to compact.

## Unattended headed runs (user instruction 2026-11-26)

The user may be off. A headed run must never require the user to move, aim, fire,
press keys, hold Tab, take screenshots, or confirm anything.

- Automate the input (SendInput + AppActivate/AttachThreadInput; the local helper is
  `%TEMP%\opencode\task8-input.ps1`) or use a headless/log-only run.
- If focused input or a screenshot cannot be automated after sensible retries, record
  the limitation and continue; do not wait for the user and do not block the task.
- Do not use `bo1_testclient_*` or `bo1_clientCommands` on the playable headed host;
  a headless client is acceptable for a log-only check.

## Detailed commit messages (mandatory)

Every future commit in this repo must say what actually happened, not just name the
change. A one-line subject alone is **not** acceptable for any commit that fixes a
bug/regression or changes behavior; the body must be understandable without the chat
history. Documentation-only or trivial typo commits may stay short, but must still
say why.

- Subject: `taskN: what changed`, <= ~72 characters.
- Body must cover: **what happened** (symptom, exact error/log lines where
  applicable), **under which conditions** (map, player count, round, timing,
  hardware/OS, input path), **root cause** (file:line / mechanism when known),
  **how it was fixed** (what changed and why, alternatives rejected),
  **validation** (runs, before/after numbers, logs, JPG paths), and
  **side effects/limitations**.
- Applies to all future commits. Do not rewrite history for past commits.

Template (copy into the commit message):

```
taskN: short summary

What happened:
- symptom, exact error/log lines
Conditions:
- map / players / round / timing / input path
Root cause:
- file:line, mechanism
Fix:
- what changed and why
Validation:
- runs, before/after numbers, logs, JPGs
Files/evidence:
- changed files, log/screenshot paths
Limitations:
- what is not covered
```

# bo1zm10 — project rules for agents

Applies to **every** subagent and session working in this repo, not only the main
one. Read this before you edit files or commit.

## Read first

1. `PLAN.md` — goal, project layout, rules, task list.
2. `COMPILING.md` — configure/build steps.
3. `handoff.md` — current state from the previous session.
4. `C:\Users\Ryzen3600\.config\opencode\AGENTS.md` — global rules (deletion safety,
   no deleting through computed variables, confirmation before other destructive
   actions, repo boundaries). They apply here as well and are not repeated below.

A subagent compacts its session first (see "Subagent bootstrap" below), then reads
this file and `PLAN.md` before any work.

## Subagent bootstrap: compact first (mandatory)

Every subagent must compact **its own** session before doing ANY work — reading or
editing files, building, testing, committing. The first action is the OpenCode
compact API call for its own session:

```powershell
C:\Users\Ryzen3600\AppData\Roaming\ai.opencode.desktop\cli\2.4.1-x64\opencode-cli.exe api post "/api/session/$env:OPENCODE_SESSION_ID/compact" --data '{}'
```

The spawning/main agent may instead compact the subagent's session before handing off
the task; either way the compaction must be confirmed before work starts. The API
returns a `type:"compaction"` message — wait for/record that confirmation. Do not
edit files, run state-changing commands, or commit until it is confirmed. If the
compact call fails or the API is unavailable, STOP and report; do not work
uncompacted. The main agent must include this bootstrap step in every subagent prompt,
including doc-only tasks. Applies to all future subagents, no exceptions.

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

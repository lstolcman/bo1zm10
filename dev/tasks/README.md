# dev/tasks - task specs and post-run summaries

This directory holds one folder per task so `PLAN.md` and `PROGRESS.md` do not
grow into full implementation documents.

Convention:

- Folder: `dev/tasks/taskNN-short-name/`
- Spec: `dev/tasks/taskNN-short-name/taskNN-short-name.md`
- Status is written near the top (`TO BE STARTED`, `IN PROGRESS`, `DONE`, ...).
- **Every task file ends with a horizontal rule (`---`) and a
  `## Result / detailed summary` section.** The implementing agent fills that
  section after the run with what happened, what was fixed, conditions, root
  cause, validation, files/evidence and limitations. Do not put the result at
  the top of the file.
- `PLAN.md` / `PROGRESS.md` only keep a short pointer and status; the detailed
  plan and the result live here.
- Task folders are not `todos/`: `todos/` is reference-only and must not be
  implemented. Files under `dev/tasks/` are meant to be implemented.

| Task | Status | Spec |
|---|---|---|
| Task 35 - `onlinegame` = network session | TO BE STARTED | `dev/tasks/task35-onlinegame-session/task35-onlinegame-session.md` |
| Task 36 - rawfile pool 1024 -> 2048 + two-map stress | TO BE STARTED | `dev/tasks/task36-rawfile-pool-2048/task36-rawfile-pool-2048.md` |

Suggested order: Task 35 first, then Task 36. Task 36's private host + guest
sub-test assumes the Task 35 fix; without it, run the host-only stress.

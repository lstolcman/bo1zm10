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
| Task 35 - `onlinegame` = network session | DONE | `dev/tasks/task35-onlinegame-session/task35-onlinegame-session.md` |
| Task 36 - rawfile pool 1024 -> 2048 + two-map stress | DONE | `dev/tasks/task36-rawfile-pool-2048/task36-rawfile-pool-2048.md` |
| Task 37 - other-pool budgets + `r_image` list fix | TO BE STARTED | `dev/tasks/task37-pool-budget-followups/task37-pool-budget-followups.md` |
| Task 40 - headed private-match rename to "CREATE MATCH" | TO BE STARTED | `dev/tasks/task40-create-match-rename/task40-create-match-rename.md` |

Order: Task 35 and Task 36 are DONE. **Task 37 is next** (the residual Task 36
observations: image/stringtable/fx headroom and the `r_image.cpp(225)` assert).
Task 36's private host + guest sub-test assumed the Task 35 fix.
Tasks 38 and 39 are documented in `docs/` and are not numbered in `PLAN.md`'s
task list; the headed rename plan is queued as Task 40 above.

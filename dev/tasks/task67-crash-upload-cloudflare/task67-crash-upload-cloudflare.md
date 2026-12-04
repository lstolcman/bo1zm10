# Task 67 - crash report upload to Cloudflare R2

Status: DONE 2026-12-04

Issue: https://github.com/lstolcman/bo1zm/issues/23
Branch: `23-crash-upload-r2`

## Goal

Upload a finished crash report zip to a Cloudflare Worker backed by R2. The
headed client asks first. A dedicated server and a headless client upload without
a dialog. The report keeps a meaningful name, the server deletes old reports
after 30 days, and the bucket stays under 1 GB.

## Decisions

| Area | Decision |
|---|---|
| Upload ceiling | 20 MB; a larger zip stays local and is not uploaded |
| Prompt | Headed client: Yes/No. Dedicated and headless: automatic. `test_crash` is skipped unless `bo1_crash_upload_test 1` |
| Kill switch | `bo1_crash_upload` (default 1). Off means no question and no upload |
| Transport | One URL, no token, raw ZIP POST through libcurl, 60 s bound |
| Retry | 3 total attempts: the crash, then the next two launches. Marker outside the report folder |
| Naming | The local zip is named after its folder and is uploaded under the same name |
| Keys | `YYYY-MM-DD/<name>.zip`, UTC upload date |
| Cap | 1 GB, delete oldest by key order |
| Lifecycle | 30 days |
| Domain | `crash.bo1zm.one.pl` |
| Scope | One task. No dashboard, no S3 overflow, no description box, no prompt on fatal `Com_Error` |

## What changed

Client:

- `src/win32/win_crashdump.cpp`: zip rename, upload thread, progress window,
  retry marker, `bo1_crash_upload*` dvars, dedicated/headless auto upload,
  `bo1_crash_upload_test` for a deliberate test crash.
- `src/win32/win_crashdump.h`: report name and the pending-upload entry point.
- `src/qcommon/bo1_http.h` / `.cpp`: `BO1_Http_Init` moved to `WinMain` (before
  `Win_InitLocalization`) and `BO1_Http_Ready()` for the crash upload.
- `src/win32/win_main.cpp`: the one early `BO1_Http_Init()` call.
- `src/qcommon/common.cpp`: start the pending-upload thread after the crash dvars.

Server:

- `crashserver/`: Worker (`src/index.ts`), `wrangler.toml`, `lifecycle.json`,
  `deploy.ps1`, `test-upload.ps1`, `.dev.vars.example`, `.gitignore`, `README.md`.

## Validation

- Release build, x86 MSVC 19.44: green, no new warnings.
- `crashserver/test-upload.ps1` against `wrangler dev --local --port 8790`:
  `201`, duplicate `200`, wrong path `404`, non-zip `415`, over 20 MiB `413`,
  and the 1 MB cap deleted the oldest (`5 -> 3` objects, `1000671 <= 1048576`).
- Headless client, assert crash: `crash upload: ... -> http 201, ok, 47 ms`.
- Retry marker: two markers uploaded on the next launch (`attempt 2/3`, 201),
  then deleted.
- Headed client, Yes: dialog found (`#32770`), Enter, `http 201, ok, 79 ms`.
- Headed client, No: dialog closed, no upload, no marker, `objects 8 -> 8`.
- New key layout: a local upload stored as `2026-12-04/...`; `/stats` sorted the
  older `2026/12/04/...` object as oldest and the new key as newest.
- Headed Yes does not call `CrashOpenFolder`; No, cancel and the over-size
  message still do.
- `test_crash`: skipped by default; `bo1_crash_upload_test 1` allows it.
- Early startup assert (run from `dist` without `fs_cdpath`): `http 201, ok,
  422 ms`.
- Timer test crash from `dist\game` with `bo1_crash_upload_test 1`: `http 201,
  ok, 468 ms`.

---

## Result / detailed summary

What happened:

- Before this task a crash wrote a local report folder with one zip, showed an
  info dialog and exited. The player had to find the zip and send it by hand.
  A dedicated crash left the report on the host.
- The zip was always `crash-report.zip`, so the file name said nothing about
  the crash.

Conditions:

- Release x86 build, Windows 10 19044, headed and headless.
- Tests used the local Worker (`wrangler dev --local --port 8790`, 50 MB cap) and
  the deliberate assert (`bo1_crash_test_assert`), because `bo1_crash_test` is a
  `test_crash` and is skipped by design.

Root cause:

- No upload path existed in `src/win32/win_crashdump.cpp`; the report writer ended
  at the dialog and `TerminateProcess`.
- Static libcurl arrived with #21, so no new dependency was needed.

Fix:

- The zip is named `<report folder>.zip`; `CrashZipNameForFolder` and
  `CrashIsReportZip` replace the fixed name. The old name is still accepted for
  retention and `bo1_crashreport_open` on older reports.
- `CrashUploadReport` posts the file through libcurl on a read callback (never
  the whole zip in RAM), with `X-BO1-Name`, `X-BO1-Build`, `X-BO1-Reason`,
  `X-BO1-Role`, `X-BO1-Map`, a 10 s connect timeout and a 60 s total timeout.
- The headed dialog asks Yes/No, then shows a painted progress window with
  Cancel. A Yes upload leaves Explorer closed; No opens the report folder.
  Dedicated and headless call the same upload without UI.
- A failed attempt leaves `<crashdumps root>\.bo1-upload-pending\<folder>.txt`.
  A one-shot thread starts 10 s after `Com_Init` and retries on the next two
  launches, then gives up and keeps the zip.
- The Worker validates the name and the ZIP magic, buffers at most 20 MiB,
  stores `YYYY-MM-DD/<name>.zip`, returns `200` for a same-size duplicate, and
  deletes the oldest objects until the bucket is under 1 GB.
- R2 lifecycle `expire-crash-reports-after-30-days` removes everything after 30
  days.

Validation:

- Build log: `%TEMP%\opencode\t23-build.log`, exit 0.
- Worker checks: 6/6 pass, including the cap delete.
- Crash log: `build\Release\main\bo1_crashdump.log` (lines 62, 64-68, 100, 117).
- Headed Yes screenshot: `%TEMP%\opencode\t23-dialog.png`.
- Headed No screenshot: `%TEMP%\opencode\t23-dialog-no.png`.

Files/evidence:

- `src/win32/win_crashdump.cpp`, `src/win32/win_crashdump.h`,
  `src/qcommon/bo1_http.cpp`, `src/qcommon/bo1_http.h`, `src/qcommon/common.cpp`.
- `crashserver/` (Worker, deploy and test scripts, README).
- `docs/task67-crash-upload-cloudflare.md`.

Limitations:

- Fatal `Com_Error` still does not prompt or upload; only terminating exceptions
  and asserts reach the dialog.
- `test_crash` never uploads, so a harness needs a non-test reason (assert) or a
  test-only override.
- The path secret is in the public source; the size cap, bucket cap and WAF rule
  are the real protection.
- A 20 MiB body is buffered in the Worker. If Cloudflare returns `1102`, lower
  `bo1_crash_upload_max_mb` and `HARD_MAX_BYTES`.
- The `+set` command line needs real quotes around the URL, because the console
  treats `//` as a comment. Config files and the baked default are unaffected.

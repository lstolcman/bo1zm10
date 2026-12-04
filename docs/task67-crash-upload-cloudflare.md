# Task 67 - crash report upload to Cloudflare R2

Issue: [#23](https://github.com/lstolcman/bo1zm/issues/23)

The game now uploads a finished crash report to a Cloudflare Worker, and the
Worker stores it in an R2 bucket. A headed client asks first. A dedicated server
and a headless client upload without a dialog. The report zip is named after its
folder. The server keeps the bucket under 1 GB and R2 deletes every report after
30 days.

## Flow

```
fatal end
  -> report folder, dump, text, zip, retention        (Task 16b / 26)
  -> headed client?   ask Yes/No
  |     No  -> open the folder
  |     Yes -> progress window, upload (Explorer stays closed)
  -> dedicated/headless? upload now, no dialog
  -> failure -> retry marker, next two launches
```

`bo1_crash_upload 0` removes the question and the upload. A `test_crash`
(`bo1_crash_test`, `bo1_crash_test_after_ms`) is skipped unless
`bo1_crash_upload_test 1`, so a harness does not pollute the bucket by accident.
A fatal `Com_Error` still does not prompt or upload; that path stays a local
report for now.

## Report name

The zip inside the report folder is now named after the folder:

```
crashdumps\20261204-183433-a41a8e-dirty-client\
  20261204-183433-a41a8e-dirty-client.zip
```

`CrashZipNameForFolder()` builds the name and `CrashIsReportZip()` recognises it.
The old `crash-report.zip` is still accepted for retention and
`bo1_crashreport_open`, so folders written by older builds are still found and
pruned. New reports are always written and uploaded under the new name.

The same name is the upload key: `YYYY-MM-DD/<name>.zip`, using the UTC upload
date. A retried upload on a later day lands under that later day.

## Upload

`CrashUploadReport()` uses the static libcurl from #21:

| Option | Value |
|---|---|
| method | `POST`, raw ZIP body |
| headers | `Content-Type: application/zip`, `Expect:`, `X-BO1-Name`, `X-BO1-Build`, `X-BO1-Reason`, `X-BO1-Role`, `X-BO1-Map` |
| read | `ReadFile` in 64 KB chunks; the zip is never loaded into RAM |
| timeouts | 10 s connect, 60 s total |
| success | HTTP 2xx |
| permanent | other 4xx, cancel |
| retry | transport error, 408, 425, 429, 5xx |

The headed dialog is a plain `MessageBoxA` because this exe has no comctl32 v6
manifest; the existing TaskDialog path falls back to it in practice. The upload
progress is a small painted window with a bar and a Cancel button. Cancel is
processed inside the libcurl progress callback, so the window stays responsive.

The question says:

```
Crash report saved to:
<zip>

Upload this report to the developer?

It can contain memory, user names and file paths.
Yes = upload now. No = keep it local (the folder opens).
```

The folder opens when the player chooses No, cancels, or the report is over the
20 MB limit. A Yes upload does not open Explorer.

## Retry

The marker lives outside the report folders:

```
crashdumps\.bo1-upload-pending\<report folder>.txt
  zip=<absolute path>
  attempts=N
```

The marker is written before the upload starts and removed after a 2xx or a
permanent failure. A crash during the upload therefore cannot lose the report. A
same-size duplicate is answered with `200` by the Worker, so a retry does not
store a second object.

`Sys_CrashDump_StartPendingUploads()` starts one thread after `BO1_Http_Init` in
`Com_Init`. The thread sleeps 10 s so `+set` and config files have been applied,
then reads each marker, increments the attempt count, uploads, and deletes the
marker on success. After the third failed attempt it deletes the marker and
keeps the zip.

## Dvars

| Dvar | Default | Meaning |
|---|---|---|
| `bo1_crash_upload` | 1 | Offer/do the upload; 0 disables it |
| `bo1_crash_upload_url` | `https://crash.bo1zm.one.pl/upload/<32-hex>` | Worker endpoint; empty disables |
| `bo1_crash_upload_max_mb` | 20 | Largest zip to upload; a larger report stays local |
| `bo1_crash_upload_test` | 0 | Test-only: let a deliberate test crash upload |

`curl_global_init` runs in `WinMain` before `Win_InitLocalization`, so even an
early startup assert has a working libcurl and can upload. Without that early
call the localization assert fired before `BO1_Http_Init` and the report stayed
local (`crash upload: libcurl is not ready`).

The URL is registered with flag `1u`, like `bo1_master_url1`, so a `set` in
`config.cfg` survives the exit-time rewrite.

## Worker

`crashserver/src/index.ts`:

- `POST /upload/<CRASH_PATH_SECRET>` stores a report.
- `GET /health` returns `ok`.
- `GET /stats` returns count, bytes, cap, oldest and newest; it needs
  `Authorization: Bearer <STATS_TOKEN>` and returns 404 when no token is set.

Checks:

1. `Content-Length` is present and at most 20 MiB.
2. The name matches `<8 digits>-<6 digits>-<ascii>[-...].zip`, no slashes.
3. The body starts with `PK\x03\x04`.
4. A same-size object under the key means the report is already stored: `200`.
5. A different-size object under the key gets a `-<6 hex>` suffix.
6. The body is buffered (at most 20 MiB) and written to R2.

The Worker reads the body with `request.arrayBuffer()`. `request.clone()` locks
the stream in the current runtime, so the first version failed with "The
ReadableStream has been locked to a reader"; the buffer is bounded by the 20 MiB
check and fits the 128 MB isolate.

## Bucket cap and lifecycle

`CRASH_MAX_BYTES` defaults to 1 GiB. After a put, the Worker lists the bucket,
sums the object sizes, and deletes the oldest keys until the total is at or under
the cap. It sorts by upload time, so mixed `YYYY/MM/DD` and `YYYY-MM-DD` keys
still delete the oldest report first.

`lifecycle.json` deletes every object after 30 days. It uses the Cloudflare API
shape: `enabled`, `conditions.prefix`, and
`deleteObjectsTransition.condition.maxAge` in seconds (`2592000`). The S3
`status`/`filter`/`expiration` shape is rejected by
`wrangler r2 bucket lifecycle set`. R2 applies the rule within about 24 hours.
The 1 GB cap is the hard guard; the 10 GB free tier is never in reach.

## Deploy

`crashserver/README.md` has the dashboard path and the full token table. The
manual token flow is:

```powershell
$env:CLOUDFLARE_API_TOKEN = "<token>"
$env:CLOUDFLARE_ACCOUNT_ID = "<32-hex account id>"
```

```bash
export CLOUDFLARE_API_TOKEN="<token>"
export CLOUDFLARE_ACCOUNT_ID="<32-hex account id>"
```

Then, from `crashserver/`:

```bash
npx --yes wrangler@4.170.0 r2 bucket create bo1zm-crashes
npx --yes wrangler@4.170.0 r2 bucket lifecycle set bo1zm-crashes --file lifecycle.json
npx --yes wrangler@4.170.0 deploy
```

The token needs Account Workers Scripts Edit, Account Workers R2 Storage Edit,
and Zone Workers Routes Edit for the `crash.bo1zm.one.pl` custom domain. The
32-hex path is in `wrangler.toml` and in `CRASH_UPLOAD_DEFAULT_URL`; both must
match.

The free plan has one WAF rate-limit rule. The README edits the existing
`/heartbeat` rule to cover `/upload/` as well instead of adding a second rule.

## Validation

| Test | Result |
|---|---|
| Release build, x86 | exit 0, no new warnings |
| `test-upload.ps1`: new, duplicate, wrong path, non-zip, over 20 MiB | `201`, `200`, `404`, `415`, `413` |
| 1 MB cap with three ~500 KB reports | oldest deleted, `5 -> 3` objects, `1000671 <= 1048576` |
| Headless assert crash, local URL | `http 201, ok, 47 ms` |
| Two markers, next launch | both uploaded (`attempt 2/3`), markers deleted |
| Headed Yes | dialog `#32770`, Enter, `http 201, ok, 79 ms` |
| Headed No | no upload, no marker, `objects 8 -> 8` |
| `bo1_crash_test` | skipped, no marker |

Evidence:

- `%TEMP%\opencode\t23-build.log`
- `%TEMP%\opencode\t23-dialog.png` (Yes question)
- `%TEMP%\opencode\t23-dialog-no.png` (No question, text without the retention line)
- `build\Release\main\bo1_crashdump.log`

## Notes for future work

- A headed harness must pass the URL with real quotes. The console treats `//`
  as a comment, so `+set bo1_crash_upload_url http://...` becomes `http:`.
- A test harness that wants the full upload path must use a non-test reason
  (`bo1_crash_test_assert`) or a future test-only override.
- A web dashboard for reading reports was out of scope. The bucket is private;
  use the R2 dashboard or `wrangler r2 object get`.

# Crash report server

One Cloudflare Worker and one R2 bucket for crash reports from the game. The
Worker accepts a zip, checks it, and stores it. R2 deletes every report after 30
days. The bucket is private.

This is a free-plan setup. It never needs a paid product. R2 has no hard spend
cap, so the Worker enforces a 1 GB bucket cap itself.

```
crashserver/
  wrangler.toml        Worker name, R2 binding, custom domain, path secret, 1 GB cap
  src/index.ts         POST /upload/<secret>, GET /health, GET /stats
  lifecycle.json       30-day delete rule (empty prefix)
  deploy.ps1           optional wrapper for the three deploy commands (not required)
  test-upload.ps1      local/deployed checks with curl.exe
  .dev.vars.example    local test overrides (copy to .dev.vars)
```

## Values and where to get them

| Value | Where it comes from |
|---|---|
| `CRASH_PATH_SECRET` | `crashserver/wrangler.toml`, `[vars]`. It is the 32-hex part of `https://crash.bo1zm.one.pl/upload/<value>`. It must match `CRASH_UPLOAD_DEFAULT_URL` in `src/win32/win_crashdump.cpp`. To rotate it, change both, redeploy the Worker and rebuild the exe. |
| `CLOUDFLARE_API_TOKEN` | Dashboard > **Manage Account** > **API Tokens** > **Create Token**. The **Edit Cloudflare Workers** template fills the Worker rows; add Account Workers R2 Storage Edit and Zone Workers Routes Edit. Scope it to the one account. |
| `CLOUDFLARE_ACCOUNT_ID` | The 32-hex id in the dashboard URL `https://dash.cloudflare.com/<id>/...`, in the Workers & Pages sidebar (**Account ID**), or from the `curl` command in the deploy section. |
| `STATS_TOKEN` | Any long random value you choose. Set it with `npx --yes wrangler@4.170.0 secret put STATS_TOKEN` from `crashserver/`, or in the dashboard under the Worker > **Settings** > **Variables** > **Secret**. Without it, `GET /stats` returns 404. |
| `CRASH_MAX_BYTES` | `crashserver/wrangler.toml`, `[vars]`. Default `1073741824` (1 GiB). |
| R2 bucket | `bo1zm-crashes`, bound as `CRASH_BUCKET` in `wrangler.toml`. |

## Game-side crash vars

These are the client dvars. The full report format is in
`docs/task16b-crash-report.md`; the upload design is in
`docs/task67-crash-upload-cloudflare.md`.

| Dvar | Default | Effect |
|---|---|---|
| `bo1_crash_upload` | 1 | Upload the report. `0` removes the upload question on a headed client and stops dedicated/headless uploads; the normal "Crash report saved" info dialog remains. |
| `bo1_crash_dialog` | 1 | Show the crash dialog on a normal launch. `0` hides it. Headless and dedicated never show it. |
| `bo1_crash_upload_url` | `https://crash.bo1zm.one.pl/upload/<32-hex>` | Worker endpoint. Empty disables the upload. Must match `CRASH_PATH_SECRET` in `wrangler.toml`. |
| `bo1_crash_upload_max_mb` | 20 | Largest zip to upload. A larger report stays local. |
| `bo1_crash_upload_test` | 0 | Test-only: let a deliberate test crash (`bo1_crash_test`, `bo1_crash_test_after_ms`) upload. |
| `bo1_crash_dump` | 1 | Write `crash.dmp`. `0` keeps the text report only. |
| `bo1_crash_dump_full` | 0 | Full-memory dump instead of `MiniDumpNormal`. |
| `bo1_crash_zip` | 1 | Build the report zip. `0` keeps the folder and its text files. |
| `bo1_crash_zip_max_mb` | 200 | Include the dump in the zip only when it is at most this size. |
| `bo1_crash_dump_dir` | empty | Report root. Empty means `Documents\BO1Zombies\crashdumps`. |
| `bo1_crash_keep_reports` | 20 | Local retention: keep at most this many report folders. |
| `bo1_crash_keep_mb` | 2048 | Local retention: keep at most this many MB of reports. |
| `bo1_crash_test_after_ms` | 0 | Test-only: deliberate crash this many ms after init. `0` is off. |

Useful combinations:

- Stop every upload, keep the info dialog:
  `+set bo1_crash_upload 0`
- Quiet crash: no upload and no dialog:
  `+set bo1_crash_upload 0 +set bo1_crash_dialog 0`
- Lightweight local report (text only, no dump, no zip):
  `+set bo1_crash_dump 0 +set bo1_crash_zip 0`
- Upload a deliberate test crash:
  `+set bo1_crash_test_after_ms 5000 +set bo1_crash_upload_test 1`
  Run from a folder with `localization.txt` (`dist\game`) or pass `fs_cdpath`;
  otherwise an early localization assert fires before the timer.

There is no single dvar that removes the crash handler. The handler is installed
for every fatal path on purpose; the dvars above control its outputs. To keep a
setting, put the same `set` lines in `config.cfg`. The upload URL is
archive-flagged; the other switches are ordinary `set` dvars.

`bo1_crash_dialog 0` also stops the upload on a headed client, because the
upload question lives in that dialog. Use `bo1_crash_upload 0` when you want the
"Crash report saved" dialog but no upload.

The test triggers are off by default. The commands are `bo1_crash_test`,
`bo1_crash_test_assert`, `bo1_crash_test_error`, `bo1_crash_test_terminate`,
`bo1_crashreport_open` and `bo1_crashreport_zip`. `bo1_crash_test_error` is a
fatal `Com_Error`: it writes a report but does not prompt or upload.

## Contract

| Method | Path | Result |
|---|---|---|
| `POST` | `/upload/<secret>` | `201` stored, `200` same report already stored, `400` bad name, `413` over 20 MiB, `415` not a zip, `404` wrong path, `507` cap cannot be met |
| `GET` | `/health` | `ok` |
| `GET` | `/stats` | JSON count, bytes, cap, oldest, newest. Needs `Authorization: Bearer <STATS_TOKEN>`; `404` when no token is set |

Request headers:

| Header | Use |
|---|---|
| `Content-Type: application/zip` | required (or `application/octet-stream`) |
| `Content-Length` | required; the Worker rejects anything over 20 MiB before reading |
| `X-BO1-Name` | required; `<YYYYMMDD>-<HHMMSS>-<build>[-dirty]-<client\|server>[-N].zip` |
| `X-BO1-Build`, `X-BO1-Reason`, `X-BO1-Role`, `X-BO1-Map` | optional metadata, stored with the object |

Storage key: `YYYY-MM-DD/<name>` using the UTC upload date. A retried upload on a
later day lands under that later day.

The Worker reads the body once (at most 20 MiB) and checks the ZIP magic
(`PK\x03\x04`), so a non-zip never reaches R2.

If the key exists with the same size, the Worker answers `200` and stores
nothing. This makes a client retry safe. If the key exists with a different
size, it appends a short random suffix.

## Bucket cap

`CRASH_MAX_BYTES` defaults to `1073741824` (1 GiB). Before a new report is
stored, the Worker has the size from `Content-Length`. After the put, it lists
the bucket, sums the sizes, and deletes the oldest keys until the total is at or
under the cap. The Worker sorts objects by upload time, so the oldest report goes
first even when an older bucket still holds `YYYY/MM/DD` keys from before the
switch to `YYYY-MM-DD`.

A single report is at most 20 MiB, far below the 1 GB cap, so `507` should not
happen unless the bucket cannot be listed or a delete fails.

## Free plan budget

| Meter | Free | This setup |
|---|---|---|
| R2 storage | 10 GB-month | 1 GB cap, 30-day lifecycle |
| R2 Class A | 1M/month | 1 put + 1 list per upload |
| R2 Class B | 10M/month | `/stats` reads only |
| Worker requests | 100,000/day per account | ~1 per upload |

A typical report is 1-2 MB, so 1 GB holds about 500 reports. At 16 crashes per
day, the oldest report is deleted after about a month. The Workers budget is
shared with the master server; crash traffic is a rounding error next to it.

## Dashboard setup

Use this path when you prefer the Cloudflare dashboard over `deploy.ps1`.

1. **R2** > **Create bucket**. Name it `bo1zm-crashes`. Location: Automatic.
2. Open the bucket > **Settings** > **Object Lifecycle Rules** > **Add rule**.
   Name `expire-crash-reports-after-30-days`, prefix empty, action **Delete
   objects after 30 days**. Save.
3. **Workers & Pages** > **Create** > **Worker**. Name it `bo1zm-crash`. Deploy
   the `src/index.ts` code from this folder.
4. Worker > **Settings** > **Bindings** > **Add** > **R2 bucket**. Variable name
   `CRASH_BUCKET`, bucket `bo1zm-crashes`.
5. Worker > **Settings** > **Variables**. Add `CRASH_PATH_SECRET` (32 hex
   characters) and `CRASH_MAX_BYTES` (`1073741824`). Add `STATS_TOKEN` as a
   secret if you want `/stats`.
6. Worker > **Settings** > **Domains & Routes** > **Add** > **Custom domain**.
   Enter `crash.bo1zm.one.pl`. The zone must be active on the same account.
7. **Security** > **WAF** > **Rate limiting rules**. The free plan has one rule.
   If `/heartbeat` already uses it, edit the expression to cover both paths:
   `(http.request.uri.path eq "/heartbeat") or (starts_with(http.request.uri.path, "/upload/"))`.
   Use 20 requests per 10 seconds by IP.
8. **Billing** > **Spend management** or **Budget alerts**. Set a small alert.
   Cloudflare cannot hard-stop R2, so this alert is the last line of defence.

The bucket stays private. Do not enable a public `r2.dev` URL or a public custom
domain. Read reports in the R2 dashboard or with:

```
npx --yes wrangler@4.170.0 r2 object get bo1zm-crashes/<key> --file report.zip
```

## Deploy with an API token

This uses an account API token instead of an interactive login, the same way as
`masterserver/cloudflare/README.md`.

1. Create an account API token (**Manage Account -> API Tokens -> Create Token**).
   The **Edit Cloudflare Workers** template covers the Worker rows; add R2 and the
   zone route for this Worker. Scope **Account resources** to the one account.

   | Tab | Permission | Needed here |
   |---|---|---|
   | Account | Workers Scripts -> Edit | Yes: deploys the Worker |
   | Account | Workers R2 Storage -> Edit | Yes: creates the bucket and writes the lifecycle rule |
   | Account | Account Settings -> Read | Optional: account lookup |
   | Account | Workers Tail -> Read | Optional: `wrangler tail` |
   | User | User Details -> Read | Recommended: `wrangler whoami` |
   | Zone | Workers Routes -> Edit | Yes: the `crash.bo1zm.one.pl` custom domain; scope it to that zone |

   Find the account ID in the dashboard URL
   (`https://dash.cloudflare.com/<32-hex-id>/...`), in the Workers & Pages
   sidebar ("Account ID", with a Copy button), or with the token:

   ```powershell
   curl.exe -s https://api.cloudflare.com/client/v4/accounts `
     -H "Authorization: Bearer $env:CLOUDFLARE_API_TOKEN"
   ```

   Export both values in the shell you deploy from:

   ```powershell
   $env:CLOUDFLARE_API_TOKEN = "<token>"
   $env:CLOUDFLARE_ACCOUNT_ID = "<32-hex account id>"
   ```

   ```bash
   export CLOUDFLARE_API_TOKEN="<token>"
   export CLOUDFLARE_ACCOUNT_ID="<32-hex account id>"
   ```

2. From `crashserver/`, create the bucket and apply the 30-day lifecycle:

   ```bash
   npx --yes wrangler@4.170.0 r2 bucket create bo1zm-crashes
   npx --yes wrangler@4.170.0 r2 bucket lifecycle set bo1zm-crashes --file lifecycle.json
   ```

   `lifecycle.json` uses the Cloudflare API shape: `enabled`, `conditions.prefix`,
   and `deleteObjectsTransition.condition.maxAge` in seconds (`2592000` = 30
   days). The S3 `status`/`filter`/`expiration` shape is rejected by wrangler.

   A bucket that already exists is kept. The create command prints "already
   exists" and stops; that is safe to ignore.

   If you already added the 30-day rule in the dashboard, skip the `lifecycle
   set` command. Check the bucket with:

   ```bash
   npx --yes wrangler@4.170.0 r2 bucket lifecycle list bo1zm-crashes
   ```

3. Deploy the Worker:

   ```bash
   npx --yes wrangler@4.170.0 deploy
   ```

The 32-hex path is in `wrangler.toml` (`CRASH_PATH_SECRET`) and in the game
(`CRASH_UPLOAD_DEFAULT_URL` in `src/win32/win_crashdump.cpp`). They must match.
The path keeps blind scanners out, but it is not authentication: the game source
and the exe are public. The size cap, the bucket cap and the rate limit do the
real work.

## Local development

```
cd crashserver
copy .dev.vars.example .dev.vars
npx --yes wrangler@4.170.0 dev --local --port 8790
```

In another shell:

```
powershell -NoProfile -ExecutionPolicy Bypass -File crashserver\test-upload.ps1
```

The test creates a small zip and checks `201`, duplicate `200`, wrong path
`404`, non-zip `415`, and the 20 MiB `413`. With `CRASH_MAX_BYTES=1048576` in
`.dev.vars` it also proves the oldest-first delete and the cap.

Point the game at the local Worker for a live test. Run from `dist\game` (it has
`localization.txt`) or pass `fs_cdpath`; otherwise the game asserts in
`win_localize.cpp` before the crash timer.

```
cd dist\game
.\BO1Zombies.exe +set fs_cdpath "C:\path\to\Call of Duty Black Ops" +set bo1_crash_upload_url "http://127.0.0.1:8790/upload/<secret>" +set bo1_crash_test_after_ms 15000 +set bo1_crash_upload_test 1
```

The quotes around the URL are required; the console treats `//` as a comment.
A `test_crash` is skipped unless `bo1_crash_upload_test 1`. `+bo1_crash_test_assert`
is an assert, not a test crash, so it uploads without that dvar.

## Cost guard rails

- The 30-day lifecycle rule removes old objects. R2 applies the rule within
  about 24 hours of the expiration time.
- The Worker deletes the oldest objects when the bucket passes 1 GB.
- The 20 MiB request cap and the rate limit bound one upload.
- The bucket is private, so a leaked URL cannot be used to download reports.
- Cloudflare has no spend limit for R2. Check **Billing** > **Usage** during the
  first weeks. If usage ever approaches 10 GB, lower `CRASH_MAX_BYTES`.

## Limits

- No web dashboard. Reports are read in the R2 dashboard or with wrangler.
- No S3 overflow. A full bucket deletes the oldest report.
- The path secret is not authentication.
- One rate-limit rule per zone on the free plan, shared with `/heartbeat`.

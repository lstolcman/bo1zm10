# Cloudflare master server

One shared server list for the game, served by a single free-plan Cloudflare
Worker and one SQLite-backed Durable Object. The Durable Object keeps the list,
so the Worker holds no state and the object can hibernate between requests.

```
masterserver/cloudflare/
  index.ts             Worker entry + Master Durable Object
  wrangler.toml        binding, SQLite migration, workers.dev switch
  .dev.vars.example    local dev/test overrides (copy to .dev.vars)
  example-client.cfg   sample bo1_master_url1 line
```

The Worker routes every request to the one object named `global`:
`env.MASTER.get(env.MASTER.idFromName("global"))`. There is no WebSocket, no
alarm and no background loop; work happens only while a request is being served.

## Wire format

A server record is ten fields separated by **US** and terminated by **RS**:

| name | byte | caret notation | meaning |
|---|---|---|---|
| US | `0x1F` | `^_` | field separator |
| RS | `0x1E` | `^^` | end of record |
| GS | `0x1D` | `^]` | reserved, never sent |

The caret notation is documentation only. The wire carries the single control
byte, not the characters `^`, `_`, `^` and so on.

A server record has this field order:

```
ip^_port^_name^_map^_gametype^_clients^_maxclients^_password^_version^_key^^
```

The trailing `key` is required. A record without it is rejected.

| # | field | type | rules |
|---|---|---|---|
| 1 | `ip` | text | heartbeat: ignored when `CF-Connecting-IP` is present, otherwise used as the client IP |
| 2 | `port` | decimal | `1`-`65535`, no leading zeros |
| 3 | `name` | UTF-8 | stored in `hostName[32]`; server keeps at most **31 UTF-8 bytes**, cut on a code point boundary |
| 4 | `map` | UTF-8 | stored in `mapName[32]`; at most **31 UTF-8 bytes**, cut on a code point boundary |
| 5 | `gametype` | UTF-8 | stored in `gameType[16]`; at most **15 UTF-8 bytes**, cut on a code point boundary |
| 6 | `clients` | decimal | `0`-`255` |
| 7 | `maxclients` | decimal | `1`-`255`, and `clients <= maxclients` |
| 8 | `password` | decimal | `0` or `1` |
| 9 | `version` | UTF-8 | server-side safety cap of 31 UTF-8 bytes, cut on a code point boundary |
| 10 | `key` | hex | required; exactly 32 hex characters (case-insensitive). The Worker stores only its SHA-256 hash |

A record with fewer or more than ten fields is rejected with `400`; there is no
keyless heartbeat.

The `key` is generated once by the game server and kept in `config.cfg` as the
archived `bo1_master_key` dvar. The Worker never stores or returns the raw key;
`GET /servers` still has only the nine public fields.

The 31/31/15 byte caps leave room for the NUL terminator in the game's
`char[32]`/`char[32]`/`char[16]` buffers. Truncation never splits a UTF-8
sequence.

Every field must be valid UTF-8. Bytes `0x20`-`0x7E` are allowed, as are valid
UTF-8 multibyte sequences (which are always `>= 0x80` and therefore cannot be
mistaken for a separator). Bytes `0x00`-`0x1F` and `0x7F` are rejected, so a
field can never contain US, RS or GS. Invalid UTF-8 (for example an overlong
sequence or a lone continuation byte) is rejected. A heartbeat body is limited
to 4096 bytes.

A `down` record has exactly three fields and always requires the key:

```
down^_3074^_0123456789abcdef0123456789abcdef^^
```

`updated_at` is stored by the server and is not on the wire.

## Endpoints

| method | path | success | notes |
|---|---|---|---|
| `POST` | `/heartbeat` | `204 No Content` | one ten-field server record, or the three-field `down` record |
| `GET` | `/servers` | `200` | all live records, each terminated by RS |
| `GET` | `/health` | `200` | `ok <count>\n` |
| any | other path | `404` | plain text |

### `POST /heartbeat`

The public IP is the `CF-Connecting-IP` header. Cloudflare sets and protects this
header in production. When it is absent (local dev only), field 1 of the body is
used instead. The body IP is ignored whenever the header exists.

The record is upserted under `(ip, port)`, so one server has one row. A keyed
row rejects a heartbeat or `down` whose key hash does not match. A `down` record
deletes `(ip, port)` for the caller's IP; a keyed row needs the matching key in
field 3. `down` has no IP field, so local tests must send `CF-Connecting-IP`
explicitly.

Only IPv4 is supported. A heartbeat with an IPv6 `CF-Connecting-IP` or body IP
is rejected with `400`, because the game's `netadr_t` cannot represent it.

Status codes:

- `204` stored, deleted, or a same-key heartbeat inside the 2 s minimum.
- `400` malformed record, wrong field count (including a missing key), bad port/counts, bad IP, bad key, or invalid field bytes.
- `409` a key that does not match the keyed row and the row is not stale.
- `413` body over 4096 bytes.
- `429` the per-IP cap is reached for a new `(ip, port)`.
- `503` the global row cap is reached for a new `(ip, port)`.
- `405` wrong method.

### `GET /servers`

Prunes stale rows, then returns the list sorted by stored IP string and numeric
port. Every record ends with RS; there is no extra newline and no JSON wrapper.
An empty list is a `200` with an empty body. The record is still the nine
public fields; `key_hash` and `updated_at` never leave the Durable Object. The
response is:

```
Content-Type: text/plain; charset=utf-8
Cache-Control: public, max-age=10
```

The Worker also stores this response in the Cache API for 10 s, so repeated
client reads do not each cost a Worker and Durable Object request.

### `GET /health`

Prunes stale rows and returns `ok <count>\n`, for example `ok 12\n`, with:

```
Content-Type: text/plain; charset=utf-8
Cache-Control: no-store
```

## TTL, cap and free-tier budget

- Heartbeat interval: **300 s** (client side). A server also sends one record within
  **2 s** of a player joining or leaving, so the player count in `/servers` stays
  current between regular heartbeats. A burst of joins is coalesced into one or two
  records by that 2 s minimum spacing; with all four master URLs set that is at most
  20 requests / 10 s from one server IP. The Worker also treats a same-key
  heartbeat inside 2 s as a `204` no-op.
- Key takeover: a row whose key has not been updated for **660 s** may be
  replaced by a heartbeat carrying a different valid key. This is the recovery
  path for a server that lost `bo1_master_key` in a crash.
- Expiry: a row older than **900 s** is pruned on every `/servers` read,
  `/health` read and accepted heartbeat.
- Global cap: **5000** rows. A heartbeat for an existing `(ip, port)` still
  succeeds at the cap; a heartbeat for a new key returns `503`
  (`server list is full`).
- Per-IP cap: **16** rows. A new `(ip, port)` past the cap returns `429`; an
  existing row can still update.
- One heartbeat costs one Worker request, one Durable Object request and one row
  write (pruning may add deletes). At a 300 s heartbeat, one server sends 288
  heartbeats/day.
- The free plan includes 100,000 Worker requests/day, so the list reaches that
  budget at roughly **300-350 servers** before client `GET /servers` traffic.
  Client reads also cost one Worker and one Durable Object request each when the
  10 s Cache API entry misses.
- The Durable Object also has daily row-read and row-write limits. A
  `GET /servers` reads one row per live server, so frequent full-list reads
  matter more than the number of stored rows.

## Local development

Requires Node 20 or newer (`npx`). Wrangler is not installed globally:

```bash
cd masterserver/cloudflare
npx --yes wrangler@4.170.0 dev --local --port 8787
```

The local Durable Object persists SQLite state under `.wrangler/` by default
(git-ignored). Point `--persist-to` at a temporary directory if the state should
not survive between runs.

To change the dev/test limits, copy `.dev.vars.example` to `.dev.vars` and edit
it. All variables are dev/test helpers; leave them unset in production so the
defaults (900 s, 5000 rows, 16 rows per IP, 660 s stale takeover) apply:

```
MASTER_TTL_SECONDS=900
MASTER_MAX_ENTRIES=5000
MASTER_MAX_PER_IP=16
MASTER_STALE_TAKEOVER_SECONDS=660
```

`wrangler dev` also accepts one-off values, useful for a short expiry/cap/key
test:

```bash
npx --yes wrangler@4.170.0 dev --local --port 8787 \
  --var MASTER_TTL_SECONDS:8 --var MASTER_MAX_PER_IP:2 \
  --var MASTER_STALE_TAKEOVER_SECONDS:3
```

### Manual checks

In Git Bash / WSL, `printf` writes the raw control bytes (`\037` is US, `\036`
is RS). Do not use an editor or PowerShell `Set-Content`; both may add a BOM or a
newline.

```bash
printf '203.0.113.7\0373074\037Test server\037zombie_pentagon\037zom\0370\0374\0370\0371.0\0370123456789abcdef0123456789abcdef\036' > hb.bin
curl.exe -i -X POST --data-binary @hb.bin \
  -H 'CF-Connecting-IP: 203.0.113.7' \
  http://127.0.0.1:8787/heartbeat

curl.exe -s http://127.0.0.1:8787/servers | xxd
curl.exe -s http://127.0.0.1:8787/health

printf 'down\0373074\0370123456789abcdef0123456789abcdef\036' > down.bin
curl.exe -i -X POST --data-binary @down.bin \
  -H 'CF-Connecting-IP: 203.0.113.7' \
  http://127.0.0.1:8787/heartbeat
```

A key mismatch returns `409`. A nine-field heartbeat with no key, and a
two-field `down`, are rejected with `400`:

```bash
printf '203.0.113.7\0373074\037Wrong key\037zombie_pentagon\037zom\0370\0374\0370\0371.0\037ffffffffffffffffffffffffffffffff\036' > hb2.bin
curl.exe -i -X POST --data-binary @hb2.bin \
  -H 'CF-Connecting-IP: 203.0.113.7' \
  http://127.0.0.1:8787/heartbeat

printf '203.0.113.7\0373074\037No key\037zombie_pentagon\037zom\0370\0374\0370\0371.0\036' > hb-nokey.bin
curl.exe -i -X POST --data-binary @hb-nokey.bin \
  -H 'CF-Connecting-IP: 203.0.113.7' \
  http://127.0.0.1:8787/heartbeat

printf 'down\0373074\036' > down-legacy.bin
curl.exe -i -X POST --data-binary @down-legacy.bin \
  -H 'CF-Connecting-IP: 203.0.113.7' \
  http://127.0.0.1:8787/heartbeat
```

On Windows without `xxd`, use `curl.exe -s -o servers.bin ...` and
`Format-Hex servers.bin` in PowerShell to inspect the bytes.

## Rate limiting (free WAF rule)

Deploy this as configuration, not in the repository. On the free plan there is
one rate-limiting rule, so use it for heartbeats and leave `/servers`
unthrottled:

1. Cloudflare dashboard -> the zone -> **Security -> WAF -> Rate limiting
   rules -> Create rule**.
2. Name: `bo1zm heartbeat`.
3. Matching expression: `http.request.uri.path eq "/heartbeat"`.
4. Rate: **20 requests per 10 seconds**, counting by **IP**.
5. Action: **Block** (or managed challenge).

This bounds heartbeat abuse without throttling the client's server-list reads.
The server's 2 s minimum spacing for join/leave heartbeats keeps a full 10-player
connect burst under this rule even when four master URLs are configured.
It is a dashboard setting, not part of `wrangler.toml`.

## Deploy

1. Log in with an account that can create Workers:

   ```bash
   npx --yes wrangler@4.170.0 login
   ```

   Or create an account API token (**Manage Account -> API Tokens -> Create
   Token**). The **Edit Cloudflare Workers** template fills these rows; if you
   build a custom token, add only what this Worker uses. The `workers.dev` URL
   has no custom route, so no zone permission is required.

   | Tab | Permission | Needed here |
   |---|---|---|
   | Account | Workers Scripts -> Edit ("Write") | Yes: deploys the script and applies the `[[migrations]]` Durable Object migration |
   | Account | Account Settings -> Read | Optional: account lookup; harmless, part of the template |
   | Account | Workers Tail -> Read | Optional: `wrangler tail` logs only |
   | Account | Workers KV Storage -> Edit | No: template padding, this Worker has no KV binding |
   | Account | Workers R2 Storage -> Edit | No: template padding, no R2 binding |
   | Account | Durable Objects -> Edit | Only if the dashboard offers a separate row; Worker Editor access already covers its own Durable Object |
   | User | User Details -> Read | Recommended: `wrangler whoami`, part of the template |
   | User | User Memberships -> Read | Optional: account listing, redundant with an explicit account ID |
   | Zone | Workers Routes -> Edit ("Write") | Only if you enable the custom-domain `routes` block below; then scope it to that one zone |

   Scope **Account resources** to the specific account, not "All accounts".
   The minimum token for this Worker is Account / Workers Scripts: Edit plus
   User / User Details: Read.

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

2. From `masterserver/cloudflare/`:

   ```bash
   npx --yes wrangler@4.170.0 deploy
   ```

3. Wrangler prints the `https://bo1zm-master.<subdomain>.workers.dev` URL. Put
   it in the client config:

   ```
   set bo1_master_url1 "https://bo1zm-master.<subdomain>.workers.dev"
   ```

   The first label comes from `name` in `wrangler.toml`; change it to get a
   different URL, for example `name = "bo1zm-a1b2c3d4"` gives
   `https://bo1zm-a1b2c3d4.<subdomain>.workers.dev`. Names with `workers.dev`
   must be at most 63 characters, use only letters, digits and dashes, and not
   start or end with a dash. A random name makes the URL harder to guess but is
   not authentication; the master-server protocol has no client auth.

   `<subdomain>` is the whole account's workers.dev subdomain, changed under
   **Workers & Pages -> "Your subdomain" -> Change**. Renaming it affects every
   Worker on the account. Changing `name` deploys a new Worker: the old URL
   keeps serving until that Worker is deleted, and clients must be moved to the
   new `bo1_master_url1`.

No token, account id or real domain is committed. `example-client.cfg` uses
`https://example.workers.dev` as a placeholder.

An optional custom domain can be enabled by uncommenting the `routes` block in
`wrangler.toml` and replacing `master.example.com`; it requires the zone to be
active on the same account. Workers.dev stays enabled.

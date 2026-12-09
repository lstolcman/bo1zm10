import { DurableObject } from "cloudflare:workers";

// Wire separators. The README writes them as ^_, ^^ and ^] only for
// readability; the wire always carries the single control byte.
const US = 0x1f; // field separator
const RS = 0x1e; // record terminator
const GS = 0x1d; // reserved, must never appear

const DEFAULT_TTL_SECONDS = 900;
const DEFAULT_MAX_ENTRIES = 5000;
const DEFAULT_MAX_PER_IP = 16;
// A keyed row that has not been updated for this long can be taken over by a
// different key. That is how a server recovers after a crash lost its key
// before config.cfg was written. Keep it below the TTL so the row still exists.
const DEFAULT_STALE_TAKEOVER_SECONDS = 660;
const MIN_HEARTBEAT_SECONDS = 2;
const MAX_HEARTBEAT_BYTES = 4096;
const SERVER_FIELD_COUNT = 9;
const KEY_LENGTH = 32;
const KEY_RE = /^[0-9a-fA-F]{32}$/;

// C buffers in the game are hostName[32], mapName[32] and gameType[16].
// Keep room for the NUL terminator and never split a UTF-8 code point.
const HOST_NAME_MAX_BYTES = 31;
const MAP_NAME_MAX_BYTES = 31;
const GAME_TYPE_MAX_BYTES = 15;
const VERSION_MAX_BYTES = 31;

const UTF8_DECODER = new TextDecoder("utf-8", { fatal: true });
const UTF8_ENCODER = new TextEncoder();
const IPV4_RE =
  /^(?:(?:25[0-5]|2[0-4][0-9]|1[0-9][0-9]|[1-9]?[0-9])\.){3}(?:25[0-5]|2[0-4][0-9]|1[0-9][0-9]|[1-9]?[0-9])$/;

export interface Env {
  MASTER: DurableObjectNamespace;
  // Dev/test overrides only. Production uses 900 s, 5000 entries, 16 rows per
  // IP and a 660 s stale takeover.
  MASTER_TTL_SECONDS?: string;
  MASTER_MAX_ENTRIES?: string;
  MASTER_MAX_PER_IP?: string;
  MASTER_STALE_TAKEOVER_SECONDS?: string;
}

interface ServerRow {
  ip: string;
  port: number;
  name: string;
  map: string;
  gametype: string;
  clients: number;
  maxclients: number;
  password: number;
  version: string;
  updated_at: number;
}

interface KeyedServerRow extends ServerRow {
  key_hash: string;
}

type ParsedRecord = { fields: string[] } | { error: string };

export default {
  async fetch(request: Request, env: Env, ctx: ExecutionContext): Promise<Response> {
    // The list changes only when a server heartbeats, so a short edge cache
    // saves both Worker and Durable Object requests. Heartbeat and health stay
    // uncached. Keep this in step with the Cache-Control header on /servers.
    const url = new URL(request.url);
    if (request.method === "GET" && url.pathname === "/servers") {
      const cache = caches.default;
      const hit = await cache.match(request);
      if (hit) return hit;

      const id = env.MASTER.idFromName("global");
      const response = await env.MASTER.get(id).fetch(request);
      if (response.status === 200) {
        ctx.waitUntil(cache.put(request, response.clone()));
      }
      return response;
    }

    const id = env.MASTER.idFromName("global");
    return env.MASTER.get(id).fetch(request);
  },
};

export class Master extends DurableObject<Env> {
  constructor(ctx: DurableObjectState, env: Env) {
    super(ctx, env);
    ctx.storage.sql.exec(`
      CREATE TABLE IF NOT EXISTS servers (
        ip TEXT NOT NULL,
        port INTEGER NOT NULL,
        name TEXT NOT NULL,
        map TEXT NOT NULL,
        gametype TEXT NOT NULL,
        clients INTEGER NOT NULL,
        maxclients INTEGER NOT NULL,
        password INTEGER NOT NULL,
        version TEXT NOT NULL,
        key_hash TEXT NOT NULL DEFAULT '',
        updated_at INTEGER NOT NULL,
        PRIMARY KEY (ip, port)
      ) WITHOUT ROWID
    `);
    // The first deployed table had no key_hash. Add it in place so the
    // existing list (and its rows) survives the upgrade.
    const columns = ctx.storage.sql
      .exec<{ name: string }>("PRAGMA table_info(servers)")
      .toArray();
    if (!columns.some((column) => column.name === "key_hash")) {
      ctx.storage.sql.exec(
        "ALTER TABLE servers ADD COLUMN key_hash TEXT NOT NULL DEFAULT ''",
      );
    }
    ctx.storage.sql.exec(
      "CREATE INDEX IF NOT EXISTS servers_updated_at ON servers (updated_at)",
    );
  }

  async fetch(request: Request): Promise<Response> {
    const path = new URL(request.url).pathname;

    if (path === "/heartbeat") {
      if (request.method !== "POST") return methodNotAllowed("POST");
      return this.heartbeat(request);
    }
    if (path === "/servers") {
      if (request.method !== "GET") return methodNotAllowed("GET");
      return this.listServers();
    }
    if (path === "/health") {
      if (request.method !== "GET") return methodNotAllowed("GET");
      return this.health();
    }
    if (path === "/") {
      if (request.method !== "GET") return methodNotAllowed("GET");
      return this.index();
    }
    return plain("not found\n", 404);
  }

  private get sql() {
    return this.ctx.storage.sql;
  }

  private settings(): {
    ttlSeconds: number;
    maxEntries: number;
    maxPerIp: number;
    staleTakeoverSeconds: number;
  } {
    const ttlSeconds = positiveInt(this.env.MASTER_TTL_SECONDS, DEFAULT_TTL_SECONDS);
    // A short dev TTL must also shorten the takeover window, otherwise a test
    // row is pruned before it can ever be taken over.
    const configuredTakeover = positiveInt(
      this.env.MASTER_STALE_TAKEOVER_SECONDS,
      DEFAULT_STALE_TAKEOVER_SECONDS,
    );
    return {
      ttlSeconds,
      maxEntries: positiveInt(this.env.MASTER_MAX_ENTRIES, DEFAULT_MAX_ENTRIES),
      maxPerIp: positiveInt(this.env.MASTER_MAX_PER_IP, DEFAULT_MAX_PER_IP),
      staleTakeoverSeconds: Math.max(1, Math.min(configuredTakeover, ttlSeconds - 1)),
    };
  }

  private prune(ttlSeconds: number): void {
    const cutoff = Math.floor(Date.now() / 1000) - ttlSeconds;
    this.sql.exec("DELETE FROM servers WHERE updated_at < ?", cutoff);
  }

  private async heartbeat(request: Request): Promise<Response> {
    const body = new Uint8Array(await request.arrayBuffer());
    if (body.length > MAX_HEARTBEAT_BYTES) {
      return plain("heartbeat record is too large\n", 413);
    }

    const parsed = parseRecord(body);
    if ("error" in parsed) {
      return plain(`bad heartbeat: ${parsed.error}\n`, 400);
    }
    const fields = parsed.fields;

    if (fields.length === 2 && fields[0] === "down") {
      return this.down(request, fields[1]);
    }
    if (fields.length === 3 && fields[0] === "down") {
      return this.down(request, fields[1], fields[2]);
    }

    let keyField: string | null = null;
    if (fields.length === SERVER_FIELD_COUNT) {
      keyField = null; // legacy heartbeat, no key
    } else if (fields.length === SERVER_FIELD_COUNT + 1) {
      keyField = fields[SERVER_FIELD_COUNT];
    } else {
      return plain(
        `bad heartbeat: expected ${SERVER_FIELD_COUNT} or ${SERVER_FIELD_COUNT + 1} fields or a down record, got ${fields.length}\n`,
        400,
      );
    }

    const port = parsePort(fields[1]);
    if (port === null) return plain("bad heartbeat: invalid port\n", 400);

    const headerIp = publicIp(request);
    const ip = headerIp ?? fields[0];
    if (ip.length === 0) return plain("bad heartbeat: missing client IP\n", 400);
    // The game and the Worker are IPv4 only. A dual-stack connection would
    // otherwise store an IPv6 row the client cannot parse.
    if (!isIpv4(ip)) return plain("bad heartbeat: invalid client IP\n", 400);

    let key: string | null = null;
    if (keyField !== null) {
      key = normalizeKey(keyField);
      if (key === null) {
        return plain("bad heartbeat: key must be 32 hex characters\n", 400);
      }
    }
    const keyHash = key === null ? "" : await sha256Hex(key);

    const clients = parseCount(fields[5], 0, 255);
    const maxclients = parseCount(fields[6], 1, 255);
    if (clients === null || maxclients === null) {
      return plain("bad heartbeat: invalid player counts\n", 400);
    }
    if (clients > maxclients) {
      return plain("bad heartbeat: clients exceeds maxclients\n", 400);
    }

    const password = fields[7] === "0" ? 0 : fields[7] === "1" ? 1 : null;
    if (password === null) {
      return plain("bad heartbeat: password must be 0 or 1\n", 400);
    }

    const name = truncateUtf8(fields[2], HOST_NAME_MAX_BYTES);
    const map = truncateUtf8(fields[3], MAP_NAME_MAX_BYTES);
    const gametype = truncateUtf8(fields[4], GAME_TYPE_MAX_BYTES);
    const version = truncateUtf8(fields[8], VERSION_MAX_BYTES);

    const { ttlSeconds, maxEntries, maxPerIp, staleTakeoverSeconds } = this.settings();
    this.prune(ttlSeconds);

    const now = Math.floor(Date.now() / 1000);
    const existing = this.sql
      .exec<Pick<KeyedServerRow, "key_hash" | "updated_at">>(
        "SELECT key_hash, updated_at FROM servers WHERE ip = ? AND port = ?",
        ip,
        port,
      )
      .toArray();

    if (existing.length > 0) {
      const row = existing[0];
      const rowKey = row.key_hash ?? "";
      if (rowKey !== "") {
        if (keyHash !== rowKey) {
          const stale =
            now - Number(row.updated_at) >= staleTakeoverSeconds;
          // Only a fresh key may take over. A legacy heartbeat must not be
          // able to clear the key of a live server after the stale window.
          if (key === null || !stale) {
            return plain("server key does not match\n", 409);
          }
        }
      }
      // The server already coalesces join/leave heartbeats at 2 s. This no-op
      // keeps a misconfigured 1 s interval from costing Durable Object writes.
      if (rowKey === keyHash && now - Number(row.updated_at) < MIN_HEARTBEAT_SECONDS) {
        return noContent();
      }
    } else {
      const { count: ipCount } = this.sql
        .exec<{ count: number }>(
          "SELECT COUNT(*) AS count FROM servers WHERE ip = ?",
          ip,
        )
        .one();
      if (Number(ipCount) >= maxPerIp) {
        return plain("too many servers from this IP\n", 429);
      }
      const { count } = this.sql
        .exec<{ count: number }>("SELECT COUNT(*) AS count FROM servers")
        .one();
      if (Number(count) >= maxEntries) {
        return plain("server list is full\n", 503);
      }
    }

    this.sql.exec(
      `INSERT INTO servers
        (ip, port, name, map, gametype, clients, maxclients, password, version, key_hash, updated_at)
       VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
       ON CONFLICT (ip, port) DO UPDATE SET
         name = excluded.name,
         map = excluded.map,
         gametype = excluded.gametype,
         clients = excluded.clients,
         maxclients = excluded.maxclients,
         password = excluded.password,
         version = excluded.version,
         key_hash = excluded.key_hash,
         updated_at = excluded.updated_at`,
      ip,
      port,
      name,
      map,
      gametype,
      clients,
      maxclients,
      password,
      version,
      keyHash,
      now,
    );

    return noContent();
  }

  private async down(
    request: Request,
    portField: string,
    keyField?: string,
  ): Promise<Response> {
    const port = parsePort(portField);
    if (port === null) return plain("bad heartbeat: invalid port\n", 400);

    const ip = publicIp(request);
    if (ip === null) return plain("bad heartbeat: missing CF-Connecting-IP\n", 400);
    if (!isIpv4(ip)) {
      return plain("bad heartbeat: invalid client IP\n", 400);
    }

    let key: string | null = null;
    if (keyField !== undefined) {
      key = normalizeKey(keyField);
      if (key === null) {
        return plain("bad heartbeat: key must be 32 hex characters\n", 400);
      }
    }
    const keyHash = key === null ? "" : await sha256Hex(key);

    const existing = this.sql
      .exec<Pick<KeyedServerRow, "key_hash">>(
        "SELECT key_hash FROM servers WHERE ip = ? AND port = ?",
        ip,
        port,
      )
      .toArray();

    if (existing.length > 0) {
      const rowKey = existing[0].key_hash ?? "";
      if (rowKey !== "") {
        if (key === null) {
          return plain("server key required\n", 403);
        }
        if (keyHash !== rowKey) {
          return plain("server key does not match\n", 409);
        }
      }
    }

    this.sql.exec("DELETE FROM servers WHERE ip = ? AND port = ?", ip, port);
    return noContent();
  }

  private listServers(): Response {
    const { ttlSeconds } = this.settings();
    this.prune(ttlSeconds);

    const rows = this.sql
      .exec<ServerRow>(
        `SELECT ip, port, name, map, gametype, clients, maxclients, password, version, updated_at
         FROM servers
         ORDER BY ip, port`,
      )
      .toArray();

    let body = "";
    for (const row of rows) {
      body +=
        [
          row.ip,
          String(row.port),
          row.name,
          row.map,
          row.gametype,
          String(row.clients),
          String(row.maxclients),
          String(row.password),
          row.version,
        ].join("\x1f") + "\x1e";
    }

    return plain(body, 200, "public, max-age=10");
  }

  private index(): Response {
    const { ttlSeconds } = this.settings();
    this.prune(ttlSeconds);

    const rows = this.sql
      .exec<ServerRow>(
        `SELECT ip, port, name, map, gametype, clients, maxclients, password, version, updated_at
         FROM servers
         ORDER BY name, ip, port`,
      )
      .toArray();

    let body = "<!doctype html>\n<meta charset=\"utf-8\">\n<title>BO1 servers</title>\n";
    body += "<table border=\"1\" cellpadding=\"4\" cellspacing=\"0\">\n";
    body +=
      "<thead><tr><th>Server</th><th>Map</th><th>Players</th><th>Address</th></tr></thead>\n<tbody>\n";
    if (rows.length === 0) {
      body += "<tr><td colspan=\"4\">No servers</td></tr>\n";
    } else {
      for (const row of rows) {
        body +=
          `<tr><td>${escapeHtml(row.name)}</td><td>${escapeHtml(row.map)}</td>` +
          `<td>${row.clients}/${row.maxclients}</td><td>${escapeHtml(row.ip)}:${row.port}</td></tr>\n`;
      }
    }
    body += "</tbody>\n</table>\n";
    return html(body, 200, "no-store");
  }

  private health(): Response {
    const { ttlSeconds } = this.settings();
    this.prune(ttlSeconds);

    const { count } = this.sql
      .exec<{ count: number }>("SELECT COUNT(*) AS count FROM servers")
      .one();

    return plain(`ok ${Number(count)}\n`, 200, "no-store");
  }
}

function plain(body: string, status: number, cacheControl?: string): Response {
  const headers = new Headers({ "Content-Type": "text/plain; charset=utf-8" });
  if (cacheControl !== undefined) headers.set("Cache-Control", cacheControl);
  return new Response(body, { status, headers });
}

function noContent(): Response {
  return new Response(null, {
    status: 204,
    headers: { "Cache-Control": "no-store" },
  });
}

async function sha256Hex(value: string): Promise<string> {
  const digest = await crypto.subtle.digest("SHA-256", UTF8_ENCODER.encode(value));
  let hex = "";
  for (const byte of new Uint8Array(digest)) {
    hex += byte.toString(16).padStart(2, "0");
  }
  return hex;
}

function normalizeKey(value: string): string | null {
  if (value.length !== KEY_LENGTH || !KEY_RE.test(value)) return null;
  return value.toLowerCase();
}

function html(body: string, status: number, cacheControl?: string): Response {
  const headers = new Headers({ "Content-Type": "text/html; charset=utf-8" });
  if (cacheControl !== undefined) headers.set("Cache-Control", cacheControl);
  return new Response(body, { status, headers });
}

function escapeHtml(value: string): string {
  return value
    .replace(/&/g, "&amp;")
    .replace(/</g, "&lt;")
    .replace(/>/g, "&gt;")
    .replace(/"/g, "&quot;")
    .replace(/'/g, "&#39;");
}

function methodNotAllowed(allow: string): Response {
  return new Response("method not allowed\n", {
    status: 405,
    headers: {
      "Allow": allow,
      "Content-Type": "text/plain; charset=utf-8",
    },
  });
}

function positiveInt(value: string | undefined, fallback: number): number {
  if (value === undefined || value === "") return fallback;
  const parsed = Number(value);
  if (!Number.isSafeInteger(parsed) || parsed <= 0) return fallback;
  return parsed;
}

function parseRecord(body: Uint8Array): ParsedRecord {
  if (body.length === 0) return { error: "empty body" };
  if (body[body.length - 1] !== RS) {
    return { error: "record must end with RS (0x1e)" };
  }

  const payload = body.subarray(0, body.length - 1);
  if (payload.includes(RS)) {
    return { error: "record contains RS inside a field" };
  }
  if (payload.includes(GS)) {
    return { error: "record contains the reserved GS byte" };
  }

  const fields: string[] = [];
  let start = 0;
  for (let i = 0; i <= payload.length; i++) {
    if (i !== payload.length && payload[i] !== US) continue;

    const raw = payload.subarray(start, i);
    for (const byte of raw) {
      if (byte < 0x20 || byte === 0x7f) {
        return { error: `field ${fields.length + 1} contains a control byte` };
      }
    }

    try {
      fields.push(UTF8_DECODER.decode(raw));
    } catch {
      return { error: `field ${fields.length + 1} is not valid UTF-8` };
    }
    start = i + 1;
  }

  return { fields };
}

function publicIp(request: Request): string | null {
  const header = request.headers.get("CF-Connecting-IP");
  if (header === null || header.trim() === "") return null;
  return header.trim();
}

function parsePort(value: string): number | null {
  if (!/^[1-9][0-9]{0,4}$/.test(value)) return null;
  const port = Number(value);
  return port <= 65535 ? port : null;
}

function parseCount(value: string, min: number, max: number): number | null {
  if (!/^(0|[1-9][0-9]*)$/.test(value)) return null;
  const count = Number(value);
  return count >= min && count <= max ? count : null;
}

function isIpv4(value: string): boolean {
  return value.length > 0 && value.length <= 15 && IPV4_RE.test(value);
}

function truncateUtf8(value: string, maxBytes: number): string {
  let used = 0;
  let out = "";
  for (const codePoint of value) {
    const size = UTF8_ENCODER.encode(codePoint).length;
    if (used + size > maxBytes) break;
    used += size;
    out += codePoint;
  }
  return out;
}

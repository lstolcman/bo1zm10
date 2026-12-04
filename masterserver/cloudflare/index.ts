import { DurableObject } from "cloudflare:workers";

// Wire separators. The README writes them as ^_, ^^ and ^] only for
// readability; the wire always carries the single control byte.
const US = 0x1f; // field separator
const RS = 0x1e; // record terminator
const GS = 0x1d; // reserved, must never appear

const DEFAULT_TTL_SECONDS = 900;
const DEFAULT_MAX_ENTRIES = 5000;
const MAX_HEARTBEAT_BYTES = 4096;
const SERVER_FIELD_COUNT = 9;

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
  // Dev/test overrides only. Production uses 900 s and 5000 entries.
  MASTER_TTL_SECONDS?: string;
  MASTER_MAX_ENTRIES?: string;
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

type ParsedRecord = { fields: string[] } | { error: string };

export default {
  async fetch(request: Request, env: Env): Promise<Response> {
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
        updated_at INTEGER NOT NULL,
        PRIMARY KEY (ip, port)
      ) WITHOUT ROWID
    `);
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

  private settings(): { ttlSeconds: number; maxEntries: number } {
    return {
      ttlSeconds: positiveInt(this.env.MASTER_TTL_SECONDS, DEFAULT_TTL_SECONDS),
      maxEntries: positiveInt(this.env.MASTER_MAX_ENTRIES, DEFAULT_MAX_ENTRIES),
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
    if (fields.length !== SERVER_FIELD_COUNT) {
      return plain(
        `bad heartbeat: expected ${SERVER_FIELD_COUNT} fields or a down record, got ${fields.length}\n`,
        400,
      );
    }

    const port = parsePort(fields[1]);
    if (port === null) return plain("bad heartbeat: invalid port\n", 400);

    const headerIp = publicIp(request);
    const ip = headerIp ?? fields[0];
    if (ip.length === 0) return plain("bad heartbeat: missing client IP\n", 400);
    if (!isIpAddress(ip)) return plain("bad heartbeat: invalid client IP\n", 400);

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

    const { ttlSeconds, maxEntries } = this.settings();
    this.prune(ttlSeconds);

    const existing = this.sql
      .exec("SELECT 1 FROM servers WHERE ip = ? AND port = ?", ip, port)
      .toArray();
    if (existing.length === 0) {
      const { count } = this.sql
        .exec<{ count: number }>("SELECT COUNT(*) AS count FROM servers")
        .one();
      if (Number(count) >= maxEntries) {
        return plain("server list is full\n", 503);
      }
    }

    const now = Math.floor(Date.now() / 1000);
    this.sql.exec(
      `INSERT INTO servers
        (ip, port, name, map, gametype, clients, maxclients, password, version, updated_at)
       VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?)
       ON CONFLICT (ip, port) DO UPDATE SET
         name = excluded.name,
         map = excluded.map,
         gametype = excluded.gametype,
         clients = excluded.clients,
         maxclients = excluded.maxclients,
         password = excluded.password,
         version = excluded.version,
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
      now,
    );

    return new Response(null, {
      status: 204,
      headers: { "Cache-Control": "no-store" },
    });
  }

  private down(request: Request, portField: string): Response {
    const port = parsePort(portField);
    if (port === null) return plain("bad heartbeat: invalid port\n", 400);

    const ip = publicIp(request);
    if (ip === null) return plain("bad heartbeat: missing CF-Connecting-IP\n", 400);
    if (!isIpAddress(ip)) {
      return plain("bad heartbeat: invalid client IP\n", 400);
    }

    this.sql.exec("DELETE FROM servers WHERE ip = ? AND port = ?", ip, port);
    return new Response(null, {
      status: 204,
      headers: { "Cache-Control": "no-store" },
    });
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

function isIpAddress(value: string): boolean {
  if (value.length === 0 || value.length > 64) return false;
  if (IPV4_RE.test(value)) return true;
  if (!value.includes(":")) return false;
  try {
    new URL(`http://[${value}]/`);
    return true;
  } catch {
    return false;
  }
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

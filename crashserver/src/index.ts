// Task 23: crash report collector.
//
// One Worker, one R2 bucket. POST /upload/<secret> stores the raw zip under
// YYYY-MM-DD/<name>.zip. The bucket is private; GET /stats is token-protected
// and GET /health is public.

interface Env {
  CRASH_BUCKET: R2Bucket;
  CRASH_PATH_SECRET: string;
  CRASH_MAX_BYTES: string;
  STATS_TOKEN?: string;
}

const HARD_MAX_BYTES = 20 * 1024 * 1024;
const DEFAULT_CAP_BYTES = 1024 * 1024 * 1024;
// <YYYYMMDD>-<HHMMSS>-<build>[-dirty]-<client|server>[-N].zip
const NAME_RE = /^[0-9]{8}-[0-9]{6}-[A-Za-z0-9._-]{1,80}\.zip$/;

function text(body: string, status = 200): Response {
  return new Response(body, {
    status,
    headers: { "content-type": "text/plain; charset=utf-8", "cache-control": "no-store" },
  });
}

function json(value: unknown, status = 200): Response {
  return new Response(JSON.stringify(value) + "\n", {
    status,
    headers: { "content-type": "application/json; charset=utf-8", "cache-control": "no-store" },
  });
}

function num(value: string | undefined, fallback: number): number {
  const n = Number(value);
  return Number.isFinite(n) && n > 0 ? Math.floor(n) : fallback;
}

function pad(n: number): string {
  return n < 10 ? `0${n}` : `${n}`;
}

function keyFor(name: string, when: Date): string {
  return `${when.getUTCFullYear()}-${pad(when.getUTCMonth() + 1)}-${pad(when.getUTCDate())}/${name}`;
}

function isZip(head: Uint8Array): boolean {
  return head.length >= 4 && head[0] === 0x50 && head[1] === 0x4b && head[2] === 0x03 && head[3] === 0x04;
}

function meta(request: Request, name: string): string {
  return (request.headers.get(name) ?? "").replace(/[\r\n]/g, " ").trim().slice(0, 200);
}

async function listAll(bucket: R2Bucket): Promise<{ total: number; objects: R2Object[] }> {
  let total = 0;
  const objects: R2Object[] = [];
  let cursor: string | undefined;
  do {
    const page = await bucket.list({ limit: 1000, cursor });
    for (const object of page.objects) {
      total += object.size;
      objects.push(object);
    }
    cursor = page.truncated ? page.cursor : undefined;
  } while (cursor);
  return { total, objects };
}

// list() is lexicographic. The key prefix is date-ordered, but an older bucket
// can still hold YYYY/MM/DD keys from before the switch, so sort by upload time
// instead of trusting the key order.
function oldestFirst(objects: R2Object[]): R2Object[] {
  return objects.slice().sort((a, b) => a.uploaded.getTime() - b.uploaded.getTime());
}

// Delete oldest-first until the bucket is at or under the cap.
async function enforceCap(bucket: R2Bucket, cap: number): Promise<number> {
  const { total, objects } = await listAll(bucket);
  if (total <= cap) return total;
  const victims: string[] = [];
  let over = total;
  for (const object of oldestFirst(objects)) {
    if (over <= cap) break;
    victims.push(object.key);
    over -= object.size;
    if (victims.length >= 1000) break;
  }
  if (victims.length) await bucket.delete(victims);
  return over;
}

async function upload(request: Request, env: Env): Promise<Response> {
  if (request.method !== "POST") return text("method not allowed\n", 405);

  const length = Number(request.headers.get("content-length") ?? "0");
  if (!Number.isFinite(length) || length <= 0) return text("content-length required\n", 411);
  if (length > HARD_MAX_BYTES) return text("report too large (20 MiB)\n", 413);

  const cap = num(env.CRASH_MAX_BYTES, DEFAULT_CAP_BYTES);
  if (length > cap) return text("report larger than the bucket cap\n", 413);

  const name = meta(request, "x-bo1-name");
  if (!NAME_RE.test(name)) return text("bad report name\n", 400);

  const contentType = (request.headers.get("content-type") ?? "").toLowerCase();
  if (contentType && !contentType.startsWith("application/zip") && !contentType.startsWith("application/octet-stream")) {
    return text("unsupported content type\n", 415);
  }

  // Read the body once (at most 20 MiB). A 20 MiB buffer fits the 128 MB
  // isolate with room to spare, and it keeps the ZIP check and put() simple.
  const buffer = await request.arrayBuffer();
  if (!isZip(new Uint8Array(buffer.slice(0, 4)))) return text("not a zip\n", 415);

  let key = keyFor(name, new Date());
  const existing = await env.CRASH_BUCKET.head(key);
  if (existing) {
    if (existing.size === length) return json({ key, size: length, duplicate: true });
    key = key.replace(/\.zip$/, `-${crypto.randomUUID().slice(0, 6)}.zip`);
  }

  const object = await env.CRASH_BUCKET.put(key, buffer, {
    httpMetadata: {
      contentType: "application/zip",
      contentDisposition: `attachment; filename="${name}"`,
      cacheControl: "no-store",
    },
    customMetadata: {
      build: meta(request, "x-bo1-build"),
      reason: meta(request, "x-bo1-reason"),
      role: meta(request, "x-bo1-role"),
      map: meta(request, "x-bo1-map"),
      uploaded_at: new Date().toISOString(),
    },
  });
  if (!object) return text("store failed\n", 500);

  const total = await enforceCap(env.CRASH_BUCKET, cap);
  console.log(JSON.stringify({ key, size: object.size, bucket_bytes: total, cap }));
  return json({ key, size: object.size, bucket_bytes: total }, 201);
}

async function stats(request: Request, env: Env): Promise<Response> {
  if (!env.STATS_TOKEN) return text("not found\n", 404);
  const auth = request.headers.get("authorization") ?? "";
  if (auth !== `Bearer ${env.STATS_TOKEN}`) return text("unauthorized\n", 401);
  const { total, objects } = await listAll(env.CRASH_BUCKET);
  const ordered = oldestFirst(objects);
  return json({
    objects: ordered.length,
    bytes: total,
    cap: num(env.CRASH_MAX_BYTES, DEFAULT_CAP_BYTES),
    oldest: ordered.length ? ordered[0].key : null,
    newest: ordered.length ? ordered[ordered.length - 1].key : null,
  });
}

export default {
  async fetch(request: Request, env: Env): Promise<Response> {
    const url = new URL(request.url);
    if (url.pathname === "/health") return text("ok\n");
    if (url.pathname === "/stats") return stats(request, env);
    if (!env.CRASH_PATH_SECRET) return text("not configured\n", 500);
    if (url.pathname !== `/upload/${env.CRASH_PATH_SECRET}`) return text("not found\n", 404);
    try {
      return await upload(request, env);
    } catch (error) {
      console.error("crash upload failed", error);
      return text("upload failed\n", 500);
    }
  },
};

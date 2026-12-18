# bo1zm UDP master server

A small, stdlib-only Go UDP master server for BO1 (protocol `1044`). Game
servers announce themselves with UDP heartbeats; the master verifies each one
with a UDP `getinfo` probe, lists only verified servers to clients over UDP
`getservers`, and serves a plain-HTTP server table and health endpoint.

The server uses only the Go standard library. It stores only SHA-256 hashes of
server keys, never raw keys, and never logs keys.

```
masterserver/
  go.mod
  main.go        flags, listeners, graceful shutdown
  config.go      key=value config and CLI overrides
  protocol.go    OOB parsing, heartbeat/getservers/infoResponse wire code
  probe.go       UDP getinfo probe, key hashing, per-IP rate limiter
  server.go      row state, verification, TTL, caps, UDP loop
  http.go        plain HTTP table and /health
  *_test.go      unit and loopback integration tests
  bo1zm-master.conf.example
  debian/bo1zm-master.service   systemd unit (Debian/Ubuntu)
  alpine/bo1zm-master.initd     OpenRC script (Alpine)
  deploy.sh      upload binary + service and start it over SSH (bash)
  deploy.bat     cmd.exe wrapper for deploy.ps1
  deploy.ps1     same deploy flow for Windows / PowerShell
```

## Protocol

All UDP OOB packets begin with four bytes `0xFF 0xFF 0xFF 0xFF` followed by
ASCII command text. The parser trims trailing NUL, CR and LF bytes. Only IPv4
is supported; packets from IPv6 sources are rejected. Invalid or malformed
packets are dropped.

### Server heartbeat

```
heartbeat BO1 1044 <32-hex-key>
```

There are no port or address fields. The server identity and advertised
connect address are the packet's UDP **source IPv4 address and source port**
(the game port). The key is exactly 32 hex characters (case-insensitive) and is
hashed with SHA-256; only the hash is stored.

On a valid heartbeat the master:

1. Creates or refreshes the row for `source IP:source port` and updates its
   `lastSeen` time.
2. Rejects a different key for an existing row unless that row has not been
   refreshed for at least **660 seconds** (stale takeover recovery).
3. Sends a UDP `getinfo <challenge>` probe to `source IP:source port` and waits
   up to `probe_timeout` (default 2 s) for an `infoResponse <challenge> ...`
   with the matching challenge and `protocol` = `1044`.
4. Parses the backslash info string fields `hostname`, `mapname`, `gametype`,
   `clients`, `sv_maxclients`, `pswrd` and `protocol`, and caches them for
   clients and the HTML table.

Only verified, non-expired rows are returned by `getservers` and shown in the
HTML table. A failed re-probe hides the row until a later heartbeat verifies
it again. Heartbeats enforce the per-IP cap (`max_per_ip`, default 16) and the
global cap (`max_servers`, default 5000) for new rows; existing rows may still
refresh at a cap. Rows expire after `ttl` (default 900 s) without a heartbeat
and are pruned periodically and on access.

### Flatline / removal

```
heartbeat BO1-flatline 1044 <32-hex-key>
```

A flatline removes the row immediately if the key matches the stored hash. A
wrong key is rejected (even when the row is stale), and a flatline for a
missing row is a no-op.

### Client query

Clients send either:

```
getservers 1044
getservers BO1 1044
```

Extra keywords are ignored; other protocol versions are ignored. The master
replies with one or more datagrams of the form:

```
0xFF 0xFF 0xFF 0xFF "getserversResponse\n"
  ( "\" + 4-byte IPv4 + 2-byte big-endian port ) *
  "\EOT\x00\x00\x00"
```

The final terminator is the 7 bytes `5C 45 4F 54 00 00 00`. Only the final
packet carries `\EOT\0\0\0`; intermediate packets have entries only. Entries are
sorted deterministically by IPv4 bytes and then port. Datagrams are paginated
to stay at or below 1200 bytes (167 entries per packet at most). An empty list
returns only the header plus `\EOT\0\0\0` (30 bytes).

### Rate limiting

Each source IPv4 has a token bucket for UDP commands (shared by heartbeats and
queries), configured by `query_rate` (tokens per second, default 20) and
`query_burst` (default 40). Packets over the limit are dropped, bounding query
amplification and probe spam.

## Configuration

Simple `key=value` file; blank lines and `#` comments (full-line or inline) are
ignored. Durations accept Go duration strings (`900s`, `2s`, `1500ms`) or bare
seconds (`900`).

| Key | Default | Meaning |
|---|---|---|
| `listen` | `:20900` | UDP IPv4 listen address |
| `http_listen` | `:8000` | Plain HTTP TCP listen address |
| `ttl` | `900s` | Row expiry without a heartbeat |
| `probe_timeout` | `2s` | `getinfo` UDP verification timeout |
| `max_servers` | `5000` | Global row cap |
| `max_per_ip` | `16` | New rows allowed per source IPv4 |
| `query_rate` | `20` | Per-IP token refill per second |
| `query_burst` | `40` | Per-IP token bucket size |

There are no advertised-address settings: the source address of the heartbeat
is always used. Unknown keys (including any advertise/public IP keys) are
configuration errors.

Command-line flags override the configuration file. Only explicitly supplied
flags override loaded file values:

| Flag | Overrides |
|---|---|
| `-config` | Path to key=value configuration file |
| `-listen` | `listen` |
| `-http-listen` | `http_listen` |
| `-ttl` | `ttl` |
| `-probe-timeout` | `probe_timeout` |
| `-max-servers` | `max_servers` |
| `-max-per-ip` | `max_per_ip` |

`SIGINT` and `SIGTERM` trigger a graceful shutdown of the UDP loop, HTTP
server and in-flight probes.

## HTTP endpoints

Plain HTTP only; there is no TLS, HTTPS, port 80 or port 443 handling in the
server. Bind it behind a reverse proxy if public TLS is desired.

- `GET /` — HTML table of verified servers with columns **Server**, **Map**,
  **Players**, **Gametype**, **Address**, **Last seen**. Values are HTML-escaped
  with `html/template`; there are no external assets and no scripts. A
  `<meta http-equiv="refresh" content="15">` auto-refreshes the page.
- `GET /health` — `200` with `text/plain` body `ok <count>\n`, where `<count>`
  is the number of verified, non-expired rows.

Unsupported methods return `405 Method Not Allowed`; unknown paths return
`404`.

## Build and run

Requires Go (tested with Go 1.27.5; module targets Go 1.22+):

```bash
cd masterserver
go test ./...
go build -o bo1zm-master .
./bo1zm-master -config bo1zm-master.conf.example
```

Or on Windows (use the full path to `go.exe` if Go is not on `PATH`):

```powershell
cd masterserver
go test ./...
go build -o bo1zm-master.exe .
.\bo1zm-master.exe -config bo1zm-master.conf.example
```

### Cross-compiling for Debian and Alpine (from Windows)

The server is standard-library only and does not use cgo, so one **static**
`linux/amd64` binary runs on both Debian (glibc) and Alpine (musl). With
`CGO_ENABLED=0` the binary has no dynamic linker or libc dependency; no build
is needed on the Linux host.

Run the tests on Windows first, then cross-compile into the gitignored
`dist/linux/` directory:

```powershell
cd masterserver
go test ./...

$env:GOOS = "linux"
$env:GOARCH = "amd64"
$env:CGO_ENABLED = "0"
go build -trimpath -ldflags "-s -w" -o ..\dist\linux\bo1zm-master .
Remove-Item Env:GOOS, Env:GOARCH, Env:CGO_ENABLED
```

From Git Bash / WSL / Linux the same build is:

```bash
cd masterserver
GOOS=linux GOARCH=amd64 CGO_ENABLED=0 go build -trimpath -ldflags "-s -w" \
  -o ../dist/linux/bo1zm-master .
```

On the target, verify it is a static 64-bit x86-64 ELF:

```bash
file bo1zm-master
# ELF 64-bit LSB executable, x86-64, version 1 (SYSV), statically linked, stripped
```

For another architecture (for example `linux/386` or `linux/arm64`), change
`GOARCH`; check the target with `uname -m` first.

Override options on the command line, for example:

```bash
./bo1zm-master -listen :20900 -http-listen :8000 -ttl 300s -probe-timeout 1s
```

### Manual UDP check

From Python 3, sending a heartbeat from a local UDP socket and mimicking the
`getinfo` responder demonstrates the exchange on loopback:

```python
import socket, threading, time, urllib.request

key = "0123456789abcdef0123456789abcdef"
master = ("127.0.0.1", 20900)
game = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
game.bind(("127.0.0.1", 0))

def answer_probe():
    pkt, peer = game.recvfrom(2048)
    if pkt.startswith(b"\xff\xff\xff\xffgetinfo "):
        challenge = pkt.split(b" ", 1)[1].decode()
        info = (r"\hostname\Local Test\mapname\mp_test\gametype\tdm"
                r"\clients\1\sv_maxclients\4\pswrd\0\protocol\1044")
        reply = b"\xff\xff\xff\xff" + f"infoResponse {challenge} {info}".encode()
        game.sendto(reply, peer)

threading.Thread(target=answer_probe, daemon=True).start()
game.sendto(b"\xff\xff\xff\xff" + f"heartbeat BO1 1044 {key}".encode(), master)
time.sleep(0.3)
print("health:", urllib.request.urlopen("http://127.0.0.1:8000/health").read())
game.sendto(b"\xff\xff\xff\xff" + f"heartbeat BO1-flatline 1044 {key}".encode(), master)
game.close()
```

## Debian (systemd)

The included `debian/bo1zm-master.service` runs:

```
/opt/bo1zm-master/bo1zm-master -config /etc/bo1zm-master/bo1zm-master.conf
```

Install example (binary built above into `dist/linux/bo1zm-master`):

```bash
sudo install -D -m 0755 ../dist/linux/bo1zm-master /opt/bo1zm-master/bo1zm-master
sudo install -D -m 0644 bo1zm-master.conf.example /etc/bo1zm-master/bo1zm-master.conf
sudo install -D -m 0644 debian/bo1zm-master.service /etc/systemd/system/bo1zm-master.service
sudo systemctl daemon-reload
sudo systemctl enable --now bo1zm-master.service
journalctl -u bo1zm-master -f
```

## Alpine (OpenRC)

The included `alpine/bo1zm-master.initd` is an OpenRC service script that uses
`supervise-daemon` (auto-restart, logs to `/var/log/bo1zm-master.log`).

```bash
sudo install -D -m 0755 ../dist/linux/bo1zm-master /opt/bo1zm-master/bo1zm-master
sudo install -D -m 0644 bo1zm-master.conf.example /etc/bo1zm-master/bo1zm-master.conf
sudo install -D -m 0755 alpine/bo1zm-master.initd /etc/init.d/bo1zm-master
sudo rc-update add bo1zm-master default
sudo rc-service bo1zm-master start
sudo rc-service bo1zm-master status
sudo tail -f /var/log/bo1zm-master.log
```

Edit `/etc/bo1zm-master/bo1zm-master.conf` before starting. Open the UDP port
(default 20900/udp) and the HTTP port (default 8000/tcp) only as needed; the
HTTP endpoint is plain HTTP.

## Deploy script

`deploy.bat` / `deploy.ps1` (Windows) and `deploy.sh` (bash) upload the
cross-compiled binary, the config example and the matching service file, then
enable and restart the service over SSH. They assume SSH key authentication
(default user `root`, default port `22`). The target host must already be
reachable by SSH.

From `cmd.exe`, run without arguments for an interactive prompt:

```bat
deploy.bat
```

It asks `1` for Alpine (OpenRC) or `0` for Debian (systemd), then asks for the
host (`IP` or `IP:port`, port 22 when omitted), and deploys on Enter.

Or pass the same arguments as `deploy.sh`:

```bat
deploy.bat alpine 192.168.100.113
deploy.bat debian 192.168.100.113:2222
deploy.bat alpine 192.168.100.113:22 root
```

From bash / Git Bash / WSL:

```bash
# Alpine host on the default port 22
bash deploy.sh alpine 192.168.100.113

# Explicit port, Debian host
bash deploy.sh debian 192.168.100.113:2222

# Optional third argument overrides the SSH user
bash deploy.sh alpine 192.168.100.113:22 root
```

The scripts install to `/opt/bo1zm-master/bo1zm-master`, `/etc/bo1zm-master/bo1zm-master.conf`
(only if missing, so an existing config is kept) and the distro service file.
Build the binary first as shown above; `MASTER_BIN` can override the binary
path and `SSH_USER` the default user.

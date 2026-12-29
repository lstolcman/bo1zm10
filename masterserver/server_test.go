package main

import (
	"bytes"
	"context"
	"crypto/sha256"
	"errors"
	"log"
	"net"
	"strings"
	"sync"
	"testing"
	"time"
)

type testClock struct {
	mu sync.Mutex
	t  time.Time
}

func (c *testClock) Now() time.Time {
	c.mu.Lock()
	defer c.mu.Unlock()
	return c.t
}

func (c *testClock) Advance(d time.Duration) {
	c.mu.Lock()
	c.t = c.t.Add(d)
	c.mu.Unlock()
}

type probeCall struct {
	addr      ServerAddr
	challenge string
}

type testProber struct {
	mu    sync.Mutex
	calls []probeCall
	fn    func(context.Context, ServerAddr, string) (ServerInfo, error)
}

func (p *testProber) Probe(ctx context.Context, addr ServerAddr, challenge string) (ServerInfo, error) {
	p.mu.Lock()
	p.calls = append(p.calls, probeCall{addr: addr, challenge: challenge})
	fn := p.fn
	p.mu.Unlock()
	if fn == nil {
		return defaultServerInfo(), nil
	}
	return fn(ctx, addr, challenge)
}

func (p *testProber) set(fn func(context.Context, ServerAddr, string) (ServerInfo, error)) {
	p.mu.Lock()
	p.fn = fn
	p.mu.Unlock()
}

func (p *testProber) count() int {
	p.mu.Lock()
	defer p.mu.Unlock()
	return len(p.calls)
}

func (p *testProber) lastCall() probeCall {
	p.mu.Lock()
	defer p.mu.Unlock()
	if len(p.calls) == 0 {
		return probeCall{}
	}
	return p.calls[len(p.calls)-1]
}

func defaultServerInfo() ServerInfo {
	return ServerInfo{
		Hostname:   "Test Server",
		MapName:    "zombie_pentagon",
		GameType:   "zom",
		Clients:    1,
		MaxClients: 4,
		Password:   false,
		Protocol:   1044,
	}
}

type testEnv struct {
	srv    *Server
	clock  *testClock
	prober *testProber
	logs   *bytes.Buffer
}

func newTestEnv(t *testing.T, mutate func(*Config)) *testEnv {
	t.Helper()
	cfg := DefaultConfig()
	cfg.ProbeTimeout = 100 * time.Millisecond
	// Keep unit tests off the network; release tests override this with an
	// httptest server URL.
	cfg.ReleaseSource = "http://127.0.0.1:1/releases/latest"
	if mutate != nil {
		mutate(&cfg)
	}
	if err := cfg.Validate(); err != nil {
		t.Fatalf("test config invalid: %v", err)
	}
	var logs bytes.Buffer
	logger := log.New(&logs, "", 0)
	srv := NewServer(cfg, logger)
	clock := &testClock{t: time.Unix(1700000000, 0).UTC()}
	srv.clock = clock.Now
	prober := &testProber{}
	srv.probe = prober.Probe
	t.Cleanup(srv.Close)
	return &testEnv{srv: srv, clock: clock, prober: prober, logs: &logs}
}

func makeAddr(t *testing.T, ip string, port int) *net.UDPAddr {
	t.Helper()
	parsed := net.ParseIP(ip)
	if parsed == nil {
		t.Fatalf("bad test IP %q", ip)
	}
	if v4 := parsed.To4(); v4 != nil {
		parsed = v4
	}
	return &net.UDPAddr{IP: parsed, Port: port}
}

func packetFor(cmd string) []byte {
	return append(append([]byte{}, oobPrefix...), []byte(cmd)...)
}

func heartbeatPacket(key string) []byte {
	return packetFor("heartbeat BO1 1044 " + key)
}

func flatlinePacket(key string) []byte {
	return packetFor("heartbeat BO1-flatline 1044 " + key)
}

func mustAddr(t *testing.T, ip string, port int) ServerAddr {
	t.Helper()
	a, err := addrFromUDPAddr(makeAddr(t, ip, port))
	if err != nil {
		t.Fatalf("addrFromUDPAddr: %v", err)
	}
	return a
}

func TestHeartbeatVerificationSuccessAndStoredHash(t *testing.T) {
	env := newTestEnv(t, nil)
	src := makeAddr(t, "203.0.113.7", 3074)

	// Heartbeat with trailing NUL/CR/LF must parse.
	pkt := append(heartbeatPacket(testKeyUpper), []byte("\x00\r\n")...)
	if replies := env.srv.HandlePacket(src, pkt); len(replies) != 0 {
		t.Fatalf("heartbeat replied with %d packets", len(replies))
	}
	env.srv.waitProbes()

	if env.prober.count() != 1 {
		t.Fatalf("probe calls = %d, want 1", env.prober.count())
	}
	call := env.prober.lastCall()
	if call.addr != mustAddr(t, "203.0.113.7", 3074) {
		t.Fatalf("probe target = %v, want source address", call.addr)
	}
	if call.challenge == "" {
		t.Fatal("probe challenge is empty")
	}

	servers := env.srv.VerifiedServers()
	if len(servers) != 1 {
		t.Fatalf("verified servers = %d, want 1", len(servers))
	}
	if servers[0].Addr != mustAddr(t, "203.0.113.7", 3074) {
		t.Fatalf("server addr = %v", servers[0].Addr)
	}
	if servers[0].Info != defaultServerInfo() {
		t.Fatalf("metadata = %+v", servers[0].Info)
	}

	// The row stores the SHA-256 hash of the lowercase key, never the key.
	env.srv.mu.Lock()
	row := env.srv.rows[mustAddr(t, "203.0.113.7", 3074)]
	env.srv.mu.Unlock()
	if row == nil {
		t.Fatal("missing row")
	}
	wantHash := sha256.Sum256([]byte(testKey))
	if row.keyHash != wantHash {
		t.Fatalf("stored key hash mismatch: %x", row.keyHash)
	}
	if strings.Contains(env.logs.String(), testKey) || strings.Contains(strings.ToLower(env.logs.String()), strings.ToLower(testKey)) {
		t.Fatalf("logs leak key: %s", env.logs.String())
	}
	if !strings.Contains(env.logs.String(), "accepted heartbeat") ||
		!strings.Contains(env.logs.String(), "verification succeeded") {
		t.Fatalf("missing expected logs: %s", env.logs.String())
	}

	// getservers returns the source IPv4 and source port (game port).
	client := makeAddr(t, "198.51.100.9", 12345)
	pkts := env.srv.HandlePacket(client, packetFor("getservers 1044"))
	entries := parseGetServersReply(t, pkts)
	if len(entries) != 1 {
		t.Fatalf("getservers entries = %d, want 1", len(entries))
	}
	wantEntry := []byte{'\\', 203, 0, 113, 7, 0x0c, 0x02} // 3074 = 0x0c02
	if !bytes.Equal(entries[0], wantEntry) {
		t.Fatalf("entry = %x, want %x", entries[0], wantEntry)
	}

	// Uppercase key is the same key and refreshes/probes the same row.
	env.srv.HandlePacket(src, heartbeatPacket(testKeyUpper))
	env.srv.waitProbes()
	if env.prober.count() != 2 {
		t.Fatalf("probe calls after refresh = %d, want 2", env.prober.count())
	}
	if len(env.srv.VerifiedServers()) != 1 {
		t.Fatal("refresh created an extra row or lost verification")
	}
}

func TestHeartbeatMalformedMissingKeyRejected(t *testing.T) {
	env := newTestEnv(t, nil)
	src := makeAddr(t, "203.0.113.7", 3074)
	secret := strings.Repeat("q", 32)
	cmds := []string{
		"heartbeat BO1 1044",
		"heartbeat BO1 1044 short",
		"heartbeat BO1 1044 " + secret,
		"heartbeat BO2 1044 " + testKey,
		"heartbeat BO1 1045 " + testKey,
		"heartbeat BO1 1044 " + testKey + " extra",
		"heartbeat BO1 1044 " + strings.Repeat("0", 31),
		"heartbeat BO1 1044 " + strings.Repeat("0", 33),
	}
	for _, cmd := range cmds {
		if replies := env.srv.HandlePacket(src, packetFor(cmd)); len(replies) != 0 {
			t.Fatalf("%q produced replies", cmd)
		}
	}
	env.srv.waitProbes()
	if env.prober.count() != 0 {
		t.Fatalf("malformed heartbeats launched %d probes", env.prober.count())
	}
	if len(env.srv.VerifiedServers()) != 0 {
		t.Fatal("malformed heartbeat created a verified row")
	}
	if strings.Contains(env.logs.String(), testKey) || strings.Contains(env.logs.String(), secret) {
		t.Fatalf("logs leak key: %s", env.logs.String())
	}
	if !strings.Contains(env.logs.String(), "203.0.113.7:3074") {
		t.Fatalf("logs missing source address: %s", env.logs.String())
	}
}

func TestWrongKeyRejectedAndStaleTakeover(t *testing.T) {
	env := newTestEnv(t, nil)
	src := makeAddr(t, "203.0.113.7", 3074)
	key2 := strings.Repeat("f", 32)

	env.srv.HandlePacket(src, heartbeatPacket(testKey))
	env.srv.waitProbes()
	if len(env.srv.VerifiedServers()) != 1 {
		t.Fatal("initial heartbeat not verified")
	}

	info2 := ServerInfo{Hostname: "New Owner", MapName: "mp_new", GameType: "tdm", Clients: 0, MaxClients: 8, Protocol: 1044}
	env.prober.set(func(context.Context, ServerAddr, string) (ServerInfo, error) { return info2, nil })
	targetSrc := mustAddr(t, "203.0.113.7", 3074)

	// Before 660 seconds a different key is rejected and does not re-probe.
	env.clock.Advance(659 * time.Second)
	env.srv.HandlePacket(src, heartbeatPacket(key2))
	env.srv.waitProbes()
	if env.prober.count() != 1 {
		t.Fatalf("rejected takeover triggered probe: calls=%d", env.prober.count())
	}
	if got := env.srv.VerifiedServers(); len(got) != 1 || got[0].Info.Hostname != "Test Server" {
		t.Fatalf("row changed on rejected key: %+v", got)
	}
	if !strings.Contains(env.logs.String(), "key mismatch") {
		t.Fatalf("missing key mismatch log: %s", env.logs.String())
	}

	// At >= 660 seconds the new key takes over.
	env.clock.Advance(2 * time.Second)
	env.srv.HandlePacket(src, heartbeatPacket(key2))
	env.srv.waitProbes()
	if env.prober.count() != 2 {
		t.Fatalf("stale takeover calls = %d, want 2", env.prober.count())
	}
	got := env.srv.VerifiedServers()
	if len(got) != 1 || got[0].Info != info2 {
		t.Fatalf("takeover row = %+v", got)
	}
	wantHash := sha256.Sum256([]byte(key2))
	env.srv.mu.Lock()
	row := env.srv.rows[targetSrc]
	env.srv.mu.Unlock()
	if row == nil || row.keyHash != wantHash {
		t.Fatal("takeover did not replace key hash")
	}

	// The old key is now rejected because the row is fresh.
	env.srv.HandlePacket(src, heartbeatPacket(testKey))
	env.srv.waitProbes()
	if env.prober.count() != 2 {
		t.Fatalf("old key after takeover triggered probe: calls=%d", env.prober.count())
	}
	if got := env.srv.VerifiedServers(); len(got) != 1 || got[0].Info.Hostname != "New Owner" {
		t.Fatalf("old key changed takeover row: %+v", got)
	}
}

func TestFlatlineRemovalAndKeyRules(t *testing.T) {
	env := newTestEnv(t, nil)
	src := makeAddr(t, "203.0.113.7", 3074)
	otherKey := strings.Repeat("f", 32)

	env.srv.HandlePacket(src, heartbeatPacket(testKey))
	env.srv.waitProbes()
	if len(env.srv.VerifiedServers()) != 1 {
		t.Fatal("heartbeat not verified")
	}

	// Wrong key cannot remove.
	env.srv.HandlePacket(src, flatlinePacket(otherKey))
	env.srv.waitProbes()
	if env.prober.count() != 1 {
		t.Fatalf("flatline triggered probe: calls=%d", env.prober.count())
	}
	if len(env.srv.VerifiedServers()) != 1 {
		t.Fatal("wrong-key flatline removed row")
	}

	// Even when stale for takeover, a wrong-key flatline must not remove.
	env.clock.Advance(700 * time.Second)
	env.srv.HandlePacket(src, flatlinePacket(otherKey))
	env.srv.waitProbes()
	if len(env.srv.VerifiedServers()) != 1 {
		t.Fatal("stale wrong-key flatline removed row")
	}

	// Matching key removes immediately, without a probe.
	env.srv.HandlePacket(src, flatlinePacket(testKey))
	env.srv.waitProbes()
	if env.prober.count() != 1 {
		t.Fatalf("matching flatline triggered probe: calls=%d", env.prober.count())
	}
	if got := env.srv.VerifiedServers(); len(got) != 0 {
		t.Fatalf("flatline left rows: %+v", got)
	}
	env.srv.mu.Lock()
	rowCount := len(env.srv.rows)
	env.srv.mu.Unlock()
	if rowCount != 0 {
		t.Fatalf("rows map has %d entries after flatline", rowCount)
	}
	client := makeAddr(t, "198.51.100.9", 12345)
	pkts := env.srv.HandlePacket(client, packetFor("getservers 1044"))
	if len(pkts) != 1 || !bytes.Equal(pkts[0], expectedEmptyGetServers()) {
		t.Fatalf("getservers after flatline = %x", pkts)
	}

	// Flatline for a missing row is a harmless no-op.
	env.srv.HandlePacket(src, flatlinePacket(testKey))
	env.srv.waitProbes()
	if len(env.srv.VerifiedServers()) != 0 {
		t.Fatal("flatline of missing row created data")
	}
	if !strings.Contains(env.logs.String(), "accepted flatline") || !strings.Contains(env.logs.String(), "key mismatch") {
		t.Fatalf("missing flatline logs: %s", env.logs.String())
	}
}

func TestTTLExpiryAndHeartbeatRefresh(t *testing.T) {
	env := newTestEnv(t, nil)
	src := makeAddr(t, "203.0.113.7", 3074)

	env.srv.HandlePacket(src, heartbeatPacket(testKey))
	env.srv.waitProbes()
	env.clock.Advance(899 * time.Second)
	if len(env.srv.VerifiedServers()) != 1 {
		t.Fatal("server expired before TTL")
	}

	// Heartbeat refreshes last-seen.
	env.srv.HandlePacket(src, heartbeatPacket(testKey))
	env.srv.waitProbes()
	if env.prober.count() != 2 {
		t.Fatalf("refresh probe calls = %d, want 2", env.prober.count())
	}
	env.clock.Advance(800 * time.Second)
	if len(env.srv.VerifiedServers()) != 1 {
		t.Fatal("server expired before refreshed TTL")
	}
	env.clock.Advance(101 * time.Second)
	if expired := env.srv.pruneNow(); expired != 1 {
		t.Fatalf("pruneNow expired %d rows, want 1", expired)
	}
	if len(env.srv.VerifiedServers()) != 0 {
		t.Fatal("expired server still listed")
	}
	logs := env.logs.String()
	if !strings.Contains(logs, "expired server 203.0.113.7:3074") || !strings.Contains(logs, "Test Server") {
		t.Fatalf("missing expiry log with metadata: %s", logs)
	}
	if strings.Contains(logs, testKey) {
		t.Fatalf("expiry log leaks key: %s", logs)
	}

	// After expiry the same address can register again with any valid key.
	env.srv.HandlePacket(src, heartbeatPacket(testKey))
	env.srv.waitProbes()
	if len(env.srv.VerifiedServers()) != 1 {
		t.Fatal("re-registration after expiry failed")
	}
}

func TestGetServersOnlyVerifiedAndReprobeFailure(t *testing.T) {
	env := newTestEnv(t, nil)
	addrA := makeAddr(t, "203.0.113.7", 3074)
	addrB := makeAddr(t, "203.0.113.8", 3075)
	targetA := mustAddr(t, "203.0.113.7", 3074)
	targetB := mustAddr(t, "203.0.113.8", 3075)
	env.prober.set(func(_ context.Context, addr ServerAddr, _ string) (ServerInfo, error) {
		if addr == targetB {
			return ServerInfo{}, errors.New("invalid protocol 1045")
		}
		return defaultServerInfo(), nil
	})

	env.srv.HandlePacket(addrA, heartbeatPacket(testKey))
	env.srv.HandlePacket(addrB, heartbeatPacket(strings.Repeat("a", 32)))
	env.srv.waitProbes()
	if env.prober.count() != 2 {
		t.Fatalf("probe calls = %d, want 2", env.prober.count())
	}

	got := env.srv.VerifiedServers()
	if len(got) != 1 || got[0].Addr != targetA {
		t.Fatalf("verified servers = %+v, want only A", got)
	}
	client := makeAddr(t, "198.51.100.9", 12345)
	entries := parseGetServersReply(t, env.srv.HandlePacket(client, packetFor("getservers 1044")))
	if len(entries) != 1 {
		t.Fatalf("getservers entries = %d, want 1", len(entries))
	}
	if !strings.Contains(env.logs.String(), "verification failed for 203.0.113.8:3075") {
		t.Fatalf("missing verification failure log: %s", env.logs.String())
	}

	// A later failing re-probe hides a previously verified row.
	env.prober.set(func(context.Context, ServerAddr, string) (ServerInfo, error) {
		return ServerInfo{}, errors.New("timeout")
	})
	env.srv.HandlePacket(addrA, heartbeatPacket(testKey))
	env.srv.waitProbes()
	if len(env.srv.VerifiedServers()) != 0 {
		t.Fatal("row stayed listed after failed re-probe")
	}
	entries = parseGetServersReply(t, env.srv.HandlePacket(client, packetFor("getservers 1044")))
	if len(entries) != 0 {
		t.Fatalf("getservers entries after failure = %d", len(entries))
	}
}

func TestGetServersCommandVariants(t *testing.T) {
	env := newTestEnv(t, nil)
	src := makeAddr(t, "203.0.113.7", 3074)
	env.srv.HandlePacket(src, heartbeatPacket(testKey))
	env.srv.waitProbes()
	client := makeAddr(t, "198.51.100.9", 12345)

	for _, cmd := range []string{"getservers 1044", "getservers BO1 1044", "getservers BO1 1044 extra keywords"} {
		entries := parseGetServersReply(t, env.srv.HandlePacket(client, packetFor(cmd)))
		if len(entries) != 1 {
			t.Fatalf("%q returned %d entries, want 1", cmd, len(entries))
		}
	}
	for _, cmd := range []string{"getservers", "getservers 1045", "getservers BO2 1044", "getservers BO1 1045", "bogus 1044"} {
		if replies := env.srv.HandlePacket(client, packetFor(cmd)); len(replies) != 0 {
			t.Fatalf("%q unexpectedly replied", cmd)
		}
	}
	if env.prober.count() != 1 {
		t.Fatalf("queries triggered extra probes: %d", env.prober.count())
	}
}

func TestUDPProbeRealTimeout(t *testing.T) {
	env := newTestEnv(t, func(c *Config) { c.ProbeTimeout = 150 * time.Millisecond })
	env.srv.probe = func(ctx context.Context, addr ServerAddr, challenge string) (ServerInfo, error) {
		return udpProbe(ctx, addr, challenge, env.srv.cfg.ProbeTimeout)
	}
	gameConn, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: 0})
	if err != nil {
		t.Fatalf("listen fake game: %v", err)
	}
	defer gameConn.Close()
	reqCh := make(chan string, 1)
	go func() {
		buf := make([]byte, 2048)
		_ = gameConn.SetReadDeadline(time.Now().Add(2 * time.Second))
		n, _, err := gameConn.ReadFromUDP(buf)
		if err == nil {
			reqCh <- string(buf[:n])
		}
	}()

	src := gameConn.LocalAddr().(*net.UDPAddr)
	start := time.Now()
	env.srv.HandlePacket(src, heartbeatPacket(testKey))
	select {
	case req := <-reqCh:
		prefix := string(oobPrefix) + "getinfo "
		if !strings.HasPrefix(req, prefix) {
			t.Fatalf("probe request = %q, want prefix %q", req, prefix)
		}
		if strings.TrimSpace(strings.TrimPrefix(req, prefix)) == "" {
			t.Fatalf("probe request has no challenge: %q", req)
		}
	case <-time.After(time.Second):
		t.Fatal("master did not send getinfo probe")
	}
	env.srv.waitProbes()
	elapsed := time.Since(start)
	if elapsed < 100*time.Millisecond {
		t.Fatalf("timeout probe returned too fast: %s", elapsed)
	}
	if elapsed > 2*time.Second {
		t.Fatalf("timeout probe took too long: %s", elapsed)
	}
	if len(env.srv.VerifiedServers()) != 0 {
		t.Fatal("timed-out probe verified server")
	}
	logs := env.logs.String()
	if !strings.Contains(logs, "verification failed") || !strings.Contains(logs, "timeout") {
		t.Fatalf("missing timeout log: %s", logs)
	}
}

func TestUDPProbeRealInvalidProtocol(t *testing.T) {
	env := newTestEnv(t, func(c *Config) { c.ProbeTimeout = 500 * time.Millisecond })
	env.srv.probe = func(ctx context.Context, addr ServerAddr, challenge string) (ServerInfo, error) {
		return udpProbe(ctx, addr, challenge, env.srv.cfg.ProbeTimeout)
	}
	gameConn, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: 0})
	if err != nil {
		t.Fatalf("listen fake game: %v", err)
	}
	defer gameConn.Close()

	reqCh := make(chan string, 1)
	go func() {
		buf := make([]byte, 2048)
		_ = gameConn.SetReadDeadline(time.Now().Add(2 * time.Second))
		n, from, err := gameConn.ReadFromUDP(buf)
		if err != nil {
			return
		}
		req := string(buf[:n])
		reqCh <- req
		prefix := string(oobPrefix) + "getinfo "
		if !strings.HasPrefix(req, prefix) {
			return
		}
		challenge := strings.TrimPrefix(req, prefix)
		bad := ServerInfo{Hostname: "Wrong Proto", MapName: "mp_bad", GameType: "tdm", Clients: 0, MaxClients: 4, Protocol: 1045}
		_, _ = gameConn.WriteToUDP(fixedInfoString(challenge, bad), from)
	}()

	src := gameConn.LocalAddr().(*net.UDPAddr)
	start := time.Now()
	env.srv.HandlePacket(src, heartbeatPacket(testKey))
	select {
	case req := <-reqCh:
		if !strings.HasPrefix(req, string(oobPrefix)+"getinfo ") {
			t.Fatalf("bad probe request: %q", req)
		}
	case <-time.After(time.Second):
		t.Fatal("master did not send getinfo probe")
	}
	env.srv.waitProbes()
	if time.Since(start) > 450*time.Millisecond {
		t.Fatalf("invalid protocol probe waited for timeout: %s", time.Since(start))
	}
	if len(env.srv.VerifiedServers()) != 0 {
		t.Fatal("invalid protocol response verified server")
	}
	if !strings.Contains(env.logs.String(), "protocol") {
		t.Fatalf("missing protocol error log: %s", env.logs.String())
	}
}

func TestCapsPerIPAndGlobal(t *testing.T) {
	env := newTestEnv(t, func(c *Config) {
		c.MaxPerIP = 2
		c.MaxServers = 10
	})
	for _, port := range []int{1000, 1001} {
		env.srv.HandlePacket(makeAddr(t, "203.0.113.10", port), heartbeatPacket(testKey))
		env.srv.waitProbes()
	}
	if got := len(env.srv.VerifiedServers()); got != 2 {
		t.Fatalf("verified after two rows = %d, want 2", got)
	}
	// Third row from the same IP is rejected.
	env.srv.HandlePacket(makeAddr(t, "203.0.113.10", 1002), heartbeatPacket(testKey))
	env.srv.waitProbes()
	if env.prober.count() != 2 {
		t.Fatalf("per-IP cap did not reject before probe: calls=%d", env.prober.count())
	}
	if got := len(env.srv.VerifiedServers()); got != 2 {
		t.Fatalf("verified after per-IP cap = %d, want 2", got)
	}
	// Existing row from the capped IP can still update.
	env.srv.HandlePacket(makeAddr(t, "203.0.113.10", 1000), heartbeatPacket(testKey))
	env.srv.waitProbes()
	if env.prober.count() != 3 {
		t.Fatalf("existing row update rejected at cap: calls=%d", env.prober.count())
	}
	// Another IP still has room.
	env.srv.HandlePacket(makeAddr(t, "203.0.113.11", 1003), heartbeatPacket(testKey))
	env.srv.waitProbes()
	if got := len(env.srv.VerifiedServers()); got != 3 {
		t.Fatalf("verified after other IP = %d, want 3", got)
	}
	if !strings.Contains(env.logs.String(), "too many servers from this IP") {
		t.Fatalf("missing per-IP cap log: %s", env.logs.String())
	}

	env2 := newTestEnv(t, func(c *Config) {
		c.MaxPerIP = 10
		c.MaxServers = 2
	})
	env2.srv.HandlePacket(makeAddr(t, "203.0.113.20", 2000), heartbeatPacket(testKey))
	env2.srv.HandlePacket(makeAddr(t, "203.0.113.21", 2001), heartbeatPacket(testKey))
	env2.srv.waitProbes()
	// Third distinct row is rejected at the global cap.
	env2.srv.HandlePacket(makeAddr(t, "203.0.113.22", 2002), heartbeatPacket(testKey))
	env2.srv.waitProbes()
	if env2.prober.count() != 2 {
		t.Fatalf("global cap did not reject before probe: calls=%d", env2.prober.count())
	}
	if got := len(env2.srv.VerifiedServers()); got != 2 {
		t.Fatalf("verified at global cap = %d, want 2", got)
	}
	// Existing row still updates.
	env2.srv.HandlePacket(makeAddr(t, "203.0.113.20", 2000), heartbeatPacket(testKey))
	env2.srv.waitProbes()
	if env2.prober.count() != 3 {
		t.Fatalf("existing row update at global cap failed: calls=%d", env2.prober.count())
	}
	if !strings.Contains(env2.logs.String(), "server list is full") {
		t.Fatalf("missing global cap log: %s", env2.logs.String())
	}
}

func TestRateLimitsPerIP(t *testing.T) {
	env := newTestEnv(t, func(c *Config) {
		c.QueryRate = 1
		c.QueryBurst = 2
	})
	serverSrc := makeAddr(t, "203.0.113.7", 3074)
	env.srv.HandlePacket(serverSrc, heartbeatPacket(testKey))
	env.srv.waitProbes()

	client := makeAddr(t, "198.51.100.5", 5555)
	cmd := packetFor("getservers 1044")
	if len(env.srv.HandlePacket(client, cmd)) == 0 {
		t.Fatal("query 1 should be allowed")
	}
	if len(env.srv.HandlePacket(client, cmd)) == 0 {
		t.Fatal("query 2 should be allowed")
	}
	if replies := env.srv.HandlePacket(client, cmd); len(replies) != 0 {
		t.Fatalf("query 3 should be rate limited, got %d packets", len(replies))
	}
	if !strings.Contains(env.logs.String(), "rate limited") {
		t.Fatalf("missing rate limit log: %s", env.logs.String())
	}

	// Half a token after 500 ms is still below one token.
	env.clock.Advance(500 * time.Millisecond)
	if replies := env.srv.HandlePacket(client, cmd); len(replies) != 0 {
		t.Fatal("query before token refilled should be limited")
	}
	env.clock.Advance(500 * time.Millisecond)
	if len(env.srv.HandlePacket(client, cmd)) == 0 {
		t.Fatal("query after refill should be allowed")
	}

	// Buckets are per IP.
	other := makeAddr(t, "198.51.100.6", 5555)
	if len(env.srv.HandlePacket(other, cmd)) == 0 {
		t.Fatal("query from a different IP should have its own bucket")
	}

	// Heartbeats use the same per-IP limiter.
	env2 := newTestEnv(t, func(c *Config) {
		c.QueryRate = 1
		c.QueryBurst = 1
	})
	src := makeAddr(t, "203.0.113.30", 3074)
	env2.srv.HandlePacket(src, heartbeatPacket(testKey))
	env2.srv.waitProbes()
	if env2.prober.count() != 1 {
		t.Fatalf("first heartbeat probes = %d, want 1", env2.prober.count())
	}
	env2.srv.HandlePacket(src, heartbeatPacket(testKey))
	env2.srv.waitProbes()
	if env2.prober.count() != 1 {
		t.Fatalf("rate-limited heartbeat triggered probe: calls=%d", env2.prober.count())
	}
	env2.clock.Advance(time.Second)
	env2.srv.HandlePacket(src, heartbeatPacket(testKey))
	env2.srv.waitProbes()
	if env2.prober.count() != 2 {
		t.Fatalf("heartbeat after refill calls = %d, want 2", env2.prober.count())
	}
}

func TestGetServersSourceAddressHandling(t *testing.T) {
	env := newTestEnv(t, nil)
	hb := heartbeatPacket(testKey)
	addrs := []*net.UDPAddr{
		makeAddr(t, "203.0.113.5", 3074),
		makeAddr(t, "203.0.113.5", 3090),
		makeAddr(t, "203.0.113.6", 3074),
		makeAddr(t, "2001:db8::1", 3074),
	}
	for _, addr := range addrs {
		env.srv.HandlePacket(addr, hb)
	}
	env.srv.waitProbes()
	if env.prober.count() != 3 {
		t.Fatalf("probe calls = %d, want 3 (IPv6 rejected)", env.prober.count())
	}
	servers := env.srv.VerifiedServers()
	if len(servers) != 3 {
		t.Fatalf("verified servers = %d, want 3", len(servers))
	}
	want := []ServerAddr{
		mustAddr(t, "203.0.113.5", 3074),
		mustAddr(t, "203.0.113.5", 3090),
		mustAddr(t, "203.0.113.6", 3074),
	}
	for i, w := range want {
		if servers[i].Addr != w {
			t.Fatalf("server[%d] addr = %v, want %v", i, servers[i].Addr, w)
		}
	}
	for _, call := range env.prober.calls {
		found := false
		for _, w := range want {
			if call.addr == w {
				found = true
			}
		}
		if !found {
			t.Fatalf("probe sent to unexpected target %v", call.addr)
		}
	}

	client := makeAddr(t, "198.51.100.9", 12345)
	entries := parseGetServersReply(t, env.srv.HandlePacket(client, packetFor("getservers 1044")))
	if len(entries) != 3 {
		t.Fatalf("getservers entries = %d, want 3", len(entries))
	}
	// Expected deterministic order by IP, port.
	expectedBytes := [][]byte{
		{'\\', 203, 0, 113, 5, 0x0c, 0x02},
		{'\\', 203, 0, 113, 5, 0x0c, 0x12}, // 3090 = 0x0c12
		{'\\', 203, 0, 113, 6, 0x0c, 0x02},
	}
	for i := range expectedBytes {
		if !bytes.Equal(entries[i], expectedBytes[i]) {
			t.Fatalf("entry %d = %x, want %x", i, entries[i], expectedBytes[i])
		}
	}
	if !strings.Contains(env.logs.String(), "not IPv4") {
		t.Fatalf("missing IPv6 rejection log: %s", env.logs.String())
	}
}

func TestLogsNeverContainKey(t *testing.T) {
	env := newTestEnv(t, nil)
	src := makeAddr(t, "203.0.113.7", 3074)
	keyA := testKey
	keyB := strings.Repeat("b", 32)
	keyC := strings.Repeat("z", 32)

	env.srv.HandlePacket(src, heartbeatPacket(keyA))
	env.srv.waitProbes()
	env.srv.HandlePacket(src, heartbeatPacket(keyB)) // rejected mismatch
	env.srv.waitProbes()
	env.srv.HandlePacket(src, heartbeatPacket(keyC)) // rejected malformed
	env.srv.waitProbes()
	env.srv.HandlePacket(src, flatlinePacket(keyB)) // rejected mismatch
	env.srv.HandlePacket(src, packetFor("getservers 1045"))
	env.srv.HandlePacket(src, []byte("no-oob-prefix heartbeat "+keyA))
	env.srv.HandlePacket(src, flatlinePacket(keyA))
	env.srv.waitProbes()

	logs := env.logs.String()
	for _, key := range []string{keyA, keyB, keyC} {
		if strings.Contains(strings.ToLower(logs), strings.ToLower(key)) {
			t.Fatalf("logs leak key %s: %s", key, logs)
		}
	}
	if !strings.Contains(logs, "203.0.113.7:3074") {
		t.Fatalf("logs missing source address: %s", logs)
	}
	for _, want := range []string{
		"accepted heartbeat from 203.0.113.7:3074 (new)",
		"verification succeeded for 203.0.113.7:3074",
		"rejected heartbeat from 203.0.113.7:3074: key mismatch",
		"rejected heartbeat from 203.0.113.7:3074: malformed heartbeat: key must be 32 hex characters",
		"accepted flatline from 203.0.113.7:3074",
		"rejected packet from 203.0.113.7:3074: missing OOB prefix",
	} {
		if !strings.Contains(logs, want) {
			t.Fatalf("logs missing %q:\n%s", want, logs)
		}
	}
}

func waitFor(t *testing.T, cond func() bool, timeout time.Duration, msg string) {
	t.Helper()
	deadline := time.Now().Add(timeout)
	for time.Now().Before(deadline) {
		if cond() {
			return
		}
		time.Sleep(10 * time.Millisecond)
	}
	t.Fatal(msg)
}

func TestServeUDPIntegration(t *testing.T) {
	cfg := DefaultConfig()
	cfg.ProbeTimeout = 500 * time.Millisecond
	cfg.ReleaseSource = "http://127.0.0.1:1/releases/latest"
	var logs bytes.Buffer
	srv := NewServer(cfg, log.New(&logs, "", 0))
	srv.probe = func(ctx context.Context, addr ServerAddr, challenge string) (ServerInfo, error) {
		return udpProbe(ctx, addr, challenge, cfg.ProbeTimeout)
	}
	t.Cleanup(srv.Close)

	masterConn, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: 0})
	if err != nil {
		t.Fatalf("listen master: %v", err)
	}
	defer masterConn.Close()
	ctx, cancel := context.WithCancel(context.Background())
	defer cancel()
	serveErr := make(chan error, 1)
	go func() { serveErr <- srv.ServeUDP(ctx, masterConn) }()
	go srv.RunPruner(ctx)

	gameConn, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: 0})
	if err != nil {
		t.Fatalf("listen fake game: %v", err)
	}
	defer gameConn.Close()
	gameInfo := ServerInfo{Hostname: "Integrated", MapName: "mp_test", GameType: "tdm", Clients: 1, MaxClients: 4, Password: true, Protocol: 1044}
	gameDone := make(chan struct{})
	go func() {
		buf := make([]byte, 2048)
		for {
			_ = gameConn.SetReadDeadline(time.Now().Add(100 * time.Millisecond))
			n, from, err := gameConn.ReadFromUDP(buf)
			if err != nil {
				select {
				case <-gameDone:
					return
				default:
					if ne, ok := err.(net.Error); ok && ne.Timeout() {
						continue
					}
					return
				}
			}
			req := string(buf[:n])
			prefix := string(oobPrefix) + "getinfo "
			if strings.HasPrefix(req, prefix) {
				challenge := strings.TrimPrefix(req, prefix)
				_, _ = gameConn.WriteToUDP(fixedInfoString(challenge, gameInfo), from)
			}
		}
	}()
	defer close(gameDone)

	masterAddr := masterConn.LocalAddr().(*net.UDPAddr)
	if _, err := gameConn.WriteToUDP(heartbeatPacket(testKey), masterAddr); err != nil {
		t.Fatalf("send heartbeat: %v", err)
	}
	waitFor(t, func() bool { return len(srv.VerifiedServers()) == 1 }, 2*time.Second, "server was not verified via UDP")

	clientConn, err := net.ListenUDP("udp4", &net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: 0})
	if err != nil {
		t.Fatalf("listen client: %v", err)
	}
	defer clientConn.Close()
	if _, err := clientConn.WriteToUDP(packetFor("getservers 1044"), masterAddr); err != nil {
		t.Fatalf("send getservers: %v", err)
	}
	_ = clientConn.SetReadDeadline(time.Now().Add(2 * time.Second))
	buf := make([]byte, 2048)
	n, _, err := clientConn.ReadFromUDP(buf)
	if err != nil {
		t.Fatalf("read getservers response: %v", err)
	}
	entries := parseGetServersReply(t, [][]byte{append([]byte{}, buf[:n]...)})
	if len(entries) != 1 {
		t.Fatalf("getservers entries = %d, want 1", len(entries))
	}
	gameLocal := gameConn.LocalAddr().(*net.UDPAddr)
	wantEntry := []byte{'\\', 127, 0, 0, 1, byte(gameLocal.Port >> 8), byte(gameLocal.Port & 0xff)}
	if !bytes.Equal(entries[0], wantEntry) {
		t.Fatalf("entry = %x, want %x", entries[0], wantEntry)
	}

	if _, err := gameConn.WriteToUDP(flatlinePacket(testKey), masterAddr); err != nil {
		t.Fatalf("send flatline: %v", err)
	}
	waitFor(t, func() bool { return len(srv.VerifiedServers()) == 0 }, 2*time.Second, "flatline did not remove server")

	cancel()
	_ = masterConn.Close()
	select {
	case err := <-serveErr:
		if err != nil {
			t.Fatalf("ServeUDP returned error: %v", err)
		}
	case <-time.After(2 * time.Second):
		t.Fatal("ServeUDP did not exit on shutdown")
	}
	if !strings.Contains(logs.String(), "verification succeeded") {
		t.Fatalf("missing verification log: %s", logs.String())
	}
	if strings.Contains(logs.String(), testKey) {
		t.Fatalf("integration logs leak key: %s", logs.String())
	}
}

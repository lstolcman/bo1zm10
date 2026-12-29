package main

import (
	"context"
	"errors"
	"fmt"
	"io"
	"log"
	"net"
	"sync"
	"time"
)

type serverRow struct {
	addr       ServerAddr
	keyHash    [32]byte
	lastSeen   time.Time
	verified   bool
	info       ServerInfo
	verifiedAt time.Time
	probeGen   uint64
}

// VerifiedServer is a verified row exposed to getservers and the HTTP table.
type VerifiedServer struct {
	Addr       ServerAddr
	Info       ServerInfo
	LastSeen   time.Time
	VerifiedAt time.Time
}

// Server is the in-memory BO1 UDP master server state and protocol handler.
type Server struct {
	cfg    Config
	logger *log.Logger

	mu    sync.Mutex
	rows  map[ServerAddr]*serverRow
	clock func() time.Time

	limiter *rateLimiter
	probe   ProbeFunc
	release *releaseManager

	ctx    context.Context
	cancel context.CancelFunc
	wg     sync.WaitGroup
}

// NewServer creates a master server with cfg and logger. A nil logger discards
// logs (useful in tests).
func NewServer(cfg Config, logger *log.Logger) *Server {
	if cfg.StaleTakeover <= 0 {
		cfg.StaleTakeover = defaultStaleTakeover
	}
	if cfg.ProbeTimeout <= 0 {
		cfg.ProbeTimeout = defaultProbeTimeout
	}
	if cfg.TTL <= 0 {
		cfg.TTL = defaultTTL
	}
	ctx, cancel := context.WithCancel(context.Background())
	if logger == nil {
		logger = log.New(io.Discard, "", 0)
	}
	s := &Server{
		cfg:     cfg,
		logger:  logger,
		rows:    make(map[ServerAddr]*serverRow),
		clock:   time.Now,
		limiter: newRateLimiter(cfg.QueryRate, cfg.QueryBurst),
		release: newReleaseManager(cfg, logger),
		ctx:     ctx,
		cancel:  cancel,
	}
	s.probe = func(ctx context.Context, addr ServerAddr, challenge string) (ServerInfo, error) {
		return udpProbe(ctx, addr, challenge, s.cfg.ProbeTimeout)
	}
	// Kick off the initial release metadata refresh so that a restart picks up
	// a newly published release immediately. Wait only briefly for it: a fast
	// GitHub response is cached before NewServer returns, while a slow or
	// unreachable GitHub never delays startup for long (the fetch itself is
	// bounded by its own 10s timeout and stays in-flight for joining requests).
	if call := s.release.startEagerRefresh(); call != nil {
		timer := time.NewTimer(eagerRefreshStartupWait)
		select {
		case <-call.done:
		case <-timer.C:
		}
		timer.Stop()
	}
	return s
}

// Close cancels in-flight probes and waits for them to finish.
func (s *Server) Close() {
	s.cancel()
	s.wg.Wait()
}

func (s *Server) waitProbes() {
	s.wg.Wait()
}

func formatInfo(info ServerInfo) string {
	return fmt.Sprintf("hostname=%q map=%q gametype=%q clients=%d/%d password=%t",
		info.Hostname, info.MapName, info.GameType, info.Clients, info.MaxClients, info.Password)
}

// HandlePacket processes one UDP datagram from src and returns zero or more
// reply datagrams to send back to src. It never logs raw packet bytes or keys.
func (s *Server) HandlePacket(src *net.UDPAddr, pkt []byte) [][]byte {
	addr, err := addrFromUDPAddr(src)
	if err != nil {
		s.logger.Printf("rejected packet from %v: %v", src, err)
		return nil
	}

	now := s.clock()
	if !s.limiter.Allow(addr.IP, now) {
		s.logger.Printf("rate limited command from %s", addr.String())
		return nil
	}

	cmd, ok := extractOOBCommand(pkt)
	if !ok {
		s.logger.Printf("rejected packet from %s: missing OOB prefix", addr.String())
		return nil
	}

	switch firstCommandWord(cmd) {
	case "heartbeat":
		hb, err := parseHeartbeatCommand(cmd)
		if err != nil {
			s.logger.Printf("rejected heartbeat from %s: %v", addr.String(), err)
			return nil
		}
		s.handleHeartbeat(addr, hb)
		return nil
	case "getservers":
		if !parseGetServersCommand(cmd) {
			s.logger.Printf("rejected getservers from %s: unsupported protocol or malformed command", addr.String())
			return nil
		}
		return s.handleGetServers()
	default:
		s.logger.Printf("rejected unknown OOB command from %s", addr.String())
		return nil
	}
}

func (s *Server) pruneLocked(now time.Time) int {
	cutoff := now.Add(-s.cfg.TTL)
	expired := 0
	for addr, row := range s.rows {
		if !row.lastSeen.After(cutoff) {
			if row.verified {
				s.logger.Printf("expired server %s: %s", addr.String(), formatInfo(row.info))
			} else {
				s.logger.Printf("expired unverified server %s", addr.String())
			}
			delete(s.rows, addr)
			expired++
		}
	}
	return expired
}

func (s *Server) pruneNow() int {
	s.mu.Lock()
	defer s.mu.Unlock()
	return s.pruneLocked(s.clock())
}

// RunPruner periodically removes expired rows until ctx is canceled.
func (s *Server) RunPruner(ctx context.Context) {
	interval := s.cfg.TTL / 4
	if interval < 50*time.Millisecond {
		interval = 50 * time.Millisecond
	}
	if interval > 30*time.Second {
		interval = 30 * time.Second
	}
	ticker := time.NewTicker(interval)
	defer ticker.Stop()
	for {
		select {
		case <-ctx.Done():
			return
		case <-ticker.C:
			s.pruneNow()
		}
	}
}

func (s *Server) handleHeartbeat(addr ServerAddr, hb heartbeatRequest) {
	keyHash := hashKey(hb.Key)
	now := s.clock()

	s.mu.Lock()
	s.pruneLocked(now)
	row, exists := s.rows[addr]

	if hb.Kind == heartbeatFlatline {
		if !exists {
			s.mu.Unlock()
			s.logger.Printf("accepted flatline from %s (no matching row)", addr.String())
			return
		}
		if row.keyHash != keyHash {
			s.mu.Unlock()
			s.logger.Printf("rejected flatline from %s: key mismatch", addr.String())
			return
		}
		info := row.info
		verified := row.verified
		delete(s.rows, addr)
		s.mu.Unlock()
		if verified {
			s.logger.Printf("accepted flatline from %s: removed %s", addr.String(), formatInfo(info))
		} else {
			s.logger.Printf("accepted flatline from %s: removed unverified row", addr.String())
		}
		return
	}

	if exists {
		if row.keyHash != keyHash {
			stale := now.Sub(row.lastSeen) >= s.cfg.StaleTakeover
			if !stale {
				s.mu.Unlock()
				s.logger.Printf("rejected heartbeat from %s: key mismatch", addr.String())
				return
			}
			row.keyHash = keyHash
			row.lastSeen = now
			row.verified = false
			row.info = ServerInfo{}
			row.verifiedAt = time.Time{}
			row.probeGen++
			gen := row.probeGen
			s.mu.Unlock()
			s.logger.Printf("accepted heartbeat from %s (stale takeover)", addr.String())
			s.launchProbe(addr, gen, keyHash)
			return
		}
		row.lastSeen = now
		row.probeGen++
		gen := row.probeGen
		s.mu.Unlock()
		s.logger.Printf("accepted heartbeat from %s", addr.String())
		s.launchProbe(addr, gen, keyHash)
		return
	}

	// New row: enforce the per-IP and global caps.
	perIP := 0
	for existing := range s.rows {
		if existing.IP == addr.IP {
			perIP++
		}
	}
	if perIP >= s.cfg.MaxPerIP {
		s.mu.Unlock()
		s.logger.Printf("rejected heartbeat from %s: too many servers from this IP (%d)", addr.String(), s.cfg.MaxPerIP)
		return
	}
	if len(s.rows) >= s.cfg.MaxServers {
		s.mu.Unlock()
		s.logger.Printf("rejected heartbeat from %s: server list is full (%d)", addr.String(), s.cfg.MaxServers)
		return
	}
	row = &serverRow{
		addr:     addr,
		keyHash:  keyHash,
		lastSeen: now,
		probeGen: 1,
	}
	s.rows[addr] = row
	s.mu.Unlock()

	s.logger.Printf("accepted heartbeat from %s (new)", addr.String())
	s.launchProbe(addr, 1, keyHash)
}

func (s *Server) launchProbe(addr ServerAddr, gen uint64, keyHash [32]byte) {
	s.wg.Add(1)
	go func() {
		defer s.wg.Done()
		ctx, cancel := context.WithTimeout(s.ctx, s.cfg.ProbeTimeout)
		defer cancel()
		challenge := newChallenge()
		info, err := s.probe(ctx, addr, challenge)
		now := s.clock()

		s.mu.Lock()
		row, ok := s.rows[addr]
		if !ok || row.keyHash != keyHash || row.probeGen != gen {
			s.mu.Unlock()
			return
		}
		if err != nil {
			row.verified = false
			row.info = ServerInfo{}
			row.verifiedAt = time.Time{}
			s.mu.Unlock()
			s.logger.Printf("verification failed for %s: %v", addr.String(), err)
			return
		}
		row.verified = true
		row.info = info
		row.verifiedAt = now
		s.mu.Unlock()
		s.logger.Printf("verification succeeded for %s: %s", addr.String(), formatInfo(info))
	}()
}

func (s *Server) handleGetServers() [][]byte {
	now := s.clock()
	s.mu.Lock()
	s.pruneLocked(now)
	addrs := make([]ServerAddr, 0, len(s.rows))
	for addr, row := range s.rows {
		if row.verified {
			addrs = append(addrs, addr)
		}
	}
	s.mu.Unlock()
	return buildGetServersPackets(addrs)
}

// VerifiedServers returns a deterministic copy of verified, non-expired rows.
func (s *Server) VerifiedServers() []VerifiedServer {
	now := s.clock()
	s.mu.Lock()
	s.pruneLocked(now)
	out := make([]VerifiedServer, 0, len(s.rows))
	for _, row := range s.rows {
		if !row.verified {
			continue
		}
		out = append(out, VerifiedServer{
			Addr:       row.addr,
			Info:       row.info,
			LastSeen:   row.lastSeen,
			VerifiedAt: row.verifiedAt,
		})
	}
	s.mu.Unlock()
	for i := 1; i < len(out); i++ {
		for j := i; j > 0 && out[j].Addr.less(out[j-1].Addr); j-- {
			out[j], out[j-1] = out[j-1], out[j]
		}
	}
	return out
}

// ServeUDP reads packets from conn until ctx is canceled or the socket fails.
func (s *Server) ServeUDP(ctx context.Context, conn *net.UDPConn) error {
	if conn == nil {
		return errors.New("nil UDP connection")
	}
	buf := make([]byte, 4096)

	done := make(chan struct{})
	defer close(done)
	go func() {
		select {
		case <-ctx.Done():
			_ = conn.SetReadDeadline(time.Now())
		case <-done:
		}
	}()

	for {
		n, addr, err := conn.ReadFromUDP(buf)
		if err != nil {
			if ctx.Err() != nil || errors.Is(err, net.ErrClosed) {
				return nil
			}
			var ne net.Error
			if errors.As(err, &ne) && ne.Timeout() && ctx.Err() != nil {
				return nil
			}
			return err
		}
		if n == 0 {
			continue
		}
		packet := make([]byte, n)
		copy(packet, buf[:n])
		responses := s.HandlePacket(addr, packet)
		for _, resp := range responses {
			if _, err := conn.WriteToUDP(resp, addr); err != nil {
				s.logger.Printf("failed to send reply to %s: %v", addr.String(), err)
				break
			}
		}
	}
}

// ListenUDP opens an IPv4 UDP socket on the configured listen address.
func ListenUDP(cfg Config) (*net.UDPConn, error) {
	addr, err := net.ResolveUDPAddr("udp4", cfg.Listen)
	if err != nil {
		return nil, fmt.Errorf("resolve listen address %q: %w", cfg.Listen, err)
	}
	conn, err := net.ListenUDP("udp4", addr)
	if err != nil {
		return nil, fmt.Errorf("listen UDP %q: %w", cfg.Listen, err)
	}
	return conn, nil
}

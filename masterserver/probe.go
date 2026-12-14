package main

import (
	"context"
	"crypto/sha256"
	"errors"
	"fmt"
	"net"
	"strings"
	"sync"
	"time"
)

// ProbeFunc verifies a server by sending getinfo <challenge> to addr and
// returning the parsed metadata from a matching infoResponse.
type ProbeFunc func(ctx context.Context, addr ServerAddr, challenge string) (ServerInfo, error)

// udpProbe sends one OOB getinfo query over IPv4 UDP and waits up to timeout
// for a matching infoResponse with protocol 1044.
func udpProbe(ctx context.Context, addr ServerAddr, challenge string, timeout time.Duration) (ServerInfo, error) {
	dialer := net.Dialer{Timeout: timeout}
	conn, err := dialer.DialContext(ctx, "udp4", addr.String())
	if err != nil {
		return ServerInfo{}, fmt.Errorf("dial getinfo target %s: %w", addr.String(), err)
	}
	defer conn.Close()

	deadline := time.Now().Add(timeout)
	if d, ok := ctx.Deadline(); ok && d.Before(deadline) {
		deadline = d
	}
	if err := conn.SetDeadline(deadline); err != nil {
		return ServerInfo{}, fmt.Errorf("set getinfo deadline: %w", err)
	}

	// Unblock a pending Read promptly when the server shuts down.
	done := make(chan struct{})
	defer close(done)
	go func() {
		select {
		case <-ctx.Done():
			_ = conn.SetDeadline(time.Now())
		case <-done:
		}
	}()

	req := make([]byte, 0, len(oobPrefix)+len("getinfo ")+len(challenge))
	req = append(req, oobPrefix...)
	req = append(req, []byte("getinfo "+challenge)...)
	if _, err := conn.Write(req); err != nil {
		return ServerInfo{}, fmt.Errorf("send getinfo to %s: %w", addr.String(), err)
	}

	buf := make([]byte, 2048)
	for {
		n, err := conn.Read(buf)
		if err != nil {
			if ctx.Err() != nil {
				if errors.Is(ctx.Err(), context.DeadlineExceeded) {
					return ServerInfo{}, fmt.Errorf("getinfo %s timeout: %w", addr.String(), ctx.Err())
				}
				return ServerInfo{}, fmt.Errorf("getinfo %s canceled: %w", addr.String(), ctx.Err())
			}
			return ServerInfo{}, fmt.Errorf("getinfo %s timeout or read error: %w", addr.String(), err)
		}
		info, parseErr := parseInfoResponse(buf[:n], challenge)
		if parseErr == nil {
			return info, nil
		}
		if errors.Is(parseErr, errNotInfoResponse) || errors.Is(parseErr, errChallengeMismatch) {
			continue
		}
		return ServerInfo{}, parseErr
	}
}

func hashKey(normalizedKey string) [32]byte {
	return sha256.Sum256([]byte(normalizedKey))
}

// rateLimiter is a per-IPv4 token bucket. Heartbeats and getservers queries
// share the same limiter, bounding both query amplification and probe spam.
type rateBucket struct {
	tokens float64
	last   time.Time
}

type rateLimiter struct {
	mu          sync.Mutex
	rate        float64
	burst       float64
	buckets     map[[4]byte]*rateBucket
	lastCleanup time.Time
}

func newRateLimiter(rate float64, burst int) *rateLimiter {
	if rate <= 0 {
		rate = defaultQueryRate
	}
	if burst <= 0 {
		burst = defaultQueryBurst
	}
	return &rateLimiter{
		rate:    rate,
		burst:   float64(burst),
		buckets: make(map[[4]byte]*rateBucket),
	}
}

func (r *rateLimiter) Allow(ip [4]byte, now time.Time) bool {
	r.mu.Lock()
	defer r.mu.Unlock()

	b, ok := r.buckets[ip]
	if !ok {
		b = &rateBucket{tokens: r.burst, last: now}
		r.buckets[ip] = b
	} else {
		elapsed := now.Sub(b.last).Seconds()
		if elapsed > 0 {
			b.tokens += elapsed * r.rate
			if b.tokens > r.burst {
				b.tokens = r.burst
			}
			b.last = now
		} else if elapsed < 0 {
			// Clock went backwards; do not add tokens and restart the window.
			b.last = now
		}
	}

	if r.lastCleanup.IsZero() {
		r.lastCleanup = now
	}
	// Keep memory bounded when many spoofed source addresses are seen.
	if len(r.buckets) > 1024 && (now.Sub(r.lastCleanup) > 30*time.Second || len(r.buckets) > 65536) {
		for key, bucket := range r.buckets {
			if now.Sub(bucket.last) > 5*time.Minute {
				delete(r.buckets, key)
			}
		}
		r.lastCleanup = now
	}

	if b.tokens < 1 {
		return false
	}
	b.tokens--
	return true
}

func firstCommandWord(cmd string) string {
	if i := strings.IndexAny(cmd, " \t"); i >= 0 {
		return cmd[:i]
	}
	return cmd
}

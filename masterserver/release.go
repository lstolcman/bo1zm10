package main

import (
	"bytes"
	"context"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"log"
	"net/http"
	"os"
	"strconv"
	"strings"
	"sync"
	"time"
)

const (
	releaseFetchTimeout     = 10 * time.Second
	archiveFetchTimeout     = 5 * time.Minute
	eagerRefreshStartupWait = 100 * time.Millisecond
	defaultRateLimitBackoff = 60 * time.Second
	maxReleaseMetadataSize  = 4 << 20
	maxArchiveSize          = 128 << 20
	releaseUserAgent        = "bo1zm-master"
	releaseAccept           = "application/vnd.github+json"
)

// githubRelease is the subset of the GitHub "latest release" JSON response
// that the master needs. It is never exposed to clients directly.
type githubRelease struct {
	TagName     string        `json:"tag_name"`
	PublishedAt string        `json:"published_at"`
	Assets      []githubAsset `json:"assets"`
}

type githubAsset struct {
	Name               string `json:"name"`
	Size               int64  `json:"size"`
	BrowserDownloadURL string `json:"browser_download_url"`
	Digest             string `json:"digest"`
}

type versionArchive struct {
	Name   string `json:"name"`
	Size   int64  `json:"size"`
	SHA256 string `json:"sha256"`
	URL    string `json:"url"`
}

// versionResponse is the public JSON body served by GET /version.
type versionResponse struct {
	Schema      int            `json:"schema"`
	Tag         string         `json:"tag"`
	Commit      string         `json:"commit"`
	PublishedAt string         `json:"published_at"`
	Archive     versionArchive `json:"archive"`
}

type releaseCache struct {
	version     versionResponse
	downloadURL string
	assetName   string
}

type releaseFetchResult struct {
	notModified  bool
	release      *githubRelease
	etag         string
	lastModified string
	rateLimited  bool
	backoffUntil time.Time
	err          error
}

type releaseFetchCall struct {
	done  chan struct{}
	cache *releaseCache
	err   error
}

type archiveFetchCall struct {
	tag  string
	done chan struct{}
	data []byte
	err  error
}

// releaseManager owns the in-memory release metadata cache, the lazy cached
// archive copy, and the single-flight GitHub refresh logic.
type releaseManager struct {
	source      string
	cacheTTL    time.Duration
	publicURL   string
	archiveMode string
	logger      *log.Logger

	clockMu sync.Mutex
	now     func() time.Time

	metadataClient *http.Client
	archiveClient  *http.Client

	mu           sync.Mutex
	cached       *releaseCache
	fetchedAt    time.Time
	etag         string
	lastModified string
	backoffUntil time.Time
	inflight     *releaseFetchCall

	// archiveMu guards the single cached archive for the current release.
	// Lock order is always metadata mu -> archiveMu; archive code never
	// acquires mu while holding archiveMu.
	archiveMu       sync.Mutex
	archiveTag      string
	archiveData     []byte
	archiveReady    bool
	archiveGen      uint64
	archiveInflight *archiveFetchCall
}

func newTransport(timeout time.Duration, disableCompression bool) *http.Transport {
	var tr *http.Transport
	if base, ok := http.DefaultTransport.(*http.Transport); ok {
		tr = base.Clone()
	} else {
		tr = &http.Transport{Proxy: http.ProxyFromEnvironment}
	}
	tr.ResponseHeaderTimeout = timeout
	tr.DisableCompression = disableCompression
	return tr
}

func newReleaseManager(cfg Config, logger *log.Logger) *releaseManager {
	if strings.TrimSpace(cfg.ReleaseSource) == "" {
		cfg.ReleaseSource = defaultReleaseSource
	}
	if cfg.ReleaseCacheTTL <= 0 {
		cfg.ReleaseCacheTTL = defaultReleaseCacheTTL
	}
	if strings.TrimSpace(cfg.PublicURL) == "" {
		cfg.PublicURL = defaultPublicURL
	}
	if cfg.ArchiveMode == "" {
		cfg.ArchiveMode = defaultArchiveMode
	}
	if logger == nil {
		logger = log.New(io.Discard, "", 0)
	}
	m := &releaseManager{
		source:         strings.TrimSpace(cfg.ReleaseSource),
		cacheTTL:       cfg.ReleaseCacheTTL,
		publicURL:      strings.TrimSpace(cfg.PublicURL),
		archiveMode:    cfg.ArchiveMode,
		logger:         logger,
		now:            time.Now,
		metadataClient: &http.Client{Timeout: releaseFetchTimeout, Transport: newTransport(releaseFetchTimeout, false)},
		// Archive downloads may legitimately take longer than 10s, so only
		// the response header wait is bounded; the request context bounds the
		// rest and the body is streamed into a capped buffer, never unbounded.
		archiveClient: &http.Client{Transport: newTransport(releaseFetchTimeout, true)},
	}
	if cfg.clock != nil {
		m.now = cfg.clock
	}
	return m
}

func (m *releaseManager) nowTime() time.Time {
	m.clockMu.Lock()
	fn := m.now
	m.clockMu.Unlock()
	return fn()
}

func (m *releaseManager) setClock(fn func() time.Time) {
	m.clockMu.Lock()
	m.now = fn
	m.clockMu.Unlock()
}

// startEagerRefresh begins an initial metadata fetch in the background. The
// fetch is registered as in-flight before returning, so concurrent /version
// requests join it instead of starting another GitHub call. Failure is
// non-fatal: the server keeps running and requests retry as needed. The
// returned call is nil when no fetch was started.
func (m *releaseManager) startEagerRefresh() *releaseFetchCall {
	m.mu.Lock()
	if m.inflight != nil || m.cached != nil {
		m.mu.Unlock()
		return nil
	}
	if m.nowTime().Before(m.backoffUntil) {
		m.mu.Unlock()
		return nil
	}
	call := &releaseFetchCall{done: make(chan struct{})}
	m.inflight = call
	etag := m.etag
	lastModified := m.lastModified
	hasCache := false
	m.mu.Unlock()
	go m.finishFetch(call, etag, lastModified, hasCache)
	return call
}

// lookup returns the cached release metadata, refreshing it from GitHub when
// the cache is missing or older than the TTL. Concurrent callers share one
// in-flight GitHub request. On upstream errors, rate limits included, a stale
// cached release is served instead.
func (m *releaseManager) lookup(ctx context.Context) (*releaseCache, error) {
	m.mu.Lock()
	now := m.nowTime()
	if m.cached != nil && now.Sub(m.fetchedAt) < m.cacheTTL {
		c := m.cached
		m.mu.Unlock()
		return c, nil
	}
	if now.Before(m.backoffUntil) {
		if m.cached != nil {
			c := m.cached
			m.mu.Unlock()
			return c, nil
		}
		m.mu.Unlock()
		return nil, errors.New("release metadata rate limited")
	}
	if call := m.inflight; call != nil {
		m.mu.Unlock()
		select {
		case <-call.done:
			return call.cache, call.err
		case <-ctx.Done():
			return nil, ctx.Err()
		}
	}

	call := &releaseFetchCall{done: make(chan struct{})}
	m.inflight = call
	etag := m.etag
	lastModified := m.lastModified
	hasCache := m.cached != nil
	m.mu.Unlock()

	m.finishFetch(call, etag, lastModified, hasCache)
	return call.cache, call.err
}

func (m *releaseManager) finishFetch(call *releaseFetchCall, etag, lastModified string, hasCache bool) {
	res := m.fetch(etag, lastModified, hasCache)
	now := m.nowTime()

	var cache *releaseCache
	var err error
	m.mu.Lock()
	if res.rateLimited {
		until := res.backoffUntil
		if until.IsZero() {
			until = now.Add(defaultRateLimitBackoff)
		}
		if until.After(m.backoffUntil) {
			m.backoffUntil = until
		}
	}
	oldTag := ""
	if m.cached != nil {
		oldTag = m.cached.version.Tag
	}
	switch {
	case res.err != nil:
		if m.cached != nil {
			cache = m.cached
		} else {
			err = res.err
		}
	case res.notModified:
		if m.cached != nil {
			m.fetchedAt = now
			if res.etag != "" {
				m.etag = res.etag
			}
			if res.lastModified != "" {
				m.lastModified = res.lastModified
			}
			if !res.rateLimited {
				m.backoffUntil = time.Time{}
			}
			cache = m.cached
		} else {
			err = errors.New("github returned 304 without cached metadata")
		}
	case res.release != nil:
		built, buildErr := m.buildCache(res.release)
		if buildErr != nil {
			if m.cached != nil {
				cache = m.cached
			} else {
				err = buildErr
			}
		} else {
			m.cached = built
			m.fetchedAt = now
			m.etag = res.etag
			m.lastModified = res.lastModified
			if !res.rateLimited {
				m.backoffUntil = time.Time{}
			}
			if oldTag != "" && oldTag != built.version.Tag {
				m.clearArchiveLocked()
			}
			cache = built
		}
	default:
		err = errors.New("release metadata unavailable")
		if m.cached != nil {
			cache = m.cached
		}
	}
	m.inflight = nil
	call.cache = cache
	call.err = err
	close(call.done)
	m.mu.Unlock()
}

// clearArchiveLocked drops the cached archive when the latest release tag
// changes. The caller must hold m.mu.
func (m *releaseManager) clearArchiveLocked() {
	m.archiveMu.Lock()
	m.archiveTag = ""
	m.archiveData = nil
	m.archiveReady = false
	m.archiveGen++
	m.archiveMu.Unlock()
}

func (m *releaseManager) fetch(etag, lastModified string, hasCache bool) releaseFetchResult {
	req, err := http.NewRequest(http.MethodGet, m.source, nil)
	if err != nil {
		return releaseFetchResult{err: err}
	}
	req.Header.Set("User-Agent", releaseUserAgent)
	req.Header.Set("Accept", releaseAccept)
	if token := os.Getenv("GITHUB_TOKEN"); token != "" {
		req.Header.Set("Authorization", "Bearer "+token)
	}
	if hasCache && etag != "" {
		req.Header.Set("If-None-Match", etag)
	}
	if hasCache && lastModified != "" {
		req.Header.Set("If-Modified-Since", lastModified)
	}

	resp, err := m.metadataClient.Do(req)
	if err != nil {
		return releaseFetchResult{err: fmt.Errorf("github release request: %w", err)}
	}
	defer resp.Body.Close()

	now := m.nowTime()
	result := releaseFetchResult{
		etag:         resp.Header.Get("ETag"),
		lastModified: resp.Header.Get("Last-Modified"),
	}
	result.rateLimited, result.backoffUntil = rateLimitBackoff(resp.Header, resp.StatusCode, now)

	switch resp.StatusCode {
	case http.StatusNotModified:
		_, _ = io.Copy(io.Discard, io.LimitReader(resp.Body, 64<<10))
		result.notModified = true
		return result
	case http.StatusOK:
		body, readErr := io.ReadAll(io.LimitReader(resp.Body, maxReleaseMetadataSize+1))
		if readErr != nil {
			result.err = fmt.Errorf("read github release response: %w", readErr)
			return result
		}
		if len(body) > maxReleaseMetadataSize {
			result.err = errors.New("github release response too large")
			return result
		}
		var release githubRelease
		if err := json.Unmarshal(body, &release); err != nil {
			result.err = fmt.Errorf("decode github release response: %w", err)
			return result
		}
		result.release = &release
		return result
	default:
		_, _ = io.Copy(io.Discard, io.LimitReader(resp.Body, 64<<10))
		result.err = fmt.Errorf("github release response status %d", resp.StatusCode)
		return result
	}
}

// rateLimitBackoff interprets GitHub rate-limit headers. It reports whether
// the response is rate limited (403/429 or X-RateLimit-Remaining == 0) and the
// time until which refreshes should pause.
func rateLimitBackoff(h http.Header, status int, now time.Time) (bool, time.Time) {
	rateLimited := status == http.StatusForbidden || status == http.StatusTooManyRequests
	if raw := strings.TrimSpace(h.Get("X-RateLimit-Remaining")); raw != "" {
		if n, err := strconv.Atoi(raw); err == nil && n <= 0 {
			rateLimited = true
		}
	}

	var until time.Time
	if raw := strings.TrimSpace(h.Get("Retry-After")); raw != "" {
		if secs, err := strconv.Atoi(raw); err == nil {
			if secs < 0 {
				secs = 0
			}
			until = now.Add(time.Duration(secs) * time.Second)
		} else if t, err := http.ParseTime(raw); err == nil {
			until = t
		}
	}
	if raw := strings.TrimSpace(h.Get("X-RateLimit-Reset")); raw != "" {
		if secs, err := strconv.ParseInt(raw, 10, 64); err == nil {
			reset := time.Unix(secs, 0)
			if until.IsZero() || reset.After(until) {
				until = reset
			}
		}
	}
	if !rateLimited {
		return false, time.Time{}
	}
	return true, until
}

func (m *releaseManager) buildCache(rel *githubRelease) (*releaseCache, error) {
	tag := rel.TagName
	if tag == "" {
		return nil, errors.New("release missing tag_name")
	}
	asset, ok := selectReleaseAsset(rel.Assets, tag)
	if !ok {
		return nil, errors.New("release has no .7z asset")
	}
	response := versionResponse{
		Schema:      1,
		Tag:         tag,
		Commit:      releaseCommit(tag),
		PublishedAt: rel.PublishedAt,
		Archive: versionArchive{
			Name:   asset.Name,
			Size:   asset.Size,
			SHA256: normalizeSHA256Digest(asset.Digest),
			URL:    strings.TrimRight(m.publicURL, "/") + "/version/download",
		},
	}
	return &releaseCache{
		version:     response,
		downloadURL: asset.BrowserDownloadURL,
		assetName:   asset.Name,
	}, nil
}

func releaseCommit(tag string) string {
	return strings.TrimSuffix(tag, "-release")
}

func selectReleaseAsset(assets []githubAsset, tag string) (githubAsset, bool) {
	preferred := tag + ".7z"
	var first *githubAsset
	for i := range assets {
		if assets[i].Name == preferred {
			return assets[i], true
		}
		if first == nil && strings.HasSuffix(assets[i].Name, ".7z") {
			first = &assets[i]
		}
	}
	if first != nil {
		return *first, true
	}
	return githubAsset{}, false
}

func normalizeSHA256Digest(digest string) string {
	return strings.TrimPrefix(strings.TrimSpace(digest), "sha256:")
}

func (m *releaseManager) version(ctx context.Context) (*versionResponse, error) {
	c, err := m.lookup(ctx)
	if err != nil {
		return nil, err
	}
	v := c.version
	return &v, nil
}

// ensureArchive returns the cached archive bytes for rel, downloading the
// asset from GitHub once (single-flight) on first use. Downloaded bytes are
// verified against the metadata size and sha256 digest before being cached.
// The archive is never fetched during metadata refresh or startup.
func (m *releaseManager) ensureArchive(ctx context.Context, rel *releaseCache) ([]byte, error) {
	tag := rel.version.Tag
	for {
		m.archiveMu.Lock()
		if m.archiveReady && m.archiveTag == tag {
			data := m.archiveData
			m.archiveMu.Unlock()
			return data, nil
		}
		if call := m.archiveInflight; call != nil {
			sameTag := call.tag == tag
			m.archiveMu.Unlock()
			select {
			case <-call.done:
			case <-ctx.Done():
				return nil, ctx.Err()
			}
			if sameTag && call.err == nil {
				return call.data, nil
			}
			if sameTag && call.err != nil {
				return nil, call.err
			}
			// A different tag was downloading; loop to use or fetch ours.
			continue
		}
		gen := m.archiveGen
		call := &archiveFetchCall{tag: tag, done: make(chan struct{})}
		m.archiveInflight = call
		m.archiveMu.Unlock()

		data, err := m.fetchArchive(rel)

		m.archiveMu.Lock()
		if err == nil && m.archiveGen != gen {
			// The latest release changed while we downloaded; discard the
			// stale archive instead of keeping it alongside the new release.
			err = errors.New("release changed during archive download")
			data = nil
		}
		if err == nil {
			m.archiveData = data
			m.archiveTag = tag
			m.archiveReady = true
		}
		m.archiveInflight = nil
		call.data = data
		call.err = err
		close(call.done)
		m.archiveMu.Unlock()
		return data, err
	}
}

func (m *releaseManager) fetchArchive(rel *releaseCache) ([]byte, error) {
	if rel.downloadURL == "" {
		return nil, errors.New("release asset has no download URL")
	}
	expectedSize := rel.version.Archive.Size
	if expectedSize > maxArchiveSize {
		return nil, fmt.Errorf("release archive size %d exceeds limit %d", expectedSize, maxArchiveSize)
	}

	ctx, cancel := context.WithTimeout(context.Background(), archiveFetchTimeout)
	defer cancel()
	req, err := http.NewRequestWithContext(ctx, http.MethodGet, rel.downloadURL, nil)
	if err != nil {
		return nil, err
	}
	req.Header.Set("User-Agent", releaseUserAgent)
	if token := os.Getenv("GITHUB_TOKEN"); token != "" {
		req.Header.Set("Authorization", "Bearer "+token)
	}

	resp, err := m.archiveClient.Do(req)
	if err != nil {
		return nil, fmt.Errorf("github release archive request: %w", err)
	}
	defer resp.Body.Close()
	if resp.StatusCode < 200 || resp.StatusCode >= 300 {
		_, _ = io.Copy(io.Discard, io.LimitReader(resp.Body, 64<<10))
		return nil, fmt.Errorf("github release archive status %d", resp.StatusCode)
	}
	if resp.ContentLength > maxArchiveSize {
		return nil, fmt.Errorf("release archive size %d exceeds limit %d", resp.ContentLength, maxArchiveSize)
	}

	data, err := io.ReadAll(io.LimitReader(resp.Body, maxArchiveSize+1))
	if err != nil {
		return nil, fmt.Errorf("read github release archive: %w", err)
	}
	if int64(len(data)) > maxArchiveSize {
		return nil, fmt.Errorf("release archive exceeds limit %d", maxArchiveSize)
	}
	if expectedSize > 0 && int64(len(data)) != expectedSize {
		return nil, fmt.Errorf("release archive size %d does not match metadata %d", len(data), expectedSize)
	}
	if digest := rel.version.Archive.SHA256; digest != "" {
		sum := sha256.Sum256(data)
		actual := hex.EncodeToString(sum[:])
		if !strings.EqualFold(actual, digest) {
			return nil, fmt.Errorf("release archive sha256 %s does not match metadata %s", actual, digest)
		}
	}
	return data, nil
}

func (m *releaseManager) proxyDownload(w http.ResponseWriter, r *http.Request, rel *releaseCache) {
	data, err := m.ensureArchive(r.Context(), rel)
	if err != nil {
		m.logger.Printf("release archive unavailable: %v", err)
		w.Header().Set("Cache-Control", "no-store")
		writeJSON(w, r, http.StatusBadGateway, errorResponse{Error: "release archive unavailable"})
		return
	}
	filename := rel.assetName
	if filename == "" {
		filename = rel.version.Archive.Name
	}
	if filename == "" {
		filename = "release.7z"
	}
	w.Header().Set("Content-Type", "application/octet-stream")
	w.Header().Set("Content-Length", strconv.Itoa(len(data)))
	w.Header().Set("Content-Disposition", contentDisposition(filename))
	w.WriteHeader(http.StatusOK)
	if r.Method == http.MethodHead {
		return
	}
	if _, err := io.Copy(w, bytes.NewReader(data)); err != nil {
		m.logger.Printf("release archive write failed: %v", err)
	}
}

func contentDisposition(filename string) string {
	var b strings.Builder
	b.WriteString(`attachment; filename="`)
	for _, r := range filename {
		switch r {
		case '"', '\\':
			b.WriteByte('\\')
			b.WriteRune(r)
		case '\r', '\n':
			// Strip line breaks to keep the header valid.
		default:
			if r < 0x20 || r == 0x7f {
				continue
			}
			b.WriteRune(r)
		}
	}
	b.WriteString(`"`)
	return b.String()
}

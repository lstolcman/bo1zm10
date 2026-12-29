package main

import (
	"bytes"
	"crypto/sha256"
	"encoding/hex"
	"encoding/json"
	"fmt"
	"io"
	"log"
	"net/http"
	"net/http/httptest"
	"strconv"
	"strings"
	"sync"
	"sync/atomic"
	"testing"
	"time"
)

const testReleasePublishedAt = "2026-12-28T18:22:00Z"

func mustJSON(t *testing.T, v any) string {
	t.Helper()
	b, err := json.Marshal(v)
	if err != nil {
		t.Fatalf("marshal: %v", err)
	}
	return string(b)
}

func releaseJSON(tag, assetURL string, size int64, digest string) string {
	rel := githubRelease{
		TagName:     tag,
		PublishedAt: testReleasePublishedAt,
		Assets: []githubAsset{
			{Name: "source.zip", Size: 123, BrowserDownloadURL: "https://github.com/example/source.zip"},
			{Name: tag + ".7z", Size: size, BrowserDownloadURL: assetURL, Digest: digest},
		},
	}
	b, _ := json.Marshal(rel)
	return string(b)
}

func sha256Hex(data []byte) string {
	sum := sha256.Sum256(data)
	return hex.EncodeToString(sum[:])
}

func newReleaseTestServer(t *testing.T, ghHandler http.HandlerFunc, mutate func(*Config)) (*Server, *testClock, *httptest.Server) {
	t.Helper()
	gh := httptest.NewServer(ghHandler)
	t.Cleanup(gh.Close)
	clock := &testClock{t: time.Unix(1700000000, 0).UTC()}
	cfg := DefaultConfig()
	cfg.ReleaseSource = gh.URL + "/releases/latest"
	cfg.PublicURL = "https://master.example.test"
	cfg.ReleaseCacheTTL = 5 * time.Minute
	cfg.clock = clock.Now
	if mutate != nil {
		mutate(&cfg)
	}
	if err := cfg.Validate(); err != nil {
		t.Fatalf("test config invalid: %v", err)
	}
	srv := NewServer(cfg, log.New(io.Discard, "", 0))
	t.Cleanup(srv.Close)
	return srv, clock, gh
}

func waitReleaseIdle(t *testing.T, srv *Server) {
	t.Helper()
	deadline := time.Now().Add(3 * time.Second)
	for {
		srv.release.mu.Lock()
		inflight := srv.release.inflight != nil
		srv.release.mu.Unlock()
		if !inflight {
			return
		}
		if time.Now().After(deadline) {
			t.Fatal("release refresh did not finish")
		}
		time.Sleep(time.Millisecond)
	}
}

func newHTTPTestServer(t *testing.T, srv *Server) *httptest.Server {
	t.Helper()
	ts := httptest.NewServer(NewHTTPHandler(srv))
	t.Cleanup(ts.Close)
	return ts
}

func doRequest(t *testing.T, method, url string) (*http.Response, []byte) {
	t.Helper()
	req, err := http.NewRequest(method, url, nil)
	if err != nil {
		t.Fatalf("new request %s %s: %v", method, url, err)
	}
	resp, err := http.DefaultClient.Do(req)
	if err != nil {
		t.Fatalf("%s %s: %v", method, url, err)
	}
	defer resp.Body.Close()
	body, err := io.ReadAll(resp.Body)
	if err != nil {
		t.Fatalf("read %s %s: %v", method, url, err)
	}
	return resp, body
}

func TestVersionEndpointContractAndAssetSelection(t *testing.T) {
	t.Setenv("GITHUB_TOKEN", "")
	var hits atomic.Int64
	var gotUA, gotAccept, gotAuth atomic.Value
	ghHandler := func(w http.ResponseWriter, r *http.Request) {
		hits.Add(1)
		gotUA.Store(r.Header.Get("User-Agent"))
		gotAccept.Store(r.Header.Get("Accept"))
		gotAuth.Store(r.Header.Get("Authorization"))
		w.Header().Set("Content-Type", "application/json")
		// A non-preferred .7z comes first; the preferred tag.7z must win.
		body := mustJSON(t, map[string]any{
			"tag_name":     "48080b6-release",
			"published_at": testReleasePublishedAt,
			"html_url":     "https://github.com/lstolcman/bo1zm10/releases/tag/48080b6-release",
			"assets": []map[string]any{
				{
					"name":                 "other.7z",
					"size":                 111,
					"browser_download_url": "https://github.com/lstolcman/bo1zm10/releases/download/x/other.7z",
					"digest":               "sha256:1111",
				},
				{
					"name":                 "48080b6-release.7z",
					"size":                 8700000,
					"browser_download_url": "https://github.com/lstolcman/bo1zm10/releases/download/x/48080b6-release.7z",
					"digest":               "sha256:abc123def",
				},
				{
					"name":                 "source.zip",
					"size":                 42,
					"browser_download_url": "https://github.com/lstolcman/bo1zm10/archive/48080b6.zip",
				},
			},
		})
		_, _ = io.WriteString(w, body)
	}
	srv, _, _ := newReleaseTestServer(t, ghHandler, func(cfg *Config) {
		cfg.PublicURL = "https://master.example.test/"
	})
	waitReleaseIdle(t, srv)
	if hits.Load() != 1 {
		t.Fatalf("eager metadata hits = %d, want 1", hits.Load())
	}
	ts := newHTTPTestServer(t, srv)

	resp, body := doRequest(t, http.MethodGet, ts.URL+"/version")
	if resp.StatusCode != http.StatusOK {
		t.Fatalf("GET /version status = %d, want 200", resp.StatusCode)
	}
	if ct := resp.Header.Get("Content-Type"); ct != "application/json" {
		t.Fatalf("GET /version Content-Type = %q, want application/json", ct)
	}
	if cc := resp.Header.Get("Cache-Control"); cc != "max-age=60" {
		t.Fatalf("GET /version Cache-Control = %q, want max-age=60", cc)
	}
	var ver versionResponse
	if err := json.Unmarshal(body, &ver); err != nil {
		t.Fatalf("decode /version: %v; body=%s", err, body)
	}
	if ver.Schema != 1 || ver.Tag != "48080b6-release" || ver.Commit != "48080b6" {
		t.Fatalf("version identity = %+v", ver)
	}
	if ver.PublishedAt != testReleasePublishedAt {
		t.Fatalf("published_at = %q, want %q", ver.PublishedAt, testReleasePublishedAt)
	}
	if ver.Archive.Name != "48080b6-release.7z" || ver.Archive.Size != 8700000 || ver.Archive.SHA256 != "abc123def" {
		t.Fatalf("archive = %+v", ver.Archive)
	}
	if ver.Archive.URL != "https://master.example.test/version/download" {
		t.Fatalf("archive url = %q", ver.Archive.URL)
	}
	raw := string(body)
	for _, bad := range []string{"github.com", "api.github.com", "browser_download_url", "html_url"} {
		if strings.Contains(raw, bad) {
			t.Fatalf("GET /version leaks %q: %s", bad, raw)
		}
	}
	if gotUA.Load() != "bo1zm-master" {
		t.Fatalf("GitHub User-Agent = %v, want bo1zm-master", gotUA.Load())
	}
	if gotAccept.Load() != "application/vnd.github+json" {
		t.Fatalf("GitHub Accept = %v", gotAccept.Load())
	}
	if auth, _ := gotAuth.Load().(string); auth != "" {
		t.Fatalf("GitHub Authorization without GITHUB_TOKEN = %q, want empty", auth)
	}

	// Second request within TTL must not call GitHub again.
	if _, _ = doRequest(t, http.MethodGet, ts.URL+"/version"); hits.Load() != 1 {
		t.Fatalf("metadata hits after cached /version = %d, want 1", hits.Load())
	}
}

func TestVersionSendsGitHubTokenWhenSet(t *testing.T) {
	t.Setenv("GITHUB_TOKEN", "secret-token-value")
	var gotAuth atomic.Value
	ghHandler := func(w http.ResponseWriter, r *http.Request) {
		gotAuth.Store(r.Header.Get("Authorization"))
		_, _ = io.WriteString(w, releaseJSON("48080b6-release", "https://github.com/x/48080b6-release.7z", 10, "sha256:aa"))
	}
	srv, _, _ := newReleaseTestServer(t, ghHandler, nil)
	waitReleaseIdle(t, srv)
	ts := newHTTPTestServer(t, srv)
	resp, _ := doRequest(t, http.MethodGet, ts.URL+"/version")
	if resp.StatusCode != http.StatusOK {
		t.Fatalf("GET /version status = %d", resp.StatusCode)
	}
	if got, _ := gotAuth.Load().(string); got != "Bearer secret-token-value" {
		t.Fatalf("GitHub Authorization = %q, want Bearer token", got)
	}
}

func TestVersionCommitStrippingAndAssetFallback(t *testing.T) {
	cases := []struct {
		name       string
		json       string
		wantTag    string
		wantCommit string
		wantAsset  string
		wantSHA    string
	}{
		{
			name: "release suffix stripped",
			json: mustJSON(t, githubRelease{
				TagName:     "48080b6-release",
				PublishedAt: testReleasePublishedAt,
				Assets:      []githubAsset{{Name: "48080b6-release.7z", Size: 5, BrowserDownloadURL: "https://github.com/x/a.7z", Digest: "sha256:deadbeef"}},
			}),
			wantTag:    "48080b6-release",
			wantCommit: "48080b6",
			wantAsset:  "48080b6-release.7z",
			wantSHA:    "deadbeef",
		},
		{
			name: "non release tag kept and first 7z picked",
			json: mustJSON(t, githubRelease{
				TagName:     "v1.2.3",
				PublishedAt: testReleasePublishedAt,
				Assets: []githubAsset{
					{Name: "source.zip", Size: 1},
					{Name: "v1.2.3-extra.7z", Size: 2, BrowserDownloadURL: "https://github.com/x/e.7z"},
					{Name: "v1.2.3-other.7z", Size: 3, BrowserDownloadURL: "https://github.com/x/v.7z"},
				},
			}),
			wantTag:    "v1.2.3",
			wantCommit: "v1.2.3",
			wantAsset:  "v1.2.3-extra.7z",
			wantSHA:    "",
		},
	}
	for _, tc := range cases {
		t.Run(tc.name, func(t *testing.T) {
			body := tc.json
			ghHandler := func(w http.ResponseWriter, r *http.Request) {
				_, _ = io.WriteString(w, body)
			}
			srv, _, _ := newReleaseTestServer(t, ghHandler, nil)
			waitReleaseIdle(t, srv)
			ts := newHTTPTestServer(t, srv)
			resp, raw := doRequest(t, http.MethodGet, ts.URL+"/version")
			if resp.StatusCode != http.StatusOK {
				t.Fatalf("GET /version status = %d, body=%s", resp.StatusCode, raw)
			}
			var ver versionResponse
			if err := json.Unmarshal(raw, &ver); err != nil {
				t.Fatalf("decode /version: %v", err)
			}
			if ver.Tag != tc.wantTag || ver.Commit != tc.wantCommit {
				t.Fatalf("tag/commit = %q/%q, want %q/%q", ver.Tag, ver.Commit, tc.wantTag, tc.wantCommit)
			}
			if ver.Archive.Name != tc.wantAsset || ver.Archive.SHA256 != tc.wantSHA {
				t.Fatalf("archive = %+v, want name=%q sha=%q", ver.Archive, tc.wantAsset, tc.wantSHA)
			}
		})
	}
}

func TestVersionTTLCacheAndRefresh(t *testing.T) {
	var hits atomic.Int64
	ghHandler := func(w http.ResponseWriter, r *http.Request) {
		n := hits.Add(1)
		_, _ = io.WriteString(w, releaseJSON(fmt.Sprintf("tag%d-release", n), "https://github.com/x/a.7z", 10, "sha256:aa"))
	}
	srv, clock, _ := newReleaseTestServer(t, ghHandler, nil)
	waitReleaseIdle(t, srv)
	ts := newHTTPTestServer(t, srv)

	resp, raw := doRequest(t, http.MethodGet, ts.URL+"/version")
	if resp.StatusCode != http.StatusOK || !strings.Contains(string(raw), `"tag":"tag1-release"`) {
		t.Fatalf("initial /version = %d %s", resp.StatusCode, raw)
	}
	if hits.Load() != 1 {
		t.Fatalf("hits after eager = %d, want 1", hits.Load())
	}

	clock.Advance(4*time.Minute + 59*time.Second)
	if _, _ = doRequest(t, http.MethodGet, ts.URL+"/version"); hits.Load() != 1 {
		t.Fatalf("hits before TTL expiry = %d, want 1", hits.Load())
	}
	clock.Advance(2 * time.Second)
	_, raw = doRequest(t, http.MethodGet, ts.URL+"/version")
	if hits.Load() != 2 {
		t.Fatalf("hits after TTL expiry = %d, want 2", hits.Load())
	}
	if !strings.Contains(string(raw), `"tag":"tag2-release"`) {
		t.Fatalf("refreshed /version = %s", raw)
	}
}

func TestVersionRefreshSingleFlight(t *testing.T) {
	var hits atomic.Int64
	ghHandler := func(w http.ResponseWriter, r *http.Request) {
		hits.Add(1)
		time.Sleep(100 * time.Millisecond)
		_, _ = io.WriteString(w, releaseJSON("tag1-release", "https://github.com/x/a.7z", 10, "sha256:aa"))
	}
	srv, clock, _ := newReleaseTestServer(t, ghHandler, nil)
	waitReleaseIdle(t, srv)
	ts := newHTTPTestServer(t, srv)
	clock.Advance(6 * time.Minute)

	const n = 12
	var wg sync.WaitGroup
	errs := make(chan string, n)
	for i := 0; i < n; i++ {
		wg.Add(1)
		go func() {
			defer wg.Done()
			resp, err := http.Get(ts.URL + "/version")
			if err != nil {
				errs <- err.Error()
				return
			}
			defer resp.Body.Close()
			_, _ = io.Copy(io.Discard, resp.Body)
			if resp.StatusCode != http.StatusOK {
				errs <- fmt.Sprintf("status %d", resp.StatusCode)
			}
		}()
	}
	wg.Wait()
	close(errs)
	for msg := range errs {
		t.Fatalf("concurrent /version: %s", msg)
	}
	if hits.Load() != 2 {
		t.Fatalf("metadata hits = %d, want 2 (1 eager + 1 shared refresh)", hits.Load())
	}
}

func TestVersionConditional304KeepsCache(t *testing.T) {
	const etag = `"release-etag-1"`
	const lastMod = "Mon, 28 Dec 2026 18:22:00 GMT"
	var hits atomic.Int64
	var condMu sync.Mutex
	var seenINM, seenIMS string
	ghHandler := func(w http.ResponseWriter, r *http.Request) {
		n := hits.Add(1)
		if n == 1 {
			w.Header().Set("ETag", etag)
			w.Header().Set("Last-Modified", lastMod)
			_, _ = io.WriteString(w, releaseJSON("48080b6-release", "https://github.com/x/a.7z", 10, "sha256:aa"))
			return
		}
		condMu.Lock()
		seenINM = r.Header.Get("If-None-Match")
		seenIMS = r.Header.Get("If-Modified-Since")
		condMu.Unlock()
		w.Header().Set("ETag", etag)
		w.WriteHeader(http.StatusNotModified)
	}
	srv, clock, _ := newReleaseTestServer(t, ghHandler, nil)
	waitReleaseIdle(t, srv)
	ts := newHTTPTestServer(t, srv)

	clock.Advance(5*time.Minute + time.Second)
	resp, raw := doRequest(t, http.MethodGet, ts.URL+"/version")
	if resp.StatusCode != http.StatusOK || !strings.Contains(string(raw), `"tag":"48080b6-release"`) {
		t.Fatalf("/version after 304 = %d %s", resp.StatusCode, raw)
	}
	if hits.Load() != 2 {
		t.Fatalf("hits after 304 refresh = %d, want 2", hits.Load())
	}
	condMu.Lock()
	gotINM, gotIMS := seenINM, seenIMS
	condMu.Unlock()
	if gotINM != etag || gotIMS != lastMod {
		t.Fatalf("conditional headers = %q / %q, want %q / %q", gotINM, gotIMS, etag, lastMod)
	}

	// 304 reset the fetch time; still fresh before TTL.
	clock.Advance(4 * time.Minute)
	if _, _ = doRequest(t, http.MethodGet, ts.URL+"/version"); hits.Load() != 2 {
		t.Fatalf("hits after 304 reset = %d, want 2", hits.Load())
	}
	clock.Advance(2 * time.Minute)
	_, _ = doRequest(t, http.MethodGet, ts.URL+"/version")
	if hits.Load() != 3 {
		t.Fatalf("hits after second TTL = %d, want 3", hits.Load())
	}
}

func TestVersionStaleOnError(t *testing.T) {
	var mode atomic.Int64
	var hits atomic.Int64
	ghHandler := func(w http.ResponseWriter, r *http.Request) {
		hits.Add(1)
		switch mode.Load() {
		case 0:
			w.Header().Set("ETag", `"v1"`)
			_, _ = io.WriteString(w, releaseJSON("good-release", "https://github.com/x/a.7z", 10, "sha256:aa"))
		case 1:
			http.Error(w, "upstream down", http.StatusInternalServerError)
		default:
			_, _ = io.WriteString(w, "{not json")
		}
	}
	srv, clock, _ := newReleaseTestServer(t, ghHandler, nil)
	waitReleaseIdle(t, srv)
	ts := newHTTPTestServer(t, srv)

	clock.Advance(6 * time.Minute)
	mode.Store(1)
	resp, raw := doRequest(t, http.MethodGet, ts.URL+"/version")
	if resp.StatusCode != http.StatusOK || !strings.Contains(string(raw), `"tag":"good-release"`) || !strings.Contains(string(raw), `"commit":"good"`) {
		t.Fatalf("/version on 500 = %d %s", resp.StatusCode, raw)
	}
	if hits.Load() != 2 {
		t.Fatalf("hits = %d, want 2", hits.Load())
	}

	mode.Store(2)
	resp, raw = doRequest(t, http.MethodGet, ts.URL+"/version")
	if resp.StatusCode != http.StatusOK || !strings.Contains(string(raw), `"tag":"good-release"`) {
		t.Fatalf("/version on malformed JSON = %d %s", resp.StatusCode, raw)
	}
	if hits.Load() != 3 {
		t.Fatalf("hits = %d, want 3", hits.Load())
	}
}

func TestVersionNoCache503AndRetry(t *testing.T) {
	var mode atomic.Int64
	var hits atomic.Int64
	ghHandler := func(w http.ResponseWriter, r *http.Request) {
		n := hits.Add(1)
		if mode.Load() == 0 {
			http.Error(w, "github down https://api.github.com/secret", http.StatusBadGateway)
			return
		}
		if n < 2 {
			http.Error(w, "still down", http.StatusBadGateway)
			return
		}
		_, _ = io.WriteString(w, releaseJSON("fresh-release", "https://github.com/x/a.7z", 10, "sha256:aa"))
	}
	srv, _, _ := newReleaseTestServer(t, ghHandler, nil)
	waitReleaseIdle(t, srv)
	ts := newHTTPTestServer(t, srv)

	resp, raw := doRequest(t, http.MethodGet, ts.URL+"/version")
	if resp.StatusCode != http.StatusServiceUnavailable {
		t.Fatalf("GET /version without cache status = %d, want 503; body=%s", resp.StatusCode, raw)
	}
	if ct := resp.Header.Get("Content-Type"); ct != "application/json" {
		t.Fatalf("503 Content-Type = %q, want application/json", ct)
	}
	var errBody errorResponse
	if err := json.Unmarshal(raw, &errBody); err != nil || errBody.Error == "" {
		t.Fatalf("503 body = %s", raw)
	}
	if strings.Contains(string(raw), "github") || strings.Contains(string(raw), "http") {
		t.Fatalf("503 leaks upstream details: %s", raw)
	}

	// A later request retries GitHub and succeeds once it is reachable.
	mode.Store(1)
	resp, raw = doRequest(t, http.MethodGet, ts.URL+"/version")
	if resp.StatusCode != http.StatusOK || !strings.Contains(string(raw), `"tag":"fresh-release"`) {
		t.Fatalf("GET /version after recovery = %d %s", resp.StatusCode, raw)
	}
}

func TestVersionRateLimitBackoff(t *testing.T) {
	t.Run("429 retry-after serves stale", func(t *testing.T) {
		var mode atomic.Int64
		var hits atomic.Int64
		ghHandler := func(w http.ResponseWriter, r *http.Request) {
			hits.Add(1)
			switch mode.Load() {
			case 0:
				w.Header().Set("ETag", `"v1"`)
				_, _ = io.WriteString(w, releaseJSON("tag1-release", "https://github.com/x/a.7z", 10, "sha256:aa"))
			case 1:
				w.Header().Set("Retry-After", "120")
				http.Error(w, "rate limited", http.StatusTooManyRequests)
			default:
				_, _ = io.WriteString(w, releaseJSON("tag1-release", "https://github.com/x/a.7z", 10, "sha256:aa"))
			}
		}
		srv, clock, _ := newReleaseTestServer(t, ghHandler, nil)
		waitReleaseIdle(t, srv)
		ts := newHTTPTestServer(t, srv)

		clock.Advance(6 * time.Minute)
		mode.Store(1)
		resp, raw := doRequest(t, http.MethodGet, ts.URL+"/version")
		if resp.StatusCode != http.StatusOK || !strings.Contains(string(raw), `"tag":"tag1-release"`) {
			t.Fatalf("/version during 429 = %d %s", resp.StatusCode, raw)
		}
		if hits.Load() != 2 {
			t.Fatalf("hits after 429 = %d, want 2", hits.Load())
		}

		clock.Advance(60 * time.Second)
		if resp, _ = doRequest(t, http.MethodGet, ts.URL+"/version"); resp.StatusCode != http.StatusOK {
			t.Fatalf("/version during backoff status = %d", resp.StatusCode)
		}
		if hits.Load() != 2 {
			t.Fatalf("hits during backoff = %d, want 2 (no refetch)", hits.Load())
		}

		clock.Advance(61 * time.Second)
		mode.Store(2)
		if resp, _ = doRequest(t, http.MethodGet, ts.URL+"/version"); resp.StatusCode != http.StatusOK {
			t.Fatalf("/version after backoff status = %d", resp.StatusCode)
		}
		if hits.Load() != 3 {
			t.Fatalf("hits after backoff = %d, want 3", hits.Load())
		}
	})

	t.Run("403 reset serves stale", func(t *testing.T) {
		var mode atomic.Int64
		var hits atomic.Int64
		var resetUnix atomic.Int64
		ghHandler := func(w http.ResponseWriter, r *http.Request) {
			hits.Add(1)
			if mode.Load() == 0 {
				_, _ = io.WriteString(w, releaseJSON("tag1-release", "https://github.com/x/a.7z", 10, "sha256:aa"))
				return
			}
			w.Header().Set("X-RateLimit-Remaining", "0")
			w.Header().Set("X-RateLimit-Reset", strconv.FormatInt(resetUnix.Load(), 10))
			http.Error(w, "rate limited", http.StatusForbidden)
		}
		srv, clock, _ := newReleaseTestServer(t, ghHandler, nil)
		waitReleaseIdle(t, srv)
		ts := newHTTPTestServer(t, srv)

		clock.Advance(6 * time.Minute)
		resetUnix.Store(clock.Now().Add(10 * time.Minute).Unix())
		mode.Store(1)
		resp, raw := doRequest(t, http.MethodGet, ts.URL+"/version")
		if resp.StatusCode != http.StatusOK || !strings.Contains(string(raw), `"tag":"tag1-release"`) {
			t.Fatalf("/version during 403 = %d %s", resp.StatusCode, raw)
		}
		if hits.Load() != 2 {
			t.Fatalf("hits after 403 = %d, want 2", hits.Load())
		}
		clock.Advance(9 * time.Minute)
		if _, _ = doRequest(t, http.MethodGet, ts.URL+"/version"); hits.Load() != 2 {
			t.Fatalf("hits before reset = %d, want 2", hits.Load())
		}
		clock.Advance(2 * time.Minute)
		mode.Store(0)
		if _, _ = doRequest(t, http.MethodGet, ts.URL+"/version"); hits.Load() != 3 {
			t.Fatalf("hits after reset = %d, want 3", hits.Load())
		}
	})

	t.Run("remaining zero on 200 backs off", func(t *testing.T) {
		var hits atomic.Int64
		var limited atomic.Bool
		var resetUnix atomic.Int64
		ghHandler := func(w http.ResponseWriter, r *http.Request) {
			hits.Add(1)
			if limited.Load() {
				w.Header().Set("X-RateLimit-Remaining", "0")
				w.Header().Set("X-RateLimit-Reset", strconv.FormatInt(resetUnix.Load(), 10))
			} else {
				w.Header().Set("X-RateLimit-Remaining", "4999")
			}
			_, _ = io.WriteString(w, releaseJSON("tag1-release", "https://github.com/x/a.7z", 10, "sha256:aa"))
		}
		srv, clock, _ := newReleaseTestServer(t, ghHandler, nil)
		waitReleaseIdle(t, srv)
		ts := newHTTPTestServer(t, srv)
		// Re-fetch after TTL with remaining=0 to arm the backoff.
		clock.Advance(6 * time.Minute)
		limited.Store(true)
		resetUnix.Store(clock.Now().Add(10 * time.Minute).Unix())
		if _, _ = doRequest(t, http.MethodGet, ts.URL+"/version"); hits.Load() != 2 {
			t.Fatalf("hits at limited refresh = %d, want 2", hits.Load())
		}
		// TTL expired again, but backoff still active: serve cache, no fetch.
		clock.Advance(6 * time.Minute)
		if _, _ = doRequest(t, http.MethodGet, ts.URL+"/version"); hits.Load() != 2 {
			t.Fatalf("hits during remaining=0 backoff = %d, want 2", hits.Load())
		}
		clock.Advance(5 * time.Minute)
		if _, _ = doRequest(t, http.MethodGet, ts.URL+"/version"); hits.Load() != 3 {
			t.Fatalf("hits after remaining=0 reset = %d, want 3", hits.Load())
		}
	})

	t.Run("no cache 429 honors backoff", func(t *testing.T) {
		var hits atomic.Int64
		var ok atomic.Bool
		ghHandler := func(w http.ResponseWriter, r *http.Request) {
			hits.Add(1)
			if !ok.Load() {
				w.Header().Set("Retry-After", "60")
				http.Error(w, "rate limited", http.StatusTooManyRequests)
				return
			}
			_, _ = io.WriteString(w, releaseJSON("tag1-release", "https://github.com/x/a.7z", 10, "sha256:aa"))
		}
		srv, clock, _ := newReleaseTestServer(t, ghHandler, nil)
		waitReleaseIdle(t, srv)
		ts := newHTTPTestServer(t, srv)
		resp, _ := doRequest(t, http.MethodGet, ts.URL+"/version")
		if resp.StatusCode != http.StatusServiceUnavailable {
			t.Fatalf("no-cache 429 /version status = %d, want 503", resp.StatusCode)
		}
		if hits.Load() != 1 {
			t.Fatalf("hits during no-cache backoff = %d, want 1", hits.Load())
		}
		clock.Advance(61 * time.Second)
		ok.Store(true)
		resp, raw := doRequest(t, http.MethodGet, ts.URL+"/version")
		if resp.StatusCode != http.StatusOK || !strings.Contains(string(raw), `"tag":"tag1-release"`) {
			t.Fatalf("/version after no-cache backoff = %d %s", resp.StatusCode, raw)
		}
		if hits.Load() != 2 {
			t.Fatalf("hits after no-cache backoff = %d, want 2", hits.Load())
		}
	})
}

func TestVersionMethodsAndHead(t *testing.T) {
	ghHandler := func(w http.ResponseWriter, r *http.Request) {
		_, _ = io.WriteString(w, releaseJSON("48080b6-release", "https://github.com/x/a.7z", 10, "sha256:aa"))
	}
	srv, _, _ := newReleaseTestServer(t, ghHandler, nil)
	waitReleaseIdle(t, srv)
	ts := newHTTPTestServer(t, srv)

	getResp, getBody := doRequest(t, http.MethodGet, ts.URL+"/version")
	if getResp.StatusCode != http.StatusOK {
		t.Fatalf("GET /version status = %d", getResp.StatusCode)
	}
	headResp, headBody := doRequest(t, http.MethodHead, ts.URL+"/version")
	if headResp.StatusCode != http.StatusOK {
		t.Fatalf("HEAD /version status = %d", headResp.StatusCode)
	}
	if len(headBody) != 0 {
		t.Fatalf("HEAD /version body = %q, want empty", headBody)
	}
	if headResp.Header.Get("Content-Type") != "application/json" || headResp.Header.Get("Cache-Control") != "max-age=60" {
		t.Fatalf("HEAD /version headers = %v", headResp.Header)
	}
	if headResp.Header.Get("Content-Length") != strconv.Itoa(len(getBody)) {
		t.Fatalf("HEAD /version Content-Length = %q, want %d", headResp.Header.Get("Content-Length"), len(getBody))
	}

	for _, path := range []string{"/version", "/version/download"} {
		resp, _ := doRequest(t, http.MethodPost, ts.URL+path)
		if resp.StatusCode != http.StatusMethodNotAllowed {
			t.Fatalf("POST %s status = %d, want 405", path, resp.StatusCode)
		}
		if allow := resp.Header.Get("Allow"); !strings.Contains(allow, "GET") || !strings.Contains(allow, "HEAD") {
			t.Fatalf("POST %s Allow = %q", path, allow)
		}
	}
}

type assetServer struct {
	mu       sync.Mutex
	data     []byte
	status   int
	hits     int
	lastUA   string
	failOnce bool
	delay    time.Duration
}

func (a *assetServer) handler(t *testing.T) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		a.mu.Lock()
		a.hits++
		a.lastUA = r.Header.Get("User-Agent")
		data := append([]byte(nil), a.data...)
		status := a.status
		failOnce := a.failOnce
		a.failOnce = false
		delay := a.delay
		a.mu.Unlock()
		if delay > 0 {
			time.Sleep(delay)
		}
		if failOnce || status != 0 {
			code := status
			if code == 0 {
				code = http.StatusInternalServerError
			}
			http.Error(w, "asset failed", code)
			return
		}
		w.Header().Set("Content-Type", "application/octet-stream")
		w.Header().Set("Content-Length", strconv.Itoa(len(data)))
		_, _ = w.Write(data)
	}
}

func (a *assetServer) hitCount() int {
	a.mu.Lock()
	defer a.mu.Unlock()
	return a.hits
}

func TestVersionDownloadProxyCacheAndHeaders(t *testing.T) {
	payload := bytes.Repeat([]byte("BO1ZM-RELEASE-DATA-0123456789abcdef"), 4096)
	digest := sha256Hex(payload)

	var metaHits atomic.Int64
	asset := &assetServer{data: payload}
	var gh *httptest.Server
	gh = httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Path == "/asset" {
			asset.handler(t)(w, r)
			return
		}
		metaHits.Add(1)
		_, _ = io.WriteString(w, releaseJSON("48080b6-release", gh.URL+"/asset", int64(len(payload)), "sha256:"+digest))
	}))
	t.Cleanup(gh.Close)

	clock := &testClock{t: time.Unix(1700000000, 0).UTC()}
	cfg := DefaultConfig()
	cfg.ReleaseSource = gh.URL + "/releases/latest"
	cfg.PublicURL = "https://master.example.test"
	cfg.clock = clock.Now
	srv := NewServer(cfg, log.New(io.Discard, "", 0))
	t.Cleanup(srv.Close)
	waitReleaseIdle(t, srv)
	ts := newHTTPTestServer(t, srv)

	// No archive fetched during startup or metadata refresh.
	resp, raw := doRequest(t, http.MethodGet, ts.URL+"/version")
	if resp.StatusCode != http.StatusOK || !strings.Contains(string(raw), `"tag":"48080b6-release"`) {
		t.Fatalf("GET /version = %d %s", resp.StatusCode, raw)
	}
	if asset.hitCount() != 0 {
		t.Fatalf("asset fetched during metadata refresh: hits=%d", asset.hitCount())
	}

	resp, body := doRequest(t, http.MethodGet, ts.URL+"/version/download")
	if resp.StatusCode != http.StatusOK {
		t.Fatalf("GET /version/download status = %d body=%s", resp.StatusCode, body)
	}
	if ct := resp.Header.Get("Content-Type"); ct != "application/octet-stream" {
		t.Fatalf("download Content-Type = %q", ct)
	}
	if cd := resp.Header.Get("Content-Disposition"); cd != `attachment; filename="48080b6-release.7z"` {
		t.Fatalf("download Content-Disposition = %q", cd)
	}
	if cl := resp.Header.Get("Content-Length"); cl != strconv.Itoa(len(payload)) {
		t.Fatalf("download Content-Length = %q, want %d", cl, len(payload))
	}
	if !bytes.Equal(body, payload) {
		t.Fatalf("download body mismatch: got %d bytes, want %d", len(body), len(payload))
	}
	if asset.hitCount() != 1 {
		t.Fatalf("asset hits after first download = %d, want 1", asset.hitCount())
	}
	asset.mu.Lock()
	ua := asset.lastUA
	asset.mu.Unlock()
	if ua != "bo1zm-master" {
		t.Fatalf("asset User-Agent = %q, want bo1zm-master", ua)
	}

	// Subsequent requests are served from the master's cached copy.
	resp, body = doRequest(t, http.MethodGet, ts.URL+"/version/download")
	if resp.StatusCode != http.StatusOK || !bytes.Equal(body, payload) {
		t.Fatalf("second download = %d, %d bytes", resp.StatusCode, len(body))
	}
	if asset.hitCount() != 1 {
		t.Fatalf("asset hits after second download = %d, want 1", asset.hitCount())
	}

	resp, body = doRequest(t, http.MethodHead, ts.URL+"/version/download")
	if resp.StatusCode != http.StatusOK || len(body) != 0 {
		t.Fatalf("HEAD download = %d, %d bytes", resp.StatusCode, len(body))
	}
	if resp.Header.Get("Content-Type") != "application/octet-stream" ||
		resp.Header.Get("Content-Length") != strconv.Itoa(len(payload)) ||
		resp.Header.Get("Content-Disposition") != `attachment; filename="48080b6-release.7z"` {
		t.Fatalf("HEAD download headers = %v", resp.Header)
	}
	if asset.hitCount() != 1 {
		t.Fatalf("asset hits after HEAD download = %d, want 1", asset.hitCount())
	}
	if metaHits.Load() != 1 {
		t.Fatalf("metadata hits = %d, want 1", metaHits.Load())
	}
}

func TestVersionDownloadSingleFlight(t *testing.T) {
	payload := bytes.Repeat([]byte("cached-release-archive-"), 4096)
	digest := sha256Hex(payload)
	asset := &assetServer{data: payload, delay: 100 * time.Millisecond}
	var gh *httptest.Server
	gh = httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Path == "/asset" {
			asset.handler(t)(w, r)
			return
		}
		_, _ = io.WriteString(w, releaseJSON("48080b6-release", gh.URL+"/asset", int64(len(payload)), "sha256:"+digest))
	}))
	t.Cleanup(gh.Close)
	clock := &testClock{t: time.Unix(1700000000, 0).UTC()}
	cfg := DefaultConfig()
	cfg.ReleaseSource = gh.URL + "/releases/latest"
	cfg.PublicURL = "https://master.example.test"
	cfg.clock = clock.Now
	srv := NewServer(cfg, log.New(io.Discard, "", 0))
	t.Cleanup(srv.Close)
	waitReleaseIdle(t, srv)
	ts := newHTTPTestServer(t, srv)

	const n = 8
	var wg sync.WaitGroup
	errs := make(chan string, n)
	for i := 0; i < n; i++ {
		wg.Add(1)
		go func() {
			defer wg.Done()
			resp, err := http.Get(ts.URL + "/version/download")
			if err != nil {
				errs <- err.Error()
				return
			}
			defer resp.Body.Close()
			body, err := io.ReadAll(resp.Body)
			if err != nil {
				errs <- err.Error()
				return
			}
			if resp.StatusCode != http.StatusOK || !bytes.Equal(body, payload) {
				errs <- fmt.Sprintf("status=%d bytes=%d", resp.StatusCode, len(body))
			}
		}()
	}
	wg.Wait()
	close(errs)
	for msg := range errs {
		t.Fatalf("concurrent download: %s", msg)
	}
	if asset.hitCount() != 1 {
		t.Fatalf("asset hits with concurrent downloads = %d, want 1", asset.hitCount())
	}
}

func TestVersionDownloadFailureNotCached(t *testing.T) {
	payload := []byte("valid-release-archive-bytes")
	digest := sha256Hex(payload)
	t.Run("upstream failure then success", func(t *testing.T) {
		asset := &assetServer{data: payload, failOnce: true}
		var gh *httptest.Server
		gh = httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
			if r.URL.Path == "/asset" {
				asset.handler(t)(w, r)
				return
			}
			_, _ = io.WriteString(w, releaseJSON("48080b6-release", gh.URL+"/asset", int64(len(payload)), "sha256:"+digest))
		}))
		t.Cleanup(gh.Close)
		clock := &testClock{t: time.Unix(1700000000, 0).UTC()}
		cfg := DefaultConfig()
		cfg.ReleaseSource = gh.URL + "/releases/latest"
		cfg.PublicURL = "https://master.example.test"
		cfg.clock = clock.Now
		srv := NewServer(cfg, log.New(io.Discard, "", 0))
		t.Cleanup(srv.Close)
		waitReleaseIdle(t, srv)
		ts := newHTTPTestServer(t, srv)

		resp, raw := doRequest(t, http.MethodGet, ts.URL+"/version/download")
		if resp.StatusCode != http.StatusBadGateway {
			t.Fatalf("download on upstream 500 status = %d, want 502; body=%s", resp.StatusCode, raw)
		}
		if ct := resp.Header.Get("Content-Type"); ct != "application/json" {
			t.Fatalf("502 Content-Type = %q", ct)
		}
		if strings.Contains(string(raw), "github") || strings.Contains(string(raw), "http") {
			t.Fatalf("502 leaks upstream URL: %s", raw)
		}
		if asset.hitCount() != 1 {
			t.Fatalf("asset hits after first failure = %d, want 1", asset.hitCount())
		}
		resp, body := doRequest(t, http.MethodGet, ts.URL+"/version/download")
		if resp.StatusCode != http.StatusOK || !bytes.Equal(body, payload) {
			t.Fatalf("download after recovery = %d, body=%q", resp.StatusCode, body)
		}
		if asset.hitCount() != 2 {
			t.Fatalf("asset hits after retry = %d, want 2", asset.hitCount())
		}
	})

	t.Run("size mismatch rejected", func(t *testing.T) {
		asset := &assetServer{data: payload}
		var gh *httptest.Server
		gh = httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
			if r.URL.Path == "/asset" {
				asset.handler(t)(w, r)
				return
			}
			_, _ = io.WriteString(w, releaseJSON("48080b6-release", gh.URL+"/asset", int64(len(payload)+5), "sha256:"+digest))
		}))
		t.Cleanup(gh.Close)
		clock := &testClock{t: time.Unix(1700000000, 0).UTC()}
		cfg := DefaultConfig()
		cfg.ReleaseSource = gh.URL + "/releases/latest"
		cfg.PublicURL = "https://master.example.test"
		cfg.clock = clock.Now
		srv := NewServer(cfg, log.New(io.Discard, "", 0))
		t.Cleanup(srv.Close)
		waitReleaseIdle(t, srv)
		ts := newHTTPTestServer(t, srv)

		for i := 0; i < 2; i++ {
			resp, raw := doRequest(t, http.MethodGet, ts.URL+"/version/download")
			if resp.StatusCode != http.StatusBadGateway {
				t.Fatalf("size mismatch attempt %d status = %d, want 502; body=%s", i, resp.StatusCode, raw)
			}
		}
		if asset.hitCount() != 2 {
			t.Fatalf("asset hits after size mismatch = %d, want 2 (nothing cached)", asset.hitCount())
		}
	})

	t.Run("digest mismatch rejected", func(t *testing.T) {
		asset := &assetServer{data: payload}
		var gh *httptest.Server
		gh = httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
			if r.URL.Path == "/asset" {
				asset.handler(t)(w, r)
				return
			}
			_, _ = io.WriteString(w, releaseJSON("48080b6-release", gh.URL+"/asset", int64(len(payload)), "sha256:"+strings.Repeat("0", 64)))
		}))
		t.Cleanup(gh.Close)
		clock := &testClock{t: time.Unix(1700000000, 0).UTC()}
		cfg := DefaultConfig()
		cfg.ReleaseSource = gh.URL + "/releases/latest"
		cfg.PublicURL = "https://master.example.test"
		cfg.clock = clock.Now
		srv := NewServer(cfg, log.New(io.Discard, "", 0))
		t.Cleanup(srv.Close)
		waitReleaseIdle(t, srv)
		ts := newHTTPTestServer(t, srv)

		resp, raw := doRequest(t, http.MethodGet, ts.URL+"/version/download")
		if resp.StatusCode != http.StatusBadGateway {
			t.Fatalf("digest mismatch status = %d, want 502; body=%s", resp.StatusCode, raw)
		}
		if strings.Contains(string(raw), "sha256") {
			t.Fatalf("502 leaks digest detail: %s", raw)
		}
	})
}

func TestVersionDownloadRedirectMode(t *testing.T) {
	const assetURL = "https://github.com/lstolcman/bo1zm10/releases/download/x/48080b6-release.7z"
	var assetHits atomic.Int64
	ghHandler := func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Path != "/releases/latest" {
			assetHits.Add(1)
			http.Error(w, "should not fetch asset in redirect mode", http.StatusInternalServerError)
			return
		}
		_, _ = io.WriteString(w, releaseJSON("48080b6-release", assetURL, 10, "sha256:aa"))
	}
	srv, _, _ := newReleaseTestServer(t, ghHandler, func(cfg *Config) {
		cfg.ArchiveMode = "redirect"
	})
	waitReleaseIdle(t, srv)
	ts := newHTTPTestServer(t, srv)
	client := &http.Client{CheckRedirect: func(*http.Request, []*http.Request) error {
		return http.ErrUseLastResponse
	}}
	for _, method := range []string{http.MethodGet, http.MethodHead} {
		req, err := http.NewRequest(method, ts.URL+"/version/download", nil)
		if err != nil {
			t.Fatalf("new request: %v", err)
		}
		resp, err := client.Do(req)
		if err != nil {
			t.Fatalf("%s /version/download: %v", method, err)
		}
		body, _ := io.ReadAll(resp.Body)
		resp.Body.Close()
		if resp.StatusCode != http.StatusFound {
			t.Fatalf("%s redirect mode status = %d, want 302", method, resp.StatusCode)
		}
		if loc := resp.Header.Get("Location"); loc != assetURL {
			t.Fatalf("%s redirect Location = %q, want %q", method, loc, assetURL)
		}
		if len(body) != 0 {
			t.Fatalf("%s redirect body = %q, want empty", method, body)
		}
	}
	if assetHits.Load() != 0 {
		t.Fatalf("redirect mode fetched asset %d times", assetHits.Load())
	}

	// /version still exposes only the public master URL.
	_, raw := doRequest(t, http.MethodGet, ts.URL+"/version")
	if strings.Contains(string(raw), "github.com") {
		t.Fatalf("/version leaks GitHub URL in redirect mode: %s", raw)
	}
}

func TestVersionDownloadNoMetadata503(t *testing.T) {
	var assetHits atomic.Int64
	ghHandler := func(w http.ResponseWriter, r *http.Request) {
		if strings.HasPrefix(r.URL.Path, "/asset") {
			assetHits.Add(1)
		}
		http.Error(w, "metadata down", http.StatusInternalServerError)
	}
	srv, _, _ := newReleaseTestServer(t, ghHandler, nil)
	waitReleaseIdle(t, srv)
	ts := newHTTPTestServer(t, srv)
	resp, raw := doRequest(t, http.MethodGet, ts.URL+"/version/download")
	if resp.StatusCode != http.StatusServiceUnavailable {
		t.Fatalf("download without metadata status = %d, want 503; body=%s", resp.StatusCode, raw)
	}
	if ct := resp.Header.Get("Content-Type"); ct != "application/json" {
		t.Fatalf("503 Content-Type = %q", ct)
	}
	if assetHits.Load() != 0 {
		t.Fatalf("asset fetched without metadata: %d", assetHits.Load())
	}
}

func TestVersionArchiveCacheInvalidatedOnTagChange(t *testing.T) {
	oldPayload := []byte("old-release-archive")
	newPayload := []byte("new-release-archive-v2")
	oldDigest := sha256Hex(oldPayload)
	newDigest := sha256Hex(newPayload)

	var mode atomic.Int64
	var oldAssetHits, newAssetHits atomic.Int64
	var gh *httptest.Server
	gh = httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		switch r.URL.Path {
		case "/releases/latest":
			if mode.Load() == 0 {
				_, _ = io.WriteString(w, releaseJSON("old123-release", gh.URL+"/asset-old", int64(len(oldPayload)), "sha256:"+oldDigest))
			} else {
				_, _ = io.WriteString(w, releaseJSON("new456-release", gh.URL+"/asset-new", int64(len(newPayload)), "sha256:"+newDigest))
			}
		case "/asset-old":
			oldAssetHits.Add(1)
			_, _ = w.Write(oldPayload)
		case "/asset-new":
			newAssetHits.Add(1)
			_, _ = w.Write(newPayload)
		default:
			http.NotFound(w, r)
		}
	}))
	t.Cleanup(gh.Close)
	clock := &testClock{t: time.Unix(1700000000, 0).UTC()}
	cfg := DefaultConfig()
	cfg.ReleaseSource = gh.URL + "/releases/latest"
	cfg.PublicURL = "https://master.example.test"
	cfg.clock = clock.Now
	srv := NewServer(cfg, log.New(io.Discard, "", 0))
	t.Cleanup(srv.Close)
	waitReleaseIdle(t, srv)
	ts := newHTTPTestServer(t, srv)

	_, raw := doRequest(t, http.MethodGet, ts.URL+"/version")
	if !strings.Contains(string(raw), `"tag":"old123-release"`) {
		t.Fatalf("initial /version = %s", raw)
	}
	_, body := doRequest(t, http.MethodGet, ts.URL+"/version/download")
	if !bytes.Equal(body, oldPayload) {
		t.Fatalf("old download body = %q", body)
	}
	if oldAssetHits.Load() != 1 || newAssetHits.Load() != 0 {
		t.Fatalf("asset hits after old download = old:%d new:%d", oldAssetHits.Load(), newAssetHits.Load())
	}

	// New release published; after TTL metadata refresh changes the tag and
	// must drop the old cached archive.
	mode.Store(1)
	clock.Advance(6 * time.Minute)
	_, raw = doRequest(t, http.MethodGet, ts.URL+"/version")
	if !strings.Contains(string(raw), `"tag":"new456-release"`) || !strings.Contains(string(raw), `"commit":"new456"`) {
		t.Fatalf("/version after tag change = %s", raw)
	}
	_, body = doRequest(t, http.MethodGet, ts.URL+"/version/download")
	if !bytes.Equal(body, newPayload) {
		t.Fatalf("new download body = %q", body)
	}
	if oldAssetHits.Load() != 1 || newAssetHits.Load() != 1 {
		t.Fatalf("asset hits after new download = old:%d new:%d", oldAssetHits.Load(), newAssetHits.Load())
	}
	// Old archive is gone from memory.
	srv.release.archiveMu.Lock()
	tag := srv.release.archiveTag
	cached := append([]byte(nil), srv.release.archiveData...)
	srv.release.archiveMu.Unlock()
	if tag != "new456-release" || !bytes.Equal(cached, newPayload) {
		t.Fatalf("cached archive tag=%q data=%q", tag, cached)
	}

	// Cached copy keeps serving without touching GitHub again.
	_, body = doRequest(t, http.MethodGet, ts.URL+"/version/download")
	if !bytes.Equal(body, newPayload) || newAssetHits.Load() != 1 {
		t.Fatalf("re-cached download mismatch or refetch: hits=%d", newAssetHits.Load())
	}
}

func TestStartupEagerRefreshImmediateAvailability(t *testing.T) {
	var hits atomic.Int64
	ghHandler := func(w http.ResponseWriter, r *http.Request) {
		hits.Add(1)
		_, _ = io.WriteString(w, releaseJSON("new789-release", "https://github.com/x/a.7z", 10, "sha256:aa"))
	}
	srv, clock, _ := newReleaseTestServer(t, ghHandler, nil)
	waitReleaseIdle(t, srv)
	if hits.Load() != 1 {
		t.Fatalf("startup metadata hits = %d, want 1", hits.Load())
	}
	ts := newHTTPTestServer(t, srv)

	// No request-triggered fetch: the startup fetch already populated cache.
	resp, raw := doRequest(t, http.MethodGet, ts.URL+"/version")
	if resp.StatusCode != http.StatusOK || !strings.Contains(string(raw), `"tag":"new789-release"`) {
		t.Fatalf("/version after startup = %d %s", resp.StatusCode, raw)
	}
	if hits.Load() != 1 {
		t.Fatalf("metadata hits after /version = %d, want 1", hits.Load())
	}

	// TTL is measured from the startup fetch.
	clock.Advance(4 * time.Minute)
	if _, _ = doRequest(t, http.MethodGet, ts.URL+"/version"); hits.Load() != 1 {
		t.Fatalf("hits before TTL from startup = %d, want 1", hits.Load())
	}
	clock.Advance(2 * time.Minute)
	if _, _ = doRequest(t, http.MethodGet, ts.URL+"/version"); hits.Load() != 2 {
		t.Fatalf("hits after TTL from startup = %d, want 2", hits.Load())
	}
}

func TestStartupEagerRefreshNonBlocking(t *testing.T) {
	entered := make(chan struct{}, 1)
	block := make(chan struct{})
	gh := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		select {
		case entered <- struct{}{}:
		default:
		}
		<-block
		_, _ = io.WriteString(w, releaseJSON("slow-release", "https://github.com/x/a.7z", 10, "sha256:aa"))
	}))
	t.Cleanup(gh.Close)
	defer close(block)

	cfg := DefaultConfig()
	cfg.ReleaseSource = gh.URL + "/releases/latest"
	start := time.Now()
	srv := NewServer(cfg, log.New(io.Discard, "", 0))
	t.Cleanup(srv.Close)
	if elapsed := time.Since(start); elapsed > time.Second {
		t.Fatalf("NewServer blocked for %s while GitHub was slow", elapsed)
	}

	select {
	case <-entered:
	case <-time.After(2 * time.Second):
		t.Fatal("startup fetch did not reach GitHub")
	}

	// Non-release HTTP endpoints and UDP handling continue while the startup
	// fetch is blocked.
	ts := httptest.NewServer(NewHTTPHandler(srv))
	defer ts.Close()
	client := &http.Client{Timeout: time.Second}
	resp, err := client.Get(ts.URL + "/health")
	if err != nil {
		t.Fatalf("GET /health while startup fetch blocked: %v", err)
	}
	body, _ := io.ReadAll(resp.Body)
	resp.Body.Close()
	if resp.StatusCode != http.StatusOK || string(body) != "ok 0\n" {
		t.Fatalf("GET /health = %d %q", resp.StatusCode, body)
	}
}

func TestReleaseConfigKeysAndFlags(t *testing.T) {
	defaults := DefaultConfig()
	if defaults.ReleaseSource != "https://api.github.com/repos/lstolcman/bo1zm10/releases/latest" {
		t.Fatalf("default ReleaseSource = %q", defaults.ReleaseSource)
	}
	if defaults.ReleaseCacheTTL != 5*time.Minute {
		t.Fatalf("default ReleaseCacheTTL = %s, want 5m", defaults.ReleaseCacheTTL)
	}
	if defaults.PublicURL != "https://master.bo1zm.one.pl" {
		t.Fatalf("default PublicURL = %q", defaults.PublicURL)
	}
	if defaults.ArchiveMode != "proxy" {
		t.Fatalf("default ArchiveMode = %q, want proxy", defaults.ArchiveMode)
	}

	path := writeTempConfig(t, `
release_source = https://example.test/releases/latest
release_cache_ttl = 30s
public_url = https://master.example.test
archive_mode = redirect
`)
	cfg, err := LoadConfigFile(path, DefaultConfig())
	if err != nil {
		t.Fatalf("LoadConfigFile: %v", err)
	}
	if cfg.ReleaseSource != "https://example.test/releases/latest" ||
		cfg.ReleaseCacheTTL != 30*time.Second ||
		cfg.PublicURL != "https://master.example.test" ||
		cfg.ArchiveMode != "redirect" {
		t.Fatalf("loaded release config = %+v", cfg)
	}

	// Bare seconds work for release_cache_ttl too.
	barePath := writeTempConfig(t, "release_cache_ttl = 90\n")
	bareCfg, err := LoadConfigFile(barePath, DefaultConfig())
	if err != nil {
		t.Fatalf("LoadConfigFile bare seconds: %v", err)
	}
	if bareCfg.ReleaseCacheTTL != 90*time.Second {
		t.Fatalf("bare ReleaseCacheTTL = %s, want 90s", bareCfg.ReleaseCacheTTL)
	}

	badConfigs := []string{
		"archive_mode = bogus\n",
		"release_cache_ttl = 0s\n",
		"release_cache_ttl = nope\n",
		"release_source = ftp://example.test/latest\n",
		"public_url = not-a-url\n",
	}
	for _, content := range badConfigs {
		badPath := writeTempConfig(t, content)
		if _, err := LoadConfigFile(badPath, DefaultConfig()); err == nil {
			t.Fatalf("config %q should be rejected", content)
		}
	}

	var out strings.Builder
	flagsCfg, err := ParseCommandLine([]string{
		"-config", path,
		"-release-source", "https://flag.example.test/latest",
		"-release-cache-ttl", "45s",
		"-public-url", "https://flag.example.test",
		"-archive-mode", "proxy",
	}, &out)
	if err != nil {
		t.Fatalf("ParseCommandLine release flags: %v", err)
	}
	if flagsCfg.ReleaseSource != "https://flag.example.test/latest" ||
		flagsCfg.ReleaseCacheTTL != 45*time.Second ||
		flagsCfg.PublicURL != "https://flag.example.test" ||
		flagsCfg.ArchiveMode != "proxy" {
		t.Fatalf("flag overrides = %+v", flagsCfg)
	}

	// Unset flags keep file values.
	keepCfg, err := ParseCommandLine([]string{"-config", path}, &out)
	if err != nil {
		t.Fatalf("ParseCommandLine keep config: %v", err)
	}
	if keepCfg.ReleaseSource != "https://example.test/releases/latest" ||
		keepCfg.ReleaseCacheTTL != 30*time.Second ||
		keepCfg.PublicURL != "https://master.example.test" ||
		keepCfg.ArchiveMode != "redirect" {
		t.Fatalf("unset release flags overwritten: %+v", keepCfg)
	}

	for _, args := range [][]string{
		{"-archive-mode", "bogus"},
		{"-release-cache-ttl", "-1s"},
		{"-release-source", "ftp://example.test/latest"},
		{"-public-url", "not a url"},
	} {
		if _, err := ParseCommandLine(args, &out); err == nil {
			t.Fatalf("ParseCommandLine %v should fail", args)
		}
	}
}

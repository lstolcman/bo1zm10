package main

import (
	"context"
	"io"
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"
	"time"
)

func TestHTTPTableAndHealth(t *testing.T) {
	env := newTestEnv(t, nil)
	src := makeAddr(t, "203.0.113.7", 3074)
	evil := ServerInfo{
		Hostname:   `<b>&"Server'`,
		MapName:    `<map>&`,
		GameType:   `zom`,
		Clients:    2,
		MaxClients: 8,
		Password:   true,
		Protocol:   1044,
	}
	env.prober.set(func(context.Context, ServerAddr, string) (ServerInfo, error) { return evil, nil })
	env.srv.HandlePacket(src, heartbeatPacket(testKey))
	env.srv.waitProbes()

	ts := httptest.NewServer(NewHTTPHandler(env.srv))
	defer ts.Close()

	resp, err := http.Get(ts.URL + "/")
	if err != nil {
		t.Fatalf("GET /: %v", err)
	}
	bodyBytes, _ := io.ReadAll(resp.Body)
	resp.Body.Close()
	if resp.StatusCode != http.StatusOK {
		t.Fatalf("GET / status = %d", resp.StatusCode)
	}
	if ct := resp.Header.Get("Content-Type"); !strings.Contains(ct, "text/html") {
		t.Fatalf("GET / content-type = %q", ct)
	}
	if cc := resp.Header.Get("Cache-Control"); cc != "no-store" {
		t.Fatalf("GET / cache-control = %q", cc)
	}
	body := string(bodyBytes)

	for _, want := range []string{
		"<th>Server</th>", "<th>Map</th>", "<th>Players</th>", "<th>Gametype</th>", "<th>Address</th>", "<th>Last seen</th>",
		"&lt;b&gt;", "&amp;", "&lt;map&gt;",
		"2/8", "zom", "203.0.113.7:3074", "2023-11-14T22:13:20Z",
	} {
		if !strings.Contains(body, want) {
			t.Fatalf("GET / missing %q:\n%s", want, body)
		}
	}
	for _, bad := range []string{
		"<b>&", `<b>&"Server'`, "<map>", "<script", "http://", "https://", "<link",
	} {
		if strings.Contains(body, bad) {
			t.Fatalf("GET / contains unescaped/external content %q:\n%s", bad, body)
		}
	}

	resp, err = http.Get(ts.URL + "/health")
	if err != nil {
		t.Fatalf("GET /health: %v", err)
	}
	healthBytes, _ := io.ReadAll(resp.Body)
	resp.Body.Close()
	if resp.StatusCode != http.StatusOK {
		t.Fatalf("GET /health status = %d", resp.StatusCode)
	}
	if string(healthBytes) != "ok 1\n" {
		t.Fatalf("GET /health body = %q, want %q", healthBytes, "ok 1\n")
	}

	// Unknown path and wrong method.
	resp, err = http.Get(ts.URL + "/nope")
	if err != nil {
		t.Fatalf("GET /nope: %v", err)
	}
	resp.Body.Close()
	if resp.StatusCode != http.StatusNotFound {
		t.Fatalf("GET /nope status = %d, want 404", resp.StatusCode)
	}
	resp, err = http.Post(ts.URL+"/", "text/plain", strings.NewReader("x"))
	if err != nil {
		t.Fatalf("POST /: %v", err)
	}
	resp.Body.Close()
	if resp.StatusCode != http.StatusMethodNotAllowed {
		t.Fatalf("POST / status = %d, want 405", resp.StatusCode)
	}
	if allow := resp.Header.Get("Allow"); !strings.Contains(allow, "GET") {
		t.Fatalf("POST / Allow = %q", allow)
	}

	// Flatline removes immediately from the table and health count.
	env.srv.HandlePacket(src, flatlinePacket(testKey))
	env.srv.waitProbes()
	resp, err = http.Get(ts.URL + "/health")
	if err != nil {
		t.Fatalf("GET /health after flatline: %v", err)
	}
	healthBytes, _ = io.ReadAll(resp.Body)
	resp.Body.Close()
	if string(healthBytes) != "ok 0\n" {
		t.Fatalf("health after flatline = %q", healthBytes)
	}
	resp, err = http.Get(ts.URL + "/")
	if err != nil {
		t.Fatalf("GET / after flatline: %v", err)
	}
	bodyBytes, _ = io.ReadAll(resp.Body)
	resp.Body.Close()
	if !strings.Contains(string(bodyBytes), "No servers") {
		t.Fatalf("empty table missing 'No servers':\n%s", bodyBytes)
	}
}

func TestHTTPOnlyVerifiedAndTTLExpiry(t *testing.T) {
	env := newTestEnv(t, nil)
	addrGood := makeAddr(t, "203.0.113.7", 3074)
	addrBad := makeAddr(t, "203.0.113.8", 3075)
	env.prober.set(func(_ context.Context, addr ServerAddr, _ string) (ServerInfo, error) {
		if addr.Port == 3075 {
			return ServerInfo{}, errInvalidProtocol
		}
		return ServerInfo{Hostname: "Visible", MapName: "mp_visible", GameType: "tdm", Clients: 0, MaxClients: 4, Protocol: 1044}, nil
	})
	env.srv.HandlePacket(addrGood, heartbeatPacket(testKey))
	env.srv.HandlePacket(addrBad, heartbeatPacket(strings.Repeat("c", 32)))
	env.srv.waitProbes()

	ts := httptest.NewServer(NewHTTPHandler(env.srv))
	defer ts.Close()

	resp, err := http.Get(ts.URL + "/")
	if err != nil {
		t.Fatalf("GET /: %v", err)
	}
	body, _ := io.ReadAll(resp.Body)
	resp.Body.Close()
	if !strings.Contains(string(body), "Visible") || !strings.Contains(string(body), "203.0.113.7:3074") {
		t.Fatalf("table missing verified server:\n%s", body)
	}
	if strings.Contains(string(body), "203.0.113.8:3075") {
		t.Fatalf("table lists unverified server:\n%s", body)
	}

	resp, err = http.Get(ts.URL + "/health")
	if err != nil {
		t.Fatalf("GET /health: %v", err)
	}
	health, _ := io.ReadAll(resp.Body)
	resp.Body.Close()
	if string(health) != "ok 1\n" {
		t.Fatalf("health = %q, want ok 1", health)
	}

	// Expire the verified row via the TTL and check both endpoints.
	env.clock.Advance(901 * time.Second)
	resp, err = http.Get(ts.URL + "/health")
	if err != nil {
		t.Fatalf("GET /health after expiry: %v", err)
	}
	health, _ = io.ReadAll(resp.Body)
	resp.Body.Close()
	if string(health) != "ok 0\n" {
		t.Fatalf("health after expiry = %q, want ok 0", health)
	}
	resp, err = http.Get(ts.URL + "/")
	if err != nil {
		t.Fatalf("GET / after expiry: %v", err)
	}
	body, _ = io.ReadAll(resp.Body)
	resp.Body.Close()
	if !strings.Contains(string(body), "No servers") {
		t.Fatalf("table after expiry missing No servers:\n%s", body)
	}
}

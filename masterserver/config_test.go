package main

import (
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"
)

func TestDefaultConfig(t *testing.T) {
	cfg := DefaultConfig()
	if cfg.Listen != ":20900" {
		t.Fatalf("Listen = %q, want :20900", cfg.Listen)
	}
	if cfg.HTTPListen != ":8000" {
		t.Fatalf("HTTPListen = %q, want :8000", cfg.HTTPListen)
	}
	if cfg.TTL != 900*time.Second {
		t.Fatalf("TTL = %s, want 900s", cfg.TTL)
	}
	if cfg.ProbeTimeout != 2*time.Second {
		t.Fatalf("ProbeTimeout = %s, want 2s", cfg.ProbeTimeout)
	}
	if cfg.MaxServers != 5000 {
		t.Fatalf("MaxServers = %d, want 5000", cfg.MaxServers)
	}
	if cfg.MaxPerIP != 16 {
		t.Fatalf("MaxPerIP = %d, want 16", cfg.MaxPerIP)
	}
	if cfg.StaleTakeover != 660*time.Second {
		t.Fatalf("StaleTakeover = %s, want 660s", cfg.StaleTakeover)
	}
	if cfg.QueryRate <= 0 || cfg.QueryBurst <= 0 {
		t.Fatalf("invalid default rate %v/%d", cfg.QueryRate, cfg.QueryBurst)
	}
}

func writeTempConfig(t *testing.T, content string) string {
	t.Helper()
	path := filepath.Join(t.TempDir(), "test.conf")
	if err := os.WriteFile(path, []byte(content), 0o600); err != nil {
		t.Fatalf("write config: %v", err)
	}
	return path
}

func TestLoadConfigFile(t *testing.T) {
	path := writeTempConfig(t, `
# comment line
listen = 127.0.0.1:21000   # inline comment
http_listen=127.0.0.1:8100
ttl = 45s
probe_timeout = 750ms
max_servers = 123
max_per_ip = 7
query_rate = 2.5
query_burst = 9
`)
	cfg, err := LoadConfigFile(path, DefaultConfig())
	if err != nil {
		t.Fatalf("LoadConfigFile: %v", err)
	}
	if cfg.Listen != "127.0.0.1:21000" || cfg.HTTPListen != "127.0.0.1:8100" {
		t.Fatalf("listen values = %q / %q", cfg.Listen, cfg.HTTPListen)
	}
	if cfg.TTL != 45*time.Second || cfg.ProbeTimeout != 750*time.Millisecond {
		t.Fatalf("durations = %s / %s", cfg.TTL, cfg.ProbeTimeout)
	}
	if cfg.MaxServers != 123 || cfg.MaxPerIP != 7 {
		t.Fatalf("caps = %d / %d", cfg.MaxServers, cfg.MaxPerIP)
	}
	if cfg.QueryRate != 2.5 || cfg.QueryBurst != 9 {
		t.Fatalf("rate = %v / %d", cfg.QueryRate, cfg.QueryBurst)
	}
}

func TestConfigBareSecondsAndMissingFile(t *testing.T) {
	path := writeTempConfig(t, "ttl=90\nprobe_timeout=1.5\n")
	cfg, err := LoadConfigFile(path, DefaultConfig())
	if err != nil {
		t.Fatalf("LoadConfigFile: %v", err)
	}
	if cfg.TTL != 90*time.Second {
		t.Fatalf("TTL = %s, want 90s", cfg.TTL)
	}
	if cfg.ProbeTimeout != 1500*time.Millisecond {
		t.Fatalf("ProbeTimeout = %s, want 1.5s", cfg.ProbeTimeout)
	}
	if _, err := LoadConfigFile(filepath.Join(t.TempDir(), "missing.conf"), DefaultConfig()); err == nil {
		t.Fatal("missing config should fail")
	}
}

func TestConfigRejectsUnknownAndAdvertiseKeys(t *testing.T) {
	for _, key := range []string{"advertise_host", "advertise_ip", "public_ip", "bogus"} {
		path := writeTempConfig(t, key+" = 1.2.3.4\n")
		if _, err := LoadConfigFile(path, DefaultConfig()); err == nil {
			t.Fatalf("config key %q should be rejected", key)
		}
	}
}

func TestConfigRejectsInvalidValues(t *testing.T) {
	cases := []string{
		"ttl = nope\n",
		"ttl = 0s\n",
		"max_servers = abc\n",
		"max_per_ip = -1\n",
		"query_rate = 0\n",
		"no equals sign\n",
		"listen = # empty\n",
	}
	for _, content := range cases {
		path := writeTempConfig(t, content)
		if _, err := LoadConfigFile(path, DefaultConfig()); err == nil {
			t.Fatalf("config %q should be rejected", content)
		}
	}
}

func TestParseCommandLineFlagsOverrideConfig(t *testing.T) {
	path := writeTempConfig(t, `
listen = 127.0.0.1:21000
http_listen = 127.0.0.1:8100
ttl = 45s
probe_timeout = 750ms
max_servers = 123
max_per_ip = 7
`)
	var out strings.Builder
	cfg, err := ParseCommandLine([]string{
		"-config", path,
		"-listen", ":33333",
		"-http-listen", ":44444",
		"-ttl", "15s",
		"-probe-timeout", "250ms",
		"-max-servers", "12",
		"-max-per-ip", "3",
	}, &out)
	if err != nil {
		t.Fatalf("ParseCommandLine: %v", err)
	}
	if cfg.Listen != ":33333" || cfg.HTTPListen != ":44444" {
		t.Fatalf("listen overrides = %q / %q", cfg.Listen, cfg.HTTPListen)
	}
	if cfg.TTL != 15*time.Second || cfg.ProbeTimeout != 250*time.Millisecond {
		t.Fatalf("duration overrides = %s / %s", cfg.TTL, cfg.ProbeTimeout)
	}
	if cfg.MaxServers != 12 || cfg.MaxPerIP != 3 {
		t.Fatalf("cap overrides = %d / %d", cfg.MaxServers, cfg.MaxPerIP)
	}
}

func TestParseCommandLineKeepsUnsetConfigValues(t *testing.T) {
	path := writeTempConfig(t, "listen = 127.0.0.1:21000\nhttp_listen = 127.0.0.1:8100\nmax_per_ip = 4\n")
	cfg, err := ParseCommandLine([]string{"-config", path, "-max-per-ip", "5"}, &strings.Builder{})
	if err != nil {
		t.Fatalf("ParseCommandLine: %v", err)
	}
	if cfg.Listen != "127.0.0.1:21000" || cfg.HTTPListen != "127.0.0.1:8100" {
		t.Fatalf("config listen values overwritten: %q / %q", cfg.Listen, cfg.HTTPListen)
	}
	if cfg.MaxPerIP != 5 {
		t.Fatalf("MaxPerIP = %d, want 5", cfg.MaxPerIP)
	}
	if cfg.TTL != defaultTTL {
		t.Fatalf("TTL = %s, want default", cfg.TTL)
	}
}

func TestParseCommandLineDefaultsAndNoAdvertiseFlags(t *testing.T) {
	cfg, err := ParseCommandLine(nil, &strings.Builder{})
	if err != nil {
		t.Fatalf("ParseCommandLine: %v", err)
	}
	if cfg.Listen != defaultListen || cfg.HTTPListen != defaultHTTPListen {
		t.Fatalf("defaults = %q / %q", cfg.Listen, cfg.HTTPListen)
	}
	for _, flagName := range []string{"-advertise-host", "-advertise-ip", "-public-ip"} {
		if _, err := ParseCommandLine([]string{flagName, "1.2.3.4"}, &strings.Builder{}); err == nil {
			t.Fatalf("flag %s must not exist", flagName)
		}
	}
	if _, err := ParseCommandLine([]string{"extra-positional"}, &strings.Builder{}); err == nil {
		t.Fatal("positional arguments should be rejected")
	}
	if _, err := ParseCommandLine([]string{"-ttl", "-1s"}, &strings.Builder{}); err == nil {
		t.Fatal("negative ttl should be rejected")
	}
}

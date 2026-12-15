package main

import (
	"bufio"
	"errors"
	"flag"
	"fmt"
	"io"
	"os"
	"strconv"
	"strings"
	"time"
)

const (
	defaultListen        = ":20900"
	defaultHTTPListen    = ":8000"
	defaultTTL           = 900 * time.Second
	defaultProbeTimeout  = 2 * time.Second
	defaultMaxServers    = 5000
	defaultMaxPerIP      = 16
	defaultQueryRate     = 20.0
	defaultQueryBurst    = 40
	defaultStaleTakeover = 660 * time.Second
)

// Config is the runtime configuration of the master server. Listen addresses
// are local bind addresses only; the advertised game-server address always
// comes from the heartbeat packet's UDP source IPv4 and source port.
type Config struct {
	Listen       string
	HTTPListen   string
	TTL          time.Duration
	ProbeTimeout time.Duration
	MaxServers   int
	MaxPerIP     int
	QueryRate    float64
	QueryBurst   int

	// StaleTakeover is the age after which a heartbeat with a different key
	// may take over an existing row. It is not exposed as a config key or
	// flag; tests override it directly.
	StaleTakeover time.Duration
}

// DefaultConfig returns the documented production defaults.
func DefaultConfig() Config {
	return Config{
		Listen:        defaultListen,
		HTTPListen:    defaultHTTPListen,
		TTL:           defaultTTL,
		ProbeTimeout:  defaultProbeTimeout,
		MaxServers:    defaultMaxServers,
		MaxPerIP:      defaultMaxPerIP,
		QueryRate:     defaultQueryRate,
		QueryBurst:    defaultQueryBurst,
		StaleTakeover: defaultStaleTakeover,
	}
}

func (c Config) Validate() error {
	if strings.TrimSpace(c.Listen) == "" {
		return errors.New("listen must not be empty")
	}
	if strings.TrimSpace(c.HTTPListen) == "" {
		return errors.New("http_listen must not be empty")
	}
	if c.TTL <= 0 {
		return errors.New("ttl must be positive")
	}
	if c.ProbeTimeout <= 0 {
		return errors.New("probe_timeout must be positive")
	}
	if c.MaxServers <= 0 {
		return errors.New("max_servers must be positive")
	}
	if c.MaxPerIP <= 0 {
		return errors.New("max_per_ip must be positive")
	}
	if c.QueryRate <= 0 {
		return errors.New("query_rate must be positive")
	}
	if c.QueryBurst <= 0 {
		return errors.New("query_burst must be positive")
	}
	if c.StaleTakeover <= 0 {
		return errors.New("stale takeover must be positive")
	}
	return nil
}

// LoadConfigFile reads a simple key=value configuration file over base.
// Blank lines and lines whose first non-space character is '#' are ignored.
// Inline '#' comments are also removed.
func LoadConfigFile(path string, base Config) (Config, error) {
	f, err := os.Open(path)
	if err != nil {
		return Config{}, fmt.Errorf("open config %s: %w", path, err)
	}
	defer f.Close()

	cfg := base
	scanner := bufio.NewScanner(f)
	lineNo := 0
	for scanner.Scan() {
		lineNo++
		line := strings.TrimSpace(scanner.Text())
		if lineNo == 1 {
			line = strings.TrimPrefix(line, "\ufeff")
		}
		if line == "" || strings.HasPrefix(line, "#") {
			continue
		}
		if idx := strings.IndexByte(line, '#'); idx >= 0 {
			line = strings.TrimSpace(line[:idx])
			if line == "" {
				continue
			}
		}
		eq := strings.IndexByte(line, '=')
		if eq <= 0 {
			return Config{}, fmt.Errorf("%s:%d: expected key=value", path, lineNo)
		}
		key := strings.ToLower(strings.TrimSpace(line[:eq]))
		value := strings.TrimSpace(line[eq+1:])
		if len(value) >= 2 {
			if (value[0] == '"' && value[len(value)-1] == '"') ||
				(value[0] == '\'' && value[len(value)-1] == '\'') {
				value = value[1 : len(value)-1]
			}
		}
		if value == "" {
			return Config{}, fmt.Errorf("%s:%d: empty value for %s", path, lineNo, key)
		}

		switch key {
		case "listen":
			cfg.Listen = value
		case "http_listen":
			cfg.HTTPListen = value
		case "ttl":
			d, err := parseDurationSeconds(value)
			if err != nil {
				return Config{}, fmt.Errorf("%s:%d: ttl: %w", path, lineNo, err)
			}
			cfg.TTL = d
		case "probe_timeout":
			d, err := parseDurationSeconds(value)
			if err != nil {
				return Config{}, fmt.Errorf("%s:%d: probe_timeout: %w", path, lineNo, err)
			}
			cfg.ProbeTimeout = d
		case "max_servers":
			n, err := strconv.Atoi(value)
			if err != nil {
				return Config{}, fmt.Errorf("%s:%d: max_servers: invalid integer %q", path, lineNo, value)
			}
			cfg.MaxServers = n
		case "max_per_ip":
			n, err := strconv.Atoi(value)
			if err != nil {
				return Config{}, fmt.Errorf("%s:%d: max_per_ip: invalid integer %q", path, lineNo, value)
			}
			cfg.MaxPerIP = n
		case "query_rate":
			n, err := strconv.ParseFloat(value, 64)
			if err != nil {
				return Config{}, fmt.Errorf("%s:%d: query_rate: invalid number %q", path, lineNo, value)
			}
			cfg.QueryRate = n
		case "query_burst":
			n, err := strconv.Atoi(value)
			if err != nil {
				return Config{}, fmt.Errorf("%s:%d: query_burst: invalid integer %q", path, lineNo, value)
			}
			cfg.QueryBurst = n
		default:
			return Config{}, fmt.Errorf("%s:%d: unknown config key %q", path, lineNo, key)
		}
	}
	if err := scanner.Err(); err != nil {
		return Config{}, fmt.Errorf("read config %s: %w", path, err)
	}
	if err := cfg.Validate(); err != nil {
		return Config{}, fmt.Errorf("config %s: %w", path, err)
	}
	return cfg, nil
}

// parseDurationSeconds accepts a Go duration ("900s", "2s", "1500ms") or a
// bare number of seconds ("900").
func parseDurationSeconds(value string) (time.Duration, error) {
	if d, err := time.ParseDuration(value); err == nil {
		return d, nil
	}
	if n, err := strconv.ParseFloat(value, 64); err == nil {
		return time.Duration(n * float64(time.Second)), nil
	}
	return 0, fmt.Errorf("invalid duration %q", value)
}

// ParseCommandLine parses flags, loads -config if set, and applies only the
// flags that were explicitly provided on top of the loaded configuration.
// Supported flags: -config, -listen, -http-listen, -ttl, -probe-timeout,
// -max-servers, -max-per-ip.
func ParseCommandLine(args []string, output io.Writer) (Config, error) {
	defaults := DefaultConfig()
	fs := flag.NewFlagSet("bo1zm-master", flag.ContinueOnError)
	if output != nil {
		fs.SetOutput(output)
	}
	configPath := fs.String("config", "", "path to key=value config file")
	listen := fs.String("listen", defaults.Listen, "UDP listen address (IPv4)")
	httpListen := fs.String("http-listen", defaults.HTTPListen, "plain HTTP listen address")
	ttl := fs.Duration("ttl", defaults.TTL, "server row TTL")
	probeTimeout := fs.Duration("probe-timeout", defaults.ProbeTimeout, "getinfo probe timeout")
	maxServers := fs.Int("max-servers", defaults.MaxServers, "maximum stored server rows")
	maxPerIP := fs.Int("max-per-ip", defaults.MaxPerIP, "maximum rows per source IPv4")
	if err := fs.Parse(args); err != nil {
		return Config{}, err
	}
	if fs.NArg() != 0 {
		return Config{}, fmt.Errorf("unexpected positional arguments: %s", strings.Join(fs.Args(), " "))
	}

	cfg := defaults
	if strings.TrimSpace(*configPath) != "" {
		loaded, err := LoadConfigFile(*configPath, defaults)
		if err != nil {
			return Config{}, err
		}
		cfg = loaded
	}

	set := make(map[string]bool)
	fs.Visit(func(f *flag.Flag) { set[f.Name] = true })
	if set["listen"] {
		cfg.Listen = *listen
	}
	if set["http-listen"] {
		cfg.HTTPListen = *httpListen
	}
	if set["ttl"] {
		cfg.TTL = *ttl
	}
	if set["probe-timeout"] {
		cfg.ProbeTimeout = *probeTimeout
	}
	if set["max-servers"] {
		cfg.MaxServers = *maxServers
	}
	if set["max-per-ip"] {
		cfg.MaxPerIP = *maxPerIP
	}

	if err := cfg.Validate(); err != nil {
		return Config{}, err
	}
	return cfg, nil
}

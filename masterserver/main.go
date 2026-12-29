package main

import (
	"context"
	"errors"
	"flag"
	"log"
	"net"
	"net/http"
	"os"
	"os/signal"
	"syscall"
	"time"
)

func main() {
	logger := log.New(os.Stderr, "bo1zm-master: ", log.LstdFlags)

	cfg, err := ParseCommandLine(os.Args[1:], os.Stderr)
	if err != nil {
		if errors.Is(err, flag.ErrHelp) {
			return
		}
		logger.Fatalf("configuration error: %v", err)
	}

	udpConn, err := ListenUDP(cfg)
	if err != nil {
		logger.Fatalf("%v", err)
	}
	defer udpConn.Close()

	httpListener, err := net.Listen("tcp", cfg.HTTPListen)
	if err != nil {
		logger.Fatalf("listen HTTP %q: %v", cfg.HTTPListen, err)
	}

	srv := NewServer(cfg, logger)
	defer srv.Close()

	ctx, stop := signal.NotifyContext(context.Background(), os.Interrupt, syscall.SIGTERM)
	defer stop()

	go srv.RunPruner(ctx)

	httpSrv := &http.Server{
		Handler:           NewHTTPHandler(srv),
		ReadHeaderTimeout: 5 * time.Second,
		ReadTimeout:       10 * time.Second,
		// No absolute write timeout: /version/download streams a cached
		// archive that can take longer than 10s on a slow client link.
		WriteTimeout: 0,
		IdleTimeout:  60 * time.Second,
	}
	httpErr := make(chan error, 1)
	go func() {
		err := httpSrv.Serve(httpListener)
		if err != nil && !errors.Is(err, http.ErrServerClosed) {
			httpErr <- err
			return
		}
		httpErr <- nil
	}()

	logger.Printf("UDP master listening on %s, HTTP listening on %s (ttl=%s probe_timeout=%s max_servers=%d max_per_ip=%d query_rate=%.1f/s burst=%d)",
		cfg.Listen, cfg.HTTPListen, cfg.TTL, cfg.ProbeTimeout, cfg.MaxServers, cfg.MaxPerIP, cfg.QueryRate, cfg.QueryBurst)

	serveDone := make(chan error, 1)
	go func() {
		serveDone <- srv.ServeUDP(ctx, udpConn)
	}()

	select {
	case <-ctx.Done():
		logger.Printf("shutdown signal received")
	case err := <-httpErr:
		if err != nil {
			logger.Printf("HTTP server error: %v", err)
		}
		stop()
	case err := <-serveDone:
		if err != nil {
			logger.Printf("UDP server error: %v", err)
		}
		stop()
	}

	// Stop accepting UDP and HTTP promptly.
	_ = udpConn.Close()
	shutdownCtx, cancel := context.WithTimeout(context.Background(), 5*time.Second)
	defer cancel()
	if err := httpSrv.Shutdown(shutdownCtx); err != nil {
		_ = httpSrv.Close()
	}
	srv.Close()
	logger.Printf("stopped")
}

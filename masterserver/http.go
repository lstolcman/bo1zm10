package main

import (
	"encoding/json"
	"html/template"
	"net/http"
	"strconv"
	"time"
)

const indexTemplate = `<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta http-equiv="refresh" content="15">
<title>BO1 servers</title>
<style>
body { font-family: sans-serif; margin: 1em; }
table { border-collapse: collapse; }
th, td { border: 1px solid #888; padding: 4px 8px; text-align: left; }
</style>
</head>
<body>
<h1>BO1 servers</h1>
<table>
<thead><tr><th>Server</th><th>Map</th><th>Players</th><th>Gametype</th><th>Address</th><th>Last seen</th></tr></thead>
<tbody>
{{range .}}<tr><td>{{.Hostname}}</td><td>{{.MapName}}</td><td>{{.Clients}}/{{.MaxClients}}</td><td>{{.GameType}}</td><td>{{.Addr}}</td><td>{{.LastSeen}}</td></tr>
{{else}}<tr><td colspan="6">No servers</td></tr>
{{end}}</tbody>
</table>
</body>
</html>
`

var indexTmpl = template.Must(template.New("index").Parse(indexTemplate))

type tableViewRow struct {
	Hostname   string
	MapName    string
	GameType   string
	Clients    int
	MaxClients int
	Addr       string
	LastSeen   string
}

type errorResponse struct {
	Error string `json:"error"`
}

// writeJSON writes v as a JSON body. HEAD requests get the same headers and
// Content-Length but no body.
func writeJSON(w http.ResponseWriter, r *http.Request, status int, v any) {
	body, err := json.Marshal(v)
	if err != nil {
		http.Error(w, "internal error", http.StatusInternalServerError)
		return
	}
	w.Header().Set("Content-Type", "application/json")
	w.Header().Set("Content-Length", strconv.Itoa(len(body)))
	w.WriteHeader(status)
	if r.Method != http.MethodHead {
		_, _ = w.Write(body)
	}
}

func allowGetHead(w http.ResponseWriter, r *http.Request) bool {
	if r.Method != http.MethodGet && r.Method != http.MethodHead {
		w.Header().Set("Allow", "GET, HEAD")
		http.Error(w, "method not allowed", http.StatusMethodNotAllowed)
		return false
	}
	return true
}

// NewHTTPHandler returns the plain HTTP handler for "/", "/health",
// "/version" and "/version/download".
func NewHTTPHandler(srv *Server) http.Handler {
	mux := http.NewServeMux()
	mux.HandleFunc("/", func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Path != "/" {
			http.NotFound(w, r)
			return
		}
		if r.Method != http.MethodGet && r.Method != http.MethodHead {
			w.Header().Set("Allow", "GET, HEAD")
			http.Error(w, "method not allowed", http.StatusMethodNotAllowed)
			return
		}
		servers := srv.VerifiedServers()
		rows := make([]tableViewRow, 0, len(servers))
		for _, s := range servers {
			rows = append(rows, tableViewRow{
				Hostname:   s.Info.Hostname,
				MapName:    s.Info.MapName,
				GameType:   s.Info.GameType,
				Clients:    s.Info.Clients,
				MaxClients: s.Info.MaxClients,
				Addr:       s.Addr.String(),
				LastSeen:   s.LastSeen.UTC().Format(time.RFC3339),
			})
		}
		w.Header().Set("Content-Type", "text/html; charset=utf-8")
		w.Header().Set("Cache-Control", "no-store")
		if err := indexTmpl.Execute(w, rows); err != nil {
			// Headers may already be written; nothing else useful to do.
			return
		}
	})

	mux.HandleFunc("/health", func(w http.ResponseWriter, r *http.Request) {
		if r.Method != http.MethodGet && r.Method != http.MethodHead {
			w.Header().Set("Allow", "GET, HEAD")
			http.Error(w, "method not allowed", http.StatusMethodNotAllowed)
			return
		}
		count := len(srv.VerifiedServers())
		w.Header().Set("Content-Type", "text/plain; charset=utf-8")
		w.Header().Set("Cache-Control", "no-store")
		w.WriteHeader(http.StatusOK)
		_, _ = w.Write([]byte("ok " + strconv.Itoa(count) + "\n"))
	})

	mux.HandleFunc("/version", func(w http.ResponseWriter, r *http.Request) {
		if !allowGetHead(w, r) {
			return
		}
		ver, err := srv.release.version(r.Context())
		if err != nil {
			srv.logger.Printf("version metadata unavailable: %v", err)
			w.Header().Set("Cache-Control", "no-store")
			writeJSON(w, r, http.StatusServiceUnavailable, errorResponse{Error: "release metadata unavailable"})
			return
		}
		w.Header().Set("Cache-Control", "max-age=60")
		writeJSON(w, r, http.StatusOK, ver)
	})

	mux.HandleFunc("/version/download", func(w http.ResponseWriter, r *http.Request) {
		if !allowGetHead(w, r) {
			return
		}
		rel, err := srv.release.lookup(r.Context())
		if err != nil {
			srv.logger.Printf("version download metadata unavailable: %v", err)
			w.Header().Set("Cache-Control", "no-store")
			writeJSON(w, r, http.StatusServiceUnavailable, errorResponse{Error: "release metadata unavailable"})
			return
		}
		if srv.release.archiveMode == "redirect" {
			if rel.downloadURL == "" {
				w.Header().Set("Cache-Control", "no-store")
				writeJSON(w, r, http.StatusBadGateway, errorResponse{Error: "release archive unavailable"})
				return
			}
			w.Header().Set("Location", rel.downloadURL)
			w.WriteHeader(http.StatusFound)
			return
		}
		srv.release.proxyDownload(w, r, rel)
	})

	return mux
}

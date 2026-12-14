package main

import (
	"bytes"
	"crypto/rand"
	"encoding/binary"
	"encoding/hex"
	"errors"
	"fmt"
	"net"
	"sort"
	"strconv"
	"strings"
)

const (
	protocolVersion = 1044
	gameName        = "BO1"
	flatlineGame    = "BO1-flatline"
	keyHexLength    = 32
	maxDatagramSize = 1200
)

var (
	oobPrefix            = []byte{0xff, 0xff, 0xff, 0xff}
	errNotInfoResponse   = errors.New("not an infoResponse packet")
	errChallengeMismatch = errors.New("infoResponse challenge mismatch")
	errInvalidProtocol   = errors.New("invalid or missing protocol")
)

// ServerAddr is the IPv4 address and UDP port a game server announced from.
// It is used both as the row identity and as the advertised connect address.
type ServerAddr struct {
	IP   [4]byte
	Port uint16
}

func (a ServerAddr) IPString() string {
	return net.IP(a.IP[:]).String()
}

func (a ServerAddr) String() string {
	return net.JoinHostPort(a.IPString(), strconv.Itoa(int(a.Port)))
}

func (a ServerAddr) less(b ServerAddr) bool {
	if bytes.Compare(a.IP[:], b.IP[:]) != 0 {
		return bytes.Compare(a.IP[:], b.IP[:]) < 0
	}
	return a.Port < b.Port
}

// addrFromUDPAddr converts a UDP source address to IPv4-only ServerAddr.
func addrFromUDPAddr(addr *net.UDPAddr) (ServerAddr, error) {
	if addr == nil {
		return ServerAddr{}, errors.New("missing source address")
	}
	ip4 := addr.IP.To4()
	if ip4 == nil || len(ip4) != 4 {
		return ServerAddr{}, errors.New("source address is not IPv4")
	}
	if addr.Port <= 0 || addr.Port > 65535 {
		return ServerAddr{}, fmt.Errorf("invalid source port %d", addr.Port)
	}
	var out ServerAddr
	copy(out.IP[:], ip4)
	out.Port = uint16(addr.Port)
	return out, nil
}

func (a ServerAddr) udpAddr() *net.UDPAddr {
	ip := make(net.IP, 4)
	copy(ip, a.IP[:])
	return &net.UDPAddr{IP: ip, Port: int(a.Port)}
}

// extractOOBCommand validates the four 0xFF OOB prefix and returns the ASCII
// command with trailing NUL/CR/LF removed.
func extractOOBCommand(pkt []byte) (string, bool) {
	if len(pkt) < len(oobPrefix) {
		return "", false
	}
	if !bytes.Equal(pkt[:len(oobPrefix)], oobPrefix) {
		return "", false
	}
	cmd := bytes.TrimRight(pkt[len(oobPrefix):], "\x00\r\n")
	return string(cmd), true
}

type heartbeatKind int

const (
	heartbeatUpdate heartbeatKind = iota
	heartbeatFlatline
)

type heartbeatRequest struct {
	Kind     heartbeatKind
	Game     string
	Protocol int
	// Key is normalized to lowercase hexadecimal. It must never be logged.
	Key string
}

// parseHeartbeatCommand parses:
//
//	heartbeat BO1 1044 <32-hex-key>
//	heartbeat BO1-flatline 1044 <32-hex-key>
//
// Errors never include the supplied key value.
func parseHeartbeatCommand(cmd string) (heartbeatRequest, error) {
	tokens := strings.Fields(cmd)
	if len(tokens) == 0 || tokens[0] != "heartbeat" {
		return heartbeatRequest{}, errors.New("not a heartbeat command")
	}
	if len(tokens) < 4 {
		return heartbeatRequest{}, errors.New("malformed heartbeat: expected 4 fields")
	}
	if len(tokens) != 4 {
		return heartbeatRequest{}, errors.New("malformed heartbeat: unexpected extra fields")
	}
	var kind heartbeatKind
	switch tokens[1] {
	case gameName:
		kind = heartbeatUpdate
	case flatlineGame:
		kind = heartbeatFlatline
	default:
		return heartbeatRequest{}, errors.New("malformed heartbeat: unknown game")
	}
	if tokens[2] != strconv.Itoa(protocolVersion) {
		return heartbeatRequest{}, errors.New("malformed heartbeat: unsupported protocol")
	}
	key, ok := normalizeKey(tokens[3])
	if !ok {
		return heartbeatRequest{}, errors.New("malformed heartbeat: key must be 32 hex characters")
	}
	return heartbeatRequest{
		Kind:     kind,
		Game:     tokens[1],
		Protocol: protocolVersion,
		Key:      key,
	}, nil
}

func normalizeKey(s string) (string, bool) {
	if len(s) != keyHexLength {
		return "", false
	}
	buf := make([]byte, keyHexLength/2)
	if _, err := hex.Decode(buf, []byte(s)); err != nil {
		return "", false
	}
	return strings.ToLower(s), true
}

// parseGetServersCommand accepts "getservers 1044" and
// "getservers BO1 1044"; extra keywords are ignored.
func parseGetServersCommand(cmd string) bool {
	tokens := strings.Fields(cmd)
	if len(tokens) < 2 || tokens[0] != "getservers" {
		return false
	}
	if tokens[1] == strconv.Itoa(protocolVersion) {
		return true
	}
	if len(tokens) >= 3 && tokens[1] == gameName && tokens[2] == strconv.Itoa(protocolVersion) {
		return true
	}
	return false
}

// ServerInfo is the metadata returned by a verified getinfo probe.
type ServerInfo struct {
	Hostname   string
	MapName    string
	GameType   string
	Clients    int
	MaxClients int
	Password   bool
	Protocol   int
}

// parseInfoResponse parses an OOB infoResponse with a matching challenge.
// The info string is a sequence of backslash-separated key/value pairs:
// \hostname\...\mapname\...\gametype\...\clients\...\sv_maxclients\...\pswrd\...\protocol\1044
func parseInfoResponse(pkt []byte, expectedChallenge string) (ServerInfo, error) {
	raw := bytes.TrimRight(pkt, "\x00\r\n")
	if bytes.HasPrefix(raw, oobPrefix) {
		raw = raw[len(oobPrefix):]
	}
	// Some transports put a newline between the OOB header and the command.
	raw = bytes.TrimLeft(raw, "\r\n")
	s := string(raw)
	if !strings.HasPrefix(s, "infoResponse ") {
		return ServerInfo{}, errNotInfoResponse
	}
	rest := s[len("infoResponse "):]
	space := strings.IndexByte(rest, ' ')
	if space <= 0 {
		return ServerInfo{}, errNotInfoResponse
	}
	challenge := rest[:space]
	if expectedChallenge != "" && challenge != expectedChallenge {
		return ServerInfo{}, errChallengeMismatch
	}
	info := rest[space+1:]
	info = strings.TrimLeft(info, " ")
	if strings.HasPrefix(info, "\\") {
		info = info[1:]
	}

	fields := make(map[string]string)
	if info != "" {
		parts := strings.Split(info, "\\")
		for i := 0; i+1 < len(parts); i += 2 {
			fields[strings.ToLower(parts[i])] = parts[i+1]
		}
	}

	protocolRaw, ok := fields["protocol"]
	if !ok {
		return ServerInfo{}, fmt.Errorf("%w: missing protocol", errInvalidProtocol)
	}
	protocol, err := strconv.Atoi(strings.TrimSpace(protocolRaw))
	if err != nil || protocol != protocolVersion {
		return ServerInfo{}, fmt.Errorf("%w: got %q", errInvalidProtocol, protocolRaw)
	}

	infoOut := ServerInfo{
		Hostname: fields["hostname"],
		MapName:  fields["mapname"],
		GameType: fields["gametype"],
		Protocol: protocol,
	}
	if v, ok := fields["clients"]; ok {
		if n, err := strconv.Atoi(strings.TrimSpace(v)); err == nil && n >= 0 {
			if n > 255 {
				n = 255
			}
			infoOut.Clients = n
		}
	}
	if v, ok := fields["sv_maxclients"]; ok {
		if n, err := strconv.Atoi(strings.TrimSpace(v)); err == nil && n >= 1 {
			if n > 255 {
				n = 255
			}
			infoOut.MaxClients = n
		}
	}
	if infoOut.MaxClients < 1 {
		infoOut.MaxClients = 1
	}
	if infoOut.Clients > infoOut.MaxClients {
		infoOut.Clients = infoOut.MaxClients
	}
	if v, ok := fields["pswrd"]; ok {
		infoOut.Password = strings.TrimSpace(v) == "1"
	}
	return infoOut, nil
}

// fixedInfoString builds a canonical infoResponse for a given challenge/info.
func fixedInfoString(challenge string, info ServerInfo) []byte {
	pw := 0
	if info.Password {
		pw = 1
	}
	body := fmt.Sprintf("infoResponse %s \\hostname\\%s\\mapname\\%s\\gametype\\%s\\clients\\%d\\sv_maxclients\\%d\\pswrd\\%d\\protocol\\%d",
		challenge, info.Hostname, info.MapName, info.GameType, info.Clients, info.MaxClients, pw, info.Protocol)
	out := make([]byte, 0, len(oobPrefix)+len(body))
	out = append(out, oobPrefix...)
	out = append(out, body...)
	return out
}

func newChallenge() string {
	var b [8]byte
	if _, err := rand.Read(b[:]); err != nil {
		// Extremely unlikely fallback; still a clean token.
		binary.BigEndian.PutUint64(b[:], uint64(len(b)))
	}
	return hex.EncodeToString(b[:])
}

// buildGetServersPackets builds one or more getserversResponse datagrams.
// Each entry is '\' + 4-byte IPv4 + 2-byte big-endian port. Only the final
// packet carries the '\EOT\x00\x00\x00' terminator. Every packet is <= 1200
// bytes. Entries are sorted deterministically by IP, then port.
func buildGetServersPackets(addrs []ServerAddr) [][]byte {
	header := append(append([]byte{}, oobPrefix...), []byte("getserversResponse\n")...)
	eot := []byte{'\\', 'E', 'O', 'T', 0x00, 0x00, 0x00}
	const entryLen = 7
	perPacket := (maxDatagramSize - len(header) - len(eot)) / entryLen
	if perPacket < 1 {
		perPacket = 1
	}

	sorted := append([]ServerAddr(nil), addrs...)
	sort.Slice(sorted, func(i, j int) bool { return sorted[i].less(sorted[j]) })

	if len(sorted) == 0 {
		pkt := make([]byte, 0, len(header)+len(eot))
		pkt = append(pkt, header...)
		pkt = append(pkt, eot...)
		return [][]byte{pkt}
	}

	var packets [][]byte
	for start := 0; start < len(sorted); start += perPacket {
		end := start + perPacket
		if end > len(sorted) {
			end = len(sorted)
		}
		pkt := make([]byte, 0, len(header)+(end-start)*entryLen+len(eot))
		pkt = append(pkt, header...)
		for _, a := range sorted[start:end] {
			pkt = append(pkt, '\\')
			pkt = append(pkt, a.IP[:]...)
			pkt = append(pkt, byte(a.Port>>8), byte(a.Port&0xff))
		}
		if end == len(sorted) {
			pkt = append(pkt, eot...)
		}
		packets = append(packets, pkt)
	}
	return packets
}

package main

import (
	"bytes"
	"encoding/binary"
	"errors"
	"net"
	"strconv"
	"strings"
	"testing"
)

const testKey = "0123456789abcdef0123456789abcdef"
const testKeyUpper = "0123456789ABCDEF0123456789ABCDEF"

func TestExtractOOBCommand(t *testing.T) {
	cases := []struct {
		name string
		pkt  []byte
		want string
		ok   bool
	}{
		{"plain", append(append([]byte{}, oobPrefix...), []byte("getservers 1044")...), "getservers 1044", true},
		{"trim", append(append([]byte{}, oobPrefix...), []byte("heartbeat BO1 1044 "+testKey+"\x00\r\n")...), "heartbeat BO1 1044 " + testKey, true},
		{"missing prefix", []byte("getservers 1044"), "", false},
		{"short", []byte{0xff, 0xff, 0xff}, "", false},
		{"bad prefix", append([]byte{0xff, 0xff, 0xfe, 0xff}, []byte("getservers 1044")...), "", false},
		{"empty", nil, "", false},
		{"only prefix", append([]byte{}, oobPrefix...), "", true},
	}
	for _, tc := range cases {
		t.Run(tc.name, func(t *testing.T) {
			got, ok := extractOOBCommand(tc.pkt)
			if ok != tc.ok || got != tc.want {
				t.Fatalf("extractOOBCommand = (%q, %v), want (%q, %v)", got, ok, tc.want, tc.ok)
			}
		})
	}
}

func TestParseHeartbeatCommand(t *testing.T) {
	hb, err := parseHeartbeatCommand("heartbeat BO1 1044 " + testKeyUpper)
	if err != nil {
		t.Fatalf("parseHeartbeatCommand: %v", err)
	}
	if hb.Kind != heartbeatUpdate || hb.Game != "BO1" || hb.Protocol != 1044 {
		t.Fatalf("unexpected heartbeat: %+v", hb)
	}
	if hb.Key != testKey {
		t.Fatalf("key was not normalized lowercase: %q", hb.Key)
	}

	fl, err := parseHeartbeatCommand("heartbeat BO1-flatline 1044 " + testKey)
	if err != nil {
		t.Fatalf("parse flatline: %v", err)
	}
	if fl.Kind != heartbeatFlatline || fl.Game != "BO1-flatline" {
		t.Fatalf("unexpected flatline: %+v", fl)
	}

	tests := []string{
		"",
		"getservers 1044",
		"heartbeat BO1 1044",
		"heartbeat BO1 1044 short",
		"heartbeat BO1 1044 " + strings.Repeat("g", 32),
		"heartbeat BO1 1044 " + testKey + " extra",
		"heartbeat BO2 1044 " + testKey,
		"heartbeat BO1-flatline 1045 " + testKey,
		"heartbeat BO1 1043 " + testKey,
	}
	for _, cmd := range tests {
		if _, err := parseHeartbeatCommand(cmd); err == nil {
			t.Fatalf("command %q should be rejected", cmd)
		}
	}

	// Error text must never echo the key.
	secret := strings.Repeat("z", 32)
	_, err = parseHeartbeatCommand("heartbeat BO1 1044 " + secret)
	if err == nil {
		t.Fatal("invalid key should fail")
	}
	if strings.Contains(err.Error(), secret) {
		t.Fatalf("error leaks key: %v", err)
	}
}

func TestParseGetServersCommand(t *testing.T) {
	valid := []string{
		"getservers 1044",
		"getservers BO1 1044",
		"getservers BO1 1044 extra keywords",
		"getservers 1044 full empty",
	}
	for _, cmd := range valid {
		if !parseGetServersCommand(cmd) {
			t.Fatalf("command %q should be accepted", cmd)
		}
	}
	invalid := []string{
		"",
		"getservers",
		"getservers 1045",
		"getservers BO2 1044",
		"getservers BO1 1045",
		"getservers BO1",
		"foo 1044",
		"getservers 1044x",
	}
	for _, cmd := range invalid {
		if parseGetServersCommand(cmd) {
			t.Fatalf("command %q should be rejected", cmd)
		}
	}
}

func TestAddrFromUDPAddr(t *testing.T) {
	a, err := addrFromUDPAddr(&net.UDPAddr{IP: net.IPv4(203, 0, 113, 7), Port: 3074})
	if err != nil {
		t.Fatalf("addrFromUDPAddr: %v", err)
	}
	if a.IPString() != "203.0.113.7" || a.Port != 3074 || a.String() != "203.0.113.7:3074" {
		t.Fatalf("unexpected addr: %+v (%s)", a, a.String())
	}
	// IPv4-mapped IPv6 is still IPv4 on the wire.
	if b, err := addrFromUDPAddr(&net.UDPAddr{IP: net.ParseIP("::ffff:198.51.100.2"), Port: 1234}); err != nil || b.IPString() != "198.51.100.2" {
		t.Fatalf("mapped IPv4 rejected: %+v %v", b, err)
	}
	if _, err := addrFromUDPAddr(&net.UDPAddr{IP: net.ParseIP("2001:db8::1"), Port: 3074}); err == nil {
		t.Fatal("IPv6 source should be rejected")
	}
	if _, err := addrFromUDPAddr(nil); err == nil {
		t.Fatal("nil source should be rejected")
	}
	if _, err := addrFromUDPAddr(&net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: 0}); err == nil {
		t.Fatal("port 0 should be rejected")
	}
	if _, err := addrFromUDPAddr(&net.UDPAddr{IP: net.IPv4(127, 0, 0, 1), Port: 70000}); err == nil {
		t.Fatal("port > 65535 should be rejected")
	}
}

func TestParseInfoResponse(t *testing.T) {
	challenge := "abc123"
	body := "infoResponse " + challenge + ` \hostname\My Server\mapname\zombie_pentagon\gametype\zom\clients\3\sv_maxclients\8\pswrd\1\protocol\1044`
	pkt := append(append([]byte{}, oobPrefix...), []byte(body+"\x00\r\n")...)
	info, err := parseInfoResponse(pkt, challenge)
	if err != nil {
		t.Fatalf("parseInfoResponse: %v", err)
	}
	if info.Hostname != "My Server" || info.MapName != "zombie_pentagon" || info.GameType != "zom" {
		t.Fatalf("metadata = %+v", info)
	}
	if info.Clients != 3 || info.MaxClients != 8 || !info.Password || info.Protocol != 1044 {
		t.Fatalf("counts/protocol = %+v", info)
	}

	// Without the OOB prefix is also accepted.
	plain := []byte("infoResponse " + challenge + ` \hostname\S\mapname\M\gametype\tdm\clients\9\sv_maxclients\4\pswrd\0\protocol\1044`)
	info, err = parseInfoResponse(plain, challenge)
	if err != nil {
		t.Fatalf("plain parse: %v", err)
	}
	if info.Clients != 4 || info.MaxClients != 4 || info.Password {
		t.Fatalf("clamp/fields = %+v", info)
	}

	if _, err := parseInfoResponse(pkt, "other"); !errors.Is(err, errChallengeMismatch) {
		t.Fatalf("challenge mismatch err = %v", err)
	}
	if _, err := parseInfoResponse([]byte("garbage"), challenge); !errors.Is(err, errNotInfoResponse) {
		t.Fatalf("not infoResponse err = %v", err)
	}

	badProto := append(append([]byte{}, oobPrefix...), []byte(`infoResponse `+challenge+` \hostname\x\protocol\1045`)...)
	if _, err := parseInfoResponse(badProto, challenge); !errors.Is(err, errInvalidProtocol) {
		t.Fatalf("invalid protocol err = %v", err)
	}
	missingProto := append(append([]byte{}, oobPrefix...), []byte(`infoResponse `+challenge+` \hostname\x\mapname\y`)...)
	if _, err := parseInfoResponse(missingProto, challenge); !errors.Is(err, errInvalidProtocol) {
		t.Fatalf("missing protocol err = %v", err)
	}
}

func expectedEmptyGetServers() []byte {
	out := append([]byte{}, oobPrefix...)
	out = append(out, []byte("getserversResponse\n")...)
	out = append(out, []byte{'\\', 'E', 'O', 'T', 0, 0, 0}...)
	return out
}

func TestBuildGetServersEmptyPacket(t *testing.T) {
	pkts := buildGetServersPackets(nil)
	if len(pkts) != 1 {
		t.Fatalf("empty list packets = %d, want 1", len(pkts))
	}
	if !bytes.Equal(pkts[0], expectedEmptyGetServers()) {
		t.Fatalf("empty packet = %x, want %x", pkts[0], expectedEmptyGetServers())
	}
	if len(pkts[0]) != 30 {
		t.Fatalf("empty packet length = %d, want 30", len(pkts[0]))
	}
}

func parseGetServersReply(t *testing.T, pkts [][]byte) [][]byte {
	t.Helper()
	header := append(append([]byte{}, oobPrefix...), []byte("getserversResponse\n")...)
	eot := []byte{'\\', 'E', 'O', 'T', 0, 0, 0}
	var lined [][]byte
	for i, pkt := range pkts {
		if len(pkt) > maxDatagramSize {
			t.Fatalf("packet %d is %d bytes, want <= %d", i, len(pkt), maxDatagramSize)
		}
		if !bytes.HasPrefix(pkt, header) {
			t.Fatalf("packet %d has wrong header: %x", i, pkt)
		}
		body := pkt[len(header):]
		if i == len(pkts)-1 {
			if !bytes.HasSuffix(body, eot) {
				t.Fatalf("final packet missing EOT: %x", body)
			}
			body = body[:len(body)-len(eot)]
		} else if bytes.Contains(body, eot) {
			t.Fatalf("non-final packet %d has EOT", i)
		}
		if len(body)%7 != 0 {
			t.Fatalf("packet %d body length %d not multiple of 7", i, len(body))
		}
		for off := 0; off < len(body); off += 7 {
			if body[off] != '\\' {
				t.Fatalf("entry separator = %x, want backslash", body[off])
			}
			entry := make([]byte, 7)
			copy(entry, body[off:off+7])
			lined = append(lined, entry)
		}
	}
	return lined
}

func TestBuildGetServersSingleAndByteLayout(t *testing.T) {
	addr := ServerAddr{IP: [4]byte{203, 0, 113, 7}, Port: 0x0c04}
	pkts := buildGetServersPackets([]ServerAddr{addr})
	if len(pkts) != 1 {
		t.Fatalf("packets = %d, want 1", len(pkts))
	}
	entries := parseGetServersReply(t, pkts)
	if len(entries) != 1 {
		t.Fatalf("entries = %d, want 1", len(entries))
	}
	wantEntry := []byte{'\\', 203, 0, 113, 7, 0x0c, 0x04}
	if !bytes.Equal(entries[0], wantEntry) {
		t.Fatalf("entry bytes = %x, want %x", entries[0], wantEntry)
	}
}

func TestBuildGetServersPaginationSortAndEOT(t *testing.T) {
	var addrs []ServerAddr
	for i := 0; i < 400; i++ {
		ip := [4]byte{10, byte(i / 250), byte(i % 250), byte(7)}
		port := uint16(1000 + (400-i)%17)
		if i%2 == 0 {
			port = uint16(3000 + i)
		}
		addrs = append(addrs, ServerAddr{IP: ip, Port: port})
	}
	pkts := buildGetServersPackets(addrs)
	if len(pkts) < 2 {
		t.Fatalf("expected pagination, got %d packets", len(pkts))
	}
	entries := parseGetServersReply(t, pkts)
	if len(entries) != len(addrs) {
		t.Fatalf("entries = %d, want %d", len(entries), len(addrs))
	}
	// Decode reply and verify deterministic IP/port sort.
	var decoded []ServerAddr
	for _, e := range entries {
		if len(e) != 7 || e[0] != '\\' {
			t.Fatalf("bad entry %x", e)
		}
		decoded = append(decoded, ServerAddr{
			IP:   [4]byte{e[1], e[2], e[3], e[4]},
			Port: binary.BigEndian.Uint16(e[5:7]),
		})
	}
	for i := 1; i < len(decoded); i++ {
		if decoded[i].less(decoded[i-1]) {
			t.Fatalf("entries not sorted at %d: %v then %v", i, decoded[i-1], decoded[i])
		}
	}
	again := buildGetServersPackets(addrs)
	if len(again) != len(pkts) {
		t.Fatalf("deterministic pagination changed packet count")
	}
	for i := range pkts {
		if !bytes.Equal(pkts[i], again[i]) {
			t.Fatalf("packet %d not deterministic", i)
		}
	}
}

func TestBuildGetServersExactPageBoundary(t *testing.T) {
	headerLen := 4 + len("getserversResponse\n")
	eotLen := 7
	perPage := (maxDatagramSize - headerLen - eotLen) / 7
	for _, n := range []int{perPage - 1, perPage, perPage + 1, perPage*2 + 1} {
		addrs := make([]ServerAddr, n)
		for i := range addrs {
			addrs[i] = ServerAddr{IP: [4]byte{192, 0, 2, byte(i % 250)}, Port: uint16(4000 + i)}
		}
		pkts := buildGetServersPackets(addrs)
		entries := parseGetServersReply(t, pkts)
		if len(entries) != n {
			t.Fatalf("n=%d: entries=%d", n, len(entries))
		}
		if len(pkts) != (n+perPage-1)/perPage {
			t.Fatalf("n=%d: packets=%d, want %d", n, len(pkts), (n+perPage-1)/perPage)
		}
	}
}

func TestFixedInfoStringRoundTrip(t *testing.T) {
	info := ServerInfo{Hostname: "H", MapName: "M", GameType: "zom", Clients: 2, MaxClients: 10, Password: true, Protocol: 1044}
	pkt := fixedInfoString("ch123", info)
	got, err := parseInfoResponse(pkt, "ch123")
	if err != nil {
		t.Fatalf("parse fixedInfoString: %v", err)
	}
	if got != info {
		t.Fatalf("round trip = %+v, want %+v", got, info)
	}
	if _, err := parseInfoResponse(fixedInfoString(strconv.Itoa(5), info), "5"); err != nil {
		t.Fatalf("numeric challenge parse: %v", err)
	}
}

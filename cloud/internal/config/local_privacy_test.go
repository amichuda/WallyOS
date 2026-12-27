package config

import (
	"os"
	"path/filepath"
	"testing"
)

func TestLocalWirePod(t *testing.T) {
	for _, tc := range []struct {
		host string
		port string
		want bool
	}{
		{"escapepod.local", "443", true},
		{"escapepod.local", "8084", true},
		{"10.1.2.3", "443", true},
		{"172.31.5.6", "9443", true},
		{"192.168.5.6", "443", true},
		{"172.32.5.6", "443", false},
		{"192.168.5.6", "0", false},
		{"192.168.5.6", "65536", false},
		{"192.168.5.6", "443/path", false},
		{"192.168.5.6.example.org", "443", false},
		{"escapepod.local.example.org", "443", false},
		{"203.0.113.5", "443", false},
		{"[::1]", "443", false},
	} {
		endpoint := tc.host + ":" + tc.port
		u := URLs{Chipper: endpoint, JDocs: endpoint, Token: endpoint, Check: tc.host + "/ok"}
		if u.localOnly() != tc.want {
			t.Errorf("unexpected decision for %s", endpoint)
		}
	}
}

func TestNoSecondaryEndpoints(t *testing.T) {
	remote := "example.org:443"
	for _, change := range []func(*URLs){
		func(u *URLs) { u.OffboardVision = &remote },
		func(u *URLs) { u.JDocs = remote },
		func(u *URLs) { u.Token = remote },
		func(u *URLs) { u.Check = "example.org/ok" },
	} {
		u := DefaultURLs
		change(&u)
		if u.localOnly() {
			t.Error("accepted a secondary destination")
		}
	}
}

func TestInvalidOverrideDoesNotFallBack(t *testing.T) {
	root := t.TempDir()
	t.Setenv("VIC_FS_ROOT", root)
	write := func(path, data string) {
		name := filepath.Join(root, path)
		if err := os.MkdirAll(filepath.Dir(name), 0700); err != nil {
			t.Fatal(err)
		}
		if err := os.WriteFile(name, []byte(data), 0600); err != nil {
			t.Fatal(err)
		}
	}
	write(defaultFilename, `{"chipper":"escapepod.local:443","jdocs":"escapepod.local:443","tms":"escapepod.local:443","check":"escapepod.local/ok"}`)
	if _, err := LoadURLs(""); err != nil {
		t.Fatal(err)
	}
	for _, invalid := range []string{"{", "{}", `{"chipper":"example.org:443"}`} {
		write(wirepodFilename, invalid)
		if _, err := LoadURLs(""); err == nil {
			t.Error("invalid override accepted")
		}
	}
}

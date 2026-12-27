package config

import (
	"encoding/json"
	"errors"
	"io/ioutil"
	"net"
	"net/netip"
	"os"
	"strconv"

	"github.com/digital-dream-labs/vector-cloud/internal/fsroot"
)

// URLs represents a set of URLs where Anki's cloud services can be reached
type URLs struct {
	JDocs          string  `json:"jdocs"`
	Token          string  `json:"tms"`
	Chipper        string  `json:"chipper"`
	Check          string  `json:"check"`
	AppKey         string  `json:"appkey"`
	OffboardVision *string `json:"offboard_vision,omitempty"`
}

// DefaultURLs provides a default, hard-coded configuration that can be used
// if an expected configuration is not found on disk. WallyOS: wire-pod's escape-pod
// defaults (what wire-pod writes into server_config.json in escape-pod mode).
var DefaultURLs = URLs{
	JDocs:   "escapepod.local:443",
	Token:   "escapepod.local:443",
	Chipper: "escapepod.local:443",
	Check:   "escapepod.local/ok",
	AppKey:  "",
}

// Env represents the URLs associated with the most recent successful call to
// SetGlobal. Before this, it has the same values as DefaultURLs.
var Env = DefaultURLs

// SetGlobal sets the public Env variable to the URLs in the given filename. If the given
// filename is blank, a known hardcoded location for server_config.json on the robot is used.
func SetGlobal(filename string) error {
	urls, err := LoadURLs(filename)
	if err != nil {
		return err
	}
	Env = *urls
	return nil
}

var defaultFilename = "/anki/data/assets/cozmo_resources/config/server_config.json"
var wirepodFilename = "/data/data/server_config.json"

// LoadURLs attempts to load a URL config from the given filename. If the given filename
// is blank, a known hardcoded location for server_config.json on the robot is used.
func LoadURLs(filename string) (*URLs, error) {
	if filename == "" {
		if _, err := os.Stat(fsroot.RobotPath(wirepodFilename)); os.IsNotExist(err) {
			filename = fsroot.RobotPath(defaultFilename)
		} else {
			filename = fsroot.RobotPath(wirepodFilename)
		}
	}
	buf, err := ioutil.ReadFile(filename)
	if err != nil {
		return nil, err
	}
	var urls URLs
	if err := json.Unmarshal(buf, &urls); err != nil {
		return nil, err
	}
	if !urls.localOnly() {
		return nil, errors.New("expected one local Wire-Pod host and no offboard vision")
	}
	return &urls, nil
}

// Match the two layouts produced by Wire-Pod setup. This is a configuration
// check, not a substitute for network isolation or authentication.
func (u URLs) localOnly() bool {
	host, port, err := net.SplitHostPort(u.Chipper)
	if err != nil || u.Chipper != host+":"+port {
		return false
	}
	n, err := strconv.ParseUint(port, 10, 16)
	if err != nil || n == 0 {
		return false
	}
	if host != "escapepod.local" {
		ip, err := netip.ParseAddr(host)
		if err != nil || !ip.Is4() || !ip.IsPrivate() {
			return false
		}
	}
	return u.Token == u.Chipper && u.JDocs == u.Chipper &&
		(u.Check == host+"/ok" || u.Check == host+"/ok:80") &&
		(u.OffboardVision == nil || *u.OffboardVision == "")
}

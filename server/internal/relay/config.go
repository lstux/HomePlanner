// Package relay is the HomePlanner relay: a household's central connects out to it (long polling)
// and phones away from home reach the central's API through it, over HTTPS.
package relay

import (
	"encoding/json"
	"fmt"
	"os"
)

// Config is read from a JSON file (see packaging/relay.json).
type Config struct {
	Listen         string     `json:"listen"`
	AllowedOrigins []string   `json:"allowed_origins"`
	BehindProxy    bool       `json:"behind_proxy"` // trust X-Real-IP set by nginx
	PollSeconds    int        `json:"poll_seconds"`
	RequestSeconds int        `json:"request_seconds"`
	RatePerMinute  int        `json:"rate_per_minute"` // per client address
	Auth           AuthConfig `json:"auth"`
}

// AuthConfig selects how a central proves it belongs to a household.
type AuthConfig struct {
	Type       string `json:"type"` // "file" or "pocketbase"
	Path       string `json:"path"` // file: households file
	URL        string `json:"url"`  // pocketbase: base URL
	Collection string `json:"collection"`
}

func (c *Config) defaults() {
	if c.Listen == "" {
		c.Listen = "127.0.0.1:8480"
	}
	if c.PollSeconds <= 0 {
		c.PollSeconds = 25
	}
	if c.RequestSeconds <= 0 {
		c.RequestSeconds = 20
	}
	if c.RatePerMinute <= 0 {
		c.RatePerMinute = 120
	}
	if c.Auth.Type == "" {
		c.Auth.Type = "file"
	}
	if c.Auth.Collection == "" {
		c.Auth.Collection = "households"
	}
}

// LoadConfig reads and validates the configuration file.
func LoadConfig(path string) (Config, error) {
	var c Config
	data, err := os.ReadFile(path)
	if err != nil {
		return c, err
	}
	if err := json.Unmarshal(data, &c); err != nil {
		return c, fmt.Errorf("%s : %w", path, err)
	}
	c.defaults()
	switch c.Auth.Type {
	case "file":
		if c.Auth.Path == "" {
			return c, fmt.Errorf("auth.path est obligatoire avec auth.type=file")
		}
	case "pocketbase":
		if c.Auth.URL == "" {
			return c, fmt.Errorf("auth.url est obligatoire avec auth.type=pocketbase")
		}
	default:
		return c, fmt.Errorf("auth.type inconnu : %q", c.Auth.Type)
	}
	return c, nil
}

// NewAuthenticator builds the authenticator described by the configuration.
func NewAuthenticator(c AuthConfig) Authenticator {
	if c.Type == "pocketbase" {
		return NewPocketBaseAuth(c.URL, c.Collection)
	}
	return NewFileAuth(c.Path)
}

package relay

import (
	"bytes"
	"crypto/rand"
	"crypto/sha256"
	"crypto/subtle"
	"encoding/base64"
	"encoding/hex"
	"encoding/json"
	"errors"
	"net/http"
	"os"
	"regexp"
	"sort"
	"strings"
	"sync"
	"time"
)

// Authenticator checks the credentials a central presents for its household.
type Authenticator interface {
	Authenticate(household, secret string) bool
}

var idPattern = regexp.MustCompile(`^[a-z0-9][a-z0-9_-]{1,31}$`)

// ValidID tells whether s can be a household identifier (it appears in URLs).
func ValidID(s string) bool { return idPattern.MatchString(s) }

// ---- file backend -------------------------------------------------------------------------

type householdsFile struct {
	Households map[string]string `json:"households"` // id -> hex sha256 of the secret
}

// FileAuth keeps households in a JSON file (only a hash of each secret is stored).
type FileAuth struct {
	path   string
	mu     sync.Mutex
	loaded time.Time
	size   int64
	hashes map[string]string
}

func NewFileAuth(path string) *FileAuth { return &FileAuth{path: path} }

func readHouseholds(path string) (householdsFile, error) {
	f := householdsFile{Households: map[string]string{}}
	data, err := os.ReadFile(path)
	if errors.Is(err, os.ErrNotExist) {
		return f, nil
	}
	if err != nil {
		return f, err
	}
	if err := json.Unmarshal(data, &f); err != nil {
		return f, err
	}
	if f.Households == nil {
		f.Households = map[string]string{}
	}
	return f, nil
}

func writeHouseholds(path string, f householdsFile) error {
	data, err := json.MarshalIndent(f, "", "  ")
	if err != nil {
		return err
	}
	tmp := path + ".tmp"
	if err := os.WriteFile(tmp, append(data, '\n'), 0o600); err != nil {
		return err
	}
	return os.Rename(tmp, path)
}

func hashSecret(secret string) string {
	sum := sha256.Sum256([]byte(secret))
	return hex.EncodeToString(sum[:])
}

func (a *FileAuth) Authenticate(household, secret string) bool {
	a.mu.Lock()
	defer a.mu.Unlock()
	if info, err := os.Stat(a.path); err == nil && (info.ModTime() != a.loaded || info.Size() != a.size) {
		if f, err := readHouseholds(a.path); err == nil {
			a.hashes, a.loaded, a.size = f.Households, info.ModTime(), info.Size()
		}
	}
	want, ok := a.hashes[household]
	got := hashSecret(secret)
	if !ok {
		want = strings.Repeat("0", len(got)) // same work whether the household exists or not
	}
	return subtle.ConstantTimeCompare([]byte(want), []byte(got)) == 1 && ok
}

func newSecret() (string, error) {
	b := make([]byte, 24)
	if _, err := rand.Read(b); err != nil {
		return "", err
	}
	return base64.RawURLEncoding.EncodeToString(b), nil
}

// AddHousehold creates a household and returns its secret (shown once). With reset, replaces the secret of an existing one.
func AddHousehold(path, id string, reset bool) (string, error) {
	if !ValidID(id) {
		return "", errors.New("identifiant invalide : 2 à 32 caractères, minuscules, chiffres, - et _")
	}
	f, err := readHouseholds(path)
	if err != nil {
		return "", err
	}
	if _, exists := f.Households[id]; exists != reset {
		if exists {
			return "", errors.New("ce foyer existe déjà (utiliser « household reset »)")
		}
		return "", errors.New("ce foyer n'existe pas")
	}
	secret, err := newSecret()
	if err != nil {
		return "", err
	}
	f.Households[id] = hashSecret(secret)
	return secret, writeHouseholds(path, f)
}

// RemoveHousehold deletes a household.
func RemoveHousehold(path, id string) error {
	f, err := readHouseholds(path)
	if err != nil {
		return err
	}
	if _, ok := f.Households[id]; !ok {
		return errors.New("ce foyer n'existe pas")
	}
	delete(f.Households, id)
	return writeHouseholds(path, f)
}

// ListHouseholds returns the identifiers, sorted.
func ListHouseholds(path string) ([]string, error) {
	f, err := readHouseholds(path)
	if err != nil {
		return nil, err
	}
	ids := make([]string, 0, len(f.Households))
	for id := range f.Households {
		ids = append(ids, id)
	}
	sort.Strings(ids)
	return ids, nil
}

// ---- PocketBase backend -------------------------------------------------------------------

// PocketBaseAuth checks credentials against an auth collection of a PocketBase server
// (identity = household identifier, password = household secret). Successes are cached for a few minutes.
type PocketBaseAuth struct {
	url, collection string
	client          *http.Client
	mu              sync.Mutex
	ok              map[string]time.Time
}

func NewPocketBaseAuth(url, collection string) *PocketBaseAuth {
	return &PocketBaseAuth{url: strings.TrimRight(url, "/"), collection: collection, client: &http.Client{Timeout: 5 * time.Second}, ok: map[string]time.Time{}}
}

func (p *PocketBaseAuth) Authenticate(household, secret string) bool {
	key := hashSecret(household + "\x00" + secret)
	p.mu.Lock()
	until, hit := p.ok[key]
	p.mu.Unlock()
	if hit && time.Now().Before(until) {
		return true
	}
	body, _ := json.Marshal(map[string]string{"identity": household, "password": secret})
	resp, err := p.client.Post(p.url+"/api/collections/"+p.collection+"/auth-with-password", "application/json", bytes.NewReader(body))
	if err != nil {
		return false
	}
	resp.Body.Close()
	if resp.StatusCode != http.StatusOK {
		return false
	}
	p.mu.Lock()
	for k, t := range p.ok {
		if time.Now().After(t) {
			delete(p.ok, k)
		}
	}
	p.ok[key] = time.Now().Add(5 * time.Minute)
	p.mu.Unlock()
	return true
}

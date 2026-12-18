package relay

import (
	"encoding/json"
	"io"
	"net/http"
	"net/http/httptest"
	"path/filepath"
	"strings"
	"sync/atomic"
	"testing"
	"time"
)

type fixedAuth map[string]string

func (f fixedAuth) Authenticate(id, secret string) bool { v, ok := f[id]; return ok && v == secret }

func testServer(t *testing.T) (*httptest.Server, Config) {
	t.Helper()
	cfg := Config{PollSeconds: 1, RequestSeconds: 2, RatePerMinute: 1000, AllowedOrigins: []string{"https://lstux.github.io"}}
	cfg.defaults()
	ts := httptest.NewServer(NewServer(cfg, fixedAuth{"dupont": "s3cret"}).Handler())
	t.Cleanup(ts.Close)
	return ts, cfg
}

// try never fails the test (usable from goroutines): code -1 on a transport error.
func try(method, url string, body string, mutate func(*http.Request)) (int, string, http.Header) {
	req, _ := http.NewRequest(method, url, strings.NewReader(body))
	if mutate != nil {
		mutate(req)
	}
	resp, err := http.DefaultClient.Do(req)
	if err != nil {
		return -1, err.Error(), nil
	}
	defer resp.Body.Close()
	data, _ := io.ReadAll(resp.Body)
	return resp.StatusCode, string(data), resp.Header
}

func do(t *testing.T, method, url string, body string, mutate func(*http.Request)) (int, string, http.Header) {
	t.Helper()
	code, data, hdr := try(method, url, body, mutate)
	if code == -1 {
		t.Fatal(data)
	}
	return code, data, hdr
}

func central(req *http.Request) { req.SetBasicAuth("dupont", "s3cret") }

// fakeCentral polls and answers every request with the status/body given by handler.
func fakeCentral(t *testing.T, base string, handler func(request) reply) (stop func()) {
	t.Helper()
	var quit atomic.Bool
	done := make(chan struct{})
	go func() {
		defer close(done)
		for !quit.Load() {
			code, body, _ := try("GET", base+"/relay/v1/poll", "", central)
			if code != 200 {
				continue
			}
			var rq request
			if err := json.Unmarshal([]byte(body), &rq); err != nil {
				t.Error(err)
				return
			}
			rep, _ := json.Marshal(handler(rq))
			try("POST", base+"/relay/v1/reply/"+rq.ID, string(rep), central)
		}
	}()
	return func() { quit.Store(true); <-done }
}

func TestPhoneReachesCentral(t *testing.T) {
	ts, _ := testServer(t)
	stop := fakeCentral(t, ts.URL, func(rq request) reply {
		return reply{Status: 200, ContentType: "application/json", Body: `{"got":"` + rq.Method + " " + rq.Path + " key=" + rq.Key + " body=" + rq.Body + `"}`}
	})
	defer stop()
	time.Sleep(100 * time.Millisecond)
	code, body, hdr := do(t, "POST", ts.URL+"/h/dupont/api/v1/sync/push", `{"x":1}`, func(r *http.Request) {
		r.Header.Set("X-HomePlanner-Key", "abc")
		r.Header.Set("Origin", "https://lstux.github.io")
	})
	if code != 200 || !strings.Contains(body, `POST /api/v1/sync/push key=abc body={"x":1}`) {
		t.Fatalf("%d %s", code, body)
	}
	if hdr.Get("Access-Control-Allow-Origin") != "https://lstux.github.io" {
		t.Fatal("CORS manquant")
	}
	code, body, _ = do(t, "GET", ts.URL+"/h/dupont/api/v1/sync/snapshot?types=list:shopping,config", "", nil)
	if code != 200 || !strings.Contains(body, "types=list:shopping,config") {
		t.Fatalf("snapshot : %d %s", code, body)
	}
}

func TestCentralStatusIsForwarded(t *testing.T) {
	ts, _ := testServer(t)
	stop := fakeCentral(t, ts.URL, func(request) reply { return reply{Status: 403, Body: `{"error":"forbidden"}`} })
	defer stop()
	time.Sleep(100 * time.Millisecond)
	code, body, _ := do(t, "GET", ts.URL+"/h/dupont/api/v1/devices", "", nil)
	if code != 403 || !strings.Contains(body, "forbidden") {
		t.Fatalf("%d %s", code, body)
	}
}

func TestOfflineCentral(t *testing.T) {
	ts, _ := testServer(t)
	code, body, _ := do(t, "GET", ts.URL+"/h/dupont/api/v1/health", "", nil)
	if code != 503 || !strings.Contains(body, "centrale_hors_ligne") {
		t.Fatalf("%d %s", code, body)
	}
	code, _, _ = do(t, "GET", ts.URL+"/h/inconnu/api/v1/health", "", nil)
	if code != 503 {
		t.Fatalf("foyer inconnu : %d", code)
	}
}

func TestSlowCentralTimesOut(t *testing.T) {
	ts, _ := testServer(t)
	go try("GET", ts.URL+"/relay/v1/poll", "", central) // online, but never answers
	time.Sleep(100 * time.Millisecond)
	start := time.Now()
	code, body, _ := do(t, "GET", ts.URL+"/h/dupont/api/v1/health", "", nil)
	if code != 504 || !strings.Contains(body, "centrale_trop_lente") || time.Since(start) < time.Second {
		t.Fatalf("%d %s", code, body)
	}
}

func TestOnlyListedPathsAreRelayed(t *testing.T) {
	ts, _ := testServer(t)
	stop := fakeCentral(t, ts.URL, func(request) reply { return reply{Status: 200, Body: "{}"} })
	defer stop()
	time.Sleep(100 * time.Millisecond)
	for _, c := range []struct{ method, path string }{
		{"POST", "/api/v1/pairing/request"}, {"POST", "/api/v1/pairing/claim"}, {"POST", "/api/v1/ota"}, {"POST", "/api/v1/update"},
		{"POST", "/api/v1/devices/join"}, {"GET", "/api/v1/sync/push"}, {"GET", "/api/v1/../ota"}, {"GET", "/api/v1/sync/snapshot?a=b%20c"}, {"GET", "/"},
		{"GET", "/api/v1/messages/read"}, {"POST", "/api/v1/messages/purge"},
	} {
		if code, _, _ := do(t, c.method, ts.URL+"/h/dupont"+c.path, "", nil); code != 404 {
			t.Errorf("%s %s : %d, attendu 404", c.method, c.path, code)
		}
	}
	if code, _, _ := do(t, "GET", ts.URL+"/h/dupont/api/v1/health", "", nil); code != 200 {
		t.Errorf("health : %d", code)
	}
	// Messagerie (ADR-011) : lecture, envoi, suppression, accusé de lecture.
	for _, c := range []struct{ method, path string }{
		{"GET", "/api/v1/messages?since=4"}, {"POST", "/api/v1/messages"}, {"POST", "/api/v1/messages/delete"}, {"POST", "/api/v1/messages/read"},
	} {
		if code, body, _ := do(t, c.method, ts.URL+"/h/dupont"+c.path, "{}", nil); code != 200 {
			t.Errorf("%s %s : %d %s", c.method, c.path, code, body)
		}
	}
}

func TestCentralAuthentication(t *testing.T) {
	ts, _ := testServer(t)
	for _, c := range []func(*http.Request){nil, func(r *http.Request) { r.SetBasicAuth("dupont", "faux") }, func(r *http.Request) { r.SetBasicAuth("autre", "s3cret") }} {
		if code, _, _ := do(t, "GET", ts.URL+"/relay/v1/poll", "", c); code != 401 {
			t.Fatalf("poll sans bons identifiants : %d", code)
		}
	}
	if code, _, _ := do(t, "POST", ts.URL+"/relay/v1/reply/abc", `{"status":200}`, nil); code != 401 {
		t.Fatalf("reply sans identifiants : %d", code)
	}
	if code, _, _ := do(t, "POST", ts.URL+"/relay/v1/reply/abc", `{"status":200}`, central); code != 404 {
		t.Fatalf("reply inconnue : %d", code)
	}
	if code, _, _ := do(t, "POST", ts.URL+"/relay/v1/reply/abc", `pas du json`, central); code != 400 {
		t.Fatalf("reply invalide : %d", code)
	}
}

func TestFailedSignInsAreLimited(t *testing.T) {
	ts, _ := testServer(t)
	last := 0
	for i := 0; i < 14; i++ {
		last, _, _ = do(t, "GET", ts.URL+"/relay/v1/poll", "", func(r *http.Request) { r.SetBasicAuth("dupont", "faux") })
	}
	if last != 429 {
		t.Fatalf("après 14 échecs : %d", last)
	}
}

func TestPreflightAndBodyLimit(t *testing.T) {
	ts, _ := testServer(t)
	code, _, hdr := do(t, "OPTIONS", ts.URL+"/h/dupont/api/v1/sync/push", "", func(r *http.Request) { r.Header.Set("Origin", "https://lstux.github.io") })
	if code != 204 || !strings.Contains(hdr.Get("Access-Control-Allow-Headers"), "X-HomePlanner-Key") {
		t.Fatalf("préambule : %d %v", code, hdr)
	}
	_, _, hdr = do(t, "OPTIONS", ts.URL+"/h/dupont/api/v1/sync/push", "", func(r *http.Request) { r.Header.Set("Origin", "https://mal.example") })
	if hdr.Get("Access-Control-Allow-Origin") != "" {
		t.Fatal("origine non autorisée acceptée")
	}
	if code, _, _ := do(t, "POST", ts.URL+"/h/dupont/api/v1/sync/push", strings.Repeat("x", maxRequestBody+10), nil); code != 413 {
		t.Fatalf("corps trop gros : %d", code)
	}
}

func TestPhoneRateLimit(t *testing.T) {
	cfg := Config{RatePerMinute: 3}
	cfg.defaults()
	ts := httptest.NewServer(NewServer(cfg, fixedAuth{}).Handler())
	defer ts.Close()
	codes := []int{}
	for i := 0; i < 5; i++ {
		c, _, _ := do(t, "GET", ts.URL+"/h/dupont/api/v1/health", "", nil)
		codes = append(codes, c)
	}
	if codes[3] != 429 || codes[0] != 503 {
		t.Fatalf("%v", codes)
	}
}

func TestFileAuthAndCommands(t *testing.T) {
	path := filepath.Join(t.TempDir(), "households.json")
	secret, err := AddHousehold(path, "martin", false)
	if err != nil || secret == "" {
		t.Fatal(err)
	}
	a := NewFileAuth(path)
	if !a.Authenticate("martin", secret) || a.Authenticate("martin", "faux") || a.Authenticate("autre", secret) {
		t.Fatal("authentification fichier")
	}
	if _, err := AddHousehold(path, "martin", false); err == nil {
		t.Fatal("doublon accepté")
	}
	if _, err := AddHousehold(path, "Bad ID", false); err == nil {
		t.Fatal("identifiant invalide accepté")
	}
	time.Sleep(10 * time.Millisecond)
	secret2, err := AddHousehold(path, "martin", true)
	if err != nil || secret2 == secret {
		t.Fatal(err)
	}
	if a.Authenticate("martin", secret) || !a.Authenticate("martin", secret2) {
		t.Fatal("le secret n'a pas été remplacé")
	}
	if ids, _ := ListHouseholds(path); len(ids) != 1 || ids[0] != "martin" {
		t.Fatal(ids)
	}
	time.Sleep(10 * time.Millisecond)
	if err := RemoveHousehold(path, "martin"); err != nil || a.Authenticate("martin", secret2) {
		t.Fatal("suppression")
	}
}

func TestPocketBaseAuth(t *testing.T) {
	var calls atomic.Int32
	pb := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		calls.Add(1)
		var in map[string]string
		json.NewDecoder(r.Body).Decode(&in)
		if r.URL.Path != "/api/collections/households/auth-with-password" || in["identity"] != "dupont" || in["password"] != "s3cret" {
			w.WriteHeader(400)
			return
		}
		w.Write([]byte(`{"token":"x"}`))
	}))
	defer pb.Close()
	a := NewPocketBaseAuth(pb.URL+"/", "households")
	if !a.Authenticate("dupont", "s3cret") || !a.Authenticate("dupont", "s3cret") || calls.Load() != 1 {
		t.Fatalf("succès non mis en cache (%d appels)", calls.Load())
	}
	if a.Authenticate("dupont", "faux") || a.Authenticate("autre", "s3cret") {
		t.Fatal("mauvais identifiants acceptés")
	}
	if NewPocketBaseAuth("http://127.0.0.1:1", "households").Authenticate("a", "b") {
		t.Fatal("serveur injoignable : doit refuser")
	}
}

func TestConfig(t *testing.T) {
	dir := t.TempDir()
	write := func(s string) string {
		p := filepath.Join(dir, "c.json")
		if err := writeFile(p, s); err != nil {
			t.Fatal(err)
		}
		return p
	}
	c, err := LoadConfig(write(`{"auth":{"type":"file","path":"/x"}}`))
	if err != nil || c.Listen != "127.0.0.1:8480" || c.PollSeconds != 25 {
		t.Fatal(c, err)
	}
	for _, bad := range []string{`{"auth":{"type":"file"}}`, `{"auth":{"type":"pocketbase"}}`, `{"auth":{"type":"autre"}}`, `pas du json`} {
		if _, err := LoadConfig(write(bad)); err == nil {
			t.Errorf("configuration invalide acceptée : %s", bad)
		}
	}
}

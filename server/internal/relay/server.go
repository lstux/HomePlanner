package relay

import (
	"crypto/rand"
	"encoding/hex"
	"encoding/json"
	"io"
	"log"
	"net"
	"net/http"
	"regexp"
	"strings"
	"sync"
	"time"
)

// What a phone may ask of a central through the relay. Pairing (/api/v1/pairing/*), firmware (/ota, /update)
// and peer admission are deliberately absent: they only work at home.
var allowed = []struct {
	method string
	path   *regexp.Regexp
}{
	{"GET", regexp.MustCompile(`^/api/v1/health$`)},
	{"GET", regexp.MustCompile(`^/api/v1/sync/snapshot$`)},
	{"POST", regexp.MustCompile(`^/api/v1/sync/push$`)},
	{"GET", regexp.MustCompile(`^/api/v1/devices$`)},
	{"POST", regexp.MustCompile(`^/api/v1/devices/(identify|validate|admin|revoke)$`)},
	{"GET", regexp.MustCompile(`^/api/v1/messages$`)},
	{"POST", regexp.MustCompile(`^/api/v1/messages(/delete|/read)?$`)},
}

var queryPattern = regexp.MustCompile(`^[A-Za-z0-9_:,=&.-]{0,256}$`)

const (
	maxRequestBody = 16 << 10
	maxReplyBody   = 256 << 10
	queueDepth     = 32
)

// request is what the central receives from its long poll.
type request struct {
	ID     string `json:"id"`
	Method string `json:"method"`
	Path   string `json:"path"` // with the query string
	Key    string `json:"key,omitempty"`
	Body   string `json:"body,omitempty"`
}

// reply is what the central posts back.
type reply struct {
	Status      int    `json:"status"`
	ContentType string `json:"content_type"`
	Body        string `json:"body"`
}

type pending struct {
	req   request
	reply chan reply
}

type household struct {
	queue chan *pending

	mu       sync.Mutex
	waiting  map[string]*pending
	lastPoll time.Time
}

// Server is the relay's HTTP handler.
type Server struct {
	cfg     Config
	auth    Authenticator
	phones  *limiter
	failed  *limiter
	mu      sync.Mutex
	homes   map[string]*household
	origins map[string]bool
}

func NewServer(cfg Config, auth Authenticator) *Server {
	s := &Server{cfg: cfg, auth: auth, phones: newLimiter(cfg.RatePerMinute), failed: newLimiter(10), homes: map[string]*household{}, origins: map[string]bool{}}
	for _, o := range cfg.AllowedOrigins {
		s.origins[o] = true
	}
	return s
}

// Handler returns the routes.
func (s *Server) Handler() http.Handler {
	mux := http.NewServeMux()
	mux.HandleFunc("/healthz", func(w http.ResponseWriter, r *http.Request) { io.WriteString(w, "ok\n") })
	mux.HandleFunc("GET /relay/v1/poll", s.poll)
	mux.HandleFunc("POST /relay/v1/reply/{id}", s.reply)
	mux.HandleFunc("/h/{household}/{rest...}", s.phone)
	return mux
}

func (s *Server) clientAddress(r *http.Request) string {
	if s.cfg.BehindProxy {
		if ip := strings.TrimSpace(r.Header.Get("X-Real-IP")); ip != "" {
			return ip
		}
	}
	host, _, err := net.SplitHostPort(r.RemoteAddr)
	if err != nil {
		return r.RemoteAddr
	}
	return host
}

func writeJSON(w http.ResponseWriter, status int, v any) {
	w.Header().Set("Content-Type", "application/json")
	w.Header().Set("Cache-Control", "no-store")
	w.Header().Set("X-Content-Type-Options", "nosniff")
	w.WriteHeader(status)
	json.NewEncoder(w).Encode(v)
}

func fail(w http.ResponseWriter, status int, code string) {
	writeJSON(w, status, map[string]string{"error": code})
}

// authCentral checks the central's credentials (HTTP Basic: household and secret).
func (s *Server) authCentral(w http.ResponseWriter, r *http.Request) (string, bool) {
	addr := s.clientAddress(r)
	if !s.failed.allow(addr) { // every attempt costs a token that a success gives back below
		fail(w, http.StatusTooManyRequests, "trop_de_tentatives")
		return "", false
	}
	id, secret, ok := r.BasicAuth()
	if !ok || !ValidID(id) || !s.auth.Authenticate(id, secret) {
		fail(w, http.StatusUnauthorized, "identifiants_refuses")
		return "", false
	}
	s.failed.refund(addr)
	return id, true
}

func (s *Server) home(id string, create bool) *household {
	s.mu.Lock()
	defer s.mu.Unlock()
	h := s.homes[id]
	if h == nil && create {
		h = &household{queue: make(chan *pending, queueDepth), waiting: map[string]*pending{}}
		s.homes[id] = h
	}
	return h
}

func (h *household) touch() {
	h.mu.Lock()
	h.lastPoll = time.Now()
	h.mu.Unlock()
}

func (h *household) online(within time.Duration) bool {
	h.mu.Lock()
	defer h.mu.Unlock()
	return time.Since(h.lastPoll) < within
}

// poll: the central asks for work; answers with one request, or 204 after the poll time.
func (s *Server) poll(w http.ResponseWriter, r *http.Request) {
	id, ok := s.authCentral(w, r)
	if !ok {
		return
	}
	h := s.home(id, true)
	h.touch()
	timer := time.NewTimer(time.Duration(s.cfg.PollSeconds) * time.Second)
	defer timer.Stop()
	select {
	case p := <-h.queue:
		h.touch()
		writeJSON(w, http.StatusOK, p.req)
	case <-timer.C:
		w.WriteHeader(http.StatusNoContent)
	case <-r.Context().Done():
	}
}

// reply: the central answers a request it received.
func (s *Server) reply(w http.ResponseWriter, r *http.Request) {
	id, ok := s.authCentral(w, r)
	if !ok {
		return
	}
	var rep reply
	if err := json.NewDecoder(io.LimitReader(r.Body, maxReplyBody)).Decode(&rep); err != nil || rep.Status < 100 || rep.Status > 599 {
		fail(w, http.StatusBadRequest, "reponse_invalide")
		return
	}
	h := s.home(id, false)
	if h == nil {
		fail(w, http.StatusNotFound, "requete_inconnue")
		return
	}
	h.mu.Lock()
	p := h.waiting[r.PathValue("id")]
	delete(h.waiting, r.PathValue("id"))
	h.mu.Unlock()
	if p == nil {
		fail(w, http.StatusNotFound, "requete_inconnue") // the phone gave up
		return
	}
	p.reply <- rep
	w.WriteHeader(http.StatusNoContent)
}

func (s *Server) cors(w http.ResponseWriter, r *http.Request) {
	origin := r.Header.Get("Origin")
	w.Header().Add("Vary", "Origin")
	if origin != "" && s.origins[origin] {
		w.Header().Set("Access-Control-Allow-Origin", origin)
		w.Header().Set("Access-Control-Allow-Headers", "X-HomePlanner-Key, Content-Type")
		w.Header().Set("Access-Control-Allow-Methods", "GET, POST, OPTIONS")
		w.Header().Set("Access-Control-Max-Age", "600")
	}
}

func newRequestID() string {
	b := make([]byte, 8)
	rand.Read(b)
	return hex.EncodeToString(b)
}

// phone: a phone's request for a central's API.
func (s *Server) phone(w http.ResponseWriter, r *http.Request) {
	s.cors(w, r)
	if r.Method == http.MethodOptions {
		w.WriteHeader(http.StatusNoContent)
		return
	}
	if !s.phones.allow(s.clientAddress(r)) {
		fail(w, http.StatusTooManyRequests, "trop_de_requetes")
		return
	}
	path := "/" + r.PathValue("rest")
	okPath := false
	for _, a := range allowed {
		if a.method == r.Method && a.path.MatchString(path) {
			okPath = true
		}
	}
	if !okPath || !queryPattern.MatchString(r.URL.RawQuery) {
		fail(w, http.StatusNotFound, "chemin_non_relaye")
		return
	}
	body, err := io.ReadAll(io.LimitReader(r.Body, maxRequestBody+1))
	if err != nil || len(body) > maxRequestBody {
		fail(w, http.StatusRequestEntityTooLarge, "corps_trop_gros")
		return
	}
	key := r.Header.Get("X-HomePlanner-Key")
	if len(key) > 64 {
		fail(w, http.StatusBadRequest, "jeton_invalide")
		return
	}
	h := s.home(r.PathValue("household"), false)
	if h == nil || !h.online(time.Duration(2*s.cfg.PollSeconds+10)*time.Second) {
		fail(w, http.StatusServiceUnavailable, "centrale_hors_ligne")
		return
	}
	target := path
	if r.URL.RawQuery != "" {
		target += "?" + r.URL.RawQuery
	}
	p := &pending{req: request{ID: newRequestID(), Method: r.Method, Path: target, Key: key, Body: string(body)}, reply: make(chan reply, 1)}
	h.mu.Lock()
	h.waiting[p.req.ID] = p
	h.mu.Unlock()
	forget := func() {
		h.mu.Lock()
		delete(h.waiting, p.req.ID)
		h.mu.Unlock()
	}
	select {
	case h.queue <- p:
	default:
		forget()
		fail(w, http.StatusServiceUnavailable, "centrale_occupee")
		return
	}
	timer := time.NewTimer(time.Duration(s.cfg.RequestSeconds) * time.Second)
	defer timer.Stop()
	select {
	case rep := <-p.reply:
		ct := rep.ContentType
		if ct == "" {
			ct = "application/json"
		}
		w.Header().Set("Content-Type", ct)
		w.Header().Set("Cache-Control", "no-store")
		w.Header().Set("X-Content-Type-Options", "nosniff")
		w.WriteHeader(rep.Status)
		io.WriteString(w, rep.Body)
	case <-timer.C:
		forget()
		log.Printf("foyer %s : pas de réponse à %s %s", r.PathValue("household"), r.Method, path)
		fail(w, http.StatusGatewayTimeout, "centrale_trop_lente")
	case <-r.Context().Done():
		forget()
	}
}

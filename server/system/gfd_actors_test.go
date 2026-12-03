package system

import (
	"context"
	"net/http"
	"net/http/httptest"
	"net/url"
	"strconv"
	"strings"
	"testing"
	"time"
)

func actorEntry(id, kind, name, mobkind string, x, z float64, hp, maxhp int, state, target string, actions ...string) string {
	esc := url.QueryEscape
	parts := []string{
		esc(id), esc(kind), esc(name), esc(mobkind),
		strconv.FormatFloat(x, 'g', -1, 64), "0", strconv.FormatFloat(z, 'g', -1, 64),
		strconv.Itoa(hp), strconv.Itoa(maxhp), esc(state), esc(target),
	}
	escaped := make([]string, len(actions))
	for i, a := range actions {
		escaped[i] = esc(a)
	}
	return strings.Join(append(parts, strings.Join(escaped, "+")), ",")
}

func actorBody(zone int, entries ...string) string {
	return "SVACTORS " + strconv.Itoa(zone) + " 0/1 " + strings.Join(entries, ";") + "\n"
}

func TestParseGFDActors_OneZoneView(t *testing.T) {
	body := actorBody(0,
		actorEntry("mob:worm-1", "mob", "worm", "worm", 10, -2, 40, 50, "idle", "player:hero", "observe", "attack"),
		actorEntry("player:hero", "player", "Goblin, the Bold;+1", "", 10, -1, 90, 90, "idle", "mob:worm-1", "observe", "party_invite"),
	)
	zone, actors, err := ParseGFDActors([]byte(body))
	if err != nil {
		t.Fatalf("ParseGFDActors: %v", err)
	}
	if zone != 0 || len(actors) != 2 {
		t.Fatalf("zone %d with %d actors", zone, len(actors))
	}
	m := actors[0]
	if m.ID != "mob:worm-1" || m.Kind != "mob" || m.MobKind != "worm" || m.X != 10 || m.Z != -2 || m.HP != 40 || m.MaxHP != 50 {
		t.Fatalf("mob = %+v", m)
	}
	if m.Target != "player:hero" || len(m.Actions) != 2 || m.Actions[1] != "attack" {
		t.Fatalf("mob target/actions = %q %v", m.Target, m.Actions)
	}
	h := actors[1]
	if h.Name != "Goblin, the Bold;+1" {
		t.Fatalf("an escaped name did not survive the wire: %q", h.Name)
	}
	if h.Kind != "player" || h.MobKind != "" || len(h.Actions) != 2 || h.Actions[1] != "party_invite" {
		t.Fatalf("hero = %+v", h)
	}
}

func TestParseGFDActors_ChunksAndEmptyView(t *testing.T) {
	e1 := actorEntry("mob:a", "mob", "worm", "worm", 1, 2, 3, 4, "idle", "")
	e2 := actorEntry("mob:b", "mob", "worm", "worm", 5, 6, 7, 8, "chase", "player:hero")
	e3 := actorEntry("mob:c", "mob", "worm", "worm", 9, 10, 11, 12, "burrowed", "")
	body := "SVACTORS 5 0/2 " + e1 + ";" + e2 + "\nSVACTORS 5 1/2 " + e3 + "\n"
	zone, actors, err := ParseGFDActors([]byte(body))
	if err != nil {
		t.Fatalf("ParseGFDActors: %v", err)
	}
	if zone != 5 || len(actors) != 3 || actors[2].ID != "mob:c" {
		t.Fatalf("chunked view = zone %d %+v", zone, actors)
	}

	zone, actors, err = ParseGFDActors([]byte("SVACTORS 5 0/1 \n"))
	if err != nil || zone != 5 || len(actors) != 0 {
		t.Fatalf("empty view = %d %v %v", zone, actors, err)
	}
}

func TestParseGFDActors_Malformed(t *testing.T) {
	short := "SVACTORS 5 0/1 mob:a,mob,worm,worm,1,0,2,3\n"
	for name, body := range map[string]string{
		"empty body":       "",
		"not a view line":  "SVMORS 5 0/1 \n",
		"zone twice":       "SVACTORS 5 0/2 \nSVACTORS 6 1/2 \n",
		"chunk skipped":    "SVACTORS 5 1/2 \n",
		"short entry":      short,
		"chunk count lost": "SVACTORS 5 0/2 \nSVACTORS 5 1/3 \n",
	} {
		if _, _, err := ParseGFDActors([]byte(body)); err == nil {
			t.Errorf("%s: accepted", name)
		}
	}
}

func TestGFDActorFeed_PollsTheLiveViewAndKeepsTheLastGoodOne(t *testing.T) {
	entries := []string{
		actorEntry("mob:worm-1", "mob", "worm", "worm", 10, -2, 40, 50, "idle", "", "observe", "attack"),
	}
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Query().Get("zone") == "0" {
			w.Header().Set("Content-Type", "text/plain")
			w.Write([]byte(actorBody(0, entries...)))
			return
		}
		http.Error(w, "unknown zone", http.StatusNotFound)
	}))
	defer srv.Close()

	feed := NewGFDActorFeed(srv.URL, 0, 0)
	if err := feed.Poll(context.Background()); err != nil {
		t.Fatalf("Poll: %v", err)
	}
	actors, at, err := feed.Actors()
	if err != nil || len(actors) != 1 || actors[0].HP != 40 || at.IsZero() {
		t.Fatalf("first poll = %+v at %v, %v", actors, at, err)
	}

	// The server's next answer is the live one.
	entries = []string{actorEntry("mob:worm-1", "mob", "worm", "worm", 12, -2, 33, 50, "chase", "player:hero", "observe", "attack")}
	if err := feed.Poll(context.Background()); err != nil {
		t.Fatalf("second Poll: %v", err)
	}
	actors, _, _ = feed.Actors()
	if actors[0].HP != 33 || actors[0].State != "chase" || actors[0].Target != "player:hero" {
		t.Fatalf("second poll did not see the live facts: %+v", actors[0])
	}

	// A failed poll keeps the last whole snapshot and reports the error.
	bad := NewGFDActorFeed(srv.URL, 9, 0)
	if err := bad.Poll(context.Background()); err == nil {
		t.Fatal("an unknown zone polled without an error")
	}
	if actors, _, err := bad.Actors(); len(actors) != 0 || err == nil {
		t.Fatalf("a failed first poll = %+v, %v", actors, err)
	}
	feed.URL = "http://127.0.0.1:1" // nothing listens there
	if err := feed.Poll(context.Background()); err == nil {
		t.Fatal("an unreachable server polled without an error")
	}
	actors, _, err = feed.Actors()
	if err == nil || len(actors) != 1 || actors[0].HP != 33 {
		t.Fatalf("a later failure changed the good snapshot: %+v, %v", actors, err)
	}
}

func TestGFDActorFeed_RunStopsWithContext(t *testing.T) {
	hits := 0
	srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		hits++
		w.Write([]byte(actorBody(0)))
	}))
	defer srv.Close()

	ctx, cancel := context.WithCancel(context.Background())
	feed := NewGFDActorFeed(srv.URL, 0, 10*time.Millisecond)
	done := make(chan struct{})
	go func() { feed.Run(ctx); close(done) }()
	time.Sleep(60 * time.Millisecond)
	cancel()
	select {
	case <-done:
	case <-time.After(time.Second):
		t.Fatal("Run did not stop with its context")
	}
	if hits < 2 {
		t.Fatalf("Run polled %d times in 60 ms", hits)
	}
}

package system

// gfd_actors.go -- SHANKPIT's side of the actor transport.
//
// GoblinFoxDragon serves one zone's read-only actor view at
// GET /actors?zone=<n> (its server/actortransport), framed as SVACTORS lines:
//
//	SVACTORS <zone> <i>/<n> <entries>        entries: id,kind,name,mobkind,x,y,z,hp,maxhp,state,target,actions
//
// The lines are the same ones a Hamr World client decodes inside the MUD
// session. This file only reads them: a GFDActorFeed polls the endpoint, keeps
// the newest decoded snapshot, and hands it to SHANKPIT code that wants to know
// what stands in a GFD zone. GFD stays the authority for every position, health,
// state and target; the feed never writes back and never invents an actor.

import (
	"context"
	"errors"
	"fmt"
	"io"
	"net/http"
	"net/url"
	"strconv"
	"strings"
	"sync"
	"time"
)

// GFDActor is one actor as GoblinFoxDragon reported it. Positions are GFD units
// (the view's own frame), not SHANKPIT scene units.
type GFDActor struct {
	ID      string
	Kind    string // "mob" or "player"
	Name    string
	MobKind string
	X, Y, Z float64
	HP      int
	MaxHP   int
	State   string
	Target  string
	Actions []string
}

// GFDActorFeed polls one GFD zone's actor view. It is safe to read while the
// poll loop runs; every reader sees whole snapshots only.
type GFDActorFeed struct {
	URL      string // GFD world API base URL, e.g. http://127.0.0.1:7171
	Zone     int
	Interval time.Duration // 0 = 250ms
	Client   *http.Client  // nil = a client with a 2s timeout

	mu        sync.RWMutex
	actors    []GFDActor
	fetchedAt time.Time
	lastErr   error
}

// NewGFDActorFeed returns a feed for one GFD zone.
func NewGFDActorFeed(baseURL string, zone int, interval time.Duration) *GFDActorFeed {
	return &GFDActorFeed{URL: baseURL, Zone: zone, Interval: interval}
}

// Actors returns the newest snapshot: its actors, when it was fetched, and the
// last poll's error (nil while polls succeed). No snapshot yet means a nil
// slice and a zero time.
func (f *GFDActorFeed) Actors() ([]GFDActor, time.Time, error) {
	f.mu.RLock()
	defer f.mu.RUnlock()
	out := make([]GFDActor, len(f.actors))
	copy(out, f.actors)
	return out, f.fetchedAt, f.lastErr
}

// Poll fetches the zone once and replaces the snapshot on success. A failed
// poll keeps the previous snapshot and records the error, so a reader never
// sees a half-applied world.
func (f *GFDActorFeed) Poll(ctx context.Context) error {
	c := f.Client
	if c == nil {
		c = &http.Client{Timeout: 2 * time.Second}
	}
	u := strings.TrimSuffix(f.URL, "/") + "/actors?zone=" + strconv.Itoa(f.Zone)
	req, err := http.NewRequestWithContext(ctx, http.MethodGet, u, nil)
	if err != nil {
		return f.fail(err)
	}
	resp, err := c.Do(req)
	if err != nil {
		return f.fail(err)
	}
	defer resp.Body.Close()
	if resp.StatusCode != http.StatusOK {
		return f.fail(fmt.Errorf("gfd actors: %s answered %s", u, resp.Status))
	}
	body, err := io.ReadAll(io.LimitReader(resp.Body, 1<<20))
	if err != nil {
		return f.fail(err)
	}
	zone, actors, err := ParseGFDActors(body)
	if err != nil {
		return f.fail(err)
	}
	if zone != f.Zone {
		return f.fail(fmt.Errorf("gfd actors: asked for zone %d, got %d", f.Zone, zone))
	}

	f.mu.Lock()
	f.actors, f.fetchedAt, f.lastErr = actors, time.Now(), nil
	f.mu.Unlock()
	return nil
}

// Run polls until ctx is done.
func (f *GFDActorFeed) Run(ctx context.Context) {
	every := f.Interval
	if every <= 0 {
		every = 250 * time.Millisecond
	}
	t := time.NewTicker(every)
	defer t.Stop()
	_ = f.Poll(ctx)
	for {
		select {
		case <-ctx.Done():
			return
		case <-t.C:
			_ = f.Poll(ctx)
		}
	}
}

func (f *GFDActorFeed) fail(err error) error {
	f.mu.Lock()
	f.lastErr = err
	f.mu.Unlock()
	return err
}

// ParseGFDActors decodes a body of SVACTORS lines (one zone's whole view,
// possibly split across chunks) into actors. It is the reader for GFD's
// server/actor wire form; a malformed body is an error, never a partial list.
func ParseGFDActors(body []byte) (int, []GFDActor, error) {
	lines := strings.Split(strings.TrimSuffix(string(body), "\n"), "\n")
	zone := -1
	var parts []string
	total := 0
	for _, line := range lines {
		if line == "" {
			continue
		}
		rest, ok := strings.CutPrefix(line, "SVACTORS ")
		if !ok {
			return 0, nil, fmt.Errorf("gfd actors: %q is not an SVACTORS line", line)
		}
		sp := strings.IndexByte(rest, ' ')
		if sp < 0 {
			return 0, nil, fmt.Errorf("gfd actors: %q has no zone", line)
		}
		z, err := strconv.Atoi(rest[:sp])
		if err != nil {
			return 0, nil, fmt.Errorf("gfd actors: zone %q: %w", rest[:sp], err)
		}
		if zone < 0 {
			zone = z
		} else if z != zone {
			return 0, nil, fmt.Errorf("gfd actors: chunks of zones %d and %d", zone, z)
		}
		rest = rest[sp+1:]
		sp = strings.IndexByte(rest, ' ')
		if sp < 0 {
			return 0, nil, fmt.Errorf("gfd actors: %q has no chunk counter", line)
		}
		before, after, found := strings.Cut(rest[:sp], "/")
		if !found {
			return 0, nil, fmt.Errorf("gfd actors: chunk counter %q", rest[:sp])
		}
		i, err1 := strconv.Atoi(before)
		n, err2 := strconv.Atoi(after)
		if err1 != nil || err2 != nil || n < 1 || i != len(parts) {
			return 0, nil, fmt.Errorf("gfd actors: chunk %q out of order", rest[:sp])
		}
		if total != 0 && total != n {
			return 0, nil, fmt.Errorf("gfd actors: chunk count changed from %d to %d", total, n)
		}
		total = n
		parts = append(parts, strings.TrimPrefix(rest[sp+1:], " "))
	}
	if zone < 0 {
		return 0, nil, errors.New("gfd actors: empty body")
	}
	if len(parts) != total {
		return 0, nil, fmt.Errorf("gfd actors: %d of %d chunks arrived", len(parts), total)
	}

	text := strings.TrimSpace(strings.Join(parts, ";"))
	if text == "" {
		return zone, nil, nil
	}
	entries := strings.Split(text, ";")
	actors := make([]GFDActor, 0, len(entries))
	for _, entry := range entries {
		a, err := parseGFDActor(entry)
		if err != nil {
			return 0, nil, err
		}
		actors = append(actors, a)
	}
	return zone, actors, nil
}

// parseGFDActor decodes one twelve-field entry of the view.
func parseGFDActor(entry string) (GFDActor, error) {
	fields := strings.Split(entry, ",")
	if len(fields) != 12 {
		return GFDActor{}, fmt.Errorf("gfd actors: entry has %d fields, want 12", len(fields))
	}
	var (
		a   GFDActor
		err error
	)
	unesc := func(s string) string {
		u, e := url.QueryUnescape(s)
		if e != nil {
			err = e
			return ""
		}
		return u
	}
	a.ID = unesc(fields[0])
	a.Kind = unesc(fields[1])
	a.Name = unesc(fields[2])
	a.MobKind = unesc(fields[3])
	if err != nil {
		return GFDActor{}, err
	}
	for _, p := range []struct {
		dst *float64
		s   string
	}{{&a.X, fields[4]}, {&a.Y, fields[5]}, {&a.Z, fields[6]}} {
		if *p.dst, err = strconv.ParseFloat(p.s, 64); err != nil {
			return GFDActor{}, fmt.Errorf("gfd actors: position %q: %w", p.s, err)
		}
	}
	if a.HP, err = strconv.Atoi(fields[7]); err != nil {
		return GFDActor{}, fmt.Errorf("gfd actors: hp %q: %w", fields[7], err)
	}
	if a.MaxHP, err = strconv.Atoi(fields[8]); err != nil {
		return GFDActor{}, fmt.Errorf("gfd actors: max hp %q: %w", fields[8], err)
	}
	a.State = unesc(fields[9])
	a.Target = unesc(fields[10])
	if err != nil {
		return GFDActor{}, err
	}
	if fields[11] != "" {
		for _, action := range strings.Split(fields[11], "+") {
			a.Actions = append(a.Actions, unesc(action))
		}
		if err != nil {
			return GFDActor{}, err
		}
	}
	return a, nil
}

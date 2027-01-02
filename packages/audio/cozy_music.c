/* cozy_music.c -- see cozy_music.h. Numbers, scores and the arithmetic of every sound: PARENA stdlib/shankpit/cozy_music.prn. */
#include "cozy_music.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int cz_pieces(void); char *cz_title(int); int cz_bpm(int); int cz_bar(int); int cz_swing(int); int cz_room(int, int); char *cz_form(int); char *cz_chords(int, int); char *cz_tune(int, int);
int cz_who(int, int, int); char *cz_pat(int, int, int); int cz_loud(int, int); int cz_note(char *, int); int cz_steps(char *, int); int cz_next(char *, int); int cz_next_bar(char *, int);
int cz_root(char *, int); int cz_low(char *, int); int cz_tone(char *, int, int); int cz_kind(int); int cz_gain(int); int cz_pan(int); int cz_send(int); int cz_touch(int, int); int cz_home(int); int cz_master(int); int cz_chair(int, int); int cz_solo(int); int cz_wants(int, int, int); int cz_instead(int, int); int cz_stay_s(int); int cz_rest_s(void); int cz_volume(void);
double cz_mode_ratio(int, int); double cz_mode_level(int, int, double, double); double cz_mode_ring(int, int, double); double cz_string(int, int, double, double); double cz_blown(int, int);
int cz_drum(int, int); double cz_drum_mode(int, int, int);
double ac_mode_b(double, double, double); double ac_mode_c(double, double); double ac_mode_start(double, double); double ac_loop_gain(double, double); double ac_loop_soft(double, double);
double ac_soft_delay(double, double); double ac_tune(double, double); double ac_tune_next(double, double, double, double); double ac_soft_next(double, double, double); double ac_pluck_harmonic(double, double, double, double);
double ac_saw(double, double); double ac_pulse(double, double, double); double ac_cents_hz(double, double);
double syn_midi_hz(int); double syn_phase_next(double, double, double); double syn_sine(double); double syn_onepole_alpha(double, double); double syn_onepole_next(double, double, double);
double syn_svf_f(double, double); double syn_svf_low_next(double, double, double); double syn_svf_band_next(double, double, double, double, double); int ac_noise_next(int); int syn_noise_bits(int); double syn_noise_unit(double);
double syn_comb_store_next(double, double, double); double syn_comb_write(double, double, double); double syn_allpass_write(double, double, double); double syn_allpass_out(double, double);
double soft_clip(double); double pan_left(double); double pan_right(double);

enum { NOTES = 9000, VOICES = 72, MODES = 8, STRING = 1500, INSTS = 16, DRUMS = INSTS - 1, BLOCK = 256, BARS = 160, STRUCK = 1, PLUCKED, BLOWN, DRUM };
typedef struct {
    int on, kind, who, off; float gate, gone, rel; float gain; double age;
    int modes; float b[MODES], c[MODES], y1[MODES], y2[MODES], damp;
    float line[STRING]; int len, at; float keep, soft, x1, tune, tx, ty;
    double hz, from, p[3], det[3]; float env, lp, lp2, band, open; int wave; float alp;
    float nl, nq, nf, nlow, nband, nenv, nup, nfall; int nseed;
} Voice;
static CozyNote notes[NOTES]; static int note_n, note_at;
static Voice voice[VOICES];
static int piece, rate; static double now_s, end_s; static float fade, fade_by;
static int seed;
/* the room: Freeverb's eight combs and four allpasses a side */
enum { COMBS = 8, PASSES = 4, COMB = 4200, PASS = 1500 };
static float comb[2][COMBS][COMB], store[2][COMBS], pass[2][PASSES][PASS]; static int comb_n[2][COMBS], comb_at[2][COMBS], pass_n[2][PASSES], pass_at[2][PASSES]; static float room_keep, room_wet, master, hp[2];
static struct { float low, band; } body[INSTS][2];
static float last_hz[9], last_end[9];

const char *cozy_music_title(int t) { return t >= 1 && t <= cz_pieces() ? cz_title(t) : ""; }
int cozy_music_piece(void) { return piece; }
float cozy_music_seconds(void) { return (float)end_s; }
float cozy_music_at(void) { return (float)now_s; }
int cozy_music_notes(const CozyNote **out) { *out = notes; return note_n; }

static float some(int a, int b, int c) { unsigned h = (unsigned)a * 2654435761u ^ (unsigned)b * 2246822519u ^ (unsigned)c * 3266489917u; h ^= h >> 15; h *= 2246822519u; h ^= h >> 13; return (float)(h & 65535u) / 65535.0f; }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

/* ---- the score, read ----------------------------------------------------------------------------------------------------------------------------------- */
static int bars_of(char *s) { int n = 0; for (int i = 0; i >= 0 && s[0]; i = cz_next_bar(s, i)) n++; return n; }
static int bar_at(char *s, int k) { int i = 0; while (k-- > 0 && i >= 0) i = cz_next_bar(s, i); return i; }
static int in_bar(char *s, int i) { for (int k = i; k > 0 && s[k] != '|'; k--) { } return i; }
/* the chords of bar k: one or two */
static int chords_of(char *s, int k, int at[2]) { int i = bar_at(s, k); if (i < 0) return 0; at[0] = i; while (s[i] && s[i] != ',' && s[i] != '|') i++; if (s[i] != ',') return 1; at[1] = i + 1; return 2; }

int cozy_music_wrong(int t, char *say, int n) {
    int bad = 0; if (n > 0) say[0] = 0; char *f = cz_form(t); char done[32] = "";
    for (int i = 0; f[i] && f[i + 1]; i += 2) {
        if (strchr(done, f[i])) continue;
        done[strlen(done) + 1] = 0; done[strlen(done)] = f[i];
        char *c = cz_chords(t, f[i]), *m = cz_tune(t, f[i]); const int b = bars_of(c);
        if (bars_of(m) != b && !bad++) snprintf(say, (size_t)n, "%s %c: %d bars of chords, %d of tune", cz_title(t), f[i], b, bars_of(m));
        for (int k = 0; k < b; k++) { int j = bar_at(m, k), sum = 0; if (j < 0) break; const int stop = cz_next_bar(m, j); for (; j >= 0 && (stop < 0 || j < stop); j = cz_next(m, j)) { const int st = cz_steps(m, j); if (!st && !bad++) snprintf(say, (size_t)n, "%s %c bar %d: how long is %.4s", cz_title(t), f[i], k + 1, m + j); sum += st; }
            if (sum != cz_bar(t) && !bad++) snprintf(say, (size_t)n, "%s %c bar %d: %d sixteenths of %d", cz_title(t), f[i], k + 1, sum, cz_bar(t)); }
    }
    (void)in_bar; return bad;
}

static void put(double t, double dur, int chair, int who, int key, float hit, int drum) {
    if (note_n >= NOTES || (key <= 0 && !drum)) return;
    CozyNote *q = &notes[note_n++]; q->t = (float)(t < 0 ? 0 : t); q->dur = (float)dur; q->chair = (unsigned char)chair; q->who = (unsigned char)who; q->key = (unsigned char)key; q->drum = (unsigned char)drum; q->hit = clampf(hit, 0.05f, 1.15f);
}
static int sooner(const void *a, const void *b) { const CozyNote *p = a, *q = b; return p->t < q->t ? -1 : p->t > q->t ? 1 : (int)p->chair - (int)q->chair; }

/* four voices for a chord, as near as can be to the four there were */
static void lay(char *s, int at, int home, int v[4], int *had) {
    int pc[4], n = 0; for (int k = 0; k < 4; k++) { const int e = cz_tone(s, at, k); if (e >= 0) pc[n++] = (cz_root(s, at) + e) % 12; }
    int best = 1 << 30, got[4] = { 0 };
    for (int low = home - 9; low <= home + 3; low++) {
        int is = 0; for (int k = 0; k < n; k++) is |= low % 12 == pc[k]; if (!is) continue;
        int w[4], m = 0; for (int key = low; m < 4; key++) for (int k = 0; k < n; k++) if (key % 12 == pc[k]) { w[m++] = key; break; }
        int cost = 0; for (int k = 0; k < 4; k++) cost += *had ? abs(w[k] - v[k]) : 0; cost = cost * 4 + abs(w[0] + w[3] - 2 * home - 3); if (cost < best) { best = cost; memcpy(got, w, sizeof got); }
    }
    memcpy(v, got, sizeof got); *had = 1;
}
static int down_to(int pc, int from) { int k = from; while (k % 12 != pc) k++; return k; }

static double bar_t[BARS + 1], step_s[BARS]; static int swing, steps;
static double when(int bar, double st) { const double beat = floor(st / 4.0), p = st / 4.0 - beat, s = swing * 0.01; return bar_t[bar] + step_s[bar] * 4.0 * (beat + (p < 0.5 ? p * 2.0 * s : s + (p - 0.5) * 2.0 * (1.0 - s))); }

static void compose(int t) {
    char *form = cz_form(t); int bar = 0; note_n = 0; steps = cz_bar(t); swing = cz_swing(t); const double st = 60.0 / cz_bpm(t) / 4.0;
    int total = 0; for (int i = 0; form[i] && form[i + 1]; i += 2) total += bars_of(cz_chords(t, form[i])); if (total > BARS) total = BARS;
    bar_t[0] = 0.12; for (int k = 0; k < total; k++) { step_s[k] = st * (k == total - 1 ? 1.22 : k == total - 2 ? 1.08 : 1.0); bar_t[k + 1] = bar_t[k] + step_s[k] * steps; }
    int v[2][4] = { { 0 } }, had[2] = { 0, 0 }, hv[4] = { 0 }, hhad = 0, was_bass = 33;
    for (int i = 0; form[i] && form[i + 1]; i += 2) {
        const int sec = form[i], arr = form[i + 1] - '0', last = !form[i + 2]; char *ch = cz_chords(t, sec), *tu = cz_tune(t, sec); const int n = bars_of(ch); const float loud = (float)cz_loud(t, arr) * 0.01f;
        const int lead = cz_who(t, arr, 0), two = cz_who(t, arr, 1), how = cz_who(t, arr, 2), hold = cz_who(t, arr, 5), bass = cz_who(t, arr, 6), drums = cz_who(t, arr, 7);
        for (int k = 0; k < n && bar < total; k++, bar++) {
            int at[2]; const int parts = chords_of(ch, k, at); const double half = steps / (double)parts; const float arch = 0.94f + 0.10f * sinf(3.14159f * ((float)(k % 8) + 0.5f) / 8.0f);      /* eight bars breathe */
            /* the tune, and who goes with it */
            int j = bar_at(tu, k), stop = cz_next_bar(tu, j); double s = 0;
            for (; j >= 0 && (stop < 0 || j < stop); j = cz_next(tu, j)) {
                const int len = cz_steps(tu, j), key = cz_note(tu, j); if (key) {
                    const int c = at[parts == 2 && s >= half ? 1 : 0]; const float late = (some(bar, (int)s, t) - 0.35f) * 0.014f, beat = s < 0.5 ? 0.10f : fmod(s, steps == 12 && t == 2 ? 6 : 4) < 0.5 ? 0.04f : -0.03f;
                    const float hit = (0.70f + beat + 0.006f * (float)(key - 69) + 0.07f * (some(bar, (int)s, 7) - 0.5f) + (len >= 6 ? 0.04f : 0)) * loud * arch; const double a = when(bar, s), b = when(bar, s + len);
                    put(a + late, (b - a) * cz_touch(t, lead) * 0.01, 0, lead, key, hit, 0);
                    if (two && how == 1) { int low = key - 3; for (; low > key - 11; low--) { int is = 0; for (int q = 0; q < 4; q++) { const int e = cz_tone(ch, c, q); if (e == 11 && cz_root(ch, c) == low % 12) { is = 0; break; } is |= e >= 0 && (cz_root(ch, c) + e) % 12 == low % 12; } if (is) break; } put(a + late + 0.012, (b - a) * cz_touch(t, two) * 0.01, 1, two, low, hit * 0.74f, 0); }
                    else if (two && len >= 2) put(a + late + 0.006, (b - a) * 0.95, 1, two, key + (how == 2 ? 12 : -12), hit * 0.62f, 0);
                }
                s += len;
            }
            /* the ones that accompany */
            for (int a = 0; a < 2; a++) {
                const int who = cz_who(t, arr, 3 + a); if (!who) continue; char *p = cz_pat(t, 3 + a, who); const int pb = bars_of(p), pi = bar_at(p, k % pb); int laid = -1;
                for (int q = 0; q < steps; q++) {
                    const int c = parts == 2 && q >= half ? 1 : 0; if (laid != c) { lay(ch, at[c], cz_home(who), v[a], &had[a]); laid = c; }
                    const char w = p[pi + q]; if (!w || w == '.') continue; if (last && k == n - 1 && q > 0) break;      /* the last bar: once, and let it ring */
                    const double x = when(bar, q) + (some(bar * 31 + q, a, t) - 0.4) * 0.016, left = when(bar, c + 1 == parts ? steps : half) - when(bar, q); const float hit = (0.50f + (q == 0 ? 0.08f : q % 4 == 0 ? 0.03f : -0.04f) + 0.10f * (some(bar, q, 11 + a) - 0.5f)) * loud * arch;
                    const double ring = last && k == n - 1 ? left + 2.5 : left;
                    if (w == 'x' || w == 'u' || w == 'm') { const int up = w == 'u'; for (int z = up ? 1 : 0; z < 4; z++) put(x + (up ? 3 - z : z) * (w == 'm' ? 0.004 : who == 1 ? 0.005 : last && k == n - 1 ? 0.045 : 0.013), w == 'm' ? 0.055 : up ? fmin(ring, 0.32) : ring, 2 + a, who, v[a][z], hit * (up ? 0.72f : w == 'm' ? 0.78f : 0.86f) * (who == 1 ? 0.86f : 1.0f), 0); }
                    else if (w == 'b') put(x, ring, 2 + a, who, down_to(cz_low(ch, at[c]), who == 1 ? 41 : 40), hit * 1.06f, 0);
                    else if (w >= '1' && w <= '6') put(x, fmin(ring, 1.9), 2 + a, who, v[a][(w - '1') % 4] + (w > '4' ? 12 : 0), hit, 0);
                }
            }
            for (int c = 0; hold && c < parts; c++) { lay(ch, at[c], cz_home(hold), hv, &hhad); const double x = when(bar, c * half), d = when(bar, c + 1 == parts ? steps : half) - x; for (int z = 0; z < (hold == 4 ? 3 : 4); z++) put(x - 0.05, d + 0.12, 4, hold, hv[z], 0.56f * loud * arch, 0); }
            if (bass) { char *p = cz_pat(t, 6, 0); const int pi = bar_at(p, k % bars_of(p));
                for (int q = 0; q < steps; q++) {
                    const int c = parts == 2 && q >= half ? 1 : 0; char w = p[pi + q]; if (parts == 2 && q == (int)half) w = 'R'; if (!w || w == '.') continue; if (last && k == n - 1 && q > 0) break; if (parts == 2 && q > half && w != 'l') continue;
                    const int low = cz_low(ch, at[c]), root = cz_root(ch, at[c]); int key = down_to(low, 28);
                    if (w == '5') { const int e = cz_tone(ch, at[c], 2); key = down_to((root + e) % 12, 31); } else if (w == '3') key = down_to((root + cz_tone(ch, at[c], 1)) % 12, 31); else if (w == 'o') key += 12;
                    else if (w == 'l') { char *nc = k + 1 < n ? ch : form[i + 2] ? cz_chords(t, form[i + 2]) : ch; int na[2]; chords_of(nc, k + 1 < n ? k + 1 : 0, na); const int to = down_to(cz_low(nc, na[0]), 28); key = to + (was_bass > to ? 1 : -1); if (key < 28) key = to + 1; }
                    int z = q + 1; while (z < steps && p[pi + z] == '.') z++; const double x = when(bar, q); put(x + 0.004, last && k == n - 1 ? 3.0 : (when(bar, z) - x) * 0.92, 5, bass, key, (q == 0 ? 0.80f : w == 'l' ? 0.50f : 0.66f) * loud * arch, 0); was_bass = key;
                } }
            for (int d = 0; d < 3 && drums; d++) { const int w = cz_drum(t, 7 + d); char *p = cz_pat(t, 7 + d, 0); if (!w || !p[0]) continue; const int pi = bar_at(p, k % bars_of(p)); for (int q = 0; q < steps; q++) { const char h = p[pi + q]; if (h < '1' || h > '9') continue; put(when(bar, q) + (some(bar * 17 + q, d, t) - 0.4) * 0.010, 0.2, 6 + d, 0, 0, (float)(h - '0') * 0.125f * loud * (0.90f + 0.2f * some(bar, q, 23 + d)), w); } }
        }
    }
    qsort(notes, (size_t)note_n, sizeof notes[0], sooner); end_s = bar_t[total] + 3.6;
}

/* ---- the sound ------------------------------------------------------------------------------------------------------------------------------------------ */
static double noise(void) { seed = ac_noise_next(seed); return syn_noise_unit(syn_noise_bits(seed)); }

static Voice *free_voice(void) { Voice *q = &voice[0]; for (int i = 0; i < VOICES; i++) { if (!voice[i].on) return &voice[i]; if (voice[i].age > q->age) q = &voice[i]; } return q; }
static void speak(const CozyNote *n) {
    Voice *v = free_voice(); memset(v, 0, sizeof *v); v->on = 1; v->who = n->who; v->gate = n->dur; v->gone = 1; v->nseed = 1;
    if (n->drum) {
        v->kind = DRUM; v->who = DRUMS; v->modes = 3; v->gain = n->hit * (float)cz_chair(piece, n->chair) * 0.01f; v->gate = 9;
        for (int k = 0; k < 3; k++) { const double hz = cz_drum_mode(n->drum, k, 0), ring = cz_drum_mode(n->drum, k, 2), lv = cz_drum_mode(n->drum, k, 1); if (lv <= 0 || hz > rate * 0.45) continue; v->b[k] = (float)ac_mode_b(hz, ring, rate); v->c[k] = (float)ac_mode_c(ring, rate); v->y1[k] = (float)(ac_mode_start(hz, rate) * lv); }
        v->nl = (float)cz_drum_mode(n->drum, 3, 1); v->nf = (float)syn_svf_f(fmin(cz_drum_mode(n->drum, 3, 0), rate / 6.5), rate); v->nq = 0.9f; v->nfall = expf(-1.0f / ((float)cz_drum_mode(n->drum, 3, 2) * (float)rate)); { const float up = (float)cz_drum_mode(n->drum, 3, 3); v->nup = up > 0 ? 1.0f / (up * (float)rate) : 1.0f; } v->nenv = 0; return;
    }
    const double hz = syn_midi_hz(n->key); v->kind = cz_kind(n->who); v->gain = (float)cz_gain(n->who) * (float)cz_chair(piece, n->chair) * 0.0001f * (n->chair ? 1.0f : (float)cz_solo(n->who) * 0.01f); v->hz = hz;
    if (v->kind == STRUCK) {
        v->rel = expf(-1.0f / (0.11f * (float)rate)); if (n->who != 1) v->gate = 99;      /* (only a piano has dampers) */
        for (int k = 0; k < MODES; k++) { const double r = cz_mode_ratio(n->who, k), f = hz * r, lv = r > 0 && f < rate * 0.45 ? cz_mode_level(n->who, k, n->hit, hz) : 0, ring = lv > 0 ? cz_mode_ring(n->who, k, hz) : 1; if (lv <= 0) continue; v->b[k] = (float)ac_mode_b(f, ring, rate); v->c[k] = (float)ac_mode_c(ring, rate); v->y1[k] = (float)(ac_mode_start(f, rate) * lv); v->modes = k + 1; }
        v->nl = n->who == 1 ? 0.030f * n->hit : 0.045f * n->hit; v->nf = (float)syn_svf_f(n->who == 1 ? 420 : 1500, rate); v->nq = 1.2f; v->nfall = expf(-1.0f / (0.012f * (float)rate)); v->nup = 1;
    } else if (v->kind == PLUCKED) {
        const int chop = n->dur < 0.07f; const double w = 6.283185307179586 * hz / rate, s = ac_loop_soft(chop ? 1.0 : cz_string(n->who, 2, hz, n->hit), rate), late = ac_soft_delay(s, w); double d = rate / hz - late; int len = (int)(d - 0.3); if (len > STRING) len = STRING; v->len = len; v->tune = (float)ac_tune(d - len, w); v->soft = (float)s;
        v->keep = (float)ac_loop_gain(hz, chop ? 0.22 : cz_string(n->who, 3, hz, n->hit)); v->rel = expf(-1.0f / ((chop ? 0.018f : 0.045f) * (float)rate));
        const double where = cz_string(n->who, 0, hz, n->hit), hard = cz_string(n->who, 1, hz, n->hit); double sum = 0; for (int k = 1; k < 48 && k * hz < rate * 0.42; k++) { const double a = ac_pluck_harmonic(k, where, hz, hard); sum += a * a; for (int i = 0; i < len; i++) v->line[i] += (float)(a * syn_sine((double)k * i / (rate / hz) + 0.13 * k * k / 7.0)); }
        const float g = (float)(0.52 * n->hit / sqrt(sum + 1e-9)); for (int i = 0; i < len; i++) v->line[i] *= g;
        v->nl = (float)cz_string(n->who, 4, hz, n->hit) * n->hit; v->nf = (float)syn_svf_f(fmin(2600, rate / 6.5), rate); v->nq = 0.8f; v->nfall = expf(-1.0f / (0.006f * (float)rate)); v->nup = 1;
    } else {
        v->wave = (int)cz_blown(n->who, 8); v->gain *= 0.42f + 0.58f * n->hit; v->open = (float)(cz_blown(n->who, 6) * (0.55 + 0.75 * n->hit) + 0.55 * hz); const double cents = cz_blown(n->who, 5);
        for (int k = 0; k < 3; k++) { v->p[k] = some(n->key, k, (int)(n->t * 50.0f)); v->det[k] = ac_cents_hz(1.0, (k - 1) * cents); } v->from = hz;
        const int c = n->chair; if (c < 2 && last_end[c] > n->t - 0.09f && last_hz[c] > 0) v->from = last_hz[c]; if (c < 2) { last_hz[c] = (float)hz; last_end[c] = n->t + n->dur; }
        v->rel = expf(-3.0f / ((float)cz_blown(n->who, 1) * (float)rate)); v->alp = (float)syn_svf_f(fmin(v->open, rate / 6.5), rate); v->nl = (float)cz_blown(n->who, 7); v->nf = (float)syn_svf_f(fmin(hz * 2.0, rate / 6.5), rate); v->nq = 0.35f;
    }
}
/* n more of one voice, on to its instrument's line */
static void sing(Voice *v, float *out, int n) {
    const double dt = 1.0 / rate; float top = 0;
    const double up = v->kind == BLOWN ? cz_blown(v->who, 0) : 0, vib = v->kind == BLOWN ? cz_blown(v->who, 2) : 0, vr = v->kind == BLOWN ? cz_blown(v->who, 3) : 0, vd = v->kind == BLOWN ? cz_blown(v->who, 4) : 0, second = v->kind == BLOWN ? cz_blown(v->who, 9) : 0; double hz = v->hz;
    if (v->kind == BLOWN) { const double g = v->who == 13 ? 0.055 : 0.028, e = clampf((float)((v->age - vd) / 0.45), 0, 1); if (v->from != v->hz && v->age < g) hz = v->from + (v->hz - v->from) * (v->age / g); hz = ac_cents_hz(hz, vib * e * syn_sine(v->age * vr)); }
    for (int i = 0; i < n; i++) {
        float x = 0; if (v->age > v->gate) v->gone *= v->rel;
        if (v->kind == STRUCK || v->kind == DRUM) { for (int k = 0; k < v->modes; k++) { const float y = v->y1[k]; x += y; v->y1[k] = v->b[k] * y - v->c[k] * v->y2[k]; v->y2[k] = y; } }
        else if (v->kind == PLUCKED) {
            const float y = v->line[v->at], d = (float)ac_soft_next(y, v->x1, v->soft), z = (float)ac_tune_next(d, v->tx, v->ty, v->tune); v->x1 = y; v->tx = d; v->ty = z; v->line[v->at] = z * v->keep; if (++v->at >= v->len) v->at = 0; x = y;
        } else {
            const double d = hz * dt; double w = 0;
            if (v->wave == 3) { v->p[0] = syn_phase_next(v->p[0], hz, rate); w = syn_sine(v->p[0]) + second * syn_sine(2.0 * v->p[0]) + 0.06 * syn_sine(3.0 * v->p[0]); w *= 0.72; }
            else { const int reeds = v->wave == 1 ? 1 : v->wave == 0 ? 2 : 3; for (int k = 0; k < reeds; k++) { const double e = d * v->det[reeds == 2 ? k * 2 : reeds == 1 ? 1 : k]; v->p[k] += e; if (v->p[k] >= 1) v->p[k] -= 1; w += v->wave == 0 ? ac_pulse(v->p[k], e, 0.30) : v->wave == 1 ? ac_pulse(v->p[k], e, 0.5) * 0.8 : ac_saw(v->p[k], e) * 0.62; } }
            v->env += (float)((1.0 - v->env) * (v->age < v->gate ? 2.6 * dt / up : 0)); v->lp = (float)syn_svf_low_next(v->lp, v->band, v->alp); v->band = (float)syn_svf_band_next(w, v->lp, v->band, v->alp, 1.25); x = v->wave == 3 ? (float)w : v->lp; x *= v->env;
            if (v->nl > 0) { v->nlow = (float)syn_svf_low_next(v->nlow, v->nband, v->nf); v->nband = (float)syn_svf_band_next(noise(), v->nlow, v->nband, v->nf, v->nq); x += v->nband * v->nl * v->env * (v->age < 0.06 ? 2.2f : 1.0f); }
        }
        if (v->kind != BLOWN && v->nl > 0.00002f) { if (v->nseed) { v->nenv += v->nup; if (v->nenv >= 1) { v->nenv = 1; v->nseed = 0; } } else v->nenv *= v->nfall; v->nlow = (float)syn_svf_low_next(v->nlow, v->nband, v->nf); v->nband = (float)syn_svf_band_next(noise(), v->nlow, v->nband, v->nf, v->nq); x += v->nband * v->nl * v->nenv; if (!v->nseed && v->nenv < 0.0005f) v->nl = 0; }
        x *= v->gone; if (fabsf(x) > top) top = fabsf(x); out[i] += x * v->gain; v->age += dt;
    }
    if ((v->age > 0.25 && top < 0.00012f) || v->gone < 0.0004f) v->on = 0;
}

int cozy_music_start(int t, int hz) {
    if (t < 1 || t > cz_pieces() || hz < 8000 || hz > 48000) return 0;
    static const int CN[COMBS] = { 1116, 1188, 1277, 1356, 1422, 1491, 1557, 1617 }, PN[PASSES] = { 556, 441, 341, 225 };
    rate = hz; piece = t; compose(t); memset(voice, 0, sizeof voice); memset(comb, 0, sizeof comb); memset(store, 0, sizeof store); memset(pass, 0, sizeof pass); memset(body, 0, sizeof body); memset(hp, 0, sizeof hp); memset(last_hz, 0, sizeof last_hz); memset(last_end, 0, sizeof last_end);
    for (int c = 0; c < 2; c++) { for (int k = 0; k < COMBS; k++) { comb_n[c][k] = (int)((CN[k] + c * 23) * (double)hz / 44100.0 * 1.28); comb_at[c][k] = 0; } for (int k = 0; k < PASSES; k++) { pass_n[c][k] = (int)((PN[k] + c * 23) * (double)hz / 44100.0); pass_at[c][k] = 0; } }
    room_keep = 0.70f + 0.28f * (float)cz_room(t, 0) * 0.01f; room_wet = (float)cz_room(t, 1) * 0.01f / 23.0f; master = (float)cz_master(t) * 0.01f;      /* (23: measured, what the combs and allpasses make of one click, 21 to 24 from the smallest room to the largest. So the number is how loud the room is beside what is played) */ note_at = 0; now_s = 0; fade = 1; fade_by = 0; seed = 20270102; return 1;
}
void cozy_music_fade(float s) { if (piece) fade_by = 1.0f / ((s < 0.05f ? 0.05f : s) * (float)rate); }

int cozy_music_render(float *lr, int frames) {
    static float line[INSTS][BLOCK]; int done = 0;
    while (done < frames && piece) {
        int n = frames - done < BLOCK ? frames - done : BLOCK; if (note_at < note_n) { const double to = (notes[note_at].t - now_s) * rate; if (to < 1) { speak(&notes[note_at++]); continue; } if (to < n) n = (int)to; }
        memset(line, 0, sizeof line); int used = 0; for (int i = 0; i < VOICES; i++) if (voice[i].on) { const int w = voice[i].kind == DRUM ? DRUMS : voice[i].who; used |= 1 << w; sing(&voice[i], line[w], n); }
        float L[BLOCK] = { 0 }, R[BLOCK] = { 0 }, S[BLOCK] = { 0 };
        for (int w = 1; w < INSTS; w++) {
            const int strung = w == 2 || w == 3 || w == 10; if (!(used >> w & 1) && !strung) continue; const float pan = w == DRUMS ? 0.06f : (float)cz_pan(w) * 0.01f, l = (float)pan_left(pan), r = (float)pan_right(pan), send = w == DRUMS ? 0.45f : (float)cz_send(w) * 0.01f;
            if (strung) { static const float AT[3][2] = { { 108, 215 }, { 260, 480 }, { 70, 165 } }; const int b = w == 2 ? 0 : w == 3 ? 1 : 2; for (int k = 0; k < 2; k++) { const float f = (float)syn_svf_f(AT[b][k], rate); for (int i = 0; i < n; i++) { body[w][k].low = (float)syn_svf_low_next(body[w][k].low, body[w][k].band, f); body[w][k].band = (float)syn_svf_band_next(line[w][i], body[w][k].low, body[w][k].band, f, 0.5); line[w][i] += 0.28f * body[w][k].band; } } }      /* the box it is strung on */
            for (int i = 0; i < n; i++) { const float x = line[w][i]; L[i] += x * l; R[i] += x * r; S[i] += x * send; }
        }
        static float cut; const float ha = (float)syn_onepole_alpha(190, rate); static float lowpass;
        for (int i = 0; i < n; i++) {
            lowpass = (float)syn_onepole_next(lowpass, S[i], ha); cut = S[i] - lowpass; float wet[2];
            for (int c = 0; c < 2; c++) { double o = 0; for (int k = 0; k < COMBS; k++) { float *q = &comb[c][k][comb_at[c][k]]; const double y = *q; o += y; store[c][k] = (float)syn_comb_store_next(y, store[c][k], 0.34); *q = (float)syn_comb_write(cut, store[c][k], room_keep); if (++comb_at[c][k] >= comb_n[c][k]) comb_at[c][k] = 0; }
                for (int k = 0; k < PASSES; k++) { float *q = &pass[c][k][pass_at[c][k]]; const double b = *q; *q = (float)syn_allpass_write(o, b, 0.5); o = syn_allpass_out(b, o); if (++pass_at[c][k] >= pass_n[c][k]) pass_at[c][k] = 0; } wet[c] = (float)o * room_wet; }
            lr[(done + i) * 2] = (float)soft_clip((L[i] + wet[0]) * master) * fade; lr[(done + i) * 2 + 1] = (float)soft_clip((R[i] + wet[1]) * master) * fade; if (fade_by > 0) { fade -= fade_by; if (fade < 0) fade = 0; }
        }
        done += n; now_s += (double)n / rate; if (now_s >= end_s || (fade_by > 0 && fade <= 0)) piece = 0;
    }
    return done;
}

/* ---- which one, and when -------------------------------------------------------------------------------------------------------------------------------- */
int cozy_music_volume(void) { return cz_volume(); }
int cozy_music_wants(int hour, int near_, int first, int after) { const int t = cz_wants(hour, near_, first); return t == after ? cz_instead(t, hour) : t; }
int cozy_music_dj(CozyDj *d, int hour, int near_, int first, unsigned now) {
    const int plays = cozy_music_piece(), t = cz_wants(hour, near_, first); if (t != d->want) { d->want = t; d->want_ms = now; }
    if (plays) {
        /* somewhere else for a while, and this one has had its time: it goes out softly */
        if (!d->fading && t != plays && plays != cz_instead(t, hour) && now - d->want_ms > (unsigned)cz_stay_s(0) * 1000u && now - d->start_ms > (unsigned)cz_stay_s(1) * 1000u) { d->fading = 1; return -1; }
        return 0;
    }
    if (d->begun && !d->over_ms) d->over_ms = now ? now : 1;
    if (d->begun && now - d->over_ms < (d->fading ? 2500u : (unsigned)cz_rest_s() * 1000u)) return 0;      /* (the sea, for a while) */
    d->last = cozy_music_wants(hour, near_, first, d->last); d->begun = 1; d->fading = 0; d->over_ms = 0; d->start_ms = now; return d->last;
}

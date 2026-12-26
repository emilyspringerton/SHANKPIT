/* campus_sea.h -- the aquariums of NEWELL UNIVERSITY: their water, their glass, and who lives in them.
 *
 * Founder 2026-12-26: "Can we add giant aquariums". Four: a drum ten storeys high round the helix, a sea two storeys high with a glass tunnel through it, jellyfish
 * behind a dance floor, a reef in the food court. Where they are is on the plans (bigo_campus_tanks); what holds the water is a mesh (campus_front.c: aquarium);
 * here is what moves. Everybody swims along a line, spine and all, so a long one bends into its turns. Included by campus_draw.h, after cd_box. */
#ifndef CAMPUS_SEA_H
#define CAMPUS_SEA_H
#ifdef __ANDROID__
#define SEA_FEW 1
#else
#define SEA_FEW GEOMETRY_SIMPLE
#endif
static int campus_sea_seen(const CampusEye *e, const CampusTank *t) {
    if (e->dist[t->h] > 90.0f || (e->in >= 0 && e->in != t->h)) return 0;
    float y = CAMPUS_STOREY * (float)e->storey; return t->y0 < y + CAMPUS_STOREY * (t->round ? 9.0f : 1.5f) && t->y1 > y - CAMPUS_STOREY * (t->round ? 9.0f : 1.0f) && (e->in == t->h || e->storey <= 1);
}
static void sea_p(const CampusEye *e, float u, float y, float v, float out[3]) { bigo_campus_at(e->q, u, v, &out[0], &out[2]); out[1] = e->G + y; }

/* a line to swim along: round a middle, with a wave in it; b under 0: the other way round. at: how far along, in radians */
typedef struct { float u, y, v, a, b, up, wave, speed, from; } SeaWay;
static void sea_on(const SeaWay *w, float at, float p[3]) { p[0] = w->u + (w->a + w->wave * sinf(at * 3.0f)) * cosf(at); p[1] = w->y + w->up * sinf(at * 2.0f + w->from); p[2] = w->v + (w->b + w->wave * sinf(at * 3.0f)) * sinf(at); }
/* the place `back` units behind its nose, and which way it looks there */
static void sea_spine(const SeaWay *w, float s, float back, float p[3], float d[3]) {
    float r = (fabsf(w->a) + fabsf(w->b)) * 0.5f, at = w->from + (s * w->speed - back) / r, q[3]; sea_on(w, at, p); sea_on(w, at + 0.04f, q); float l = 0; for (int k = 0; k < 3; k++) { d[k] = q[k] - p[k]; l += d[k] * d[k]; } l = sqrtf(l) + 1e-5f; for (int k = 0; k < 3; k++) d[k] /= l;
}
static void sea_small(const CampusEye *e, const float p[3], const float d[3], float size, float beat, const float *c) {      /* one of a shoal */
    float x = -d[2], z = d[0], f = 0.34f * size, w = 0.16f * size, pale[3] = { c[0] * 0.6f + 0.4f, c[1] * 0.6f + 0.4f, c[2] * 0.6f + 0.4f }, dark[3] = { c[0] * 0.55f, c[1] * 0.55f, c[2] * 0.6f }, n[3], up[3], dn[3], l[3], r[3], t[3], t1[3], t2[3]; float b = 0.3f * size * sinf(beat);
    #define AT(OUT, F, Y, S) sea_p(e, p[0] + d[0] * (F) + x * (S), p[1] + d[1] * (F) + (Y), p[2] + d[2] * (F) + z * (S), OUT)
    AT(n, 0.8f * size, 0, 0); AT(up, 0.1f * size, f, 0); AT(dn, 0.1f * size, -f, 0); AT(l, 0.15f * size, 0, w); AT(r, 0.15f * size, 0, -w); AT(t, -0.6f * size, 0, b * 0.4f); AT(t1, -1.05f * size, f * 0.95f, b); AT(t2, -1.05f * size, -f * 0.95f, b);
    prop_tri(n, up, l, c, dark, c); prop_tri(n, up, r, c, dark, c); prop_tri(n, dn, l, c, pale, c); prop_tri(n, dn, r, c, pale, c); prop_tri(up, t, l, dark, c, c); prop_tri(up, t, r, dark, c, c); prop_tri(dn, t, l, pale, c, c); prop_tri(dn, t, r, pale, c, c); prop_tri(t, t1, t2, dark, dark, dark);
}
static void sea_shoal(const CampusEye *e, const SeaWay *w, float s, int n, float loose, float size, const float *c, unsigned h) {
    for (int k = 0; k < n; k++) { float p[3], d[3]; sea_spine(w, s, (float)k * loose * 0.34f + 2.0f * prop_deal(h, k), p, d); for (int j = 0; j < 3; j++) p[j] += loose * (prop_deal(h + 17u * (unsigned)j, k) - 0.5f) * (j == 1 ? 1.6f : 1.0f) + 0.16f * sinf(s * 1.7f + (float)(k * 3 + j)); sea_small(e, p, d, size * (0.8f + 0.4f * prop_deal(h, k + 90)), s * 13.0f + (float)k, c); }
}
/* the great one: spots in rows on slate, white below */
static void sea_whale(const CampusEye *e, const SeaWay *w, float s, float len) {
    enum { N = 15, M = 12 }; static const float R[N] = { 0.35f, 0.80f, 0.96f, 1.0f, 1.0f, 0.97f, 0.90f, 0.80f, 0.68f, 0.55f, 0.42f, 0.30f, 0.20f, 0.13f, 0.07f }; float p[N][M][3], c[N][M][3], big = len * 0.115f, sp[N][3], dir[N][3];
    for (int k = 0; k < N; k++) {
        sea_spine(w, s, len * (float)k / (N - 1), sp[k], dir[k]); float x = -dir[k][2], z = dir[k][0], sway = 0.055f * len * sinf(s * 1.5f - (float)k * 0.42f) * (float)(k * k) / (N * N); sp[k][0] += x * sway; sp[k][2] += z * sway;
        for (int m = 0; m < M; m++) { float a = 6.2832f * (float)m / M, side = cosf(a) * big * R[k] * 1.12f, up = sinf(a) * big * R[k] * (k < 2 ? 0.62f : 0.86f); sea_p(e, sp[k][0] + x * side, sp[k][1] + up, sp[k][2] + z * side, p[k][m]); float top = 0.5f + 0.5f * sinf(a), l = 0.62f + 0.42f * top; int spot = top > 0.42f && (k + m) % 2 == 0; const float *q = top < 0.28f ? (const float[3]){ 0.90f, 0.94f, 0.92f } : spot ? (const float[3]){ 0.74f, 0.82f, 0.82f } : (const float[3]){ 0.20f, 0.32f, 0.40f }; for (int j = 0; j < 3; j++) c[k][m][j] = q[j] * l; }
    }
    for (int k = 0; k + 1 < N; k++) for (int m = 0; m < M; m++) { int o = (m + 1) % M; prop_tri(p[k][m], p[k + 1][m], p[k + 1][o], c[k][m], c[k + 1][m], c[k + 1][o]); prop_tri(p[k][m], p[k + 1][o], p[k][o], c[k][m], c[k + 1][o], c[k][o]); }
    for (int m = 1; m + 1 < M; m++) prop_tri(p[0][0], p[0][m], p[0][m + 1], c[0][0], c[0][m], c[0][m + 1]);
    static const float slate[3] = { 0.18f, 0.29f, 0.37f }, edge[3] = { 0.42f, 0.54f, 0.60f }, mouth[3] = { 0.05f, 0.08f, 0.10f }; float a_[3], b_[3], c_[3];
    #define ON(K, F, Y, S, OUT) sea_p(e, sp[K][0] + dir[K][0] * (F) - dir[K][2] * (S), sp[K][1] + (Y), sp[K][2] + dir[K][2] * (F) + dir[K][0] * (S), OUT)
    for (int q = -1; q <= 1; q += 2) { float S = (float)q, flap = 0.10f * len * (0.3f * sinf(s * 1.1f) - 0.35f); ON(4, 0.4f, -big * 0.2f, S * big * 0.95f, a_); ON(5, -0.5f, -big * 0.2f, S * big * 0.9f, b_); ON(5, -big * 0.9f, flap, S * big * 2.5f, c_); prop_tri(a_, b_, c_, slate, slate, edge); }
    ON(7, 0.8f, big * 0.62f, 0, a_); ON(8, -0.6f, big * 0.50f, 0, b_); ON(8, -0.9f, big * 1.35f, 0, c_); prop_tri(a_, b_, c_, slate, slate, edge);
    ON(N - 1, 0.6f, 0, 0, a_); { float t = big * 1.1f; float tip[3], low[3]; ON(N - 1, -t * 0.9f, t * 1.35f, 0, tip); ON(N - 1, -t * 0.55f, -t * 0.8f, 0, low); ON(N - 1, -t * 0.25f, 0.1f, 0, b_); prop_tri(a_, tip, b_, slate, edge, slate); prop_tri(a_, low, b_, slate, edge, slate); }
    ON(0, 0.06f * big, -0.02f, big * 0.36f, a_); ON(0, 0.06f * big, -0.02f, -big * 0.36f, b_); ON(0, 0.06f * big, -0.2f * big, 0, c_); prop_tri(a_, b_, c_, mouth, mouth, mouth);
    for (int q = -1; q <= 1; q += 2) { ON(1, 0.35f, 0.05f, (float)q * big * 0.92f, a_); ON(1, 0.05f, 0.05f, (float)q * big * 0.95f, b_); ON(1, 0.2f, 0.32f, (float)q * big * 0.93f, c_); prop_tri(a_, b_, c_, mouth, mouth, mouth); }
}
static void sea_manta(const CampusEye *e, const SeaWay *w, float s, float span) {
    float p[3], d[3], n[3], t[3], tail[3], q[3]; static const float top[3] = { 0.10f, 0.15f, 0.22f }, mid[3] = { 0.20f, 0.30f, 0.40f }, tip[3] = { 0.34f, 0.46f, 0.56f }, pale[3] = { 0.90f, 0.93f, 0.94f }, grey[3] = { 0.74f, 0.80f, 0.84f }; sea_spine(w, s, 0, p, d); float x = -d[2], z = d[0], L = span * 0.26f, beat = s * 2.1f + w->from;
    for (int low = 0; low < 2; low++) {
        float o = low ? -0.10f * L : 0.10f * L; const float *C0 = low ? pale : top, *C1 = low ? pale : mid, *C2 = low ? grey : tip; AT(n, L, o * 0.4f, 0); AT(t, -L, o * 0.4f, 0); AT(q, 0, o * 2.2f, 0);
        for (int g = -1; g <= 1; g += 2) { float G = (float)g, y1 = span * 0.09f * sinf(beat), y2 = span * 0.20f * sinf(beat - 0.7f), a[3], b[3], c[3], h[3]; AT(a, 0.72f * L, y1 * 0.6f, G * span * 0.22f); AT(b, -0.62f * L, y1 * 0.6f, G * span * 0.22f); AT(c, -0.55f * L, y2, G * span * 0.56f); AT(h, 1.32f * L, -0.05f * L, G * span * 0.07f);
            prop_tri(n, a, q, C0, C1, C0); prop_tri(q, a, b, C0, C1, C1); prop_tri(q, b, t, C0, C1, C0); prop_tri(a, c, b, C1, C2, C1); if (!low) prop_tri(n, h, a, C0, C2, C1); }
    }
    AT(tail, -3.0f * L, 0.1f * L * sinf(s * 1.3f), 0.25f * L * sinf(s * 1.1f)); prop_line(t[0], t[1], t[2], tail[0], tail[1], tail[2], top);
}
static void sea_turtle(const CampusEye *e, const SeaWay *w, float s, float size) {
    enum { M = 8 }; float p[3], d[3], c0[3], ring[M][3], in[M][3], y; static const float shell[2][3] = { { 0.34f, 0.40f, 0.20f }, { 0.50f, 0.44f, 0.22f } }, pale[3] = { 0.86f, 0.80f, 0.56f }, skin[3] = { 0.44f, 0.54f, 0.34f }; sea_spine(w, s, 0, p, d); float x = -d[2], z = d[0]; AT(c0, 0, 0.55f * size, 0);
    for (int m = 0; m < M; m++) { float a = 6.2832f * (float)m / M; AT(ring[m], size * 1.15f * cosf(a), 0, size * 0.9f * sinf(a)); AT(in[m], size * 0.6f * cosf(a), 0.42f * size, size * 0.48f * sinf(a)); }
    float under[3]; AT(under, 0, -0.25f * size, 0); for (int m = 0; m < M; m++) { int o = (m + 1) % M; const float *c = shell[m & 1], *k = shell[~m & 1]; prop_tri(c0, in[m], in[o], c, c, c); prop_tri(in[m], ring[m], ring[o], k, k, k); prop_tri(in[m], ring[o], in[o], k, k, k); prop_tri(under, ring[m], ring[o], pale, pale, pale); }
    for (int g = -1; g <= 1; g += 2) { float G = (float)g, a[3], b[3], c[3]; y = 0.7f * size * sinf(s * 1.9f + w->from); AT(a, 0.85f * size, 0, G * size * 0.5f); AT(b, 0.25f * size, 0, G * size * 0.85f); AT(c, 0.1f * size, y, G * size * 2.1f); prop_tri(a, b, c, skin, skin, skin); AT(a, -0.8f * size, 0, G * size * 0.4f); AT(b, -1.0f * size, 0, G * size * 0.1f); AT(c, -1.6f * size, -y * 0.3f, G * size * 0.9f); prop_tri(a, b, c, skin, skin, skin); }
    float a[3], b[3], c[3], top[3]; AT(a, 1.0f * size, 0.1f * size, 0.28f * size); AT(b, 1.0f * size, 0.1f * size, -0.28f * size); AT(c, 1.85f * size, 0.12f * size, 0); AT(top, 1.4f * size, 0.42f * size, 0); prop_tri(a, top, c, skin, skin, skin); prop_tri(b, top, c, skin, skin, skin); prop_tri(a, b, top, skin, skin, skin); prop_tri(a, b, c, pale, pale, pale);
}
#undef AT
#undef ON
static void sea_shark(const CampusEye *e, const SeaWay *w, float s, float lean, unsigned now_ms) { float p[3], d[3], a[3], b[3]; sea_spine(w, s, 0, p, d); sea_p(e, p[0], p[1], p[2], a); sea_p(e, p[0] + d[0], p[1], p[2] + d[2], b); if (prop_seen(a[0], a[1], a[2], 9.0f)) bigo_shark_swims(a[0], a[1], a[2], atan2f(b[0] - a[0], b[2] - a[2]) * 57.29578f, lean, w->speed, now_ms); }
static void sea_bubbles(const CampusEye *e, const CampusTank *t, float s, float y0, float y1, float ring) {
    for (int k = 0; k < (SEA_FEW ? 14 : 34); k++) { float up = fmodf(s * 0.11f + prop_deal(0xB0Bu, k), 1.0f), c = (float)(k % 5), a = 1.2566f * c + 0.4f, u = ring > 0 ? (t->u0 + t->u1) * 0.5f + ring * cosf(a) : t->u0 + (t->u1 - t->u0) * (0.1f + 0.8f * prop_deal(0xB1Bu, k % 5)), v = ring > 0 ? (t->v0 + t->v1) * 0.5f + ring * sinf(a) : t->v0 + (t->v1 - t->v0) * (k % 5 & 1 ? 0.12f : 0.88f), z = 0.12f + 0.12f * up; cd_box(e, u + 0.4f * sinf(s * 3 + (float)k), y0 + (y1 - y0) * up, v + 0.3f * cosf(s * 2.6f + (float)k), z, z, z, 0.85f, 0.97f, 1.0f, 0); }
}
static void campus_sea_alive(const CampusEye *e, float s, unsigned now_ms) {
    static const float C[8][3] = { { 1.0f, 0.60f, 0.12f }, { 0.40f, 0.76f, 1.0f }, { 1.0f, 0.90f, 0.36f }, { 0.98f, 0.36f, 0.42f }, { 0.76f, 0.86f, 0.92f }, { 0.62f, 0.46f, 1.0f }, { 0.30f, 0.92f, 0.76f }, { 1.0f, 0.56f, 0.80f } }; const CampusTank *t; int n = bigo_campus_tanks(&t), few = SEA_FEW;
    for (int k = 0; k < n; k++, t++) {
        if (!campus_sea_seen(e, t)) continue; float u = (t->u0 + t->u1) * 0.5f, v = (t->v0 + t->v1) * 0.5f;
        if (t->live == 0) {      /* ten storeys of it: what is within a few of yours */
            float reach = CAMPUS_STOREY * (few ? 1.6f : 3.4f);
            for (int f = 0; f < 19; f++) { float y = t->y0 + 5.0f + 6.6f * (float)f; if (fabsf(y - e->y) > reach) continue; SeaWay w = { u, y, v, 11.6f, f & 1 ? -11.6f : 11.6f, 1.6f, 0.5f, 3.0f + (float)(f % 3), (float)f * 1.9f }; sea_shoal(e, &w, s, few ? 9 : 18, 2.0f, 0.95f, C[f % 8], 77u + (unsigned)f); }
            for (int f = 0; f < 5; f++) { float y = t->y0 + 12.0f + 25.0f * (float)f; if (fabsf(y - e->y) > reach) continue; SeaWay w = { u, y, v, 11.4f, 11.4f, 3.0f, 0, 5.0f, (float)f * 2.3f }; sea_shark(e, &w, s, 14.0f, now_ms); }
            for (int f = 0; f < 5; f++) { float y = t->y0 + 24.0f + 23.0f * (float)f; if (fabsf(y - e->y) > reach) continue; SeaWay w = { u, y, v, 11.7f, 11.7f, 4.0f, 0, 3.4f, (float)f * 1.7f + 3.0f }; sea_manta(e, &w, s, 6.4f); SeaWay g = { u, y + 9.0f, v, 12.0f, 12.0f, 2.0f, 0, 2.2f, (float)f * 2.9f }; sea_turtle(e, &g, s, 1.25f); }
            sea_bubbles(e, t, s, fmaxf(t->y0 + 2.0f, e->y - 26.0f), fminf(t->y1 - 1.5f, e->y + 34.0f), 13.4f);
        } else if (t->live == 1) {
            SeaWay whale = { u, 18.4f, v, 12.0f, 16.0f, 2.2f, 0, 3.2f, 0.4f }; sea_whale(e, &whale, s, 19.0f);
            for (int f = 0; f < 2; f++) { SeaWay a = { u, 13.4f + 7.0f * (float)f, v, 16.0f, 20.0f, 1.2f, 0, 5.2f, 2.6f + 2.8f * (float)f }; sea_shark(e, &a, s, 8.0f, now_ms); }
            for (int f = 0; f < 3; f++) { SeaWay a = { u, 12.6f + 4.2f * (float)f, v, 14.0f - 2.0f * (float)f, 19.0f - 3.0f * (float)f, 1.4f, 0, 3.8f, 1.2f + 2.1f * (float)f }; sea_manta(e, &a, s, 8.6f - (float)f); }
            for (int f = 0; f < 2; f++) { float m = f ? (t->g1 + t->v1) * 0.5f : (t->v0 + t->g0) * 0.5f; SeaWay a = { u, 7.2f, m, 15.0f, 5.2f, 0.8f, 0, 2.4f, 1.0f + 3.0f * (float)f }; sea_turtle(e, &a, s, 1.5f);
                for (int q = 0; q < 3; q++) { SeaWay b = { u + 3.0f * (float)(q - 1), 4.6f + 1.9f * (float)q, m, 14.0f, 5.6f, 0.5f, 0.5f, 4.0f + (float)q, (float)(q * 2 + f) }; sea_shoal(e, &b, s, few ? 9 : 22, 2.0f, 0.9f, C[(q + f * 3) % 8], 31u + (unsigned)(q + f * 3)); } }
            for (int q = 0; q < 3; q++) { SeaWay b = { u, 13.0f + 4.4f * (float)q, v, 9.0f + 4.0f * (float)q, 13.0f + 4.0f * (float)q, 1.0f, 1.2f, 5.0f, 2.0f * (float)q }; sea_shoal(e, &b, s, few ? 14 : 44, 3.4f, 1.05f, C[(q * 2 + 1) % 8], 61u + (unsigned)q); }
            sea_bubbles(e, t, s, 2.0f, 24.6f, 0);
        } else if (t->live == 3) {
            for (int q = 0; q < 4; q++) { SeaWay b = { u, t->y0 + 4.4f + 2.1f * (float)q, v, 3.2f, 10.8f, 0.6f, 0.3f, 2.2f + 0.7f * (float)q, 1.7f * (float)q }; sea_shoal(e, &b, s, few ? 9 : 20, 1.5f, 0.75f, C[(q * 3) % 8], 91u + (unsigned)q); }
            SeaWay a = { u, t->y0 + 8.0f, v, 3.0f, 9.5f, 0.8f, 0, 1.6f, 0 }; sea_turtle(e, &a, s, 1.0f); sea_bubbles(e, t, s, t->y0 + 2.0f, t->y1 - 1.0f, 0);
        }
    }
}

/* ---- water, glass and what one sees through, last. In the campus' own places ----------------------------------------------------------------------------------------- */
static void sea_face(float ua, float va, float ub, float vb, float y0, float y1, const float *lo, const float *hi) { glColor4fv(lo); glVertex3f(ua, y0, va); glVertex3f(ub, y0, vb); glColor4fv(hi); glVertex3f(ub, y1, vb); glVertex3f(ua, y1, va); }
static void sea_jelly(float u, float y, float v, float r, float beat, const float *c) {
    enum { M = 10, K = 4 }; float open = 1.0f + 0.16f * sinf(beat), tall = 1.0f - 0.18f * sinf(beat); glBegin(GL_TRIANGLES);
    for (int k = 0; k < K; k++) for (int m = 0; m < M; m++) { float a0 = 1.65f * (float)k / K, a1 = 1.65f * (float)(k + 1) / K, b0 = 6.2832f * (float)m / M, b1 = 6.2832f * (float)(m + 1) / M, p[4][3]; for (int i = 0; i < 4; i++) { float a = i & 1 ? a1 : a0, b = i & 2 ? b1 : b0, w = r * open * sinf(a); p[i][0] = u + w * cosf(b); p[i][1] = y + r * tall * cosf(a) * 0.85f; p[i][2] = v + w * sinf(b); } float s0 = 0.30f + 0.12f * (float)k, s1 = 0.42f + 0.12f * (float)k;
        glColor4f(c[0], c[1], c[2], s0); glVertex3fv(p[0]); glColor4f(c[0], c[1], c[2], s1); glVertex3fv(p[1]); glVertex3fv(p[3]); glColor4f(c[0], c[1], c[2], s0); glVertex3fv(p[0]); glVertex3fv(p[2]); glColor4f(c[0], c[1], c[2], s1); glVertex3fv(p[3]); }
    for (int m = 0; m < 7; m++) { float b = 0.8976f * (float)m, w = r * (m & 1 ? 0.35f : 0.8f) * open, pu = u + w * cosf(b), pv = v + w * sinf(b), py = y - 0.05f * r; int n = m & 1 ? 4 : 6; for (int k = 0; k < n; k++) { float t = (float)(k + 1) / (float)n, qu = u + w * (1 - 0.3f * t) * cosf(b) + 0.34f * r * t * sinf(beat - 2.6f * t + (float)m), qv = v + w * (1 - 0.3f * t) * sinf(b) + 0.34f * r * t * cosf(beat * 0.8f - 2.2f * t), qy = y - r * t * (m & 1 ? 1.7f : 2.9f), f = (m & 1 ? 0.24f : 0.09f) * r * (1.0f - 0.7f * t), a = 0.75f * (1 - 0.6f * t); glColor4f(c[0], c[1], c[2], a); glVertex3f(pu - f, py, pv); glVertex3f(pu + f, py, pv); glVertex3f(qu, qy, qv); glVertex3f(pu, py, pv - f); glVertex3f(pu, py, pv + f); glVertex3f(qu, qy, qv); pu = qu; pv = qv; py = qy; } }
    glEnd();
}
static void campus_sea_water(const CampusEye *e, float s) {
    static const float J[5][3] = { { 1.0f, 0.50f, 0.86f }, { 0.52f, 0.78f, 1.0f }, { 0.80f, 0.56f, 1.0f }, { 1.0f, 0.76f, 0.52f }, { 0.50f, 1.0f, 0.90f } }; const CampusTank *t; int n = bigo_campus_tanks(&t), few = SEA_FEW; glDisable(GL_TEXTURE_2D);
    for (int k = 0; k < n; k++, t++) {
        if (!campus_sea_seen(e, t)) continue; float u = (t->u0 + t->u1) * 0.5f, v = (t->v0 + t->v1) * 0.5f, a = (t->u1 - t->u0) * 0.5f, b = (t->v1 - t->v0) * 0.5f, y0 = t->y0 + 1.5f, y1 = t->y1 - 0.9f;
        if (t->live == 2) { float lo[4] = { 0.10f, 0.05f, 0.34f, 0.62f }, hi[4] = { 0.28f, 0.10f, 0.56f, 0.46f }; glBegin(GL_QUADS); sea_face(t->u0, t->v1, t->u1, t->v1, y0, t->y1, lo, hi); glEnd(); for (int j = 0; j < (few ? 7 : 13); j++) { float p = fmodf(prop_deal(0x3E1u, j) + s * 0.012f * (1.0f + prop_deal(0x3E2u, j)), 1.0f), x = t->u0 + 2.4f + (2 * a - 4.8f) * ((float)j + 0.5f) / (few ? 7.0f : 13.0f); sea_jelly(x + 0.8f * sinf(s * 0.3f + (float)j), t->y0 + 4.6f + 7.2f * (0.5f - 0.5f * cosf(6.2832f * p)), v + 1.2f * sinf(s * 0.24f + 2.1f * (float)j), 0.9f + 0.7f * prop_deal(0x3E3u, j), s * 2.3f + 1.3f * (float)j, J[j % 5]); }
            glBegin(GL_QUADS); lo[3] = 0.26f; hi[3] = 0.16f; sea_face(t->u0, t->v0, t->u1, t->v0, y0, t->y1, lo, hi); sea_face(t->u0, t->v0, t->u0, t->v1, y0, t->y1, lo, hi); sea_face(t->u1, t->v0, t->u1, t->v1, y0, t->y1, lo, hi); glEnd(); continue; }
        if (t->live == 0) for (int j = 0; j < 14; j++) { float y = t->y0 + 7.0f + 8.4f * (float)j, g = s * 0.10f + 2.4f * (float)j; if (fabsf(y - e->y) > CAMPUS_STOREY * (few ? 1.2f : 2.6f)) continue; sea_jelly(u + 12.4f * cosf(g), y + 1.4f * sinf(s * 0.5f + (float)j), v + 12.4f * sinf(g), 1.1f, s * 2.2f + (float)j, J[j % 5]); }
        /* light that comes down through it */
        glBlendFunc(GL_SRC_ALPHA, GL_ONE); glBegin(GL_QUADS); float yt = t->round ? fminf(y1, e->y + 40.0f) : y1, yb = t->round ? fmaxf(y0, yt - 60.0f) : y0;
        for (int j = 0; j < (few ? 4 : 9); j++) { float g = 2.4f * (float)j, r = t->round ? a * 0.80f : 0, x = t->round ? u + r * cosf(g) : t->u0 + 2 * a * (0.10f + 0.8f * prop_deal(0x9A1u, j)), z = t->round ? v + r * sinf(g) : t->v0 + 2 * b * (0.08f + 0.84f * prop_deal(0x9A2u, j)), w = 1.3f + 1.2f * prop_deal(0x9A3u, j), on = 0.075f * (0.5f + 0.5f * sinf(s * 0.7f + 1.9f * (float)j)); if (t->gap && z > t->g0 - 3.0f && z < t->g1 + 3.0f) z = j & 1 ? t->g0 - 4.0f : t->g1 + 4.0f; float lean = t->round ? 0 : fminf(3.0f, t->u1 - 3.0f - x) * 0.6f;
            for (int q = 0; q < 2; q++) { float du = q ? 0 : w * 0.5f, dv = q ? w * 0.5f : 0; glColor4f(0.60f, 0.95f, 1.0f, on); glVertex3f(x - du, yt, z - dv); glVertex3f(x + du, yt, z + dv); glColor4f(0.40f, 0.85f, 1.0f, 0); glVertex3f(x + lean + du * 1.6f, yb, z + dv * 1.6f); glVertex3f(x + lean - du * 1.6f, yb, z - dv * 1.6f); } }
        glEnd(); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        const float lo[4] = { 0.02f, 0.24f, 0.42f, 0.36f }, hi[4] = { 0.14f, 0.60f, 0.72f, 0.24f }, top[4] = { 0.62f, 0.92f, 0.96f, 0.34f }; glBegin(GL_QUADS);
        if (t->round) {      /* only as much of it as is before you */
            float c0 = fmaxf(y0, e->y - CAMPUS_STOREY * ((float)CAMPUS_UP + 1.0f)), c1 = fminf(y1, e->y + CAMPUS_STOREY * ((float)CAMPUS_UP + 1.0f)); if (e->in < 0) c0 = fmaxf(c0, 0); int M = few ? 16 : 32; float q0 = (c0 - y0) / (y1 - y0), q1 = (c1 - y0) / (y1 - y0), l[4], h[4]; for (int j = 0; j < 4; j++) { l[j] = lo[j] + (hi[j] - lo[j]) * q0; h[j] = lo[j] + (hi[j] - lo[j]) * q1; }
            for (int m = 0; m < M; m++) { float g = 6.2832f * (float)m / (float)M, q = 6.2832f * (float)(m + 1) / (float)M, r = a - 0.1f; sea_face(u + r * cosf(g), v + r * sinf(g), u + r * cosf(q), v + r * sinf(q), c0, c1, l, h); if (c1 > y1 - 1.0f) { glColor4fv(top); glVertex3f(u, y1, v); glVertex3f(u, y1, v); glVertex3f(u + r * cosf(g), y1, v + r * sinf(g)); glVertex3f(u + r * cosf(q), y1, v + r * sinf(q)); } }
        } else {
            sea_face(t->u0, t->v0, t->u1, t->v0, y0, y1, lo, hi); sea_face(t->u0, t->v1, t->u1, t->v1, y0, y1, lo, hi);
            for (int side = 0; side < 2; side++) { float x = side ? t->u1 : t->u0;
                if (!t->gap) { sea_face(x, t->v0, x, t->v1, y0, y1, lo, hi); continue; }
                sea_face(x, t->v0, x, t->g0, y0, y1, lo, hi); sea_face(x, t->g1, x, t->v1, y0, y1, lo, hi); float r = (t->g1 - t->g0) * 0.5f, c = (t->g0 + t->g1) * 0.5f, m[4]; for (int j = 0; j < 4; j++) m[j] = (lo[j] + hi[j]) * 0.5f;
                for (int j = 0; j < 12; j++) { float p = 3.14159f * (float)j / 12.0f, q = 3.14159f * (float)(j + 1) / 12.0f, za = c - r * cosf(p), zb = c - r * cosf(q), ya = 4.0f + (CAMPUS_ARCH - 4.0f) * sinf(p), yb2 = 4.0f + (CAMPUS_ARCH - 4.0f) * sinf(q); glColor4fv(m); glVertex3f(x, ya, za); glVertex3f(x, yb2, zb); glColor4fv(hi); glVertex3f(x, y1, zb); glVertex3f(x, y1, za); } }
            glColor4fv(top); for (int i = 0; i < 6; i++) for (int j = 0; j < 6; j++) { float x0 = t->u0 + 2 * a * (float)i / 6.0f, x1 = x0 + 2 * a / 6.0f, z0 = t->v0 + 2 * b * (float)j / 6.0f, z1 = z0 + 2 * b / 6.0f; 
                #define SURF(X, Z) glVertex3f(X, y1 - 0.25f + 0.22f * sinf(s * 1.4f + (X) * 0.4f + (Z) * 0.3f), Z)
                SURF(x0, z0); SURF(x1, z0); SURF(x1, z1); SURF(x0, z1); }
                #undef SURF
            if (t->gap) { float r = (t->g1 - t->g0) * 0.5f, c = (t->g0 + t->g1) * 0.5f; for (int j = -1; j <= 12; j++) { float za, zb, ya, yb2; if (j < 0) { za = zb = c - r; ya = 0; yb2 = 4.0f; } else if (j == 12) { za = zb = c + r; ya = 4.0f; yb2 = 0; } else { float p = 3.14159f * (float)j / 12.0f, q = 3.14159f * (float)(j + 1) / 12.0f; za = c - r * cosf(p); zb = c - r * cosf(q); ya = 4.0f + (CAMPUS_ARCH - 4.0f) * sinf(p); yb2 = 4.0f + (CAMPUS_ARCH - 4.0f) * sinf(q); }
                float g = 0.10f + 0.07f * sinf(s * 1.6f + 0.9f * (float)j); glColor4f(0.40f, 0.86f, 0.98f, g); glVertex3f(t->u0, ya, za); glVertex3f(t->u0, yb2, zb); glColor4f(0.40f, 0.86f, 0.98f, 0.27f - g); glVertex3f(t->u1, yb2, zb); glVertex3f(t->u1, ya, za); } }
        }
        glEnd();
    }
}
#endif

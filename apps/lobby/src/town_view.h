/* town_view.h -- COZYTOWN's town, drawn: what is on the streets that is not a box of the level, and everybody in them. Included by bigo_cozy_draw.c, whose
 * tools it uses (fb, in, out, item, thought, glow, fire). What there is to see is what there is: the heaps on the market's counters are its stock, a sign over a
 * door says what whoever lives there does, a window is lit when somebody is up behind it. The houses themselves are packages/world/bigo_isles.c's. */
#ifndef TOWN_VIEW_H
#define TOWN_VIEW_H
#include "bigo_bodies.h"
#include "../../../packages/common/humanoid.h"

int town_good(int); int town_target(int, int); int town_plot(int, int); int town_plots(void); int town_makes(int, int); int town_site_of(int); int town_mood_level(int); int town_dream_at(int);
char *town_trade_name(int); char *town_mood_word(int); char *town_dream_short(int); char *town_bond_word(int); char *town_event(int); char *town_doing(int); char *snug_lesson_do(int); int snug_lessons(void); int snug_lesson_who(int); int snug_lesson_of(int);
_Static_assert(BIGO_BODY_MIRROR - BIGO_BODY_CAMPUS >= TOWN_FOLK, "a walk for each of them: the university's, where you are not");

static int town_sign(int trade) { static const int G[12] = { 29, 21, 84, 9, 33, 64, 14, 46, 61, 65, 32, 73 }; return G[trade < 0 || trade > 11 ? 0 : trade]; }
static void town_lit(float k, Rgb c, float x, float y, float z, float w, float h, float d) { const float was[3] = { g_lit[0], g_lit[1], g_lit[2] }; for (int j = 0; j < 3; j++) g_lit[j] += (1.0f - g_lit[j]) * k; fb(x, y, z, w, h, d, c); for (int j = 0; j < 3; j++) g_lit[j] = was[j]; }
static void town_bed(float x, float z, int k) { static const Rgb Q[5] = { { 96, 126, 172 }, { 190, 86, 78 }, { 104, 150, 96 }, { 206, 160, 74 }, { 148, 104, 160 } }; in(x, 0.3f, z, 0, 1); fb(0, 0.4f, 0, 1.0f, 0.3f, 2.0f, C(150, 108, 70)); fb(0, 0.78f, 0, 0.95f, 0.14f, 1.9f, C(248, 244, 232)); fb(0, 0.90f, 0.5f, 1.02f, 0.1f, 1.45f, Q[k % 5]); fb(0, 0.98f, -1.5f, 0.7f, 0.13f, 0.34f, C(255, 252, 246)); out(); }
/* what stands before the door of somebody who works at home; they stand behind it, and look at the street (+z) */
static void town_bench(int trade, int busy) {
    const Rgb w = C(168, 122, 80), d = C(120, 84, 56), iron = C(116, 122, 132), clay = C(186, 112, 82);
    fb(0, 1.15f, 0, 1.9f, 0.10f, 0.75f, w); for (int k = 0; k < 4; k++) fb(k & 1 ? 1.7f : -1.7f, 0.55f, k & 2 ? 0.55f : -0.55f, 0.11f, 0.55f, 0.11f, d);
    switch (trade) {
    case 2: fb(3.2f, 0.9f, 0, 0.95f, 0.9f, 0.9f, C(176, 120, 96)); fb(3.2f, 1.95f, 0, 0.7f, 0.2f, 0.7f, C(160, 106, 84)); town_lit(1, C(255, 168, 74), 3.2f, 0.8f, 0.92f, 0.42f, 0.34f, 0.03f); for (int k = 0; k < 3; k++) { in(-1.1f + 0.95f * (float)k, 1.25f, 0, 20.0f * (float)k, 0.42f); item(84); out(); } break;
    case 4: in(-0.8f, 1.25f, 0, 0, 0.55f); item(33); out(); in(0.9f, 1.25f, 0.1f, 40.0f, 0.5f); item(55); out(); fb(3.0f, 0.4f, 0, 0.9f, 0.4f, 0.5f, C(192, 142, 92)); break;
    case 5: fb(0, 1.5f, 0, 0.5f, 0.12f, 0.5f, iron); in(0, 1.62f, 0, busy ? 400.0f * g_t : 0, 0.55f); item(64); out(); fb(2.9f, 0.45f, 0, 0.6f, 0.45f, 0.6f, clay); break;
    case 7: fb(2.9f, 0.5f, 0, 0.35f, 0.5f, 0.35f, d); fb(2.9f, 1.15f, 0, 0.32f, 0.17f, 0.62f, iron); fb(2.9f, 1.22f, 0.8f, 0.14f, 0.09f, 0.24f, iron); fb(-3.0f, 0.6f, 0, 0.8f, 0.6f, 0.8f, C(110, 104, 100)); if (busy) fire(-3.0f, 1.1f, 0, 0.7f); in(0, 1.25f, 0, 0, 0.5f); item(46); out(); break;
    case 8: for (int e = -1; e <= 1; e += 2) fb(1.3f * (float)e, 2.1f, 0, 0.09f, 1.0f, 0.09f, d); fb(0, 3.0f, 0, 1.4f, 0.08f, 0.08f, d); for (int k = 0; k < 5; k++) fb(0, 1.5f + 0.28f * (float)k, 0, 1.15f, 0.13f, 0.04f, CLOTHS[k]); break;
    case 10: in(-0.8f, 1.25f, 0, 50.0f * g_t, 0.5f); item(32); out(); in(0.9f, 1.25f, 0, 20, 0.45f); item(73); out(); break;
    default: in(0, 1.25f, 0, 20, 0.5f); item(town_sign(trade)); out(); break;
    }
}
static void town_ferry(const BigoIsle *q, int home) {      /* a broad boat at the jetty with a bench round it, and a sign to say so */
    const float x = q->jx1 - 12.0f, z = q->jz, s = -(float)q->jway /* the side the other boats are not on */, y = 0.15f + 0.12f * sinf(1.3f * g_t); (void)home; const Rgb hull = C(66, 110, 128), wood = C(168, 124, 82), cream = C(246, 238, 218);
    in(q->jx0 + 12.0f, y, z + s * (q->jwide * 0.5f + 4.6f), 0, 1); glRotatef(1.5f * sinf(1.1f * g_t), 1, 0, 0);
    fb(0, 0.5f, 0, 7.0f, 0.9f, 2.9f, hull); fb(-7.6f, 0.7f, 0, 0.9f, 0.8f, 2.1f, hull); fb(7.4f, 0.7f, 0, 0.7f, 0.8f, 2.4f, hull); fb(0, 1.45f, 0, 7.2f, 0.1f, 3.0f, wood); for (int e = -1; e <= 1; e += 2) { fb(0, 2.0f, 2.8f * (float)e, 7.0f, 0.45f, 0.14f, cream); fb(-1.0f, 1.9f, 2.0f * (float)e, 4.4f, 0.14f, 0.5f, wood); } fb(5.0f, 2.8f, 0, 1.3f, 1.3f, 1.5f, cream); fb(5.0f, 4.2f, 0, 1.6f, 0.12f, 1.8f, C(190, 80, 66)); fb(3.68f, 3.1f, 0, 0.03f, 0.5f, 1.1f, C(70, 92, 104)); stick(-3.0f, 1.5f, 0, -3.0f, 7.6f, 0, 0.09f, wood); fb(-2.0f, 6.9f, 0.2f * sinf(3.0f * g_t), 0.9f, 0.5f, 0.04f, C(250, 200, 80)); out();
    in(x + 3.0f, q->jy, z + s * 3.9f, s > 0 ? 180.0f : 0.0f, 1); fb(0, 1.3f, 0, 0.11f, 1.3f, 0.11f, wood); fb(0, 2.7f, 0.1f, 1.3f, 0.62f, 0.07f, hull); fb(0, 2.7f, 0.18f, 1.16f, 0.5f, 0.02f, cream); glPushMatrix(); glTranslatef(0, 2.34f, 0.24f); glScalef(0.56f, 0.56f, 0.2f); item(54); glPopMatrix(); out();
}
static void town_field(const BigoTown *t) {
    const Rgb soil = C(104, 74, 52), leaf = C(88, 146, 66), gold = C(226, 190, 96); const float y0 = 0.05f;
    for (int r = 0; r < 7; r++) { const float v = 86.0f - 18.0f + 6.0f * (float)r; fb(-128.0f, y0 + 0.14f, v, 21.0f, 0.16f, 1.5f, soil);
        for (int k = 0; k < 11; k++) { const float u = -148.0f + 4.0f * (float)k, sw = 0.10f * sinf(1.8f * g_t + 0.6f * (float)(k + r)); if (r & 1) { for (int e = 0; e < 3; e++) { fb(u + 0.55f * (float)(e - 1) + sw, y0 + 1.15f, v + 0.3f * (float)(e & 1), 0.07f, 0.85f, 0.07f, gold); fb(u + 0.55f * (float)(e - 1) + 1.5f * sw, y0 + 2.1f, v + 0.3f * (float)(e & 1), 0.15f, 0.34f, 0.15f, shade(gold, 1.12f)); } } else { fb(u, y0 + 0.6f, v, 0.8f, 0.24f, 0.75f, leaf); if ((k * 7 + r * 3 + t->day) % 3 == 0) { in(u + 0.4f, y0 + 0.4f, v + 0.5f, 30.0f * (float)k, 0.62f); item(29); out(); } } } }
    fb(-150.5f, 2.2f, 86.0f, 0.12f, 2.2f, 0.12f, C(120, 84, 56)); fb(-150.5f, 3.2f, 86.0f, 0.1f, 0.1f, 1.5f, C(120, 84, 56)); fb(-150.5f, 3.0f, 86.0f, 0.34f, 0.7f, 0.6f, C(176, 84, 72)); fb(-150.5f, 4.2f, 86.0f, 0.42f, 0.4f, 0.42f, C(226, 196, 140)); fb(-150.5f, 4.7f, 86.0f, 0.8f, 0.1f, 0.8f, C(150, 110, 60));      /* it scares nobody */
}
static void town_things(const BigoCozy *c, float hx, float hz, unsigned now) {
    const BigoTownRun *w = &c->town; const BigoTown *t = &w->t; const BigoIsle *q = &w->q; const float X = q->pad[0].x, Y = q->pad[0].y, Z = q->pad[0].z, mu = hx - X, mv = hz - Z; const Rgb wood = C(150, 108, 70), cream = C(250, 244, 230), warm = C(255, 214, 130);
    glPushMatrix(); glTranslatef(X, Y, Z); face_begin();
    #define NEAR(U, V, D) (hypotf(mu - (U), mv - (V)) < (D))
    /* the fountain: where the tent stood */
    for (int k = 0; k < 2; k++) { in(0, 1.78f + 0.02f * (float)k, -12.0f, 45.0f * (float)k, 1); fb(0, 0, 0, 2.5f, 0.05f, 2.5f, C(108, 184, 206)); out(); } for (int k = 0; k < 12; k++) { float a = 0.5236f * (float)k, e = g_t * 1.3f + 0.17f * (float)k; e -= floorf(e); fb((0.5f + 2.2f * e) * cosf(a), 5.5f + 2.4f * e - 6.0f * e * e, -12.0f + (0.5f + 2.2f * e) * sinf(a), 0.13f, 0.16f, 0.13f, C(206, 236, 246)); } fb(0, 5.7f, -12.0f, 0.9f, 0.14f, 0.9f, C(190, 186, 176));
    /* the market's counters: what there is, in heaps */
    for (int k = 0; k < TOWN_GOODS && NEAR(0, -28, 130); k++) {
        const float x = (k < 7 ? -14.0f : 4.0f) + 1.68f * (float)(k % 7), fill = (float)t->stock[k] / (float)town_target(k, t->people < 1 ? 1 : t->people); const int n = t->stock[k] <= 0 ? 0 : fill < 0.35f ? 1 : fill < 0.8f ? 2 : fill < 1.4f ? 3 : 5; for (int e = 0; e < n; e++) { in(x + (e == 1 || e == 4 ? 0.34f : e == 2 ? -0.34f : 0), 3.55f + (e > 2 ? 0.55f : 0), -28.4f + (e == 0 || e == 3 ? 0.35f : -0.35f), 47.0f * (float)(e + k), 0.44f); item(town_good(k)); out(); }
        if (!n) fb(x, 3.56f, -28.2f, 0.3f, 0.02f, 0.3f, C(90, 70, 54));
    }
    for (int k = 0; k < 12; k++) fb(-16.5f + 3.0f * (float)k, 9.2f, -21.4f, 1.5f, 0.7f, 0.10f, k & 1 ? cream : C(206, 84, 72));
    /* the town's book, open */
    in(24.0f, 3.1f, -13.0f, 0, 1); glRotatef(18.0f, 1, 0, 0); fb(0, 0.05f, 0, 1.15f, 0.07f, 0.75f, C(120, 62, 48)); for (int e = -1; e <= 1; e += 2) { fb(0.54f * (float)e, 0.18f, 0, 0.52f, 0.08f, 0.68f, cream); for (int k = 0; k < 4; k++) fb(0.54f * (float)e, 0.27f, -0.42f + 0.25f * (float)k, 0.38f, 0.01f, 0.03f, C(120, 110, 104)); } out();
    /* the last best thing anybody made, where all can see it */
    fb(-24.0f, 0.9f, -13.0f, 1.3f, 0.9f, 1.3f, C(190, 186, 176)); fb(-24.0f, 1.85f, -13.0f, 1.55f, 0.1f, 1.55f, C(206, 202, 192)); if (t->arts) { in(-24.0f, 1.95f, -13.0f, 14.0f * g_t, 1.5f); item(town_sign(t->art[t->arts - 1].trade)); out(); glow(-24.0f, 3.2f, -13.0f, 2.6f, warm, 0.10f + 0.24f * g_lamp); }
    /* the inn: its sign, its tables, the bar */
    stick(4.2f, 9.2f, 21.0f, 4.2f, 9.2f, 18.0f, 0.09f, wood); fb(4.2f, 7.9f, 18.6f, 0.08f, 1.0f, 1.1f, C(96, 64, 46)); glPushMatrix(); glTranslatef(4.05f, 7.3f, 18.6f); glRotatef(-90, 0, 1, 0); glScalef(1.0f, 1.0f, 0.3f); item(65); glPopMatrix();
    if (NEAR(0, 30, 90)) { for (int k = 0; k < 10; k++) { const float x = -11.2f + 5.2f * (float)(k % 5), z = k < 5 ? 25.6f : 31.4f; if (k == 7 || k == 2) continue; fb(x, 1.5f, z, 0.9f, 0.07f, 0.9f, C(150, 104, 66)); fb(x, 0.9f, z, 0.13f, 0.6f, 0.13f, wood); if ((k + t->day) % 3) { in(x + 0.2f, 1.58f, z, 40.0f * (float)k, 0.4f); item(k & 1 ? 64 : 65); out(); } for (int e = -1; e <= 1; e += 2) fb(x + 1.55f * (float)e, 0.75f, z, 0.34f, 0.45f, 0.34f, C(126, 88, 58)); } for (int k = 0; k < 8; k++) fb(7.4f + 1.0f * (float)k, 5.4f, 38.0f, 0.16f, 0.5f, 0.16f, CLOTHS[(k * 5) % 6]); fb(11.0f, 4.85f, 38.0f, 4.4f, 0.07f, 0.3f, wood); fire(-12.0f, 0.4f, 37.4f, 0.9f); }
    town_field(t);
    /* the pit, the wood: what has been dug and felled */
    if (NEAR(142, 92, 130)) { for (int k = 0; k < 5; k++) fb(142.0f + 3.4f * cosf(1.3f * (float)k), 0.3f, 92.0f + 3.4f * sinf(1.3f * (float)k), 1.5f - 0.2f * (float)k, 0.5f + 0.12f * (float)k, 1.3f, k & 1 ? C(186, 112, 82) : C(150, 104, 84)); in(136.0f, 0.1f, 86.0f, 30, 1); fb(0, 1.0f, 0, 1.5f, 0.5f, 1.0f, wood); fb(0, 1.6f, 0, 1.2f, 0.2f, 0.8f, C(186, 112, 82)); for (int e = -1; e <= 1; e += 2) fb(0, 0.5f, 1.1f * (float)e, 0.5f, 0.5f, 0.1f, C(84, 64, 50)); out(); }
    if (NEAR(146, -98, 130)) for (int k = 0; k < 9; k++) { in(140.0f, 0.2f + 0.66f * (float)(k > 6 ? 2 : k > 3 ? 1 : 0), -90.0f + 0.9f * (float)(k > 6 ? k - 6 : k > 3 ? k - 4 : k), 0, 1); item(9); out(); }
    /* the houses */
    for (int k = 0; k < TOWN_PLOTS; k++) {
        const TownPlot *p = &t->plot[k]; const float u = (float)town_plot(k, 0), v = (float)town_plot(k, 1), o = town_plot(k, 2) == 2 ? 1.0f : -1.0f; if (!NEAR(u, v, 260)) continue;
        if (p->state != 2) { if (!p->state) { fb(u - 6.0f, 2.9f, v + o * 6.0f, 0.9f, 0.5f, 0.06f, cream); fb(u - 6.0f, 2.9f, v + o * 6.08f, 0.16f, 0.26f, 0.03f, C(196, 84, 70)); } else if (p->planks) for (int e = 0; e < p->planks && e < 12; e++) fb(u - 2.2f + 2.2f * (float)(e % 3), 2.2f + 0.22f * (float)(e / 3), v - o * 9.7f, 1.0f, 0.1f, 0.9f, e & 1 ? C(192, 142, 92) : C(214, 164, 112)); continue; }
        int lives = 0, up = 0, trade = -1, busy = 0, asleep[2] = { -1, -1 }, ns = 0; for (int i = 0; i < TOWN_FOLK; i++) if (t->of[i].on && t->of[i].plot == k) { lives++; if (trade < 0 || t->plot[k].owner == t->of[i].serial) trade = t->of[i].trade; up += t->of[i].site == k && t->of[i].act != TA_SLEEP && t->of[i].act != TA_WORK; busy |= t->of[i].site == k && t->of[i].act == TA_WORK; if (ns < 2) asleep[ns++] = i; } (void)asleep;
        if (p->owner == -1) trade = -2;
        if (NEAR(u, v, 120)) {
            for (int e = -1; e <= 1; e += 2) { fb(u + 4.9f * (float)e, 2.3f, v + o * 7.0f, 1.3f, 0.3f, 0.34f, wood); for (int n = 0; n < 4 && lives; n++) fb(u + 4.9f * (float)e - 0.9f + 0.6f * (float)n, 2.85f, v + o * 7.0f, 0.2f, 0.26f, 0.2f, CLOTHS[(n + k) % 6]); }
            town_bed(u - 5.4f, v - o * 2.6f, k); if (lives > 1) town_bed(u - 2.9f, v - o * 2.6f, k + 2); fb(u + 4.4f, 1.5f, v - o * 3.0f, 1.4f, 0.08f, 0.9f, C(160, 114, 74)); fb(u + 4.4f, 0.9f, v - o * 3.0f, 0.15f, 0.6f, 0.15f, wood); fb(u, 0.34f, v, 2.2f, 0.03f, 1.6f, CLOTHS[(k * 3) % 6]);
            if (trade >= 0 || trade == -2) { stick(u + 3.4f, 8.6f, v + o * 6.5f, u + 3.4f, 8.6f, v + o * 8.4f, 0.07f, wood); in(u + 3.4f, 7.1f, v + o * 7.8f, 90, 0.95f); item(trade == -2 ? 72 : town_sign(trade)); out(); }
            if (trade >= 0 && town_site_of(trade) < 0) { in(u + 4.4f, 0, v + o * 11.4f, o > 0 ? 0 : 180, 1); town_bench(trade, busy); out(); }
            if (p->leaks) fb(u - 2.0f, 11.6f, v + o * 3.0f, 1.3f, 0.1f, 1.3f, C(120, 150, 190));
        }
        const unsigned h = city_hash(q->h, k, 41, 0x70A5u); if (up && NEAR(u, v, 200)) for (int e = 0; e < 4; e++) { float a = g_t * 0.22f + 0.25f * (float)e + 0.1f * (float)k; a -= floorf(a); g_al = 0.30f * (1.0f - a); const float s = 0.35f + 1.1f * a; fb(u + (h >> 11 & 1u ? 4.6f : -4.6f) + 2.2f * a + 0.3f * sinf(3.0f * a + (float)k), 16.4f + 6.0f * a, v - o * 3.0f, s, s, s, C(236, 234, 230)); } g_al = 1.0f;
        if (g_lamp > 0.05f) { if (up) glow(u, 5.0f, v + o * 4.0f, 7.0f, warm, 0.42f * g_lamp); else if (lives) glow(u, 8.0f, v + o * 7.2f, 2.2f, warm, 0.20f * g_lamp); }
    }
    /* lamps along the streets, and between the market and the inn */
    for (int k = 0; k < 14; k++) { static const float L[14][2] = { { -165, 8 }, { -128, -8 }, { -100, 8 }, { -72, -8 }, { -36, 12 }, { 36, 12 }, { 72, -8 }, { 100, 8 }, { 128, -8 }, { 162, 8 }, { -46, 62 }, { 46, 62 }, { -46, -62 }, { 46, -62 } }; const float u = L[k][0], v = L[k][1]; if (!NEAR(u, v, 200)) continue; fb(u, 2.6f, v, 0.14f, 2.6f, 0.14f, C(70, 62, 60)); fb(u, 5.9f, v, 0.5f, 0.08f, 0.5f, C(70, 62, 60)); town_lit(g_lamp, mixc(C(214, 206, 186), C(255, 226, 150), g_lamp), u, 5.4f, v, 0.32f, 0.42f, 0.32f); if (g_lamp > 0.05f) glow(u, 5.4f, v, 4.6f, warm, 0.36f * g_lamp); }
    string_(-34.0f, 21.0f, 9.0f, 0, 20.8f, 11.0f, 9, 1); string_(0, 20.8f, 11.0f, 34.0f, 21.0f, 9.0f, 9, 1); if (g_lamp > 0.05f) { string_glows(-34.0f, 21.0f, 9.0f, 0, 20.8f, 11.0f, 9); string_glows(0, 20.8f, 11.0f, 34.0f, 21.0f, 9.0f, 9); glow(0, 6.0f, 24.0f, 12.0f, warm, 0.34f * g_lamp); glow(0, 7.0f, -28.0f, 12.0f, warm, 0.26f * g_lamp); }
    for (int e = -1; e <= 1; e += 2) fb(34.0f * (float)e, 4.5f, 21.0f, 0.14f, 4.5f, 0.14f, wood);
    #undef NEAR
    glPopMatrix(); (void)now;
}
static void town_people(const BigoCozy *c, float hx, float hz, unsigned now) {
    static CitizenAvatar look[TOWN_FOLK]; static int whose[TOWN_FOLK]; static unsigned seed; const BigoTownRun *w = &c->town; const BigoTown *t = &w->t; if (!w->there) return; if (seed != t->seed) { memset(whose, 0, sizeof whose); seed = t->seed; }
    for (int i = 0; i < TOWN_FOLK; i++) {
        const TownFolk *f = &t->of[i]; const TownBody *b = &w->body[i]; if (!f->on || b->hid || hypotf(b->x - hx, b->z - hz) > 230.0f) continue; if (whose[i] != f->serial) { bigo_town_look(t, f->serial, &look[i]); whose[i] = f->serial; }
        BigoBodyPose q; memset(&q, 0, sizeof q); q.id = BIGO_BODY_CAMPUS + i; q.x = b->x; q.y = b->y; q.z = b->z; q.now_ms = now; q.scale = 1.0f; q.light = 1.0f - 0.25f * g_lamp; q.who = &look[i]; q.turn = b->turn; float up = 0; const int there = b->at >= b->n, says = (c->speaker == TOWN_SPEAKS + i && now < c->words_until) || (b->talks && now < b->talk_till && (now / 1700u + (unsigned)(i < b->talks - 1 ? i : b->talks - 1)) % 2u == (i < b->talks - 1 ? 0u : 1u));
        q.talk = says ? 1.0f : 0;
        if (there) switch (f->act) {
        case TA_SLEEP: if (b->in) { q.tumble = -86.0f; up = 0.86f; } break;
        case TA_WORK: if (f->trade == 1) { q.holds = 0; q.type = 0.55f; } else if (f->trade == 0 || f->trade == 6) { q.bend = 26.0f + 18.0f * sinf((float)now * 0.0035f + (float)i); q.drop = 0.3f; q.type = 0.8f; } else if (f->trade == 3) { const float a = sinf((float)now * 0.0045f + (float)i); q.lift = a > 0 ? a : 0; q.bend = a < 0 ? -20.0f * a : 0; } else q.type = says ? 0 : 1.0f; break;
        case TA_BUILD: { const float a = sinf((float)now * 0.006f + (float)i); q.lift = a > 0 ? 0.7f * a : 0; q.type = a > 0 ? 0 : 0.8f; break; }
        case TA_EAT: q.holds = BIGO_HOLDS_FOOD; break;
        case TA_INN: q.holds = (i + (int)(now / 5000u)) % 3 ? BIGO_HOLDS_CUP : 0; break;
        case TA_PARTY: { const float a = (float)now * (0.0085f + 0.0006f * (float)(i % 5)) + (float)i, s = sinf(a); const unsigned how = (now / 5200u + (unsigned)i) % 4u; up = 0.16f * fabsf(s); q.lift = how == 0u ? 0.55f + 0.35f * s : 0; q.wave = how == 1u ? 1.0f : 0; q.talk = how == 2u ? 1.0f : q.talk; q.turn = 16.0f * sinf(a * 0.5f); q.roll = 7.0f * s; break; }
        case TA_PLAY: q.type = 0.6f; q.roll = 4.0f * sinf((float)now * 0.005f); break;
        case TA_CRAFT: q.type = 1.0f; q.bend = 8.0f; break;
        case TA_MOPE: q.bend = 14.0f; break;
        default: break;
        } else if (f->act == TA_GIFT) q.holds = BIGO_HOLDS_TRAY; else if (f->leaves) q.holds = BIGO_HOLDS_CASE; else if (f->mood < 30) q.bend = 9.0f;
        shadow(b->x, b->y, b->z, 0.9f); glPushMatrix(); glTranslatef(b->x, b->y + up, b->z); glRotatef(b->yaw, 0, 1, 0); bigo_body_draw(BIGO_BODY_CITIZEN, &q); glPopMatrix();
    }
    face_begin();
    for (int i = 0; i < TOWN_FOLK; i++) {      /* over their heads: what they would like and you have; that they talk; that they cannot be spoken to */
        const TownFolk *f = &t->of[i]; const TownBody *b = &w->body[i]; const float d = hypotf(b->x - hx, b->z - hz); if (!f->on || b->hid || d > 70.0f) continue; const int has = f->want >= 0 && bigo_cozy_total(c, town_good(f->want)) > 0, there = b->at >= b->n; const float y = b->y + HUMANOID_MARK(8.6f) + 0.10f * sinf(2.4f * g_t + (float)i);
        const int o = f->act == TA_CRAFT && there ? SNUG_O_WOW : f->act == TA_SLEEP && there ? SNUG_O_Z : f->act == TA_PLAY && there ? SNUG_O_NOTE : b->talks && now < b->talk_till ? SNUG_O_DOTS : 0;
        if (has && f->act != TA_SLEEP) { in(b->x, y, b->z, 50.0f * g_t, 0.5f); item(town_good(f->want)); out(); glow(b->x, y + 0.3f, b->z, 1.3f, C(255, 230, 150), 0.35f); } else if (o && d < 45.0f) { in(b->x, y + (o == SNUG_O_Z ? -1.0f : 0), b->z, atan2f(hx - b->x, hz - b->z) * 57.29578f, 0.36f); thought(o, i); out(); }
    }
}
#endif

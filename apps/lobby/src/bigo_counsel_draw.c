/* bigo_counsel_draw.c -- see bigo_counsel_draw.h. */
#include "bigo_counsel_draw.h"
#include "bigo_bodies.h"
#include "bigo_client.h"
#include "bigo_taxi_draw.h"
#include "game_hud.h"

#include <math.h>
#include <string.h>

int gunn_num(int); char *gunn_letter(int); int job_who(int); int taxi_ring_cu(void); int taxi_drop_cu(void); int gunn_line(int);
const float bigo_counsel_ink[3] = { 0.97f, 0.94f, 0.84f };
#define INK bigo_counsel_ink

/* noodles: a bowl on the counter, sticks across it, and steam. (dx, dz): from him to the counter */
static void bowl(float x, float y, float z, float dx, float dz, unsigned now_ms) {
    #define RING(R0, Y0, R1, Y1, R, G, B) do { glBegin(GL_TRIANGLE_STRIP); for (int i = 0; i <= 14; i++) { float a = (float)i * 0.4487990f, l = 0.72f + 0.28f * cosf(a - 0.8f); glColor3f((R) * l, (G) * l, (B) * l); glVertex3f(x + cosf(a) * (R0), y + (Y0), z + sinf(a) * (R0)); glVertex3f(x + cosf(a) * (R1), y + (Y1), z + sinf(a) * (R1)); } glEnd(); } while (0)
    RING(0.34f, 0.0f, 0.74f, 0.52f, 0.86f, 0.24f, 0.18f); RING(0.74f, 0.52f, 0.66f, 0.52f, 0.96f, 0.93f, 0.86f); RING(0.66f, 0.52f, 0.0f, 0.46f, 0.88f, 0.70f, 0.38f);
    #undef RING
    glColor3f(0.95f, 0.84f, 0.52f); glLineWidth(2.5f);
    for (int k = 0; k < 4; k++) { glBegin(GL_LINE_STRIP); for (int i = 0; i <= 8; i++) { float a = (float)i * 0.6f + (float)k * 1.4f, q = 0.14f + 0.12f * (float)k; glVertex3f(x + cosf(a) * q, y + 0.55f, z + sinf(a) * q); } glEnd(); }
    glColor3f(0.42f, 0.26f, 0.15f); glLineWidth(3.0f); glBegin(GL_LINES); for (int k = -1; k <= 1; k += 2) { glVertex3f(x - dz * 0.95f + dx * 0.10f * (float)k, y + 0.62f, z + dx * 0.95f + dz * 0.10f * (float)k); glVertex3f(x + dz * 0.95f + dx * 0.16f * (float)k, y + 0.62f, z - dx * 0.95f + dz * 0.16f * (float)k); } glEnd();
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); glLineWidth(4.0f);
    for (int k = 0; k < 3; k++) { glBegin(GL_LINE_STRIP); for (int i = 0; i <= 8; i++) { float u = (float)i / 8.0f, w = 0.16f * sinf(u * 5.0f + (float)now_ms * 0.003f + (float)k * 2.0f); glColor4f(1, 1, 1, 0.42f * (1.0f - u) * (i ? 1.0f : 0.2f)); glVertex3f(x + ((float)k - 1.0f) * 0.26f * dz + w * dz, y + 0.7f + u * 1.9f, z - ((float)k - 1.0f) * 0.26f * dx - w * dx); } glEnd(); }
    glDepthMask(GL_TRUE); glLineWidth(1.0f);
}

void bigo_counsel_draw_world(const BigoRun *r, unsigned now_ms) {
    const BigoCounsel *g = &r->story.counsel; const BigoFolk *f = &g->him; const BigoJob *j = &r->story.job; float turn = (float)(now_ms % 62832u) * 0.004f, x, y, z;
    if (!r->story.on || g->placed < 1) return;
    int sits = g->stage >= BIGO_GUNN_EATS || g->stage == BIGO_GUNN_WAITS;
    if (g->shown && g->stage != BIGO_GUNN_RIDES) {
        BigoBodyPose q; memset(&q, 0, sizeof q); q.id = BIGO_BODY_FOLK + BIGO_COUNSEL; q.x = f->wx; q.y = f->wy; q.z = f->wz; q.now_ms = now_ms; q.scale = 1.0f; q.light = 1.0f; q.who = &f->look;
        q.sit = sits ? 1.0f : 0.0f; q.talk = j->say_n > 0 && job_who(j->say) == 4 ? 1.0f : 0.0f; q.holds = f->foe ? BIGO_HOLDS_PISTOL : 0; q.attack = f->foe && now_ms - g->shot_ms < 120u ? 1.0f : 0.0f;
        q.airborne = g->stage == BIGO_GUNN_BOARDS; q.wave = g->stage == BIGO_GUNN_KERB && r->taxi.at_wheel && !f->foe ? 1.0f : 0.0f;
        glPushMatrix(); glTranslatef(f->wx, f->wy, f->wz); glRotatef(f->yaw, 0, 1, 0); bigo_body_draw(BIGO_BODY_CITIZEN, &q); glPopMatrix();
        glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        if (sits) { float a = (bigo_frame_out(&g->shop.at) + 180.0f) * 0.0174533f, dx = sinf(a), dz = cosf(a); bowl(g->seat[0] + dx * 2.3f, g->shop.at.oy + 3.92f, g->seat[2] + dz * 2.3f, dx, dz, now_ms); }
    }
    if (!g->open || !bigo_counsel_where(r, &x, &y, &z)) return;
    float dx = r->hx - x, dz = r->hz - z, d = sqrtf(dx * dx + dz * dz);
    switch (g->stage) {
    case BIGO_GUNN_WAITS:
        if (bigo_counsel_stays(r)) { bigo_mark_ring(x, y, z, 3.0f, 1.6f, INK, 0.55f, turn); bigo_mark_stone(x, y + HUMANOID_MARK(10.4f) + 0.4f * sinf(turn * 1.3f), z, 0.8f, turn * 0.8f, INK); }
        if (d > 45.0f) bigo_mark_column(g->door[0], g->door[1] + 13.0f, g->door[2], 1.1f, 150.0f, INK, 0.32f);
        break;
    case BIGO_GUNN_OUT: case BIGO_GUNN_KERB: case BIGO_GUNN_BOARDS:
        bigo_mark_ring(x, y, z, (float)taxi_ring_cu() * 0.01f, 5.0f, INK, 0.90f, turn); bigo_mark_column(x, y, z, 1.1f, 70.0f, INK, 0.30f);
        if (g->stage == BIGO_GUNN_KERB) bigo_mark_stone(f->wx, f->wy + HUMANOID_MARK(11.0f) + 0.6f * sinf(turn * 1.3f), f->wz, 1.0f, turn * 0.8f, INK);
        break;
    case BIGO_GUNN_RIDES: bigo_mark_ring(x, y, z, (float)taxi_drop_cu() * 0.01f, 9.0f, INK, 0.90f, turn); bigo_mark_column(x, y, z, 2.4f, 170.0f, INK, 0.45f); break;
    default: if (d > 7.0f) bigo_mark_stone(f->wx, f->wy + (sits ? HUMANOID_SEAT + HUMANOID_MARK(8.6f) : HUMANOID_MARK(10.4f)) + 0.4f * sinf(turn * 1.3f), f->wz, 0.8f, turn * 0.8f, INK); break;
    }
}

void bigo_counsel_draw_map(const BigoRun *r, const BigoCity *c, unsigned now_ms) {
    const BigoCounsel *g = &r->story.counsel; float x, y, z, beat = 1.2f * sinf((float)now_ms * 0.008f), px[BIGO_TAXI_WAY], pz[BIGO_TAXI_WAY]; int n = 0;
    if (g->stage == BIGO_GUNN_SHELL) { const BigoJob *j = &r->story.job; x = j->door_x; z = j->door_z; if (j->way_side) n = bigo_taxi_way(c, r->hx, r->hz, r->taxi.at_wheel ? r->taxi.yaw : 999.0f, j->way_x, j->way_z, px, pz, BIGO_TAXI_WAY, NULL); }
    else if (!bigo_counsel_where(r, &x, &y, &z)) return;
    else if (g->stage == BIGO_GUNN_RIDES && c && c->built) n = bigo_taxi_way(c, r->hx, r->hz, r->taxi.at_wheel ? r->taxi.yaw : 999.0f, x, z, px, pz, BIGO_TAXI_WAY, NULL);
    if (n) { gh_map_way(px, pz, n, 7.0f, 0, 0, 0); gh_map_way(px, pz, n, 4.0f, INK[0], INK[1], INK[2]); }
    gh_map_dot(x, z, 6.4f + beat, 0.05f, 0.05f, 0.07f, 1); gh_map_dot(x, z, 5.0f + beat, INK[0], INK[1], INK[2], 1); gh_map_dot(x, z, 2.2f, 0.05f, 0.05f, 0.07f, 1);
}

void bigo_counsel_draw_hud(const BigoRun *r, const BigoCity *c, const GLdouble mv[16], const GLdouble pr[16], unsigned now_ms) {
    const BigoCounsel *g = &r->story.counsel; const BigoJob *j = &r->story.job; float x, y, z, yaw = r->taxi.at_wheel ? r->taxi.yaw : 999.0f;
    if (r->phase != BIGO_PHASE_PLAY || r->taxi.riding) return;
    if (g->stage == BIGO_GUNN_SHELL) { if ((r->hx - j->door_x) * (r->hx - j->door_x) + (r->hz - j->door_z) * (r->hz - j->door_z) > 14.0f * 14.0f) bigo_mark_way(c, mv, pr, r->hx, r->hz, yaw, j->way_x, j->door_y + 12.0f, j->way_z, INK, now_ms); return; }
    if (!bigo_counsel_where(r, &x, &y, &z)) return;
    float d = sqrtf((r->hx - x) * (r->hx - x) + (r->hz - z) * (r->hz - z));
    if (d > (g->stage == BIGO_GUNN_RIDES ? 0.0f : 24.0f) && (g->stage != BIGO_GUNN_WAITS || d < 420.0f)) bigo_mark_way(c, mv, pr, r->hx, r->hz, yaw, x, y + 13.0f, z, INK, now_ms);      /* (from farther off it is a dot on the map) */
}
const char *bigo_counsel_letter(const BigoRun *r) { const BigoCounsel *g = &r->story.counsel; return r->story.on && g->paid_ms ? gunn_letter(g->had) : NULL; }

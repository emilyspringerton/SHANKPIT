/* bigo_taxi_draw.c -- see bigo_taxi_draw.h. */
#include "bigo_taxi_draw.h"
#include "../../../packages/simulation/witness_ai.h"
#include "bigo_client.h"
#include "bigo_bodies.h"
#include "game_hud.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

int story_fare_cash(int); int taxi_tier_pm(int, int); int taxi_ring_cu(void); int taxi_drop_cu(void); int taxi_stop_kmh(void); int taxi_drop_kmh(void); int taxi_hurry_ms(void); int taxi_board_ms(void);

static void rgb_of(int tier, float *r, float *g, float *b) { *r = (float)taxi_tier_pm(tier, 0) * 0.001f; *g = (float)taxi_tier_pm(tier, 1) * 0.001f; *b = (float)taxi_tier_pm(tier, 2) * 0.001f; }
static int in_ring(const BigoTaxi *t, float x, float z, float cu) { float dx = t->x - x, dz = t->z - z; return dx * dx + dz * dz < cu * cu * 0.0001f; }

/* ---- in the street ------------------------------------------------------------------------------------------------------------- */
/* a ring on the road: a band, a faint floor, and a curtain of light that fades as it rises */
static void ring(float x, float y, float z, float rad, float tall, float r, float g, float b, float a, float turn) {
    #define ON(DX, DZ, UP) glVertex3f(x + (DX), y + (UP) + bigo_client_lie(x + (DX), z + (DZ), x, z), z + (DZ))
    glDepthMask(GL_FALSE);
    glColor4f(r, g, b, a * 0.16f); glBegin(GL_TRIANGLE_FAN); glVertex3f(x, y + 0.14f, z);
    for (int i = 0; i <= 40; i++) { float u = (float)i * 0.15708f; ON(cosf(u) * rad, sinf(u) * rad, 0.14f); }
    glEnd();
    glColor4f(r, g, b, a); glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= 40; i++) { float u = (float)i * 0.15708f, c = cosf(u), s = sinf(u); ON(c * rad * 0.90f, s * rad * 0.90f, 0.18f); ON(c * rad, s * rad, 0.18f); }
    glEnd();
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= 40; i++) {
        float u = (float)i * 0.15708f, k = 0.55f + 0.45f * sinf(u * 6.0f + turn);
        glColor4f(r, g, b, a * 0.55f * k); ON(cosf(u) * rad, sinf(u) * rad, 0.2f);
        glColor4f(r, g, b, 0.0f); ON(cosf(u) * rad, sinf(u) * rad, 0.2f + tall);
    }
    glEnd();
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_TRUE);
    #undef ON
}
/* light straight up: where it is, from the next street */
static void column(float x, float y, float z, float w, float tall, float r, float g, float b, float a) {
    glDepthMask(GL_FALSE); glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    for (int i = 0; i < 2; i++) {
        float dx = i ? w : 0, dz = i ? 0 : w;
        glBegin(GL_QUADS);
        glColor4f(r, g, b, a); glVertex3f(x - dx, y, z - dz); glVertex3f(x + dx, y, z + dz);
        glColor4f(r, g, b, 0); glVertex3f(x + dx, y + tall, z + dz); glVertex3f(x - dx, y + tall, z - dz);
        glEnd();
    }
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_TRUE);
}
/* a marker over somebody's head: a stone that points down at them, turning */
static void pointer(float x, float y, float z, float s, float turn, float r, float g, float b) {
    for (int i = 0; i < 4; i++) {
        float u0 = turn + (float)i * 1.5708f, u1 = u0 + 1.5708f, k = 0.62f + 0.38f * fabsf(sinf(u0 + 0.6f));
        float ax = x + cosf(u0) * s, az = z + sinf(u0) * s, bx = x + cosf(u1) * s, bz = z + sinf(u1) * s;
        glBegin(GL_TRIANGLES);
        glColor4f(r * k, g * k, b * k, 1.0f); glVertex3f(x, y - s * 1.5f, z); glVertex3f(ax, y, az); glVertex3f(bx, y, bz);
        k = 0.55f + 0.45f * k; glColor4f(r * k, g * k, b * k, 1.0f); glVertex3f(x, y + s * 0.7f, z); glVertex3f(ax, y, az); glVertex3f(bx, y, bz);
        glEnd();
    }
}
/* three chevrons across the far side of a crossing, lit one after the other the way you turn. (ix, iz) the way you come, (ox, oz) the way out */
static void corner_sign(float x, float y, float z, float ix, float iz, float ox, float oz, float half, float r, float g, float b, unsigned now_ms) {
    float cx = x + ix * (half - 2.0f), cz = z + iz * (half - 2.0f);
    glDepthMask(GL_FALSE);
    for (int k = 0; k < 3; k++) {
        float at = ((float)k - 1.0f) * 6.5f - 1.5f, lit = (now_ms / 160u) % 4u == (unsigned)k ? 1.0f : 0.55f, h = 3.4f, w = 3.4f, t = 2.6f, cy = y + 9.5f;
        #define V(U, H) glVertex3f(cx + ox * (at + (U)), cy + (H), cz + oz * (at + (U)))
        glColor4f(0, 0, 0, 0.55f * lit); glBegin(GL_QUADS);
        V(-0.5f, h + 0.6f); V(t + 0.5f, h + 0.6f); V(w + t + 0.7f, 0); V(w - 0.3f, 0); V(-0.5f, -h - 0.6f); V(t + 0.5f, -h - 0.6f); V(w + t + 0.7f, 0); V(w - 0.3f, 0);
        glEnd();
        glColor4f(r, g, b, lit); glBegin(GL_QUADS);
        V(0, h); V(t, h); V(w + t, 0); V(w, 0); V(0, -h); V(t, -h); V(w + t, 0); V(w, 0);
        glEnd();
        #undef V
    }
    glDepthMask(GL_TRUE);
}

void bigo_mark_ring(float x, float y, float z, float rad, float tall, const float c[3], float a, float turn) { ring(x, y, z, rad, tall, c[0], c[1], c[2], a, turn); }
void bigo_mark_column(float x, float y, float z, float w, float tall, const float c[3], float a) { column(x, y, z, w, tall, c[0], c[1], c[2], a); }
void bigo_mark_stone(float x, float y, float z, float s, float turn, const float c[3]) { pointer(x, y, z, s, turn, c[0], c[1], c[2]); }

void bigo_taxi_draw_world(const BigoRun *r, const BigoCity *c, unsigned now_ms) {
    const BigoTaxi *t = &r->taxi;
    float turn = (float)(now_ms % 62832u) * 0.004f, pulse = 0.5f + 0.5f * sinf(turn * 1.5f);
    for (int k = 0; k < BIGO_FARES_MAX; k++) {
        const BigoFare *f = &t->fare[k];
        float cr, cg, cb;
        if (!f->state) continue;
        rgb_of(f->tier, &cr, &cg, &cb);
        if (f->state != BIGO_FARE_RIDES) {
            float dx = t->x - f->x, dz = t->z - f->z, near_ = sqrtf(dx * dx + dz * dz);
            int hail = f->state == BIGO_FARE_WAITS, keen = hail && t->at_wheel && !t->riding && near_ < 90.0f;
            BigoBodyPose q = { .id = MAX_CLIENTS + 32 + k, .x = f->x, .y = f->y, .z = f->z, .now_ms = now_ms, .scale = 1.0f, .light = 1.0f, 
                               .airborne = f->state == BIGO_FARE_BOARDS, .wave = hail && !t->riding ? 1.0f : f->state == BIGO_FARE_LEAVES && f->ms < 1200 ? 1.0f : 0.0f,
                               .lift = f->state == BIGO_FARE_LEAVES && !f->glad && f->ms < 1200 ? 0.8f : 0.0f };
            static struct { int look; CitizenAvatar a; } who[BIGO_FARES_MAX];                 /* the same people as everybody in the street */
            if (who[k].look != f->look + 1) { who[k].look = f->look + 1; witness_ai_person((unsigned)f->look, 0, &who[k].a); }
            q.who = &who[k].a;
            float hop = keen ? fabsf(sinf(turn * 2.2f + (float)k)) * 0.45f : 0.0f;
            glPushMatrix();
            glTranslatef(f->x, f->y + hop, f->z);
            glRotatef(f->yaw + (f->state == BIGO_FARE_LEAVES && f->ms > 1200 && f->ms < 4000 ? 180.0f : 0.0f), 0, 1, 0);
            bigo_body_draw(BIGO_BODY_CITIZEN, &q);
            glPopMatrix();
            glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        if (f->state == BIGO_FARE_WAITS) {
            float a = t->riding ? 0.25f : 0.95f;             /* you have somebody already */
            ring(f->ring_x, f->stand_y, f->ring_z, (float)taxi_ring_cu() * 0.01f, 5.0f, cr, cg, cb, a, turn);
            if (!t->riding) {
                pointer(f->x, f->y + HUMANOID_MARK(11.5f) + 0.8f * sinf(turn * 1.3f), f->z, 1.1f, turn * 0.8f, cr, cg, cb);
                column(f->ring_x, f->stand_y, f->ring_z, 1.1f, 60.0f, cr, cg, cb, 0.30f);
            }
        }
    }
    if (!t->riding) return;
    const BigoFare *f = &t->fare[t->riding - 1];
    if (f->state != BIGO_FARE_RIDES) return;
    float cr, cg, cb;
    rgb_of(f->tier, &cr, &cg, &cb);
    ring(f->to_x, f->to_y, f->to_z, (float)taxi_drop_cu() * 0.01f, 9.0f, cr, cg, cb, 0.75f + 0.25f * pulse, turn);
    column(f->to_x, f->to_y, f->to_z, 2.6f, 170.0f, cr, cg, cb, 0.40f + 0.15f * pulse);
    if (!c || !c->built || !t->at_wheel) return;
    float px[BIGO_TAXI_WAY], pz[BIGO_TAXI_WAY], lx = t->x, lz = t->z;
    int n = bigo_taxi_way(c, t->x, t->z, t->yaw, f->to_x, f->to_z, px, pz, BIGO_TAXI_WAY, NULL);
    for (int k = 0; k + 1 < n && k < 2; k++) {               /* the next corner, and the one after when they are close together */
        float ix = px[k] - lx, iz = pz[k] - lz, il = sqrtf(ix * ix + iz * iz), ox = px[k + 1] - px[k], oz = pz[k + 1] - pz[k], ol = sqrtf(ox * ox + oz * oz), y;
        lx = px[k]; lz = pz[k];
        if (il < 1.0f || ol < 1.0f || il > 260.0f || (ix * ox + iz * oz) / (il * ol) < -0.7f) continue;
        /* on the grid's own lines: you are never quite in the middle of the street */
        if (fabsf(ix) > fabsf(iz)) { ix = ix > 0 ? 1.0f : -1.0f; iz = 0; } else { iz = iz > 0 ? 1.0f : -1.0f; ix = 0; }
        if (fabsf(ox) > fabsf(oz)) { ox = ox > 0 ? 1.0f : -1.0f; oz = 0; } else { oz = oz > 0 ? 1.0f : -1.0f; ox = 0; }
        if (fabsf(ix * ox + iz * oz) > 0.5f || !bigo_city_street_y(c, px[k], pz[k], &y)) continue;
        corner_sign(px[k], y, pz[k], ix, iz, ox, oz, bigo_street_half(c, 0, (int)floorf(pz[k] / (float)c->pitch + 0.5f)), cr, cg, cb, now_ms);
    }
}

/* ---- the map ---------------------------------------------------------------------------------------------------------------------- */
void bigo_taxi_draw_map(const BigoRun *r, const BigoCity *c, unsigned now_ms) {
    const BigoTaxi *t = &r->taxi;
    float cr, cg, cb;
    if (t->riding && t->fare[t->riding - 1].state == BIGO_FARE_RIDES) {
        const BigoFare *f = &t->fare[t->riding - 1];
        float px[BIGO_TAXI_WAY], pz[BIGO_TAXI_WAY];
        int n = c && c->built ? bigo_taxi_way(c, t->x, t->z, t->at_wheel ? t->yaw : 999.0f, f->to_x, f->to_z, px, pz, BIGO_TAXI_WAY, NULL) : 0;
        rgb_of(f->tier, &cr, &cg, &cb);
        gh_map_way(px, pz, n, 7.0f, 0.0f, 0.0f, 0.0f); gh_map_way(px, pz, n, 4.0f, cr, cg, cb);
        gh_map_dot(f->to_x, f->to_z, 6.0f + 1.5f * sinf((float)now_ms * 0.008f), cr, cg, cb, 1); gh_map_dot(f->to_x, f->to_z, 2.6f, 1, 1, 1, 1);
        return;
    }
    for (int k = 0; k < BIGO_FARES_MAX; k++) if (t->fare[k].state == BIGO_FARE_WAITS) {
        rgb_of(t->fare[k].tier, &cr, &cg, &cb);
        gh_map_dot(t->fare[k].ring_x, t->fare[k].ring_z, 4.6f, cr, cg, cb, t->at_wheel); gh_map_dot(t->fare[k].ring_x, t->fare[k].ring_z, 1.8f, 0.08f, 0.08f, 0.08f, t->at_wheel);
    }
}

/* ---- over the picture ---------------------------------------------------------------------------------------------------------------- */
/* a place in the world on the 1280x720 screen; 0 when it is behind you, and then (ex, ez) still says which way: right, ahead */
static int on_screen(const GLdouble m[16], const GLdouble p[16], float x, float y, float z, float *sx, float *sy, float *ex, float *ez) {
    double e[4], q[4];
    for (int i = 0; i < 4; i++) e[i] = m[i] * x + m[4 + i] * y + m[8 + i] * z + m[12 + i];
    for (int i = 0; i < 4; i++) q[i] = p[i] * e[0] + p[4 + i] * e[1] + p[8 + i] * e[2] + p[12 + i] * e[3];
    *ex = (float)e[0]; *ez = (float)-e[2];
    if (q[3] < 0.5) return 0;
    *sx = (float)((q[0] / q[3] * 0.5 + 0.5) * 1280.0); *sy = (float)((q[1] / q[3] * 0.5 + 0.5) * 720.0);
    return 1;
}
static void diamond(float x, float y, float s, float r, float g, float b, float a) {
    glColor4f(r, g, b, a); glBegin(GL_QUADS); glVertex2f(x, y - s * 1.25f); glVertex2f(x + s, y); glVertex2f(x, y + s * 1.25f); glVertex2f(x - s, y); glEnd();
}
static void arrow(float x, float y, float ang, float s, float r, float g, float b, float a) {      /* ang: from straight up, clockwise */
    float ux = sinf(ang), uy = cosf(ang);
    glColor4f(r, g, b, a); glBegin(GL_TRIANGLES);
    glVertex2f(x + ux * s, y + uy * s); glVertex2f(x - ux * s * 0.6f - uy * s * 0.85f, y - uy * s * 0.6f + ux * s * 0.85f); glVertex2f(x - ux * s * 0.6f + uy * s * 0.85f, y - uy * s * 0.6f - ux * s * 0.85f);
    glEnd();
}

/* the waypoint: over the place itself, or round the middle of the screen on the side it is; and how far it is, along the streets */
void bigo_mark_way(const BigoCity *c, const GLdouble mv[16], const GLdouble pr[16], float x, float z, float yaw, float tx, float ty, float tz, const float rgb[3], unsigned now_ms) {
    char b[24]; float sx = 0, sy = 0, ex, ez, px[BIGO_TAXI_WAY], pz[BIGO_TAXI_WAY], cr = rgb[0], cg = rgb[1], cb = rgb[2]; int metres = 0;
    float near_ = sqrtf((tx - x) * (tx - x) + (tz - z) * (tz - z));
    if (near_ < 90.0f) metres = (int)(near_ * 0.5f + 0.5f); else if (c && c->built) bigo_taxi_way(c, x, z, yaw, tx, tz, px, pz, BIGO_TAXI_WAY, &metres);      /* (across a yard: not round by the street) */
    int seen = on_screen(mv, pr, tx, ty, tz, &sx, &sy, &ex, &ez) && sx > 60 && sx < 1000 && sy > 230 && sy < 540;
    if (!seen) {
        float ang = atan2f(ex, ez);
        if (fabsf(ang) < 0.35f && sx > 60 && sx < 1000) sy = sy < 230 ? 230 : 540;       /* ahead, only too high or too low */
        else { sx = 640.0f + sinf(ang) * 330.0f; sy = 440.0f + cosf(ang) * (cosf(ang) > 0 ? 90.0f : 180.0f); arrow(sx + sinf(ang) * 30.0f, sy + cosf(ang) * 30.0f, ang, 13.0f, 0, 0, 0, 0.8f); arrow(sx + sinf(ang) * 30.0f, sy + cosf(ang) * 30.0f, ang, 10.0f, cr, cg, cb, 1); }
    }
    float bob = seen ? 3.0f * sinf((float)now_ms * 0.006f) : 0.0f;
    diamond(sx, sy + bob, 17.0f, 0, 0, 0, 0.85f); diamond(sx, sy + bob, 13.5f, cr, cg, cb, 1); diamond(sx, sy + bob, 6.0f, 1, 1, 1, 0.95f);
    snprintf(b, sizeof b, "%d M", metres > 95 ? (metres + 5) / 10 * 10 : metres);
    gh_text_c(b, sx, sy - 40.0f, 2.2f, 1, 1, 1);
}

void bigo_taxi_draw_hud(const BigoRun *r, const BigoCity *c, const GLdouble mv[16], const GLdouble pr[16], unsigned now_ms) {
    const BigoTaxi *t = &r->taxi;
    char b[96];
    float cr, cg, cb, sx = 0, sy = 0, ex, ez;
    if (r->phase != BIGO_PHASE_PLAY) return;
    /* how the last one went */
    if (t->last == BIGO_TAXI_PAID && t->last_ago < 2600) {
        float pop = t->last_ago < 160 ? 1.0f + 0.5f * (1.0f - (float)t->last_ago / 160.0f) : 1.0f;
        if (r->story.on) snprintf(b, sizeof b, t->last_mood == 2 ? "SPEEDY  +$%d" : t->last_mood == 1 ? "NICE ONE  +$%d" : "JUST IN TIME  +$%d", story_fare_cash(t->last_xp));
        else snprintf(b, sizeof b, t->last_mood == 2 ? "SPEEDY  +%d XP" : t->last_mood == 1 ? "NICE ONE  +%d XP" : "JUST IN TIME  +%d XP", t->last_xp);
        gh_text_c(b, 640, 456, 4.2f * pop, t->last_mood == 2 ? 0.45f : 1.0f, t->last_mood ? 1.0f : 0.85f, t->last_mood == 2 ? 0.5f : 0.4f);
        if (t->streak > 1) { snprintf(b, sizeof b, "%d IN A ROW", t->streak); gh_text_c(b, 640, 432, 2.2f, 1.0f, 0.82f, 0.25f); }
    }
    if (!t->riding || t->fare[t->riding - 1].state != BIGO_FARE_RIDES) {
        for (int k = 0; k < BIGO_FARES_MAX && !t->riding; k++) {
            const BigoFare *f = &t->fare[k];
            if (f->state != BIGO_FARE_WAITS) continue;
            float dx = t->x - f->ring_x, dz = t->z - f->ring_z, d2 = dx * dx + dz * dz;
            rgb_of(f->tier, &cr, &cg, &cb);
            if (in_ring(t, f->ring_x, f->ring_z, (float)taxi_ring_cu())) {
                if (!t->at_wheel) gh_text_c("THEY NEED A RIDE: GET A CAR", 640, 286, 1.9f, cr, cg, cb);
                else if (t->kmh >= taxi_stop_kmh() && (now_ms / 120u) & 1u) gh_text_c("STOP", 640, 300, 5.0f, cr, cg, cb);
            } else if (t->at_wheel && d2 < 230.0f * 230.0f && on_screen(mv, pr, f->x, f->y + 15.0f, f->z, &sx, &sy, &ex, &ez) && sx > 40 && sx < 1240 && sy > 220 && sy < 700) {
                snprintf(b, sizeof b, "%d M", (f->metres + 5) / 10 * 10);      /* how far they are going */
                float w = gh_text_w(b, 1.7f);
                gh_rect(sx - w * 0.5f - 6, sy - 4, w + 12, 20, 0, 0, 0, 0.6f); gh_rect(sx - w * 0.5f - 6, sy - 6, w + 12, 2, cr, cg, cb, 1);
                gh_text_c(b, sx, sy, 1.7f, 1, 1, 1);
            }
        }
        return;
    }
    const BigoFare *f = &t->fare[t->riding - 1];
    int hurry = t->left_ms < taxi_hurry_ms(), on = !hurry || (now_ms / 140u) & 1u;
    rgb_of(f->tier, &cr, &cg, &cb);
    bigo_mark_way(c, mv, pr, t->x, t->z, t->at_wheel ? t->yaw : 999.0f, f->to_x, f->to_y + 16.0f, f->to_z, (const float[3]){ cr, cg, cb }, now_ms);
    /* the clock */
    float left = t->all_ms > 0 ? (float)t->left_ms / (float)t->all_ms : 0;
    int tenths = t->left_ms > 0 ? t->left_ms / 100 : 0;
    gh_panel(500, 556, 280, 56);
    if (hurry) snprintf(b, sizeof b, "%d.%d", tenths / 10, tenths % 10); else snprintf(b, sizeof b, "%d", (t->left_ms + 999) / 1000);
    gh_text_r(b, 592, 575, 4.0f, 1.0f, hurry ? (on ? 0.25f : 0.7f) : 1.0f, hurry ? (on ? 0.2f : 0.6f) : 1.0f);
    const char *to = bigo_city_district_name(c ? bigo_city_district_of(c, bigo_city_block_of(c, f->to_x), bigo_city_block_of(c, f->to_z)) : 0);
    gh_text(to, 608, 588, gh_fit(to, 2.0f, 164), cr, cg, cb);
    if (t->streak) { snprintf(b, sizeof b, "%d IN A ROW", t->streak); gh_text(b, 608, 573, gh_fit(b, 1.3f, 164), 1.0f, 0.82f, 0.25f); }
    gh_rect(508, 561, 264, 6, 0, 0, 0, 0.7f); gh_rect(508, 561, 264.0f * (left < 0 ? 0 : left > 1 ? 1 : left), 6, hurry ? 1.0f : cr, hurry ? 0.2f : cg, hurry ? 0.15f : cb, 1);
    if (t->at_wheel && in_ring(t, f->to_x, f->to_z, (float)taxi_drop_cu()) && t->kmh >= taxi_drop_kmh() && (now_ms / 120u) & 1u) gh_text_c("STOP", 640, 300, 5.0f, cr, cg, cb);
}

int bigo_taxi_draw_summary(const BigoRun *r, char *out, int n) {
    const BigoTaxi *t = &r->taxi;
    if (!t->done && !t->late && !t->lost) return 0;
    snprintf(out, (size_t)n, "TAXI  %d FARES   BEST %d IN A ROW   %d TOO LATE", t->done, t->best_streak, t->late);
    return 1;
}

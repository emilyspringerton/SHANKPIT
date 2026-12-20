/* vip_client.c -- PROTECT THE VIP in the lobby client. See vip_client.h for the contract and main.c's calls.
 * Founder real-time, 2026-12-20: "protect the VIP mode? give it a full game treatment use shankpit fps server for server
 * authoritative have it be 6 v 6 build out special levels in the shankpit engine using the destructable terrain
 * thoughtfully". The server owns the match; this file is what it looks like from inside it. */
#include "vip_client.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "../../../packages/simulation/vip_maps.h"

#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#endif

void draw_string(const char *str, float x, float y, float size);   /* main.c: the 5x7 turtle font */

static NetVipState g_vs;
static int g_have = 0;
static unsigned int g_rx_ms = 0;
static int g_my_id = -1;
static int g_map_loaded = -1;
static int g_prev_phase = -1;
static unsigned int g_phase_seen_ms = 0;

static void (*g_apply)(const CustomLevelData *) = 0;
static int (*g_pos)(int pid, float *x, float *y, float *z) = 0;
static int (*g_los)(float, float, float, float, float, float) = 0;
void vip_client_set_level_apply(void (*fn)(const CustomLevelData *lvl)) { g_apply = fn; }
void vip_client_set_player_pos(int (*fn)(int pid, float *x, float *y, float *z)) { g_pos = fn; }
void vip_client_set_los(int (*fn)(float, float, float, float, float, float)) { g_los = fn; }

static const NetVipSeat *seat_for(int pid) {
    for (int k = 0; k < g_vs.seat_count && k < NET_VIP_MAX_SEATS; k++) if (g_vs.seats[k].pid == pid) return &g_vs.seats[k];
    return NULL;
}
static const NetVipSeat *me(void) { return g_my_id >= 0 ? seat_for(g_my_id) : NULL; }

void vip_client_on_packet(const unsigned char *buf, int len, int my_client_id, unsigned int now_ms) {
    if (len < (int)sizeof(NetVipState)) return;
    memcpy(&g_vs, buf, sizeof g_vs);
    if (g_vs.seat_count > NET_VIP_MAX_SEATS) g_vs.seat_count = NET_VIP_MAX_SEATS;
    if (g_vs.charge_count > NET_VIP_MAX_CHARGES) g_vs.charge_count = NET_VIP_MAX_CHARGES;
    g_have = 1;
    g_rx_ms = now_ms;
    g_my_id = my_client_id;
    if (g_vs.phase != g_prev_phase) { g_prev_phase = g_vs.phase; g_phase_seen_ms = now_ms; }
    if ((int)g_vs.map != g_map_loaded && g_vs.map < (unsigned char)vip_map_count()) {
        static CustomLevelData lvl;
        vip_maps_build(&lvl, g_vs.map);
        if (g_apply) g_apply(&lvl);
        g_map_loaded = g_vs.map;
        printf("[VIP] map %s (%d boxes)\n", vip_maps_name(g_vs.map), lvl.count);
    }
}

int vip_client_active(unsigned int now_ms) { return g_have && now_ms - g_rx_ms < 2000u; }
void vip_client_reset(void) { g_have = 0; g_map_loaded = -1; g_prev_phase = -1; }

void vip_client_filter_input(unsigned int now_ms, float *fwd, float *str, int *jump, int *shoot) {
    if (!vip_client_active(now_ms)) return;
    if (g_vs.phase == VIP_PHASE_WARMUP || g_vs.phase == VIP_PHASE_LIVE) return;
    if (fwd) *fwd = 0.0f;
    if (str) *str = 0.0f;
    if (jump) *jump = 0;
    if (shoot) *shoot = 0;
}

/* ---- 2D helpers (the HUD is a 1280 x 720 ortho, y up, like the race's) ---- */
static void text2d(const char *s, float x, float y, float size, float r, float g, float b) {
    glColor3f(0.0f, 0.0f, 0.0f);
    draw_string(s, x + size * 0.7f, y - size * 0.7f, size);
    glColor3f(r, g, b);
    draw_string(s, x, y, size);
}
static float text_w(const char *s, float size) { return (float)strlen(s) * 6.0f * size; }
static void text2d_c(const char *s, float cx, float y, float size, float r, float g, float b) {
    text2d(s, cx - text_w(s, size) * 0.5f, y, size, r, g, b);
}
static void rect2d(float x, float y, float w, float h, float r, float g, float b, float a) {
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}

static const float k_team_col[2][3] = { { 0.95f, 0.30f, 0.26f }, { 0.30f, 0.58f, 1.0f } };
static const char *const k_team_name[2] = { "RED", "BLUE" };
static const float k_gold[3] = { 1.0f, 0.82f, 0.2f };

static const char *reason_text(int r) {
    switch (r) {
    case VIP_END_EXTRACTED: return "THE VIP GOT OUT";
    case VIP_END_VIP_KILLED: return "THE VIP IS DEAD";
    case VIP_END_ASSASSINS_DOWN: return "EVERY ASSASSIN IS DOWN";
    case VIP_END_ESCORTS_DOWN: return "THE ESCORT WAS WIPED OUT";
    case VIP_END_TIME: return "TIME RAN OUT ON THE VIP";
    default: return "";
    }
}
static void fmt_clock(char *out, size_t n, unsigned int ms) {
    unsigned int s = (ms + 999u) / 1000u;
    snprintf(out, n, "%u:%02u", s / 60u, s % 60u);
}
static void seat_name(const NetVipSeat *s, char *out, size_t n) {
    if (s->pid == g_my_id) snprintf(out, n, "YOU");
    else if (s->bot) snprintf(out, n, "BOT %d", s->pid);
    else snprintf(out, n, "PLAYER %d", s->pid);
}

static void draw_board(float top) {
    /* the scoreboard: both teams side by side, points, kills, deaths */
    rect2d(200, top - 330, 880, 340, 0.0f, 0.0f, 0.0f, 0.62f);
    for (int t = 0; t < 2; t++) {
        float x = 230 + t * 440;
        char b[96];
        snprintf(b, sizeof b, "%s  %d", k_team_name[t], g_vs.score[t]);
        text2d(b, x, top - 26, 3.0f, k_team_col[t][0], k_team_col[t][1], k_team_col[t][2]);
        text2d("POINTS  K  D", x + 190, top - 26, 1.8f, 0.7f, 0.7f, 0.75f);
        /* sorted by points */
        const NetVipSeat *rows[NET_VIP_MAX_SEATS];
        int n = 0;
        for (int k = 0; k < g_vs.seat_count; k++) if (g_vs.seats[k].team == t) rows[n++] = &g_vs.seats[k];
        for (int a = 0; a < n; a++) for (int c = a + 1; c < n; c++)
            if (rows[c]->points > rows[a]->points) { const NetVipSeat *tmp = rows[a]; rows[a] = rows[c]; rows[c] = tmp; }
        for (int i = 0; i < n; i++) {
            const NetVipSeat *s = rows[i];
            char nm[32];
            seat_name(s, nm, sizeof nm);
            float y = top - 62 - i * 34;
            int mvp = g_vs.mvp_pid == s->pid;
            const float *c = s->pid == g_my_id ? k_gold : (s->alive ? (const float[3]){ 0.92f, 0.92f, 0.92f } : (const float[3]){ 0.5f, 0.5f, 0.5f });
            snprintf(b, sizeof b, "%s%s", nm, mvp ? "  MVP" : "");
            text2d(b, x, y, 2.2f, c[0], c[1], c[2]);
            snprintf(b, sizeof b, "%4d  %2d %2d", s->points, s->kills, s->deaths);
            text2d(b, x + 190, y, 2.2f, c[0], c[1], c[2]);
        }
    }
}

void vip_client_hud(unsigned int now_ms, int show_board) {
    if (!vip_client_active(now_ms)) return;
    const NetVipSeat *m = me();
    char b[160], t[32];
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, 1280, 0, 720, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();

    int esc = g_vs.escort_team & 1, ass = 1 - esc;
    int my_team = m ? m->team : -1;
    int my_role = m ? m->role : VIP_ROLE_NONE;

    /* ---- the score strip: RED n  round  n BLUE, the clock ---- */
    rect2d(430, 578, 420, 64, 0.0f, 0.0f, 0.0f, 0.55f);
    snprintf(b, sizeof b, "%d", g_vs.score[0]);
    text2d_c(b, 480, 596, 5.0f, k_team_col[0][0], k_team_col[0][1], k_team_col[0][2]);
    snprintf(b, sizeof b, "%d", g_vs.score[1]);
    text2d_c(b, 800, 596, 5.0f, k_team_col[1][0], k_team_col[1][1], k_team_col[1][2]);
    if (g_vs.phase == VIP_PHASE_LIVE) fmt_clock(t, sizeof t, g_vs.round_left_ms);
    else fmt_clock(t, sizeof t, g_vs.phase_left_ms);
    int hurry = g_vs.phase == VIP_PHASE_LIVE && g_vs.round_left_ms < 20000u && ((now_ms / 300u) & 1u);
    text2d_c(t, 640, 612, 3.2f, 1.0f, hurry ? 0.3f : 1.0f, hurry ? 0.3f : 1.0f);
    if (g_vs.round) snprintf(b, sizeof b, "ROUND %d  -  FIRST TO %d", g_vs.round, g_vs.rounds_to_win);
    else snprintf(b, sizeof b, "%s", vip_maps_name(g_vs.map));
    text2d_c(b, 640, 586, 1.6f, 0.8f, 0.8f, 0.85f);

    /* ---- who is standing: a pip per seat, the VIP's in gold ---- */
    for (int tm = 0; tm < 2; tm++) {
        int k = 0;
        for (int s = 0; s < g_vs.seat_count; s++) {
            const NetVipSeat *st = &g_vs.seats[s];
            if (st->team != tm) continue;
            float x = tm == 0 ? 616 - (k + 1) * 20 : 664 + k * 20, y = 546;
            const float *c = st->role == VIP_ROLE_VIP ? k_gold : k_team_col[tm];
            float a = st->alive ? 1.0f : 0.22f;
            rect2d(x, y, 14, 22, c[0] * a, c[1] * a, c[2] * a, 0.95f);
            if (st->pid == g_my_id) rect2d(x, y - 5, 14, 3, 1.0f, 1.0f, 1.0f, 0.9f);
            k++;
        }
        text2d_c(tm == esc ? "ESCORT" : "ASSASSINS", tm == 0 ? 450 : 826, 526, 1.6f,
                 k_team_col[tm][0], k_team_col[tm][1], k_team_col[tm][2]);
    }

    /* ---- the VIP's health ---- */
    if (g_vs.vip_pid != 255 && g_vs.vip_health_max > 0 && g_vs.phase != VIP_PHASE_WARMUP) {
        float f = (float)g_vs.vip_health / (float)g_vs.vip_health_max;
        if (f < 0.0f) f = 0.0f;
        if (f > 1.0f) f = 1.0f;
        rect2d(540, 526, 200, 12, 0.0f, 0.0f, 0.0f, 0.6f);
        rect2d(542, 528, 196 * f, 8, k_gold[0], k_gold[1] * (0.4f + 0.6f * f), k_gold[2], 0.95f);
        text2d_c("VIP", 520, 526, 1.6f, k_gold[0], k_gold[1], k_gold[2]);
    }

    /* ---- the extraction bar ---- */
    if (g_vs.phase == VIP_PHASE_LIVE && g_vs.extract_ms > 0 && g_vs.extract_need_ms > 0) {
        float f = (float)g_vs.extract_ms / (float)g_vs.extract_need_ms;
        if (f > 1.0f) f = 1.0f;
        rect2d(440, 500, 400, 26, 0.0f, 0.0f, 0.0f, 0.6f);
        rect2d(443, 503, 394 * f, 20, 0.35f, 1.0f, 0.5f, 0.9f);
        snprintf(b, sizeof b, g_vs.extract_zone != 255 ? "EXTRACTING  %.1f" : "EXTRACTION SLIPPING  %.1f",
                 (double)((g_vs.extract_need_ms - (g_vs.extract_ms > g_vs.extract_need_ms ? g_vs.extract_need_ms : g_vs.extract_ms)) / 1000.0f));
        text2d_c(b, 640, 534, 2.4f, 0.5f, 1.0f, 0.6f);
    }

    /* ---- the phase ---- */
    if (g_vs.phase == VIP_PHASE_WARMUP) {
        rect2d(320, 380, 640, 170, 0.0f, 0.0f, 0.0f, 0.55f);
        text2d_c("PROTECT THE VIP", 640, 500, 5.0f, k_gold[0], k_gold[1], k_gold[2]);
        snprintf(b, sizeof b, "%s  -  6 V 6  -  FIRST TO %d", vip_maps_name(g_vs.map), g_vs.rounds_to_win);
        text2d_c(b, 640, 462, 2.6f, 0.95f, 0.95f, 0.95f);
        text2d_c("ONE LIFE A ROUND. GET THE VIP TO AN EXTRACTION, OR KILL THE VIP.", 640, 432, 1.8f, 0.8f, 0.85f, 0.9f);
        snprintf(b, sizeof b, "MATCH STARTS IN %u", (g_vs.phase_left_ms + 999u) / 1000u);
        text2d_c(b, 640, 398, 2.6f, 0.4f, 1.0f, 0.5f);
    } else if (g_vs.phase == VIP_PHASE_FREEZE) {
        const char *job = my_role == VIP_ROLE_VIP ? "YOU ARE THE VIP - REACH AN EXTRACTION"
                        : my_role == VIP_ROLE_ESCORT ? "ESCORT - GET THE VIP OUT ALIVE"
                        : my_role == VIP_ROLE_ASSASSIN ? "ASSASSIN - KILL THE VIP" : "WATCHING THIS ROUND";
        const float *c = my_role == VIP_ROLE_VIP ? k_gold : (my_team >= 0 ? k_team_col[my_team] : k_gold);
        rect2d(300, 400, 680, 130, 0.0f, 0.0f, 0.0f, 0.55f);
        snprintf(b, sizeof b, "ROUND %d", g_vs.round);
        text2d_c(b, 640, 492, 4.0f, 0.95f, 0.95f, 0.95f);
        text2d_c(job, 640, 456, 2.6f, c[0], c[1], c[2]);
        snprintf(b, sizeof b, "GO IN %u", (g_vs.phase_left_ms + 999u) / 1000u);
        text2d_c(b, 640, 420, 2.4f, 0.4f, 1.0f, 0.5f);
    } else if (g_vs.phase == VIP_PHASE_ROUND_END && g_vs.round_winner != 255) {
        int w = g_vs.round_winner & 1;
        rect2d(300, 410, 680, 110, 0.0f, 0.0f, 0.0f, 0.55f);
        snprintf(b, sizeof b, "%s WINS THE ROUND", k_team_name[w]);
        text2d_c(b, 640, 478, 4.0f, k_team_col[w][0], k_team_col[w][1], k_team_col[w][2]);
        text2d_c(reason_text(g_vs.reason), 640, 440, 2.4f, 0.95f, 0.95f, 0.95f);
    } else if (g_vs.phase == VIP_PHASE_HALFTIME) {
        rect2d(300, 410, 680, 110, 0.0f, 0.0f, 0.0f, 0.55f);
        text2d_c("HALF TIME", 640, 478, 4.0f, 0.95f, 0.95f, 0.95f);
        snprintf(b, sizeof b, "SWITCHING SIDES - %s ESCORTS NEXT", k_team_name[ass]);
        text2d_c(b, 640, 440, 2.4f, 0.8f, 0.85f, 0.9f);
    } else if (g_vs.phase == VIP_PHASE_MATCH_END) {
        int w = g_vs.match_winner;
        if (w == 0 || w == 1) snprintf(b, sizeof b, "%s WINS THE MATCH  %d : %d", k_team_name[w], g_vs.score[0], g_vs.score[1]);
        else snprintf(b, sizeof b, "A DRAW  %d : %d", g_vs.score[0], g_vs.score[1]);
        text2d_c(b, 640, 600, 4.0f, w == 0 || w == 1 ? k_team_col[w][0] : 1.0f, w == 0 || w == 1 ? k_team_col[w][1] : 1.0f,
                 w == 0 || w == 1 ? k_team_col[w][2] : 1.0f);
        const NetVipSeat *mvp = g_vs.mvp_pid != 255 ? seat_for(g_vs.mvp_pid) : NULL;
        if (mvp) {
            char nm[32];
            seat_name(mvp, nm, sizeof nm);
            snprintf(b, sizeof b, "MVP  %s  -  %d POINTS", nm, mvp->points);
            text2d_c(b, 640, 568, 2.6f, k_gold[0], k_gold[1], k_gold[2]);
        }
        draw_board(540);
        snprintf(b, sizeof b, "NEXT MAP IN %u", (g_vs.phase_left_ms + 999u) / 1000u);
        text2d_c(b, 640, 180, 2.2f, 0.8f, 0.85f, 0.9f);
    }

    /* ---- me ---- */
    if (g_vs.phase == VIP_PHASE_LIVE && m) {
        if (!m->alive) {
            text2d_c("YOU ARE DOWN - BACK NEXT ROUND", 640, 360, 3.0f, 1.0f, 0.4f, 0.35f);
        } else {
            const char *line = my_role == VIP_ROLE_VIP ? "YOU ARE THE VIP: REACH A GREEN BEACON AND HOLD IT"
                             : my_role == VIP_ROLE_ESCORT ? "ESCORT THE VIP (GOLD) TO A GREEN BEACON"
                             : "KILL THE VIP - THE RED BEACONS ARE THEIR WAY OUT";
            const float *c = my_role == VIP_ROLE_VIP ? k_gold : k_team_col[my_team & 1];
            text2d_c(line, 640, 96, 1.8f, c[0], c[1], c[2]);
            if (m->charges > 0)
                text2d_c("BREACH CHARGE: HOLD F ON BRICK, WOOD OR GLASS - THEN STAND BACK", 640, 68, 1.7f, 1.0f, 0.75f, 0.3f);
        }
    } else if (g_vs.phase != VIP_PHASE_WARMUP && g_vs.phase != VIP_PHASE_MATCH_END && m && !m->alive && g_vs.round == 0) {
        text2d_c("JOINING - YOU PLAY FROM THE NEXT ROUND", 640, 360, 2.6f, 0.9f, 0.9f, 0.9f);
    }
    if (show_board && g_vs.phase != VIP_PHASE_MATCH_END) draw_board(600);

    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopAttrib();
}

/* ---- the world ---- */
static void box3(float cx, float cy, float cz, float w, float h, float d, float r, float g, float b, float a) {
    float x0 = cx - w * 0.5f, x1 = cx + w * 0.5f, y0 = cy - h * 0.5f, y1 = cy + h * 0.5f, z0 = cz - d * 0.5f, z1 = cz + d * 0.5f;
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    glVertex3f(x0, y0, z1); glVertex3f(x1, y0, z1); glVertex3f(x1, y1, z1); glVertex3f(x0, y1, z1);
    glVertex3f(x0, y0, z0); glVertex3f(x0, y1, z0); glVertex3f(x1, y1, z0); glVertex3f(x1, y0, z0);
    glVertex3f(x0, y0, z0); glVertex3f(x0, y0, z1); glVertex3f(x0, y1, z1); glVertex3f(x0, y1, z0);
    glVertex3f(x1, y0, z0); glVertex3f(x1, y1, z0); glVertex3f(x1, y1, z1); glVertex3f(x1, y0, z1);
    glVertex3f(x0, y1, z1); glVertex3f(x1, y1, z1); glVertex3f(x1, y1, z0); glVertex3f(x0, y1, z0);
    glVertex3f(x0, y0, z1); glVertex3f(x0, y0, z0); glVertex3f(x1, y0, z0); glVertex3f(x1, y0, z1);
    glEnd();
}

static void beacon(float x, float z, float r, float cr, float cg, float cb, unsigned int now_ms, float fill) {
    /* a ring on the ground and a column of light: visible across the map, so everyone knows where the fight ends */
    float pulse = 0.5f + 0.5f * sinf((float)now_ms * 0.004f);
    glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= 48; i++) {
        float a = (float)i / 48.0f * 6.2831853f, c = cosf(a), s = sinf(a);
        glColor4f(cr, cg, cb, 0.85f);
        glVertex3f(x + c * r, 0.06f, z + s * r);
        glColor4f(cr, cg, cb, 0.85f);
        glVertex3f(x + c * (r - 0.8f), 0.06f, z + s * (r - 0.8f));
    }
    glEnd();
    if (fill > 0.0f) {   /* the extraction filling the ring */
        glBegin(GL_TRIANGLE_FAN);
        glColor4f(cr, cg, cb, 0.35f);
        glVertex3f(x, 0.05f, z);
        for (int i = 0; i <= 48; i++) {
            float a = (float)i / 48.0f * 6.2831853f;
            glVertex3f(x + cosf(a) * r * fill, 0.05f, z + sinf(a) * r * fill);
        }
        glEnd();
    }
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= 24; i++) {
        float a = (float)i / 24.0f * 6.2831853f, c = cosf(a) * 2.2f, s = sinf(a) * 2.2f;
        glColor4f(cr, cg, cb, 0.28f + 0.12f * pulse);
        glVertex3f(x + c, 0.0f, z + s);
        glColor4f(cr, cg, cb, 0.0f);
        glVertex3f(x + c, 60.0f, z + s);
    }
    glEnd();
}

void vip_client_draw_world(unsigned int now_ms) {
    if (!vip_client_active(now_ms) || g_map_loaded < 0) return;
    const NetVipSeat *m = me();
    int my_team = m ? m->team : -1;
    int escorting = my_team >= 0 && my_team == (int)g_vs.escort_team;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    /* the extraction beacons: green for the side getting out, red for the side stopping it */
    for (int k = 0; k < vip_map_extract_count(g_map_loaded); k++) {
        float x = (float)vip_map_extract(g_map_loaded, k, 0), z = (float)vip_map_extract(g_map_loaded, k, 1);
        float r = (float)vip_map_extract(g_map_loaded, k, 2);
        float fill = (g_vs.extract_zone == k && g_vs.extract_need_ms) ? (float)g_vs.extract_ms / (float)g_vs.extract_need_ms : 0.0f;
        if (fill > 1.0f) fill = 1.0f;
        if (escorting || my_team < 0) beacon(x, z, r, 0.3f, 1.0f, 0.45f, now_ms, fill);
        else beacon(x, z, r, 1.0f, 0.3f, 0.25f, now_ms, fill);
    }
    glDepthMask(GL_TRUE);
    /* the VIP: a gold marker over their head -- always for the escort, for an assassin only in sight */
    if (g_vs.vip_pid != 255 && g_pos && g_vs.phase != VIP_PHASE_WARMUP) {
        const NetVipSeat *vs = seat_for(g_vs.vip_pid);
        float x, y, z;
        if (vs && vs->alive && g_pos(g_vs.vip_pid, &x, &y, &z)) {
            int show = escorting || g_vs.vip_pid == g_my_id;
            if (!show && g_los && g_my_id >= 0) {
                float mx, my, mz;
                if (g_pos(g_my_id, &mx, &my, &mz)) show = g_los(mx, my + 2.6f, mz, x, y + 3.0f, z);
            }
            if (show && g_vs.vip_pid != g_my_id) {
                float bob = 0.4f * sinf((float)now_ms * 0.005f), top = y + 9.5f + bob;
                glDisable(GL_DEPTH_TEST);   /* the escort sees it through walls: it is how they keep formation */
                if (!escorting) glEnable(GL_DEPTH_TEST);
                glBegin(GL_TRIANGLES);
                const float sx[4] = { 1, 0, -1, 0 }, sz[4] = { 0, 1, 0, -1 };
                for (int i = 0; i < 4; i++) {
                    int j = (i + 1) & 3;
                    float shade = 0.75f + 0.25f * (float)(i & 1);
                    glColor4f(k_gold[0] * shade, k_gold[1] * shade, k_gold[2] * shade, 0.95f);
                    glVertex3f(x, top + 1.6f, z);
                    glVertex3f(x + sx[i] * 1.0f, top, z + sz[i] * 1.0f);
                    glVertex3f(x + sx[j] * 1.0f, top, z + sz[j] * 1.0f);
                    glColor4f(k_gold[0] * shade * 0.7f, k_gold[1] * shade * 0.7f, k_gold[2] * shade * 0.7f, 0.95f);
                    glVertex3f(x, top - 1.6f, z);
                    glVertex3f(x + sx[j] * 1.0f, top, z + sz[j] * 1.0f);
                    glVertex3f(x + sx[i] * 1.0f, top, z + sz[i] * 1.0f);
                }
                glEnd();
                glEnable(GL_DEPTH_TEST);
            }
        }
    }
    /* planted charges: a red block on the wall that blinks faster as the fuse runs down */
    for (int k = 0; k < g_vs.charge_count; k++) {
        const NetVipCharge *c = &g_vs.charges[k];
        float period = 80.0f + (float)c->fuse_ms * 0.18f;
        int on = ((unsigned int)((float)now_ms / period)) & 1u;
        float r = on ? 1.0f : 0.35f;
        box3(c->x, c->y, c->z, fabsf(c->nz) > 0.5f ? 1.6f : 0.4f, 1.0f, fabsf(c->nx) > 0.5f ? 1.6f : 0.4f, r, 0.08f, 0.05f, 1.0f);
    }
    glPopAttrib();
}

/* ================================================================================================================
 * THE CONSTRUCT CABINET: a stand-up machine beside BEDROCK RACERS; F hosts a match on loopback and joins it
 * ================================================================================================================ */
#define VCAB_X 6.5f
#define VCAB_Z (-5.0f)
#define VCAB_FACE_YAW (-90.0f)
#define VIP_HOST_PORT 6978
static int g_cab_in_hub = 0, g_cab_near = 0, g_cab_anchored = 0, g_cab_launch = 0;
static float g_cab_floor = 0.0f;
static char g_cab_status[160] = "";

static void cab_face_text(const char *s, float cx, float cy, float z, float w, float r, float g, float b) {
    float units = (float)strlen(s) * 6.0f - 1.0f, k = w / units;
    glPushMatrix();
    glTranslatef(cx - w * 0.5f, cy + 3.5f * k, z);
    glScalef(k, k, 1.0f);
    glColor3f(r, g, b);
    draw_string(s, 0.0f, 0.0f, 1.0f);
    glPopMatrix();
}

void vip_cabinet_draw_world(unsigned int now_ms, int in_hub, float hx, float hy, float hz) {
    if (!in_hub) { g_cab_in_hub = 0; g_cab_anchored = 0; g_cab_near = 0; return; }
    if (!g_cab_anchored) { g_cab_anchored = 1; g_cab_floor = hy; }
    g_cab_in_hub = 1;
    float dx = hx - (VCAB_X - 1.2f), dz = hz - VCAB_Z;
    g_cab_near = dx * dx + dz * dz < 1.6f * 1.6f && fabsf(hy - g_cab_floor) < 1.5f;
    float p = 0.5f + 0.5f * sinf((float)now_ms * 0.004f);
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glPushMatrix();
    glTranslatef(VCAB_X, g_cab_floor, VCAB_Z);
    glRotatef(VCAB_FACE_YAW, 0.0f, 1.0f, 0.0f);
    /* a stand-up machine: black and gold, a light gun on each side */
    box3(0.0f, 0.95f, 0.0f, 0.9f, 1.9f, 0.8f, 0.06f, 0.06f, 0.07f, 1.0f);
    box3(0.0f, 1.55f, 0.22f, 0.74f, 0.58f, 0.05f, 0.02f, 0.02f, 0.03f, 1.0f);
    box3(-0.46f, 1.0f, 0.0f, 0.03f, 2.1f, 0.82f, k_gold[0], k_gold[1], k_gold[2], 1.0f);
    box3(0.46f, 1.0f, 0.0f, 0.03f, 2.1f, 0.82f, k_gold[0], k_gold[1], k_gold[2], 1.0f);
    box3(0.0f, 2.12f, 0.0f, 0.92f, 0.32f, 0.82f, 0.55f + 0.35f * p, 0.42f + 0.3f * p, 0.08f, 1.0f);
    cab_face_text("PROTECT THE VIP", 0.0f, 2.14f, 0.42f, 0.8f, 0.08f, 0.06f, 0.04f);
    /* the screen: a gold diamond and a ring */
    cab_face_text("6 V 6", 0.0f, 1.7f, 0.255f, 0.34f, k_gold[0], k_gold[1], k_gold[2]);
    box3(0.0f, 1.52f, 0.25f, 0.08f, 0.08f, 0.01f, k_gold[0], k_gold[1], k_gold[2], 1.0f);
    if (((int)(now_ms / 500u)) & 1) cab_face_text("PRESS F", 0.0f, 1.34f, 0.255f, 0.3f, 1.0f, 1.0f, 1.0f);
    box3(-0.3f, 1.0f, 0.48f, 0.1f, 0.1f, 0.3f, 0.2f, 0.2f, 0.22f, 1.0f);   /* the light guns */
    box3(0.3f, 1.0f, 0.48f, 0.1f, 0.1f, 0.3f, 0.2f, 0.2f, 0.22f, 1.0f);
    glPopMatrix();
    glPopAttrib();
}

int vip_cabinet_use(int in_hub, float hx, float hy, float hz) {
    (void)hx; (void)hy; (void)hz;
    if (!in_hub || !g_cab_anchored || !g_cab_near) return 0;
    g_cab_launch = 1;
    snprintf(g_cab_status, sizeof g_cab_status, "STARTING A 6 V 6 SERVER...");
    return 1;
}
int vip_cabinet_take_launch(int *port) {
    if (!g_cab_launch) return 0;
    g_cab_launch = 0;
    if (port) *port = VIP_HOST_PORT;
    return 1;
}
void vip_cabinet_set_status(const char *msg) { snprintf(g_cab_status, sizeof g_cab_status, "%s", msg ? msg : ""); }

void vip_cabinet_hud(unsigned int now_ms) {
    (void)now_ms;
    if (!g_cab_in_hub || (!g_cab_near && !g_cab_status[0])) return;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, 1280, 0, 720, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    if (g_cab_near) {
        rect2d(380, 150, 520, 74, 0.0f, 0.0f, 0.0f, 0.55f);
        text2d_c("PROTECT THE VIP", 640, 196, 3.0f, k_gold[0], k_gold[1], k_gold[2]);
        text2d_c("F - PLAY 6 V 6 (BOTS FILL THE SEATS)", 640, 164, 2.0f, 0.95f, 0.95f, 0.95f);
    }
    if (g_cab_status[0]) text2d_c(g_cab_status, 640, 120, 2.0f, 1.0f, 0.75f, 0.3f);
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopAttrib();
}

/* ================================================================================================================
 * THE LOCAL HOST: one shank_server --vip on loopback; its bots play the empty seats in-process
 * ================================================================================================================ */
#ifdef _WIN32
static HANDLE g_host = NULL;
#else
static pid_t g_host = 0;
#endif

int vip_host_start(const char *server_bin, int port, char *err, int errsz) {
    return vip_host_start_mode(server_bin, port, "--vip", err, errsz);
}

/* any loopback match: the mode's flag (--vip, --mission) */
int vip_host_start_mode(const char *server_bin, int port, const char *flag, char *err, int errsz) {
    vip_host_stop();
    char port_s[16];
    snprintf(port_s, sizeof port_s, "%d", port);
#ifdef _WIN32
    char cmd[1400];
    snprintf(cmd, sizeof cmd, "\"%s\" %s --port %d --beacon-port 0", server_bin, flag, port);
    STARTUPINFOA si; PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof si); si.cb = sizeof si; ZeroMemory(&pi, sizeof pi);
    if (!CreateProcessA(NULL, cmd, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        snprintf(err, (size_t)errsz, "CreateProcess failed (error %lu)", GetLastError());
        return 0;
    }
    CloseHandle(pi.hThread);
    g_host = pi.hProcess;
    Sleep(400);
#else
    if (access(server_bin, X_OK) != 0) { snprintf(err, (size_t)errsz, "not found: %s", server_bin); return 0; }
    pid_t pid = fork();
    if (pid == 0) {
        char *argv[] = { (char *)server_bin, (char *)flag, "--port", port_s, "--beacon-port", "0", NULL };
        execv(server_bin, argv);
        _exit(127);
    }
    if (pid < 0) { snprintf(err, (size_t)errsz, "fork failed (errno %d)", errno); return 0; }
    g_host = pid;
    struct timespec ts = { 0, 400000000L };
    nanosleep(&ts, NULL);
    int status = 0;
    if (waitpid(g_host, &status, WNOHANG) == g_host) {
        snprintf(err, (size_t)errsz, "the local server exited on startup (port %d busy?)", port);
        g_host = 0;
        return 0;
    }
#endif
    printf("[vip_host] shank_server %s on port %d\n", flag, port);
    return 1;
}

int vip_host_running(void) { return g_host != 0; }

void vip_host_stop(void) {
    if (!g_host) return;
#ifdef _WIN32
    TerminateProcess(g_host, 0);
    CloseHandle(g_host);
    g_host = NULL;
#else
    kill(g_host, SIGTERM);
    for (int i = 0; i < 20; i++) {
        if (waitpid(g_host, NULL, WNOHANG) == g_host) { g_host = 0; return; }
        struct timespec ts = { 0, 50000000L };
        nanosleep(&ts, NULL);
    }
    kill(g_host, SIGKILL);
    waitpid(g_host, NULL, 0);
    g_host = 0;
#endif
}

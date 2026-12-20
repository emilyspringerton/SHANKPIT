/* mission_client.c -- BIG_O missions in the lobby client. See mission_client.h for the contract and main.c's calls.
 * Founder real-time, 2026-12-20: "we have missions, but we need to wire them all up". The server owns the mission;
 * this file is what the night looks like from inside it. */
#include "mission_client.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../../../packages/simulation/mission_maps.h"
#include "../../../packages/simulation/witness_sim.h"

void draw_string(const char *str, float x, float y, float size);   /* main.c: the 5x7 turtle font */

static NetMissionState g_ms;
static int g_have = 0;
static unsigned int g_rx_ms = 0;
static int g_my_id = -1;
static int g_map_loaded = -1;
static int g_msg_serial = -1;
static unsigned int g_msg_ms = 0;
static char g_msg[96] = "";

static void (*g_apply)(const CustomLevelData *) = 0;
static int (*g_pos)(int pid, float *x, float *y, float *z) = 0;
void mission_client_set_level_apply(void (*fn)(const CustomLevelData *lvl)) { g_apply = fn; }
void mission_client_set_player_pos(int (*fn)(int pid, float *x, float *y, float *z)) { g_pos = fn; }

static const NetMisCrew *me(void) {
    for (int k = 0; k < g_ms.crew_count && k < NET_MIS_MAX_CREW; k++) if (g_ms.crew[k].pid == g_my_id) return &g_ms.crew[k];
    return NULL;
}

void mission_client_on_packet(const unsigned char *buf, int len, int my_client_id, unsigned int now_ms) {
    if (len < (int)sizeof(NetMissionState)) return;
    memcpy(&g_ms, buf, sizeof g_ms);
    g_ms.msg[sizeof g_ms.msg - 1] = 0;
    g_ms.fail_reason[sizeof g_ms.fail_reason - 1] = 0;
    if (g_ms.crew_count > NET_MIS_MAX_CREW) g_ms.crew_count = NET_MIS_MAX_CREW;
    if (g_ms.npc_count > NET_MIS_MAX_NPCS) g_ms.npc_count = NET_MIS_MAX_NPCS;
    g_have = 1;
    g_rx_ms = now_ms;
    g_my_id = my_client_id;
    if ((int)g_ms.msg_serial != g_msg_serial) {
        g_msg_serial = g_ms.msg_serial;
        if (g_ms.msg_pid == 255 || g_ms.msg_pid == my_client_id) { snprintf(g_msg, sizeof g_msg, "%s", g_ms.msg); g_msg_ms = now_ms; }
    }
    if ((int)g_ms.map != g_map_loaded && g_ms.map < (unsigned char)mis_map_count()) {
        static CustomLevelData lvl;
        mis_maps_build(&lvl, g_ms.map);
        if (g_apply) g_apply(&lvl);
        g_map_loaded = g_ms.map;
        printf("[MISSION] level %s (%d boxes)\n", mis_maps_name(g_ms.map), lvl.count);
    }
}

int mission_client_active(unsigned int now_ms) { return g_have && now_ms - g_rx_ms < 2000u; }
void mission_client_reset(void) { g_have = 0; g_map_loaded = -1; g_msg_serial = -1; g_msg[0] = 0; }

/* ---- 2D helpers (1280 x 720 ortho, y up) ---- */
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
static void bar2d(float x, float y, float w, float h, float fill, float r, float g, float b) {
    if (fill < 0.0f) fill = 0.0f;
    if (fill > 1.0f) fill = 1.0f;
    rect2d(x - 2, y - 2, w + 4, h + 4, 0.0f, 0.0f, 0.0f, 0.6f);
    rect2d(x, y, w * fill, h, r, g, b, 0.95f);
}
static void begin2d(void) {
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, 1280, 0, 720, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
}
static void end2d(void) {
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopAttrib();
}

static const float k_gold[3] = { 1.0f, 0.82f, 0.2f };
static const char *costume_name(int c) {
    switch (c) { case COS_LAB_SMOCK: return "LAB SMOCK"; case COS_JANITOR: return "JANITOR"; case COS_STREET: return "STREET"; default: return "SUIT"; }
}
static const char *band_name(int b) {
    switch (b) { case BAND_SUSPICION: return "SUSPICIOUS"; case BAND_HYSTERIC: return "HYSTERIC"; case BAND_CANCELLED: return "CANCELLED"; default: return "CALM"; }
}

/* what to do next, and where (a MIS_PT_*, -1 for nowhere in particular) */
static const char *objective(char *buf, size_t n, int *pt) {
    int f = g_ms.flags;
    *pt = -1;
    if (f & MIS_F_ESCAPED) { *pt = MIS_PT_CENTRIFUGE; return "UPLOAD THE DATA AT THE CENTRIFUGE TERMINAL (BASEMENT)"; }
    if (f & MIS_F_STOLEN) { *pt = MIS_PT_MOP; return "GRAB A MOP AT THE JANITOR'S CART, THEN THE SERVICE ELEVATOR DOWN"; }
    if (f & MIS_F_DRIVE_IN) {
        *pt = MIS_PT_TERMINAL;
        if (g_ms.transfer_pct >= 100) return "COPY DONE: SWAP THE DRIVE OUT (F AT THE TERMINAL)";
        if (g_ms.sup_change_min > 0) snprintf(buf, n, "COPYING %d%% -- HE IS BACK IN %d MIN", g_ms.transfer_pct, g_ms.sup_change_min);
        else snprintf(buf, n, "COPYING %d%%", g_ms.transfer_pct);
        return buf;
    }
    if (f & MIS_F_PIN) {
        *pt = MIS_PT_TERMINAL;
        if (f & MIS_F_SUP_PRESENT) {
            if (g_ms.sup_change_min > 0) snprintf(buf, n, "YOU HAVE THE PIN. WAIT FOR HIS BREAK (%d MIN)", g_ms.sup_change_min);
            else snprintf(buf, n, "YOU HAVE THE PIN. WAIT FOR HIS BREAK");
            return buf;
        }
        return "HE IS ON BREAK: DRIVE INTO THE ROOM 404 TERMINAL, NOW";
    }
    if (f & MIS_F_SMOCK) { *pt = MIS_PT_SUP_DESK; return "READ HIS PIN: BEHIND THE SUPERVISOR IN ROOM 404, EYES ON THE SCREEN, HOLD F"; }
    const NetMisCrew *m = me();
    if (m && m->zone == ZONE_PUBLIC) { *pt = MIS_PT_ELEVATOR_BOTTOM; return "TAKE THE SERVICE ELEVATOR UP (F)"; }
    *pt = MIS_PT_LAUNDRY_CHUTE;
    return "GET A LEVEL-2 SMOCK FROM THE LAUNDRY CHUTE (WEST END OF THE HALLWAY)";
}

/* the F prompt at a place, from where I stand (the same table the server checks against) */
static const char *place_prompt(void) {
    float x, y, z;
    if (!g_pos || g_my_id < 0 || !g_pos(g_my_id, &x, &y, &z) || g_map_loaded < 0) return NULL;
    int m = g_map_loaded, f = g_ms.flags;
    float r = 10.0f;
#define NEAR(pt, rad) ((x - mis_pt_x(m, pt)) * (x - mis_pt_x(m, pt)) + (z - mis_pt_z(m, pt)) * (z - mis_pt_z(m, pt)) <= (rad) * (rad))
    if (NEAR(MIS_PT_ELEVATOR_BOTTOM, r)) return "F - SERVICE ELEVATOR UP";
    if (NEAR(MIS_PT_ELEVATOR_TOP, r)) return (f & MIS_F_STOLEN) && !(f & MIS_F_ESCAPED) ? "F - OUT WITH THE DATA (JANITORS ONLY)" : "F - SERVICE ELEVATOR DOWN";
    if (NEAR(MIS_PT_LAUNDRY_CHUTE, r)) return "F - TAKE A LEVEL-2 SMOCK";
    if (NEAR(MIS_PT_MOP, r)) return "F - TAKE A MOP (JANITOR)";
    if (NEAR(MIS_PT_TERMINAL, mis_pt_w(m, MIS_PT_TERMINAL))) {
        if (f & MIS_F_STOLEN) return NULL;
        if (f & MIS_F_DRIVE_IN) return g_ms.transfer_pct >= 100 ? "F - SWAP THE DRIVE OUT" : NULL;
        if ((f & MIS_F_PIN) && !(f & MIS_F_SUP_PRESENT)) return "F - DRIVE IN";
        return NULL;
    }
    if (NEAR(MIS_PT_CENTRIFUGE, mis_pt_w(m, MIS_PT_CENTRIFUGE))) return (f & MIS_F_ESCAPED) ? "F - UPLOAD" : NULL;
    if (NEAR(MIS_PT_BRIEF_TERMINAL, mis_pt_w(m, MIS_PT_BRIEF_TERMINAL))) return "F - READ THE BRIEF AGAIN";
#undef NEAR
    return NULL;
}

void mission_client_hud(unsigned int now_ms) {
    if (!mission_client_active(now_ms)) return;
    begin2d();
    char b[160], ob[128];
    int pt;
    const NetMisCrew *m = me();
    /* the clock */
    int mins = g_ms.minutes, hh = (23 + mins / 60) % 24, mm = mins % 60;
    rect2d(440, 664, 400, 50, 0.0f, 0.0f, 0.0f, 0.55f);
    text2d_c("CLEAN UP YOUR MATH", 640, 696, 2.0f, k_gold[0], k_gold[1], k_gold[2]);
    snprintf(b, sizeof b, "%02d:%02d   WINDOW CLOSES 03:00", hh, mm);
    float late = mins > 200 ? 1.0f : 0.0f;
    text2d_c(b, 640, 674, 2.0f, 1.0f, 1.0f - late * 0.6f, 1.0f - late * 0.6f);
    if (g_ms.phase == MIS_PHASE_BRIEFING) {
        rect2d(250, 360, 780, 210, 0.02f, 0.03f, 0.05f, 0.82f);
        text2d_c("ENCRYPTED MESSAGE -- DR. A. THORNE", 640, 540, 2.4f, k_gold[0], k_gold[1], k_gold[2]);
        text2d_c("YOUR MATH IS WRONG. THE SEQUENCE IN SECTOR-2 IS NOT.", 640, 504, 1.8f, 0.9f, 0.9f, 0.9f);
        text2d_c("GET A LEVEL-2 SMOCK. READ THE SUPERVISOR'S PIN OVER HIS SHOULDER.", 640, 480, 1.8f, 0.9f, 0.9f, 0.9f);
        text2d_c("ON HIS BREAK, COPY FA_REPRESSOR_LOOPS_WGS.FA TO THE DRIVE.", 640, 456, 1.8f, 0.9f, 0.9f, 0.9f);
        text2d_c("LEAVE AS A JANITOR. UPLOAD IT DOWN HERE BEFORE 03:00.", 640, 432, 1.8f, 0.9f, 0.9f, 0.9f);
        snprintf(b, sizeof b, "THE NIGHT SHIFT STARTS IN %u", (g_ms.phase_left_ms + 999u) / 1000u);
        text2d_c(b, 640, 392, 2.0f, 1.0f, 0.75f, 0.3f);
    } else if (g_ms.phase == MIS_PHASE_RESULT) {
        int won = g_ms.state == 2;   /* mission.h M_COMPLETE */
        rect2d(240, 400, 800, 130, 0.0f, 0.0f, 0.0f, 0.7f);
        text2d_c(won ? "MISSION COMPLETE" : "MISSION FAILED", 640, 492, 4.0f, won ? 0.3f : 1.0f, won ? 1.0f : 0.3f, won ? 0.45f : 0.25f);
        text2d_c(won ? "THE EMBRYOS ARE PATCHED. THORNE WILL BE IN TOUCH." : g_ms.fail_reason, 640, 450, 2.0f, 0.95f, 0.95f, 0.95f);
        snprintf(b, sizeof b, "A NEW NIGHT IN %u   (CLEAN RUNS %d, FAILS %d)", (g_ms.phase_left_ms + 999u) / 1000u, g_ms.completes, g_ms.fails);
        text2d_c(b, 640, 418, 1.8f, 0.7f, 0.7f, 0.75f);
    }
    /* what next */
    if (g_ms.phase != MIS_PHASE_RESULT) {
        const char *o = objective(ob, sizeof ob, &pt);
        rect2d(20, 612, text_w(o, 1.8f) + 30, 34, 0.0f, 0.0f, 0.0f, 0.5f);
        text2d(o, 34, 622, 1.8f, 1.0f, 1.0f, 1.0f);
    }
    /* me: costume, Decorum, who can see me */
    if (m && m->wslot != 255) {
        float dec = (float)m->decorum / 100.0f;
        float cr = m->band >= BAND_HYSTERIC ? 1.0f : (m->band == BAND_SUSPICION ? 1.0f : 0.35f);
        float cg = m->band >= BAND_HYSTERIC ? 0.25f : (m->band == BAND_SUSPICION ? 0.75f : 0.9f);
        rect2d(20, 20, 330, 92, 0.0f, 0.0f, 0.0f, 0.5f);
        snprintf(b, sizeof b, "%s   DECORUM %d  %s", costume_name(m->costume), m->decorum, band_name(m->band));
        text2d(b, 32, 90, 1.7f, 0.95f, 0.95f, 0.95f);
        bar2d(32, 66, 300, 10, dec, cr, cg, 0.3f);
        if (m->zone == ZONE_LAB) {
            if (m->watchers > 0) snprintf(b, sizeof b, "SEEN BY %d TECH%s", m->watchers, m->watchers == 1 ? "" : "S");
            else snprintf(b, sizeof b, "NOBODY IS LOOKING");
            text2d(b, 32, 38, 1.8f, m->watchers ? 1.0f : 0.5f, m->watchers ? 0.45f : 1.0f, m->watchers ? 0.3f : 0.6f);
        } else {
            text2d(m->zone == ZONE_GENERATOR ? "MAINTENANCE HALLWAY" : "THE BASEMENT", 32, 38, 1.8f, 0.7f, 0.7f, 0.75f);
        }
        if (m->gear) text2d("YOUR KNIFE IS OUT", 32, 120, 1.6f, 1.0f, 0.4f, 0.3f);
        if (m->surf_ms > 0 && g_ms.surf_need_ms) {
            text2d_c("READING THE PIN...", 640, 250, 2.0f, k_gold[0], k_gold[1], k_gold[2]);
            bar2d(490, 226, 300, 12, (float)m->surf_ms / (float)g_ms.surf_need_ms, k_gold[0], k_gold[1], k_gold[2]);
        }
    } else if (m) {
        text2d("WATCHING: THE CREW IS FULL", 32, 38, 1.8f, 0.7f, 0.7f, 0.75f);
    }
    if (g_ms.flags & MIS_F_DRIVE_IN) {
        text2d("COPY", 1000, 90, 1.7f, 0.95f, 0.95f, 0.95f);
        bar2d(1000, 66, 250, 10, (float)g_ms.transfer_pct / 100.0f, 0.3f, 0.75f, 1.0f);
    }
    /* the prompt where F works, and the mission's last line */
    const char *pp = g_ms.phase != MIS_PHASE_RESULT ? place_prompt() : NULL;
    if (pp) {
        rect2d(440, 150, 400, 40, 0.0f, 0.0f, 0.0f, 0.55f);
        text2d_c(pp, 640, 163, 2.0f, 1.0f, 1.0f, 1.0f);
    }
    if (g_msg[0] && now_ms - g_msg_ms < 6000u) text2d_c(g_msg, 640, 290, 1.8f, 1.0f, 0.85f, 0.5f);
    end2d();
}

/* ---- the world: a column of light on the next step, a marker on the supervisor ---- */
static void column(float x, float z, float r, float cr, float cg, float cb, unsigned int now_ms) {
    float pulse = 0.5f + 0.5f * sinf((float)now_ms * 0.004f);
    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= 20; i++) {
        float a = (float)i / 20.0f * 6.2831853f, c = cosf(a) * r, s = sinf(a) * r;
        glColor4f(cr, cg, cb, 0.25f + 0.15f * pulse);
        glVertex3f(x + c, 0.0f, z + s);
        glColor4f(cr, cg, cb, 0.0f);
        glVertex3f(x + c, 26.0f, z + s);
    }
    glEnd();
}

void mission_client_draw_world(unsigned int now_ms) {
    if (!mission_client_active(now_ms) || g_map_loaded < 0) return;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDepthMask(GL_FALSE);
    char ob[128];
    int pt = -1;
    if (g_ms.phase != MIS_PHASE_RESULT) objective(ob, sizeof ob, &pt);
    if (pt >= 0) {
        int m = g_map_loaded;
        float x = mis_pt_x(m, pt), z = mis_pt_z(m, pt);
        /* the up-elevator first if I am still in the basement and the step is upstairs (and back down at the end) */
        const NetMisCrew *me_c = me();
        if (me_c && me_c->zone == ZONE_PUBLIC && pt != MIS_PT_CENTRIFUGE && pt != MIS_PT_ELEVATOR_BOTTOM) {
            x = mis_pt_x(m, MIS_PT_ELEVATOR_BOTTOM); z = mis_pt_z(m, MIS_PT_ELEVATOR_BOTTOM);
        }
        if (pt == MIS_PT_MOP && me_c && me_c->costume == COS_JANITOR) { x = mis_pt_x(m, MIS_PT_ELEVATOR_TOP); z = mis_pt_z(m, MIS_PT_ELEVATOR_TOP); }
        column(x, z, 2.4f, k_gold[0], k_gold[1], k_gold[2], now_ms);
    }
    glDepthMask(GL_TRUE);
    /* the supervisor: green while he is logged in, grey on his break */
    for (int k = 0; k < g_ms.npc_count && g_pos; k++) {
        if (g_ms.npcs[k].kind != MIS_NPC_SUPERVISOR) continue;
        float x, y, z;
        if (!g_pos(g_ms.npcs[k].pid, &x, &y, &z)) continue;
        int at_desk = g_ms.npcs[k].state == MIS_SUP_AT_DESK;
        float top = y + 9.0f + 0.3f * sinf((float)now_ms * 0.005f);
        float cr = at_desk ? 0.3f : 0.6f, cg = at_desk ? 1.0f : 0.6f, cb = at_desk ? 0.45f : 0.65f;
        glBegin(GL_TRIANGLES);
        const float sx[4] = { 1, 0, -1, 0 }, sz[4] = { 0, 1, 0, -1 };
        for (int i = 0; i < 4; i++) {
            int j = (i + 1) & 3;
            glColor4f(cr, cg, cb, 0.95f);
            glVertex3f(x, top + 1.2f, z);
            glVertex3f(x + sx[i] * 0.8f, top, z + sz[i] * 0.8f);
            glVertex3f(x + sx[j] * 0.8f, top, z + sz[j] * 0.8f);
            glVertex3f(x, top - 1.2f, z);
            glVertex3f(x + sx[j] * 0.8f, top, z + sz[j] * 0.8f);
            glVertex3f(x + sx[i] * 0.8f, top, z + sz[i] * 0.8f);
        }
        glEnd();
    }
    glPopAttrib();
}

/* ================================================================================================================
 * THE CONSTRUCT CABINET: next in the row after PROTECT THE VIP; F hosts the mission on loopback and joins it
 * ================================================================================================================ */
#define MCAB_X 6.5f
#define MCAB_Z (-8.5f)
#define MCAB_FACE_YAW (-90.0f)
#define MISSION_HOST_PORT 6979
static int g_cab_in_hub = 0, g_cab_near = 0, g_cab_anchored = 0, g_cab_launch = 0;
static float g_cab_floor = 0.0f;
static char g_cab_status[160] = "";

static void box3(float cx, float cy, float cz, float w, float h, float d, float r, float g, float b, float a) {
    float x0 = cx - w * 0.5f, x1 = cx + w * 0.5f, y0 = cy - h * 0.5f, y1 = cy + h * 0.5f, z0 = cz - d * 0.5f, z1 = cz + d * 0.5f;
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    glVertex3f(x0, y0, z1); glVertex3f(x1, y0, z1); glVertex3f(x1, y1, z1); glVertex3f(x0, y1, z1);
    glVertex3f(x1, y0, z0); glVertex3f(x0, y0, z0); glVertex3f(x0, y1, z0); glVertex3f(x1, y1, z0);
    glVertex3f(x0, y0, z0); glVertex3f(x0, y0, z1); glVertex3f(x0, y1, z1); glVertex3f(x0, y1, z0);
    glVertex3f(x1, y0, z1); glVertex3f(x1, y0, z0); glVertex3f(x1, y1, z0); glVertex3f(x1, y1, z1);
    glVertex3f(x0, y1, z1); glVertex3f(x1, y1, z1); glVertex3f(x1, y1, z0); glVertex3f(x0, y1, z0);
    glVertex3f(x0, y0, z0); glVertex3f(x1, y0, z0); glVertex3f(x1, y0, z1); glVertex3f(x0, y0, z1);
    glEnd();
}
static void cab_face_text(const char *s, float cx, float cy, float z, float w, float r, float g, float b) {
    float units = (float)strlen(s) * 6.0f - 1.0f, k = w / units;
    glPushMatrix();
    glTranslatef(cx - w * 0.5f, cy + 3.5f * k, z);
    glScalef(k, k, 1.0f);
    glColor3f(r, g, b);
    draw_string(s, 0.0f, 0.0f, 1.0f);
    glPopMatrix();
}

void mission_cabinet_draw_world(unsigned int now_ms, int in_hub, float hx, float hy, float hz) {
    if (!in_hub) { g_cab_in_hub = 0; g_cab_anchored = 0; g_cab_near = 0; return; }
    if (!g_cab_anchored) { g_cab_anchored = 1; g_cab_floor = hy; }
    g_cab_in_hub = 1;
    float dx = hx - (MCAB_X - 1.2f), dz = hz - MCAB_Z;
    g_cab_near = dx * dx + dz * dz < 1.6f * 1.6f && fabsf(hy - g_cab_floor) < 1.5f;
    float p = 0.5f + 0.5f * sinf((float)now_ms * 0.003f);
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glDisable(GL_BLEND);
    glPushMatrix();
    glTranslatef(MCAB_X, g_cab_floor, MCAB_Z);
    glRotatef(MCAB_FACE_YAW, 0.0f, 1.0f, 0.0f);
    /* a lab terminal on a stand: white plastic, a green phosphor screen */
    box3(0.0f, 0.95f, 0.0f, 0.9f, 1.9f, 0.8f, 0.82f, 0.84f, 0.86f, 1.0f);
    box3(0.0f, 1.55f, 0.22f, 0.74f, 0.58f, 0.05f, 0.02f, 0.06f, 0.03f, 1.0f);
    box3(0.0f, 2.12f, 0.0f, 0.92f, 0.32f, 0.82f, 0.15f, 0.45f + 0.35f * p, 0.25f, 1.0f);
    cab_face_text("CLEAN UP YOUR MATH", 0.0f, 2.14f, 0.42f, 0.84f, 0.02f, 0.08f, 0.03f);
    cab_face_text("ACT I  MISSION 1", 0.0f, 1.7f, 0.255f, 0.5f, 0.35f, 1.0f, 0.45f);
    cab_face_text("SECTOR-2  23:00", 0.0f, 1.55f, 0.255f, 0.44f, 0.35f, 1.0f, 0.45f);
    if (((int)(now_ms / 500u)) & 1) cab_face_text("PRESS F", 0.0f, 1.36f, 0.255f, 0.3f, 1.0f, 1.0f, 1.0f);
    box3(0.0f, 1.0f, 0.46f, 0.6f, 0.06f, 0.24f, 0.7f, 0.72f, 0.74f, 1.0f);   /* the keyboard */
    glPopMatrix();
    glPopAttrib();
}

int mission_cabinet_use(int in_hub, float hx, float hy, float hz) {
    (void)hx; (void)hy; (void)hz;
    if (!in_hub || !g_cab_anchored || !g_cab_near) return 0;
    g_cab_launch = 1;
    snprintf(g_cab_status, sizeof g_cab_status, "STARTING THE NIGHT SHIFT...");
    return 1;
}
int mission_cabinet_take_launch(int *port) {
    if (!g_cab_launch) return 0;
    g_cab_launch = 0;
    if (port) *port = MISSION_HOST_PORT;
    return 1;
}
void mission_cabinet_set_status(const char *msg) { snprintf(g_cab_status, sizeof g_cab_status, "%s", msg ? msg : ""); }

void mission_cabinet_hud(unsigned int now_ms) {
    (void)now_ms;
    if (!g_cab_in_hub || (!g_cab_near && !g_cab_status[0])) return;
    begin2d();
    if (g_cab_near) {
        rect2d(360, 150, 560, 74, 0.0f, 0.0f, 0.0f, 0.55f);
        text2d_c("CLEAN UP YOUR MATH", 640, 196, 3.0f, 0.35f, 1.0f, 0.45f);
        text2d_c("F - PLAY ACT I MISSION 1 (CO-OP UP TO 3)", 640, 164, 2.0f, 0.95f, 0.95f, 0.95f);
    }
    if (g_cab_status[0]) text2d_c(g_cab_status, 640, 120, 2.0f, 1.0f, 0.75f, 0.3f);
    end2d();
}

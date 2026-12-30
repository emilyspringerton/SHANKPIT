/* apps/lobby/src/apoc_client.c -- see apoc_client.h. Immediate-mode GL, the 1280x720 HUD ortho every mode here uses. */
#include "apoc_client.h"
#include "bigo_client.h"
#include "game_hud.h"
#include "hero_client.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

extern int apoc_cooldown_ms(int, int); extern int apoc_kind(int, int); extern int war_core_hp(void); extern int bigo_dna_need(int);
extern int war_max_ms(void); extern int apoc_level_kills(void);

static void frame(float x, float y, float w, float h, float r, float g, float b, float a) {
    glColor4f(r, g, b, a); glBegin(GL_LINE_LOOP); glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h); glEnd();
}

static void box3(float cx, float cy, float cz, float w, float h, float d, float r, float g, float b, float a) {
    float x0 = cx - w * 0.5f, x1 = cx + w * 0.5f, y0 = cy - h * 0.5f, y1 = cy + h * 0.5f, z0 = cz - d * 0.5f, z1 = cz + d * 0.5f;
    glBegin(GL_QUADS);
    glColor4f(r, g, b, a);
    glVertex3f(x0, y0, z1); glVertex3f(x1, y0, z1); glVertex3f(x1, y1, z1); glVertex3f(x0, y1, z1);
    glVertex3f(x0, y0, z0); glVertex3f(x0, y1, z0); glVertex3f(x1, y1, z0); glVertex3f(x1, y0, z0);
    glColor4f(r * 0.72f, g * 0.72f, b * 0.72f, a);
    glVertex3f(x0, y0, z0); glVertex3f(x0, y0, z1); glVertex3f(x0, y1, z1); glVertex3f(x0, y1, z0);
    glVertex3f(x1, y0, z0); glVertex3f(x1, y1, z0); glVertex3f(x1, y1, z1); glVertex3f(x1, y0, z1);
    glColor4f(r * 0.5f + 0.5f * r * r, g * 0.5f + 0.5f * g * g, b * 0.5f + 0.5f * b * b, a);
    glVertex3f(x0, y1, z1); glVertex3f(x1, y1, z1); glVertex3f(x1, y1, z0); glVertex3f(x0, y1, z0);
    glVertex3f(x0, y0, z1); glVertex3f(x0, y0, z0); glVertex3f(x1, y0, z0); glVertex3f(x1, y0, z1);
    glEnd();
}
static void ring(float x, float y, float z, float rad, const float c[3], float a, float width) {
    glColor4f(c[0], c[1], c[2], a);
    glBegin(GL_TRIANGLE_STRIP);
    for (int i = 0; i <= 48; i++) { float t = (float)i / 48.0f * 6.2831853f, q = rad - width; if (q < 0) q = 0; glVertex3f(x + cosf(t) * rad, y, z + sinf(t) * rad); glVertex3f(x + cosf(t) * q, y, z + sinf(t) * q); }
    glEnd();
}
static void disc(float x, float y, float z, float rad, const float c[3], float a) { ring(x, y, z, rad, c, a, rad); }
static void diamond(float x, float y, float z, float s, const float c[3]) {
    glColor3f(c[0], c[1], c[2]);
    glBegin(GL_TRIANGLES);
    for (int i = 0; i < 4; i++) {
        float a = (float)i * 1.5708f, b = a + 1.5708f, ax = x + cosf(a) * s, az = z + sinf(a) * s, bx = x + cosf(b) * s, bz = z + sinf(b) * s;
        glVertex3f(ax, y, az); glVertex3f(bx, y, bz); glVertex3f(x, y - s * 1.7f, z);
        glVertex3f(ax, y, az); glVertex3f(bx, y, bz); glVertex3f(x, y + s * 0.8f, z);
    }
    glEnd();
}

void apoc_client_side_rgb(int side, int my_side, float c[3]) {
    if (side == WAR_NEUTRAL) { c[0] = 0.75f; c[1] = 0.72f; c[2] = 0.65f; }
    else if (side == my_side) { c[0] = 0.25f; c[1] = 0.85f; c[2] = 1.0f; }
    else { c[0] = 1.0f; c[1] = 0.22f; c[2] = 0.45f; }
}
static void unit_rgb(const WarUnit *u, float c[3]) {
    if (u->strain) bigo_client_strain_rgb(u->strain, &c[0], &c[1], &c[2]); else c[0] = c[1] = c[2] = 0.42f;
}
void apoc_client_far_body(const WarUnit *u, int my_side) {
    float c[3], k = (u->strain == 4 ? 1.8f : 1.0f) * HUMANOID_SIZE; (void)my_side;
    unit_rgb(u, c);
    box3(u->x, u->y + 1.5f * k, u->z, 1.3f * k, 3.0f * k, 0.9f * k, c[0] * 0.6f, c[1] * 0.6f, c[2] * 0.6f, 1);
    box3(u->x, u->y + 4.2f * k, u->z, 2.0f * k, 2.5f * k, 1.1f * k, c[0], c[1], c[2], 1);
    box3(u->x, u->y + 6.0f * k, u->z, 1.0f * k, 1.1f * k, 1.0f * k, c[0] * 0.8f, c[1] * 0.8f, c[2] * 0.8f, 1);
}

static void core(const ApocMatch *m, int side, int mine, unsigned now) {
    const WarSide *w = &m->war.side[side];
    float c[3], x = m->war.core_x[side], z = m->war.core_z[side], y = 0, f = (float)w->core_hp / (float)war_core_hp(), t = (float)now * 0.001f;
    if (m->war.city) bigo_city_street_y(m->war.city, x, z, &y);
    apoc_client_side_rgb(side, mine, c);
    box3(x, y + 1.0f, z, 13.0f, 2.0f, 13.0f, 0.16f, 0.16f, 0.19f, 1);
    if (w->core_hp <= 0) { box3(x + 2, y + 3.5f, z - 1, 7, 3, 6, 0.2f, 0.18f, 0.18f, 1); return; }
    for (int i = 0; i < 4; i++) {                  /* four pylons and the thing they hold up */
        float px = x + (i & 1 ? 5.0f : -5.0f), pz = z + (i & 2 ? 5.0f : -5.0f);
        box3(px, y + 9.0f, pz, 1.6f, 16.0f, 1.6f, 0.22f, 0.22f, 0.27f, 1);
        box3(px, y + 17.4f, pz, 1.9f, 0.8f, 1.9f, c[0], c[1], c[2], 1);
    }
    float beat = 1.0f + 0.05f * sinf(t * (2.0f + (1.0f - f) * 9.0f));
    glPushMatrix(); glTranslatef(x, y + 14.0f, z); glRotatef(t * 25.0f, 0, 1, 0);
    box3(0, 0, 0, 5.5f * beat, 13.0f * beat, 5.5f * beat, c[0] * (0.35f + 0.65f * f), c[1] * (0.35f + 0.65f * f), c[2] * (0.35f + 0.65f * f), 1);
    glPopMatrix();
    glDepthMask(GL_FALSE); glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    box3(x, y + 90.0f, z, 2.2f, 150.0f, 2.2f, c[0], c[1], c[2], 0.20f);     /* seen from the other end of the avenue */
    if (bigo_war_sieged(&m->war, side)) { float red[3] = {1, 0.5f, 0.1f}; ring(x, y + 0.4f, z, 60.0f, red, 0.35f + 0.2f * sinf(t * 6.0f), 1.5f); }
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_TRUE);
}

void apoc_client_draw_world(const ApocMatch *m, const ServerState *s, int me, unsigned now_ms) {
    int mine = m->war.heroes[me].side;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glEnable(GL_DEPTH_TEST);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (int i = 0; i < 2; i++) core(m, i, mine, now_ms);
    for (int i = 0; i < WAR_UNITS_MAX; i++) {      /* whose is it: a mark over every body that is somebody's */
        const WarUnit *u = &m->war.units[i]; float c[3];
        if (!u->alive || u->side == WAR_NEUTRAL) continue;
        apoc_client_side_rgb(u->side, mine, c);
        diamond(u->x, u->y + (u->strain == 4 ? 14.5f : 9.0f), u->z, 0.55f, c);
    }
    for (int h = 0; h < m->hero_count; h++) {
        const PlayerState *p = &s->players[m->heroes[h].slot]; float c[3];
        if (h == me || !p->active || p->state == STATE_DEAD || (m->war.heroes[h].hidden && m->war.heroes[h].side != mine)) continue;
        apoc_client_side_rgb(m->war.heroes[h].side, mine, c);
        diamond(p->x, p->y + HUMANOID_MARK(11.0f) + 0.4f * sinf((float)now_ms * 0.005f), p->z, 1.4f, c);
    }
    glDepthMask(GL_FALSE); glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    for (int i = 0; i < APOC_ZONES; i++) {
        const ApocZone *z = &m->zones[i]; float c[3];
        if (!z->kind) continue;
        apoc_client_side_rgb(z->side, mine, c);
        float left = (float)(int)(z->until_ms - now_ms) * 0.001f; if (left < 0) left = 0;
        disc(z->x, z->y + 0.35f, z->z, z->radius, c, z->kind == APOC_FUSE ? 0.10f + 0.12f * (sinf(18.0f / (0.25f + left)) > 0) : 0.14f);
        ring(z->x, z->y + 0.4f, z->z, z->radius, c, 0.8f, 0.7f);
        if (z->kind == APOC_FUSE) ring(z->x, z->y + 0.45f, z->z, z->radius * (1.0f - (left > 1.8f ? 1.0f : left / 1.8f)), c, 0.9f, 0.6f);
    }
    for (int i = 0; i < APOC_FX; i++) {
        const ApocFx *f = &m->fx[i]; float c[3], age = (float)(int)(now_ms - f->at_ms) * 0.001f, life = f->kind == APOC_FUSE ? 0.8f : f->kind == 0 ? 0.35f : 0.5f;
        if (!f->at_ms || age < 0 || age > life) continue;
        float q = age / life, a = 1.0f - q;
        apoc_client_side_rgb(f->side, mine, c);
        if (f->kind == APOC_BOLT) {
            glLineWidth(5.0f); glColor4f(c[0], c[1], c[2], a); glBegin(GL_LINES); glVertex3f(f->x, f->y, f->z); glVertex3f(f->x2, f->y2, f->z2); glEnd();
            glLineWidth(2.0f); glColor4f(1, 1, 1, a); glBegin(GL_LINES); glVertex3f(f->x, f->y, f->z); glVertex3f(f->x2, f->y2, f->z2); glEnd();
            box3(f->x2, f->y2, f->z2, 1 + 4 * q, 1 + 4 * q, 1 + 4 * q, c[0], c[1], c[2], a * 0.6f);
        } else if (f->kind == 0) { box3(f->x, f->y + 3.0f + 3.0f * q, f->z, 1.5f + 2 * q, 1.5f + 2 * q, 1.5f + 2 * q, c[0], c[1], c[2], a * 0.45f); }
        else if (f->kind == APOC_PULL) ring(f->x + (f->x2 - f->x) * q, f->y, f->z + (f->z2 - f->z) * q, f->radius * (1.0f - q * 0.8f), c, a, 2.0f);
        else {
            float r = f->radius * (0.3f + 0.7f * sqrtf(q));
            ring(f->x, f->y + 0.2f, f->z, r, c, a, 2.0f);
            if (f->kind == APOC_FUSE || f->kind == APOC_BURST) disc(f->x, f->y + 0.15f, f->z, r, c, a * 0.4f);
            if (f->kind == APOC_FUSE) box3(f->x, f->y + 20.0f * q, f->z, r * 0.8f, 40.0f * q, r * 0.8f, 1.0f, 0.6f, 0.2f, a * 0.35f);
        }
    }
    glPopAttrib();
}

static const char *const KINDS[] = { "", "SHOT", "CHARGE", "PULL", "GROUND", "BLAST", "HEAL", "SHIELD", "TO THE FRONT", "UNSEEN", "BOMB" };

static void draft(unsigned now) {
    gh_rect(0, 0, 1280, 720, 0, 0, 0.02f, 0.72f);
    gh_text_c("APOCALYPSE_CITY", 640, 660, 5.0f, 1.0f, 0.22f, 0.45f);
    gh_text_c("YOUR HORDE AGAINST THEIRS. WHAT YOU KILL MARCHES IN YOUR NEXT WAVE", 640, 630, 1.7f, 0.92f, 0.92f, 0.96f);
    gh_text_c("WALK THEM TO THE OTHER CORE: IT ONLY BREAKS WHILE YOUR HORDE STANDS AT IT", 640, 608, 1.7f, 0.92f, 0.92f, 0.96f);
    for (int h = 0; h < APOC_HEROES; h++) {
        float x = 40.0f + (float)(h % 4) * 303.0f, y = h < 4 ? 340.0f : 80.0f, w = 291.0f, t = 245.0f; char key[4];
        gh_rect(x, y, w, t, 0.05f, 0.05f, 0.08f, 0.94f);
        frame(x, y, w, t, 0.25f, 0.85f, 1.0f, 0.45f + 0.25f * sinf((float)now * 0.003f + (float)h));
        { static const float you[3] = { 0.25f, 0.85f, 1.0f }; hero_client_figure(h, x + w - 62.0f, y + 14.0f, 128.0f, you, now); }
        snprintf(key, sizeof key, "%d", h + 1);
        gh_text(key, x + 12, y + t - 34, 3.0f, 1.0f, 0.82f, 0.2f);
        gh_text(APOC_NAMES[h].name, x + 44, y + t - 30, 2.2f, 1, 1, 1);
        gh_text(APOC_NAMES[h].line, x + 12, y + t - 56, 1.35f, 0.7f, 0.75f, 0.82f);
        for (int k = 0; k < 3; k++) {
            float ry = y + t - 88.0f - (float)k * 50.0f; char b[2] = { "QEF"[k], 0 };
            gh_rect(x + 12, ry - 14, 24, 28, 0.25f, 0.85f, 1.0f, 0.22f);
            gh_text(b, x + 17, ry - 7, 2.2f, 1, 1, 1);
            gh_text(KINDS[apoc_kind(h, k)], x + 46, ry + 4, 1.4f, 0.25f, 0.85f, 1.0f);
            gh_text(APOC_NAMES[h].ability[k], x + 46, ry - 12, 1.35f, 0.92f, 0.92f, 0.96f);
        }
    }
    gh_text_c("PRESS 1 TO 8", 640, 36, 2.2f, 1, 1, 1);
}

static float wave_row(const ApocMatch *m, int side, const char *who, float y, const float c[3]) {
    int mk[WAR_STRAINS], n = bigo_war_next_wave(&m->war, side, mk); char b[24];
    snprintf(b, sizeof b, "%d", n);
    float next = gh_track_line(who, b, y, c[0], c[1], c[2]), px = GH_TRACK_X + 78.0f;
    for (int k = WAR_STRAINS - 1; k >= 0; k--) for (int i = 0; i < mk[k]; i++) {
        float r = 0.5f, g = 0.5f, bl = 0.5f;
        if (k) bigo_client_strain_rgb(k, &r, &g, &bl);
        gh_rect(px, y, 4.0f, 10.0f, r, g, bl, 1); px += 6.0f;
    }
    return next;
}

void apoc_client_hud(const ApocMatch *m, const ServerState *s, int me, unsigned now_ms) {
    static const char *const strain[WAR_STRAINS] = { "", "FROST", "ROT", "JITTER", "TITAN", "CLIMBER" };
    const ApocHero *a = &m->heroes[me];
    const PlayerState *p = &s->players[a->slot];
    int mine = m->war.heroes[me].side; char b[96]; float ca[3], cb[3];
    apoc_client_side_rgb(mine, mine, ca); apoc_client_side_rgb(1 - mine, mine, cb);
    gh_begin();
    if (a->hero < 0) { draft(now_ms); gh_end(); return; }
    const WarSide *w = &m->war.side[mine], *o = &m->war.side[1 - mine];
    int left = war_max_ms() - (int)(m->war.now_ms - m->war.start_ms), full = war_core_hp(); if (left < 0) left = 0;
    /* both cores and the clock */
    char h1[24], h2[24];
    snprintf(h1, sizeof h1, "%d", w->core_hp); snprintf(h2, sizeof h2, "%d", o->core_hp);
    gh_panel(400, 664, 480, 44);
    gh_bar(408, 672, 170, 16, (float)w->core_hp / (float)full, ca[0], ca[1], ca[2], h1);
    gh_bar(702, 672, 170, 16, (float)o->core_hp / (float)full, cb[0], cb[1], cb[2], h2);
    gh_text("YOUR CORE", 408, 693, 1.4f, ca[0], ca[1], ca[2]); gh_text_r("THEIR CORE", 872, 693, 1.4f, cb[0], cb[1], cb[2]);
    snprintf(b, sizeof b, "%d:%02d", left / 60000, left / 1000 % 60); gh_text_c(b, 640, 677, 2.8f, 1, 1, 1);
    int blink = (now_ms / 250u) & 1u;
    if (bigo_war_sieged(&m->war, mine)) gh_text_c("THEY ARE AT YOUR CORE", 640, 638, 2.0f, 1.0f, blink ? 0.3f : 0.6f, 0.2f);
    else if (bigo_war_sieged(&m->war, 1 - mine)) gh_text_c("YOUR HORDE IS AT THEIR CORE: SHOOT IT", 640, 638, 1.8f, 0.4f, 1.0f, blink ? 0.4f : 0.7f);
    /* you, and them */
    GhUnit u = { APOC_NAMES[a->hero].name, a->hero, apoc_level(m, me) + 1, p->health, 100, p->shield, 100, bigo_client_shield_note, -1.0f, NULL, { ca[0], ca[1], ca[2] }, GH_UNIT_SCALE };
    gh_unit(&u, GH_YOU_X, GH_UNIT_Y);
    for (int h = 0; h < m->hero_count; h++) {
        const PlayerState *q = &s->players[m->heroes[h].slot];
        if (h == me || m->war.heroes[h].side == mine || m->heroes[h].hero < 0) continue;
        GhUnit f = { APOC_NAMES[m->heroes[h].hero].name, m->heroes[h].hero, apoc_level(m, h) + 1, q->state == STATE_DEAD ? 0 : q->health, 100, q->shield, 100, NULL, -1.0f, NULL, { cb[0], cb[1], cb[2] }, GH_UNIT_SCALE };
        gh_unit(&f, GH_THEM_X, GH_UNIT_Y);
        break;
    }
    /* the map: both cores, both hordes, them */
    gh_map_begin(m->war.city, p->x, p->z, p->yaw, 300.0f);
    for (int i = 0; i < WAR_UNITS_MAX; i++) {
        const WarUnit *q = &m->war.units[i]; float c[3];
        if (!q->alive) continue;
        apoc_client_side_rgb(q->side, mine, c); gh_map_dot(q->x, q->z, 1.8f, c[0], c[1], c[2], 0);
    }
    gh_map_dot(m->war.core_x[mine], m->war.core_z[mine], 5.5f, ca[0], ca[1], ca[2], 1); gh_map_dot(m->war.core_x[1 - mine], m->war.core_z[1 - mine], 5.5f, cb[0], cb[1], cb[2], 1);
    for (int h = 0; h < m->hero_count; h++) if (h != me && !m->war.heroes[h].hidden && s->players[m->heroes[h].slot].state != STATE_DEAD)
        gh_map_dot(s->players[m->heroes[h].slot].x, s->players[m->heroes[h].slot].z, 3.6f, 1.0f, 0.9f, 0.3f, 1);
    gh_map_end("APOCALYPSE_CITY");
    /* what is coming, both ways, and the DNA in your horde */
    float y = GH_TRACK_Y;
    snprintf(b, sizeof b, "%d", (int)(m->war.next_wave_ms - m->war.now_ms) / 1000 + 1);
    y = gh_track_head("NEXT WAVES", b, y);
    y = wave_row(m, mine, "YOURS", y, ca); y = wave_row(m, 1 - mine, "THEIRS", y, cb) - 8.0f;
    snprintf(b, sizeof b, "%d KILLS", w->kills);
    y = gh_track_head("YOUR HORDE", b, y);
    for (int k = 1; k < WAR_STRAINS; k++) {
        float r, g, bl; bigo_client_strain_rgb(k, &r, &g, &bl);
        y = gh_track_dna(strain[k], w->dna[k], w->spliced[k] < 3 ? bigo_dna_need(w->spliced[k]) : 0, w->spliced[k], y, r, g, bl);
    }
    /* Q E F, and how near the next level is */
    gh_xp((float)(w->kills % apoc_level_kills()) / (float)apoc_level_kills());
    for (int k = 0; k < 3; k++) {
        int wait = (int)(a->ready_ms[k] - now_ms); char key[2] = { "QEF"[k], 0 };
        if (wait < 0 || !a->casts[k]) wait = 0;
        gh_slot(gh_slots_x(3) + 54.0f * (float)k, GH_SLOT_Y, key, apoc_kind(a->hero, k), (float)wait / (float)apoc_cooldown_ms(a->hero, k), (float)wait * 0.001f, p->state != STATE_DEAD, ca[0], ca[1], ca[2]);
    }
    if (now_ms - m->war.start_ms < 12000u) {      /* what they are called, while you find your feet */
        for (int k = 0; k < 3; k++) { snprintf(b, sizeof b, "%c  %s", "QEF"[k], APOC_NAMES[a->hero].ability[k]); gh_text_c(b, 640, 176.0f - 15.0f * (float)k, 1.4f, 0.92f, 0.92f, 0.96f); }
    }
    if (m->war.heroes[me].hidden) gh_text_c("THE HORDE CANNOT SEE YOU", 640, 196, 1.8f, 0.7f, 0.9f, 1.0f);
    if (p->state == STATE_DEAD && !m->war.over) {
        int back = (int)(p->respawn_time - now_ms); if (back < 0) back = 0;
        snprintf(b, sizeof b, "BACK AT YOUR CORE IN %d", back / 1000 + 1); gh_text_c(b, 640, 400, 3.0f, 1, 1, 1);
    }
    if (m->war.over) {
        int won = m->war.winner == mine;
        gh_rect(0, 0, 1280, 720, 0, 0, 0.02f, 0.62f);
        gh_text_c(m->war.winner < 0 ? "NOBODY WINS" : won ? "THE CITY IS YOURS" : "THE CITY IS THEIRS", 640, 440, 6.0f, won ? ca[0] : cb[0], won ? ca[1] : cb[1], won ? ca[2] : cb[2]);
        gh_text_c(!o->core_hp ? "YOU BROKE THEIR CORE" : !w->core_hp ? "THEY BROKE YOUR CORE" : w->core_hp != o->core_hp ? "TIME. THE HEALTHIER CORE HAS IT" : "TIME. THE CORES ARE LEVEL: KILLS DECIDE", 640, 400, 2.0f, 0.9f, 0.9f, 0.95f);
        snprintf(b, sizeof b, "KILLS %d TO %d     SENT %d TO %d", w->kills, o->kills, w->sent, o->sent); gh_text_c(b, 640, 350, 2.0f, 0.9f, 0.9f, 0.95f);
        gh_text_c("R AGAIN     ESC MENU", 640, 290, 2.4f, 1.0f, 0.82f, 0.2f);
    }
    gh_end();
}

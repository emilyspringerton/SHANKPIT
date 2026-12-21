/* apps/lobby/src/bigo_client.c -- see bigo_client.h. Immediate-mode GL, the same 1280x720 HUD ortho as the race/VIP. */
#include "bigo_client.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

void draw_string(const char *str, float x, float y, float size);   /* main.c: the 5x7 turtle font */

static const float k_gold[3] = { 1.0f, 0.82f, 0.2f };
static const float k_cyan[3] = { 0.35f, 0.95f, 1.0f };

/* ---- 2D ------------------------------------------------------------------------------------------------------------- */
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
static void frame2d(float x, float y, float w, float h, float r, float g, float b, float a) {
    glColor4f(r, g, b, a);
    glBegin(GL_LINE_LOOP);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}
static void begin2d(void) {
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT);
    glDisable(GL_DEPTH_TEST); glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, 1280, 0, 720, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
}
static void end2d(void) {
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopAttrib();
}

/* ---- 3D ------------------------------------------------------------------------------------------------------------- */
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
static void ring3(float x, float y, float z, float rad, float r, float g, float b, float a) {
    glColor4f(r, g, b, a);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 48; i++) {
        float t = (float)i / 48.0f * 6.2831853f;
        glVertex3f(x + cosf(t) * rad, y, z + sinf(t) * rad);
    }
    glEnd();
}

void bigo_client_draw_world(const BigoRun *r, const BigoCity *c, float hx, float hy, float hz, unsigned now_ms) {
    if (!r) return;
    (void)hy;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    float pulse = 0.5f + 0.5f * sinf((float)now_ms * 0.005f);
    /* pickups: scrap crates, and the shrines on the rooftops with a column of light you can see across the city */
    if (c) {
        for (int k = 0; k < c->pickup_count; k++) {
            const BigoPickup *p = &c->pickups[k];
            if (p->taken) continue;
            float dx = p->x - hx, dz = p->z - hz;
            if (dx * dx + dz * dz > 900.0f * 900.0f) continue;
            if (p->kind == BIGO_PICKUP_SHRINE) {
                float bob = 2.0f + sinf((float)now_ms * 0.003f + (float)k) * 0.8f;
                box3(p->x, p->y + bob, p->z, 3.0f, 3.0f, 3.0f, k_gold[0], k_gold[1], k_gold[2], 1.0f);
                glDepthMask(GL_FALSE);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE);
                box3(p->x, p->y + 120.0f, p->z, 1.6f, 240.0f, 1.6f, 1.0f, 0.85f, 0.35f, 0.18f + 0.1f * pulse);
                box3(p->x, p->y + bob, p->z, 6.0f, 6.0f, 6.0f, 1.0f, 0.8f, 0.3f, 0.25f);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                glDepthMask(GL_TRUE);
            } else {
                box3(p->x, p->y + 1.0f, p->z, 2.4f, 2.0f, 2.4f, 0.85f, 0.45f, 0.12f, 1.0f);
                box3(p->x, p->y + 2.1f, p->z, 2.6f, 0.3f, 2.6f, 0.35f, 0.25f, 0.15f, 1.0f);
                glDepthMask(GL_FALSE);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE);
                box3(p->x, p->y + 9.0f, p->z, 0.5f, 16.0f, 0.5f, 1.0f, 0.55f, 0.15f, 0.12f + 0.12f * pulse);
                glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                glDepthMask(GL_TRUE);
            }
        }
    }
    /* the pack's shots and the ultimates */
    glDepthMask(GL_FALSE);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    for (int k = 0; k < BIGO_FX_MAX; k++) {
        const BigoFx *f = &r->fx[k];
        if (!f->kind || now_ms < f->start_ms || now_ms >= f->end_ms) continue;
        float t = (float)(now_ms - f->start_ms) / (float)(f->end_ms - f->start_ms), a = 1.0f - t;
        switch (f->kind) {
        case BIGO_FX_LASER:
            glLineWidth(3.0f);
            glColor4f(k_cyan[0], k_cyan[1], k_cyan[2], a);
            glBegin(GL_LINES); glVertex3f(f->x0, f->y0, f->z0); glVertex3f(f->x1, f->y1, f->z1); glEnd();
            box3(f->x1, f->y1, f->z1, 1.5f, 1.5f, 1.5f, k_cyan[0], k_cyan[1], k_cyan[2], a * 0.6f);
            break;
        case BIGO_FX_RAIL:
            glLineWidth(5.0f);
            glColor4f(0.85f, 0.6f, 1.0f, a);
            glBegin(GL_LINES); glVertex3f(f->x0, f->y0, f->z0); glVertex3f(f->x1, f->y1, f->z1); glEnd();
            break;
        case BIGO_FX_SHELL: {
            /* the arc in, then the blast */
            glLineWidth(2.0f);
            glColor4f(1.0f, 0.6f, 0.2f, a * 0.7f);
            glBegin(GL_LINE_STRIP);
            for (int i = 0; i <= 16; i++) {
                float u = (float)i / 16.0f;
                glVertex3f(f->x0 + (f->x1 - f->x0) * u, f->y0 + (f->y1 - f->y0) * u + sinf(u * 3.14159f) * 30.0f, f->z0 + (f->z1 - f->z0) * u);
            }
            glEnd();
            float rad = f->radius * (0.3f + 0.7f * t);
            box3(f->x1, f->y1 + rad * 0.3f, f->z1, rad, rad * 0.6f, rad, 1.0f, 0.5f, 0.15f, a * 0.35f);
            ring3(f->x1, f->y1 + 0.3f, f->z1, rad, 1.0f, 0.7f, 0.2f, a);
            break;
        }
        case BIGO_FX_BEAM: {
            float dx = f->x1 - f->x0, dz = f->z1 - f->z0, len = sqrtf(dx * dx + dz * dz);
            if (len < 0.01f) break;
            float px = -dz / len * f->radius, pz = dx / len * f->radius;
            glColor4f(1.0f, 0.95f, 0.6f, a * 0.55f);
            glBegin(GL_QUADS);
            glVertex3f(f->x0 + px, f->y0 - 3.0f, f->z0 + pz); glVertex3f(f->x1 + px, f->y1 - 3.0f, f->z1 + pz);
            glVertex3f(f->x1 - px, f->y1 - 3.0f, f->z1 - pz); glVertex3f(f->x0 - px, f->y0 - 3.0f, f->z0 - pz);
            glVertex3f(f->x0, f->y0 - 3.0f - f->radius * 0.5f, f->z0); glVertex3f(f->x1, f->y1 - 3.0f - f->radius * 0.5f, f->z1);
            glVertex3f(f->x1, f->y1 - 3.0f + f->radius * 0.5f, f->z1); glVertex3f(f->x0, f->y0 - 3.0f + f->radius * 0.5f, f->z0);
            glEnd();
            break;
        }
        case BIGO_FX_RING:
            glLineWidth(4.0f);
            ring3(f->x0, f->y0, f->z0, f->radius * (0.2f + 0.8f * t), 1.0f, 0.85f, 0.4f, a);
            ring3(f->x0, f->y0 + 2.0f, f->z0, f->radius * (0.1f + 0.9f * t), 1.0f, 0.6f, 0.9f, a * 0.6f);
            break;
        case BIGO_FX_FREEZE:
            glLineWidth(3.0f);
            ring3(f->x0, f->y0, f->z0, f->radius, 0.55f, 0.85f, 1.0f, 0.5f + 0.3f * pulse);
            break;
        case BIGO_FX_PICKUP:
            glLineWidth(6.0f);
            glColor4f(1.0f, 0.85f, 0.4f, a);
            glBegin(GL_LINES); glVertex3f(f->x0, f->y0, f->z0); glVertex3f(f->x1, f->y0 + (f->y1 - f->y0) * t, f->z1); glEnd();
            break;
        default: break;
        }
    }
    glLineWidth(1.0f);
    glDepthMask(GL_TRUE);
    glPopAttrib();
}

/* ---- the backpack, drawn ---------------------------------------------------------------------------------------- */
static void item_color(int item, float *r, float *g, float *b) {
    const Dw2ItemDef *d = &dw2_catalog[item];
    switch (item) {
    case DW2_ITEM_GENERATOR: case DW2_ITEM_QUANTUM_CORE: case DW2_ITEM_BATTERY: *r = 1.0f; *g = 0.82f; *b = 0.2f; return;
    case DW2_ITEM_PULSE_LASER: *r = 0.35f; *g = 0.95f; *b = 1.0f; return;
    case DW2_ITEM_RAILGUN: *r = 0.8f; *g = 0.55f; *b = 1.0f; return;
    case DW2_ITEM_SIEGE_CANNON: *r = 1.0f; *g = 0.5f; *b = 0.2f; return;
    case DW2_ITEM_MENDER: case DW2_ITEM_AEGIS: case DW2_ITEM_BIOMASS: *r = 0.4f; *g = 0.95f; *b = 0.45f; return;
    default: break;
    }
    if (d->kind == DW2_KIND_DEFENSE) { *r = 0.45f; *g = 0.6f; *b = 0.95f; }
    else if (d->kind == DW2_KIND_OFFENSE) { *r = 0.85f; *g = 0.4f; *b = 0.35f; }
    else { *r = 0.62f; *g = 0.62f; *b = 0.66f; }
}

static void draw_pack(const BigoRun *r, float x0, float ytop, float cell, unsigned now_ms) {
    const Dw2Ship *p = &r->pack;
    int owner[DW2_GRID_CELLS];
    for (int i = 0; i < DW2_GRID_CELLS; i++) owner[i] = -1;
    for (int q = 0; q < p->placement_n; q++) {
        if (p->placements[q].item_id < 0) continue;
        for (int i = 0; i < DW2_GRID_CELLS; i++) if (p->placements[q].mask & dw2_bit(i)) owner[i] = q;
    }
    rect2d(x0 - 6.0f, ytop - cell * 6.0f - 6.0f, cell * 6.0f + 12.0f, cell * 6.0f + 12.0f, 0.0f, 0.0f, 0.0f, 0.55f);
    float pulse = 0.5f + 0.5f * sinf((float)now_ms * 0.008f);
    for (int row = 0; row < DW2_GRID_H; row++)
        for (int col = 0; col < DW2_GRID_W; col++) {
            int c = dw2_cell(row, col);
            float x = x0 + (float)col * cell, y = ytop - (float)(row + 1) * cell;
            int q = owner[c];
            if (q < 0) { rect2d(x + 1, y + 1, cell - 2, cell - 2, 0.12f, 0.12f, 0.14f, 0.8f); continue; }
            float cr, cg, cb;
            item_color(p->placements[q].item_id, &cr, &cg, &cb);
            int alive = dw2_cell_alive(p, c);
            float lit = alive ? (p->pin[c] > 0.01f ? 1.0f : 0.6f) : 0.18f;
            rect2d(x + 1, y + 1, cell - 2, cell - 2, cr * lit, cg * lit, cb * lit, 0.95f);
            if (alive && p->cell_max[c] > 0.0f) {   /* health of the cell along its foot */
                float f = p->cell_hp[c] / p->cell_max[c];
                rect2d(x + 2, y + 2, (cell - 4) * f, 2.0f, 1.0f - f, f, 0.2f, 0.9f);
            }
            if (!alive) {
                glColor4f(1.0f, 0.2f, 0.2f, 0.9f);
                glBegin(GL_LINES); glVertex2f(x + 3, y + 3); glVertex2f(x + cell - 3, y + cell - 3);
                glVertex2f(x + cell - 3, y + 3); glVertex2f(x + 3, y + cell - 3); glEnd();
            }
            if (q == r->last_placed && now_ms < r->toast_until_ms) frame2d(x + 1, y + 1, cell - 2, cell - 2, 1.0f, 1.0f, 1.0f, pulse);
        }
    text2d("BOW", x0, ytop + 4.0f, 1.2f, 0.7f, 0.7f, 0.75f);
}

static void wrap_text(const char *s, float cx, float y, float size, int width_chars, float r, float g, float b) {
    char line[64];
    int n = (int)strlen(s), start = 0;
    while (start < n) {
        int end = start + width_chars;
        if (end >= n) end = n;
        else { int k = end; while (k > start && s[k] != ' ') k--; if (k > start) end = k; }
        int len = end - start;
        if (len > 63) len = 63;
        memcpy(line, s + start, (size_t)len); line[len] = 0;
        text2d_c(line, cx, y, size, r, g, b);
        y -= size * 10.0f;
        start = end;
        while (start < n && s[start] == ' ') start++;
    }
}

static void draw_cards(const BigoRun *r, unsigned now_ms) {
    rect2d(0, 0, 1280, 720, 0.0f, 0.0f, 0.02f, 0.62f);
    int draft = r->phase == BIGO_PHASE_DRAFT;
    text2d_c(draft ? "BIG O" : (r->offer_from_shrine ? "SHRINE" : "LEVEL UP"), 640, 640, 5.0f, k_gold[0], k_gold[1], k_gold[2]);
    text2d_c(draft ? "CHOOSE YOUR ULTIMATE. KILLS FILL FLOW: Q SPENDS IT AT 100 200 300"
                   : "CHOOSE A PART. IT IS PACKED WHERE THE CIRCUIT USES IT BEST", 640, 596, 1.8f, 0.9f, 0.9f, 0.95f);
    for (int k = 0; k < r->choice_count; k++) {
        float cx = 640.0f + (float)(k - 1) * 380.0f, w = 340.0f, h = 210.0f, y = 340.0f;
        float pulse = 0.5f + 0.5f * sinf((float)now_ms * 0.004f + (float)k);
        rect2d(cx - w * 0.5f, y, w, h, 0.05f, 0.05f, 0.08f, 0.92f);
        frame2d(cx - w * 0.5f, y, w, h, k_gold[0], k_gold[1], k_gold[2], 0.5f + 0.4f * pulse);
        char key[8];
        snprintf(key, sizeof key, "%d", k + 1);
        text2d_c(key, cx, y + h - 40.0f, 3.0f, k_gold[0], k_gold[1], k_gold[2]);
        if (draft) {
            text2d_c(bigo_run_ult_name(r->choices[k]), cx, y + h - 80.0f, 2.4f, 1.0f, 1.0f, 1.0f);
            wrap_text(bigo_run_ult_blurb(r->choices[k]), cx, y + 90.0f, 1.6f, 30, 0.8f, 0.85f, 0.9f);
        } else {
            int it = r->choices[k];
            float cr, cg, cb;
            item_color(it, &cr, &cg, &cb);
            text2d_c(bigo_run_item_name(it), cx, y + h - 80.0f, 2.4f, cr, cg, cb);
            wrap_text(bigo_run_item_blurb(it), cx, y + 100.0f, 1.6f, 30, 0.8f, 0.85f, 0.9f);
            char st[64];
            snprintf(st, sizeof st, "%d CELLS  %d T", dw2_catalog[it].base_n, dw2_catalog[it].weight);
            text2d_c(st, cx, y + 24.0f, 1.4f, 0.6f, 0.6f, 0.65f);
        }
    }
    if (!draft) {
        text2d_c("YOUR PACK", 640, 296, 1.6f, 0.8f, 0.8f, 0.85f);
        draw_pack(r, 640.0f - 3.0f * 30.0f, 286.0f, 30.0f, now_ms);
    }
    text2d_c("PRESS 1 2 OR 3", 640, 40, 2.0f, 1.0f, 1.0f, 1.0f);
}

void bigo_client_hud(const BigoRun *r, const BigoCity *c, const PlayerState *hero, unsigned now_ms) {
    if (!r) return;
    begin2d();
    if (r->phase == BIGO_PHASE_DRAFT || r->phase == BIGO_PHASE_OFFER) { draw_cards(r, now_ms); end2d(); return; }
    unsigned t_ms = (r->phase == BIGO_PHASE_DEAD ? r->end_ms : now_ms) - r->start_ms;
    char buf[128];
    snprintf(buf, sizeof buf, "%02u:%02u", t_ms / 60000u, (t_ms / 1000u) % 60u);
    text2d_c(buf, 640, 680, 3.2f, 1.0f, 1.0f, 1.0f);
    snprintf(buf, sizeof buf, "KILLS %d   LEVEL %d   BEST %d", r->kills, r->level + 1, r->best_score);
    text2d_c(buf, 640, 650, 1.6f, 0.85f, 0.85f, 0.9f);
    if (c) {
        int bx = bigo_city_block_of(c, hero->x), bz = bigo_city_block_of(c, hero->z);
        snprintf(buf, sizeof buf, "%s  %d,%d", bigo_city_district_name(bigo_city_district_of(c, bx, bz)), bx, bz);
        text2d_c(buf, 640, 630, 1.3f, 0.6f, 0.65f, 0.7f);
    }
    /* XP across the bottom */
    float need = (float)bigo_run_xp_needed(r), f = need > 0.0f ? (float)r->xp / need : 0.0f;
    if (f > 1.0f) f = 1.0f;
    rect2d(340, 6, 600, 9, 0.0f, 0.0f, 0.0f, 0.6f);
    rect2d(341, 7, 598.0f * f, 7, 0.35f, 0.7f, 1.0f, 0.95f);
    /* Flow: a bar up the right edge, the three tiers marked */
    {
        float x = 1236.0f, y0 = 180.0f, h = 300.0f, ff = (float)r->flow / 300.0f;
        int tier = bigo_run_tier(r);
        float pulse = 0.5f + 0.5f * sinf((float)now_ms * 0.01f);
        rect2d(x - 3, y0 - 3, 22, h + 6, 0.0f, 0.0f, 0.0f, 0.6f);
        rect2d(x, y0, 16, h * ff, tier ? 1.0f : 0.5f, tier ? 0.55f + 0.3f * pulse : 0.4f, tier ? 0.95f : 0.6f, 0.95f);
        for (int k = 1; k < 3; k++) rect2d(x - 4, y0 + h * (float)k / 3.0f, 24, 2, 1.0f, 1.0f, 1.0f, 0.8f);
        text2d_c("FLOW", x + 8, y0 - 22, 1.4f, 0.9f, 0.8f, 1.0f);
        snprintf(buf, sizeof buf, "%d", r->flow);
        text2d_c(buf, x + 8, y0 + h + 10, 1.6f, 1.0f, 1.0f, 1.0f);
        const char *un = bigo_run_ult_name(r->ult);
        text2d(un, 1222.0f - text_w(un, 1.5f), y0 + h + 34, 1.5f, 1.0f, 0.85f, 0.4f);
        if (tier) {
            snprintf(buf, sizeof buf, "Q  %d", tier * 100);
            text2d(buf, 1222.0f - text_w(buf, 2.0f), y0 + h + 54, 2.0f, 1.0f, 0.55f + 0.3f * pulse, 0.95f);
        }
    }
    /* the backpack, top left (the quest card owns the top right) */
    draw_pack(r, 24.0f, 700.0f - 24.0f, 22.0f, now_ms);
    if (now_ms < r->toast_until_ms) text2d_c(r->toast, 640, 520, 2.2f, k_gold[0], k_gold[1], k_gold[2]);
    if (now_ms < r->will_until_ms) text2d_c("UNBREAKABLE", 640, 470, 2.0f, 1.0f, 0.95f, 0.6f);
    if (r->phase == BIGO_PHASE_DEAD) {
        rect2d(0, 0, 1280, 720, 0.12f, 0.0f, 0.0f, 0.6f);
        text2d_c("THE CITY TOOK YOU", 640, 520, 4.5f, 1.0f, 0.35f, 0.3f);
        snprintf(buf, sizeof buf, "%02u:%02u   %d KILLS   LEVEL %d", t_ms / 60000u, (t_ms / 1000u) % 60u, r->kills, r->level + 1);
        text2d_c(buf, 640, 440, 2.4f, 1.0f, 1.0f, 1.0f);
        snprintf(buf, sizeof buf, "SCORE %d", r->score);
        text2d_c(buf, 640, 390, 3.4f, k_gold[0], k_gold[1], k_gold[2]);
        snprintf(buf, sizeof buf, r->score >= r->best_score && r->score > 0 ? "NEW BEST" : "BEST %d", r->best_score);
        text2d_c(buf, 640, 350, 2.0f, 0.9f, 0.9f, 0.95f);
        snprintf(buf, sizeof buf, "PACK FIRED %d LASER  %d RAIL  %d SHELL   %d SHRINES", r->shots[1], r->shots[2], r->shots[3], r->shrines);
        text2d_c(buf, 640, 310, 1.5f, 0.75f, 0.75f, 0.8f);
        text2d_c("R  A NEW CITY        ESC  BACK", 640, 230, 2.2f, 1.0f, 1.0f, 1.0f);
    }
    end2d();
}

/* ---- the machine in the hub ------------------------------------------------------------------------------------------ */
#define BCAB_X 6.5f
#define BCAB_Z 8.0f
#define BCAB_FACE_YAW (90.0f)    /* local +z (the screen, the deck) toward -x, where the player stands (x ~ 5.3) */
static int (*g_launch)(void) = 0;
static int g_cab_in_hub = 0, g_cab_near = 0, g_cab_anchored = 0;
static float g_cab_floor = 0.0f;

void bigo_cabinet_set_launch(int (*launch)(void)) { g_launch = launch; }

static void cab_face_text(const char *s, float cx, float cy, float z, float w, float r, float g, float b) {
    float units = (float)strlen(s) * 6.0f - 1.0f, k = w / units;
    glPushMatrix();
    glTranslatef(cx - w * 0.5f, cy + 3.5f * k, z);
    glScalef(k, k, 1.0f);
    glColor3f(r, g, b);
    draw_string(s, 0.0f, 0.0f, 1.0f);
    glPopMatrix();
}

void bigo_cabinet_draw_world(unsigned now_ms, int in_hub, float hx, float hy, float hz) {
    if (!in_hub) { g_cab_in_hub = 0; g_cab_anchored = 0; g_cab_near = 0; return; }
    if (!g_cab_anchored) { g_cab_anchored = 1; g_cab_floor = hy; }
    g_cab_in_hub = 1;
    float dx = hx - (BCAB_X - 1.2f), dz = hz - BCAB_Z;
    g_cab_near = dx * dx + dz * dz < 1.6f * 1.6f && fabsf(hy - g_cab_floor) < 1.5f;
    float p = 0.5f + 0.5f * sinf((float)now_ms * 0.004f);
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_BLEND);
    glPushMatrix();
    glTranslatef(BCAB_X, g_cab_floor, BCAB_Z);
    glRotatef(BCAB_FACE_YAW, 0.0f, 1.0f, 0.0f);
    /* a stand-up machine in night-city colours: violet sides, a cyan-lit marquee, a zombie-green screen */
    box3(0.0f, 0.95f, 0.0f, 0.9f, 1.9f, 0.8f, 0.07f, 0.05f, 0.1f, 1.0f);
    box3(0.0f, 1.55f, 0.405f, 0.74f, 0.58f, 0.02f, 0.02f, 0.05f, 0.03f, 1.0f);   /* the screen, proud of the body (front 0.415) */
    box3(-0.46f, 1.0f, 0.0f, 0.03f, 2.1f, 0.82f, 0.6f, 0.3f, 0.95f, 1.0f);
    box3(0.46f, 1.0f, 0.0f, 0.03f, 2.1f, 0.82f, 0.6f, 0.3f, 0.95f, 1.0f);
    box3(0.0f, 2.12f, 0.0f, 0.92f, 0.32f, 0.82f, 0.2f + 0.2f * p, 0.7f + 0.25f * p, 0.9f, 1.0f);
    cab_face_text("BIG O", 0.0f, 2.14f, 0.42f, 0.6f, 0.05f, 0.04f, 0.08f);
    /* the attract screen: a skyline and a horde */
    for (int i = 0; i < 7; i++) {
        float bh = 0.08f + 0.05f * (float)((i * 37) % 5);
        box3(-0.3f + 0.1f * (float)i, 1.30f + bh * 0.5f, 0.42f, 0.08f, bh, 0.01f, 0.25f, 0.32f, 0.5f, 1.0f);
    }
    cab_face_text("NIGHT CITY", 0.0f, 1.72f, 0.428f, 0.5f, 0.4f, 1.0f, 0.5f);
    for (int i = 0; i < 5; i++) {
        float zx = -0.28f + 0.14f * (float)i + 0.02f * sinf((float)now_ms * 0.003f + (float)i);
        box3(zx, 1.32f, 0.428f, 0.03f, 0.06f, 0.01f, 0.4f, 0.9f, 0.4f, 1.0f);
    }
    if (((int)(now_ms / 500u)) & 1) cab_face_text("PRESS F", 0.0f, 1.56f, 0.428f, 0.3f, 1.0f, 1.0f, 1.0f);
    box3(0.0f, 1.0f, 0.46f, 0.6f, 0.06f, 0.26f, 0.1f, 0.1f, 0.12f, 1.0f);   /* the control deck */
    box3(-0.15f, 1.07f, 0.48f, 0.04f, 0.1f, 0.04f, 0.9f, 0.2f, 0.2f, 1.0f);  /* stick */
    box3(0.1f, 1.04f, 0.48f, 0.06f, 0.03f, 0.06f, 0.3f, 0.9f, 1.0f, 1.0f);  /* buttons */
    box3(0.22f, 1.04f, 0.48f, 0.06f, 0.03f, 0.06f, 1.0f, 0.8f, 0.2f, 1.0f);
    glPopMatrix();
    glPopAttrib();
}

int bigo_cabinet_use(int in_hub, float hx, float hy, float hz) {
    (void)hx; (void)hy; (void)hz;
    if (!in_hub || !g_cab_anchored || !g_cab_near || !g_launch) return 0;
    return g_launch();
}

void bigo_cabinet_hud(void) {
    if (!g_cab_in_hub || !g_cab_near) return;
    begin2d();
    rect2d(380, 220, 520, 74, 0.0f, 0.0f, 0.0f, 0.55f);
    text2d_c("BIG O  NIGHT CITY", 640, 266, 3.0f, 0.6f, 0.95f, 0.6f);
    text2d_c("F - PLAY: SURVIVE THE CITY, BUILD THE PACK", 640, 234, 2.0f, 0.95f, 0.95f, 0.95f);
    end2d();
}

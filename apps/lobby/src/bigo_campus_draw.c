/* bigo_campus_draw.c -- the people of NEWELL UNIVERSITY (packages/simulation/bigo_campus_life.h), and the two panels it has: what a lift stops at, what a
 * counter sells. Its rooms are campus_draw.h's. */
#include "pad_menu.h"
#include "bigo_office_draw.h"
#include "bigo_scientist_draw.h"
#include "bigo_bodies.h"
#include "bigo_client.h"
#include "bigo_campus_draw.h"
#include "game_hud.h"
#include "../../../packages/ui/lang.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

char *campus_storey_name(int, int); char *campus_shop_name(int); char *campus_shop_dish(int); char *campus_picture_name(int); char *campus_house_name(int); int campus_shop_price(int); int campus_shop_heal(int); int campus_shop_shield(int); int campus_shop_awake_s(int); int barista_awake_s(void); char *barista_word(int, int);

_Static_assert(BIGO_BODY_MIRROR - BIGO_BODY_CAMPUS >= CAMPUS_FOLK, "a walk for each of them");
_Static_assert(BIGO_HOLDS_TRAY == 5 && BIGO_HOLDS_FOOD == 6 && BIGO_HOLDS_PHONE == 7, "as bigo_campus_minds.c has them, and one more");
/* what one of the students has just thought of: a cloud, and the thing in it. act: STU_* */
static void tri(float ax, float ay, float bx, float by, float cx, float cy) { glBegin(GL_TRIANGLES); glVertex3f(ax, ay, 0.03f); glVertex3f(bx, by, 0.03f); glVertex3f(cx, cy, 0.03f); glEnd(); }
static void quad(float x, float y, float w, float h) { glBegin(GL_QUADS); glVertex3f(x - w, y - h, 0.03f); glVertex3f(x + w, y - h, 0.03f); glVertex3f(x + w, y + h, 0.03f); glVertex3f(x - w, y + h, 0.03f); glEnd(); }
static void disc(float x, float y, float r, float z) { glBegin(GL_TRIANGLE_FAN); glVertex3f(x, y, z); for (int k = 0; k <= 14; k++) { float t = (float)k * 0.4487990f; glVertex3f(x + r * cosf(t), y + r * sinf(t), z); } glEnd(); }
static void thought(float x, float y, float z, float ex, float ez, int act, unsigned now_ms, float a) {
    float yaw = atan2f(ex - x, ez - z) * 57.29578f; glPushMatrix(); glTranslatef(x, y + 0.10f * sinf((float)now_ms * 0.003f), z); glRotatef(yaw, 0, 1, 0); glScalef(0.62f, 0.62f, 0.62f);
    glColor4f(0.97f, 0.97f, 0.95f, 0.94f * a); disc(-0.55f, 0, 0.62f, 0); disc(0.55f, 0, 0.62f, 0); disc(0, 0.28f, 0.74f, 0); disc(0, -0.20f, 0.66f, 0); disc(-0.50f, -1.00f, 0.17f, 0); disc(-0.66f, -1.32f, 0.10f, 0);
    #define INK(r, g, b) glColor4f(r, g, b, a)
    switch (act) {
    case STU_LECTURE: INK(0.10f, 0.24f, 0.17f); quad(0, 0.08f, 0.62f, 0.40f); INK(0.95f, 0.95f, 0.90f); quad(-0.18f, 0.22f, 0.30f, 0.035f); quad(0.02f, 0.06f, 0.44f, 0.035f); quad(-0.10f, -0.10f, 0.36f, 0.035f); break;
    case STU_STUDY: case STU_SHELVES: INK(0.72f, 0.16f, 0.14f); quad(-0.30f, 0.05f, 0.28f, 0.38f); INK(0.84f, 0.24f, 0.18f); quad(0.30f, 0.05f, 0.28f, 0.38f); INK(0.98f, 0.97f, 0.92f); quad(-0.28f, 0.07f, 0.21f, 0.30f); quad(0.28f, 0.07f, 0.21f, 0.30f); INK(0.45f, 0.45f, 0.48f); for (int k = 0; k < 3; k++) { quad(-0.28f, 0.22f - 0.14f * (float)k, 0.15f, 0.02f); quad(0.28f, 0.22f - 0.14f * (float)k, 0.15f, 0.02f); } break;
    case STU_EAT: INK(0.86f, 0.33f, 0.16f); glBegin(GL_TRIANGLE_FAN); glVertex3f(0, 0.05f, 0.03f); for (int k = 0; k <= 10; k++) { float t = 3.14159f + (float)k * 0.314159f; glVertex3f(0.58f * cosf(t), 0.05f + 0.48f * sinf(t), 0.03f); } glEnd(); INK(0.98f, 0.84f, 0.42f); quad(0, 0.08f, 0.50f, 0.07f); INK(0.35f, 0.20f, 0.10f); quad(0.20f, 0.38f, 0.03f, 0.28f); quad(0.34f, 0.38f, 0.03f, 0.28f); break;
    case STU_COFFEE: INK(0.20f, 0.42f, 0.62f); quad(-0.06f, -0.04f, 0.34f, 0.32f); quad(0.38f, 0.0f, 0.10f, 0.16f); INK(0.97f, 0.97f, 0.95f); quad(0.36f, 0.0f, 0.05f, 0.09f); INK(0.55f, 0.55f, 0.58f); for (int k = 0; k < 3; k++) quad(-0.24f + 0.18f * (float)k + 0.04f * sinf((float)now_ms * 0.005f + (float)k), 0.48f, 0.03f, 0.12f); break;
    case STU_PLAY: INK(0.24f, 0.24f, 0.30f); disc(-0.34f, 0.0f, 0.30f, 0.02f); disc(0.34f, 0.0f, 0.30f, 0.02f); quad(0, 0.06f, 0.36f, 0.22f); INK(0.95f, 0.95f, 0.95f); quad(-0.34f, 0.04f, 0.15f, 0.045f); quad(-0.34f, 0.04f, 0.045f, 0.15f); INK(0.95f, 0.28f, 0.28f); disc(0.26f, -0.02f, 0.08f, 0.04f); INK(0.30f, 0.80f, 0.42f); disc(0.43f, 0.11f, 0.08f, 0.04f); break;
    case STU_DANCE: INK(0.62f, 0.20f, 0.72f); disc(-0.28f, -0.20f, 0.17f, 0.03f); disc(0.30f, -0.08f, 0.17f, 0.03f); quad(-0.14f, 0.14f, 0.035f, 0.34f); quad(0.44f, 0.26f, 0.035f, 0.34f); tri(-0.175f, 0.48f, 0.475f, 0.60f, 0.475f, 0.44f); tri(-0.175f, 0.48f, 0.475f, 0.44f, -0.175f, 0.32f); break;
    case STU_LOOK: INK(0.66f, 0.46f, 0.16f); quad(0, 0.06f, 0.56f, 0.44f); INK(0.55f, 0.80f, 0.95f); quad(0, 0.06f, 0.46f, 0.34f); INK(0.30f, 0.58f, 0.30f); tri(-0.46f, -0.28f, -0.14f, 0.16f, 0.18f, -0.28f); INK(0.22f, 0.46f, 0.26f); tri(-0.06f, -0.28f, 0.22f, 0.04f, 0.46f, -0.28f); INK(1.0f, 0.86f, 0.30f); disc(0.26f, 0.24f, 0.09f, 0.04f); break;
    case STU_REST: INK(0.24f, 0.34f, 0.72f); for (int k = 0; k < 3; k++) { float s = 0.14f + 0.07f * (float)k, cx = -0.38f + 0.34f * (float)k, cy = -0.18f + 0.20f * (float)k; quad(cx, cy + s, s, 0.04f); quad(cx, cy - s, s, 0.04f); tri(cx + s, cy + s, cx + s - 0.10f, cy + s, cx - s, cy - s); tri(cx + s, cy + s, cx - s, cy - s, cx - s + 0.10f, cy - s); } break;
    case STU_FRIEND: INK(0.92f, 0.24f, 0.34f); disc(-0.18f, 0.16f, 0.23f, 0.03f); disc(0.18f, 0.16f, 0.23f, 0.03f); tri(-0.39f, 0.07f, 0.39f, 0.07f, 0, -0.42f); break;
    case STU_HOME: INK(0.70f, 0.30f, 0.20f); tri(-0.56f, 0.12f, 0.56f, 0.12f, 0, 0.60f); INK(0.90f, 0.80f, 0.60f); quad(0, -0.12f, 0.40f, 0.26f); INK(0.35f, 0.22f, 0.14f); quad(0, -0.20f, 0.10f, 0.18f); break;
    default: break;
    }
    #undef INK
    glPopMatrix();
}
void bigo_campus_folk_draw(const BigoRun *r, float ex, float ey, float ez, unsigned now_ms) {
    const BigoCampusLife *o = &r->campus; const CampusPlace *all; if (!o->on) return; bigo_campus_places(&all);
    for (int k = 0; k < CAMPUS_FOLK && k < BIGO_BODY_IDS - BIGO_BODY_CAMPUS; k++) {
        const CampusFolk *f = &o->folk[k]; if (f->state == CAMPUS_GONE || f->hid) continue;
        float d = hypotf(f->wx - ex, f->wz - ez); if (d > 230.0f || fabsf(f->wy - ey) > 34.0f) continue;
        const CampusPlace *p = f->state == CAMPUS_STAYS ? &all[f->place] : NULL; float up = p ? p->up : 0.0f; if (p && p->kind == CAMPUS_AT_BOARD) up = 0;
        if (f->job == CAMPUS_SCIENTIST && !(p && p->sit) && f->state != CAMPUS_DOWN && f->state != CAMPUS_COWERS) { float pace = f->state == CAMPUS_WALKS && !f->wait_ms ? f->pace : f->state == CAMPUS_RUNS ? 30.0f : 0.0f; if (bigo_scientist_stands(k, f->wx, f->wy + up, f->wz, f->wyaw, pace, f->speaks || (p && p->kind == CAMPUS_AT_LAB && (now_ms / 4100u + (unsigned)k) % 3u == 0u), f->turn, now_ms)) continue; }
        BigoBodyPose q; memset(&q, 0, sizeof q);
        q.id = BIGO_BODY_CAMPUS + k; q.x = f->wx; q.y = f->wy; q.z = f->wz; q.now_ms = now_ms; q.scale = 1.0f; q.light = 1.0f; q.who = &f->look; q.turn = f->turn;
        q.sit = p && p->sit ? 1.0f : 0.0f; q.talk = f->speaks ? 1.0f : 0.0f; q.type = p && !f->speaks && (p->kind == CAMPUS_AT_DESK || p->kind == CAMPUS_AT_GAME || p->kind == CAMPUS_AT_LAB || (p->kind == CAMPUS_AT_COUNTER && (now_ms / 3300u + (unsigned)k) % 3u)) ? 1.0f : 0.0f;
        if (p && !q.type) { int eats = p->h == CAMPUS_REFECTORY || p->h == CAMPUS_UNION || p->h == CAMPUS_LIBRARY || p->h < 0 || (p->h == CAMPUS_HELIX && (p->s == 7 || p->s == 0)); q.holds = p->kind == CAMPUS_AT_BOOKS || (p->kind == CAMPUS_AT_TABLE && !eats) || (p->kind == CAMPUS_AT_HALL && f->who % 3u == 0u && p->h == CAMPUS_HELIX) ? BIGO_HOLDS_PAPERS : (eats && p->sit && f->who % 3u) || p->kind == CAMPUS_AT_STOOL ? BIGO_HOLDS_CUP : 0; }
        if (p && p->kind == CAMPUS_AT_FLOOR) {      /* each in their own way, and not quite in time */
            float b = (float)now_ms * (0.0085f + 0.0008f * (float)(f->who % 5u)) + (float)(f->who % 17u), s = sinf(b); unsigned how = (now_ms / 5200u + f->who) % 4u; q.type = 0; q.holds = 0; up += 0.16f * fabsf(s); q.lift = how == 0u ? 0.55f + 0.35f * s : 0; q.wave = how == 1u ? 1.0f : 0; q.talk = how == 2u ? 1.0f : 0; q.type = how == 3u ? 0.8f : 0; q.turn = 16.0f * sinf(b * 0.5f); q.roll = 7.0f * s;
        }
        if (f->holds) { q.holds = f->holds - 1; if (q.holds == BIGO_HOLDS_PAPERS && q.type > 0) q.holds = 0; if (q.holds >= BIGO_HOLDS_TRAY) q.type = 0; if (q.holds == BIGO_HOLDS_PHONE) q.bend = p ? 6.0f : 4.0f; }
        if (f->wave_ms && now_ms - f->wave_ms < 1300u && q.holds < BIGO_HOLDS_TRAY) q.wave = 1.0f;
        if (f->cheer_ms && now_ms - f->cheer_ms < 1100u) { q.type = 0; q.lift = 1.0f; up += 0.35f * fabsf(sinf((float)(now_ms - f->cheer_ms) * 0.0086f)); }
        if (!f->holds && f->state == CAMPUS_WALKS) q.holds = f->who % 5u == 0u ? BIGO_HOLDS_CUP : f->who % 5u < 3u ? BIGO_HOLDS_PAPERS : 0;
        if (f->job == CAMPUS_GUARD && f->state == CAMPUS_STAYS) { q.ease = !f->foe; q.attack = f->foe && now_ms - f->shot_ms < 120u ? 1.0f : 0.0f; }
        if (p && p->kind == CAMPUS_AT_COUNTER) { q.crate = 1; q.up = HUMANOID_CRATE; }
        q.cower = f->state == CAMPUS_COWERS ? 1.0f : 0.0f; q.dead = f->state == CAMPUS_DOWN; if (q.dead) { float u = (float)(now_ms - f->since_ms) / 450.0f; q.tumble = -86.0f * (u > 1 ? 1 : u); }
        glPushMatrix(); glTranslatef(f->wx, f->wy + up, f->wz); glRotatef(f->wyaw, 0, 1, 0); bigo_body_draw(f->job == CAMPUS_GUARD ? BIGO_BODY_MEN : BIGO_BODY_CITIZEN, &q); glPopMatrix();
    }
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT); glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
    for (int i = 0; i < CAMPUS_MINDS; i++) {
        const CampusMind *m = &o->mind[i]; const CampusFolk *f = &o->folk[CAMPUS_EXTRAS + i]; unsigned at = now_ms - m->icon_ms; if (!m->icon || m->icon == 1 + STU_STANDS || at > 3200u || f->hid || f->state == CAMPUS_GONE || f->state == CAMPUS_DOWN) continue;
        float d = hypotf(f->wx - ex, f->wz - ez), a = d > 70.0f || fabsf(f->wy - ey) > 9.0f ? 0.0f : d > 50.0f ? (70.0f - d) / 20.0f : 1.0f; if (at < 250u) a *= (float)at / 250.0f; if (at > 2700u) a *= (3200.0f - (float)at) / 500.0f; if (a > 0) thought(f->wx, f->wy + (f->state == CAMPUS_STAYS && all[f->place].sit ? HUMANOID_SEAT + HUMANOID_MARK(7.9f) + all[f->place].up : HUMANOID_MARK(9.7f)), f->wz, ex, ez, m->icon - 1, now_ms, a);
    }
    for (int k = 0; k < CAMPUS_FOLK; k++) { const CampusFolk *f = &o->folk[k]; if (f->hid || (k >= CAMPUS_EXTRAS && o->mind[k - CAMPUS_EXTRAS].icon && now_ms - o->mind[k - CAMPUS_EXTRAS].icon_ms < 3200u)) continue; if (f->speaks && f->state == CAMPUS_STANDS) { float d = hypotf(f->wx - ex, f->wz - ez), a = d > 62.0f || fabsf(f->wy - ey) > 9.0f ? 0.0f : d > 44.0f ? (62.0f - d) / 18.0f : 1.0f; if (a > 0) bigo_office_bubble(f->wx, f->wy + HUMANOID_MARK(9.0f), f->wz, ex, ez, now_ms, a); continue; } if (!f->speaks || f->state != CAMPUS_STAYS) continue; float d = hypotf(f->wx - ex, f->wz - ez), a = d > 62.0f || fabsf(f->wy - ey) > 9.0f ? 0.0f : d > 44.0f ? (62.0f - d) / 18.0f : 1.0f; if (a > 0) bigo_office_bubble(f->wx, f->wy + (all[f->place].sit ? HUMANOID_SEAT + HUMANOID_MARK(7.4f) : HUMANOID_MARK(9.0f)) + all[f->place].up, f->wz, ex, ez, now_ms, a); }
    glPopAttrib();
}

/* ---- in a lift: where it goes. A finger on a line, or its number ---- */
static const float GOLD_[3] = { 1.0f, 0.80f, 0.30f };
#define PX 40.0f
#define PW 300.0f
#define ROW 38.0f
static float row_0 = 208.0f;      /* a short panel hangs over the hero's card, not behind it */
static float row_y(int s) { return row_0 + ROW * (float)s; }
static int riding(const BigoRun *r) { return r && r->campus.on && r->campus.riding && r->phase == BIGO_PHASE_PLAY; }
static int ridden(const BigoRun *r) { return bigo_campus_lift_house(r->campus.riding - 1); }      /* the house of the lift you are in */
int bigo_campus_panel_key(const BigoRun *r, float x, float y) {      /* what is under that point: '1' + the storey */
    if (!riding(r) || x < PX - 10.0f || x > PX + PW + 10.0f) return 0;
    row_0 = bigo_campus_house(ridden(r))->hi <= 5 ? 372.0f : 208.0f;
    for (int s = 0; s < bigo_campus_house(ridden(r))->hi; s++) if (y >= row_y(s) && y < row_y(s) + ROW) return '1' + s;
    return 0;
}
void bigo_campus_draw_panel(const BigoRun *r, unsigned now_ms) {
    if (!riding(r)) return;
    const CampusLift *l = &r->campus.lift[r->campus.riding - 1]; int at = ridden(r), n = bigo_campus_house(at)->hi; char b[16]; (void)now_ms; row_0 = n <= 5 ? 372.0f : 208.0f;
    gh_panel(PX - 8.0f, row_y(0) - 10.0f, PW + 16.0f, ROW * (float)n + 52.0f); gh_text(campus_house_name(at), PX + 4.0f, row_y(n) + 12.0f, 2.2f, GOLD_[0], GOLD_[1], GOLD_[2]);
    for (int s = 0; s < n; s++) {
        int there = l->at == s, going = l->to == s && !there, held = bigo_client_key_held == '1' + s; float y = row_y(s); const char *name = campus_storey_name(at, s);
        if (there || going || held) gh_rect(PX, y + 2.0f, PW, ROW - 4.0f, there ? 0.44f : 0.24f, there ? 0.34f : 0.19f, there ? 0.10f : 0.08f, 0.9f);
        if (held && pad_menu_kind()) gh_text_c(pad_sign(0), PX + 18.0f, y + 11.0f, 2.3f, 1, 1, 1);      /* a controller's light: A goes there */
        else { gh_rect(PX + 5.0f, y + 6.0f, 26.0f, 26.0f, GOLD_[0], GOLD_[1], GOLD_[2], 1.0f); snprintf(b, sizeof b, "%d", s + 1); gh_text_c(b, PX + 18.0f, y + 11.0f, 2.4f, 0.05f, 0.04f, 0.02f); }
        gh_text(name, PX + 42.0f, y + 12.0f, gh_fit(name, 2.0f, PW - 50.0f), 1, 1, there || going ? 0.75f : 1.0f);
        if (held && pad_menu_kind()) gh_rect(PX - 4.0f, y + 2.0f, 4.0f, ROW - 4.0f, GOLD_[0], GOLD_[1], GOLD_[2], 1.0f);
    }
}
/* what E gives you here, or NULL */
const char *bigo_campus_prompt(const BigoRun *r, const ServerState *s, unsigned now_ms) {
    static char b[96]; const BigoCampusLife *o = &r->campus; if (!o->on || s->players[0].in_vehicle || r->phase != BIGO_PHASE_PLAY) return NULL;
    if (r->lab.at) return r->lab.at == 4 ? "TAKE THE BOX" : "TAKE THE PASS";
    if (o->gold_at) return !bigo_clothes_works_there(r) ? "TAKE THE GOLD" : o->watched ? "A GUARD IS LOOKING. WAIT" : "TAKE THE GOLD: NOBODY LOOKS";      /* (in a smock or overalls: bigo_clothes.h) */
    if (r->barista.at) { if (r->barista.ordered && r->barista.cup != BARISTA_CUP_OUT) return NULL; if (r->story.on) snprintf(b, sizeof b, "%s  $%d", campus_shop_dish(1), campus_shop_price(1)); else snprintf(b, sizeof b, "%s", campus_shop_dish(1)); return b; }
    if (!o->shop || !bigo_campus_open_now(r)) return NULL;
    int n = o->shop, price = campus_shop_price(n); if (r->story.on) snprintf(b, sizeof b, "%s  $%d", campus_shop_dish(n), price); else if ((int)(o->served_ms[n] - now_ms) > 0) snprintf(b, sizeof b, "%s", "YOU JUST HAD ONE"); else snprintf(b, sizeof b, "%s", campus_shop_dish(n));
    return b;
}
/* the lab: how much of you they have seen, who it is and from where; and what a shut door wants. Over the prompt's place, under the crosshair */
char *lab_hint(int); int lab_door(int, int); int lab_full(void);
void bigo_lab_draw_hud(const BigoRun *r, const PlayerState *h, unsigned now_ms) {
    const BigoLab *l = &r->lab; if (r->phase != BIGO_PHASE_PLAY || !r->campus.on || h->in_vehicle) return;
    int hot = r->campus.cross_ms && (int)(r->campus.cross_ms - now_ms) > 0, in = l->depth != 0; float part = l->eye / (float)lab_full(); if (part > 1) part = 1;
    if (in && (part > 0.01f || l->by || hot)) {
        float x = 640.0f, y = 470.0f, red = hot ? 1.0f : part, beat = hot ? 0.6f + 0.4f * sinf((float)now_ms * 0.012f) : 1.0f, c[3] = { 0.95f, 0.92f - 0.70f * red, 0.85f - 0.70f * red };
        for (int k = -9; k <= 9; k++) { float t = (float)k / 9.5f, tall = 13.0f * (1.0f - t * t) * (l->by || hot ? 1.0f : 0.35f) + 1.5f; gh_rect(x + (float)k * 3.4f - 1.7f, y - tall, 3.6f, tall * 2.0f, 0.02f, 0.02f, 0.03f, 0.75f); if (((float)k + 9.5f) / 19.0f <= part || hot) gh_rect(x + (float)k * 3.4f - 1.7f, y - tall + 1.5f, 3.6f, tall * 2.0f - 3.0f, c[0], c[1], c[2], 0.85f * beat); }
        gh_rect(x - 4.0f, y - 4.0f, 8, 8, 0.02f, 0.02f, 0.03f, 1.0f);
        const char *say = hot ? "HIDE, OR CHANGE YOUR CLOTHES" : l->by == 1 ? "A GUARD IS LOOKING AT YOU" : l->by == 2 ? "A CAMERA SEES YOU" : ""; if (*say) gh_text_c(say, x, y - 34.0f, 1.7f, c[0], c[1], c[2]);
        if (l->by && !hot) {      /* from where: a mark on the ring round the crosshair, up is ahead */
            float a = atan2f(l->by_x - h->x, -(l->by_z - h->z)) + h->yaw * 0.0174533f; float mx = x + 108.0f * sinf(a), my = 360.0f + 108.0f * cosf(a); for (int k = 0; k < 4; k++) gh_rect(mx - 7.0f + 1.8f * (float)k, my - 7.0f + 1.8f * (float)k, 14.0f - 3.6f * (float)k, 14.0f - 3.6f * (float)k, c[0], c[1], c[2], 0.5f);
        }
    }
    if (l->shut) { const char *say = tr(lab_hint(lab_door(l->shut - 1, 4))); float a = (float)(now_ms - l->shut_ms) / 200.0f, size = gh_fit(say, 2.2f, 640.0f), w = gh_text_w(say, size); if (a > 1) a = 1; gh_rect(622.0f - w * 0.5f, 172, w + 36.0f, 36, 0.05f, 0.01f, 0.02f, 0.80f * a); gh_rect(622.0f - w * 0.5f, 172, 4, 36, 1.0f, 0.36f, 0.30f, a); gh_text_c(say, 640, 183, size, 1.0f, 0.80f * a, 0.74f * a); }
    /* the passes you have, over your card while you are down there */
    static const float INK[3][3] = { { 0.40f, 0.95f, 0.60f }, { 0.35f, 0.75f, 1.0f }, { 1.0f, 0.36f, 0.30f } };
    if (in || l->shut) for (int n = 0; n < 3; n++) { float x = 300.0f + 36.0f * (float)n, y = 352.0f; int has = (int)(l->passes >> n & 1u); char b[4]; snprintf(b, sizeof b, "%d", n + 1); gh_rect(x, y, 28, 18, 0.03f, 0.03f, 0.04f, 0.75f); if (has) gh_rect(x + 1.5f, y + 1.5f, 25, 15, INK[n][0], INK[n][1], INK[n][2], 0.9f); gh_text_c(b, x + 14.0f, y + 4.0f, 1.5f, has ? 0.03f : 0.4f, has ? 0.03f : 0.4f, has ? 0.05f : 0.44f); }
}
/* whose counter it is, over the prompt; and what it does for you */
void bigo_campus_draw_counter(const BigoRun *r, float y, unsigned now_ms) {
    const BigoCampusLife *o = &r->campus; int six = r->barista.at, n = six ? 1 : o->shop; if (!six && (!n || !bigo_campus_open_now(r))) return; char b[200] = ""; int h = campus_shop_heal(n), sh = campus_shop_shield(n), a = six ? barista_awake_s() : campus_shop_awake_s(n);
    char w[48];      /* each in the player's language, one after another */
    if (h) { snprintf(w, sizeof w, "+%d HEALTH", h); snprintf(b, sizeof b, "%s", tr(w)); }
    if (sh) { snprintf(w, sizeof w, "+%d SHIELD", sh); snprintf(b + strlen(b), sizeof b - strlen(b), "%s%s", *b ? "   " : "", tr(w)); }
    if (a) { snprintf(w, sizeof w, "FASTER FOR %d S", a); snprintf(b + strlen(b), sizeof b - strlen(b), "%s%s", *b ? "   " : "", tr(w)); }
    int no = o->no_ms && now_ms - o->no_ms < 1800u && r->story.on; gh_text_c(campus_shop_name(n), 640.0f, y + 34.0f, 2.6f, GOLD_[0], GOLD_[1], GOLD_[2]); gh_text_c(no ? "NOT ENOUGH MONEY" : b, 640.0f, y + 12.0f, 1.6f, no ? 1.0f : 0.86f, no ? 0.36f : 0.92f, no ? 0.28f : 0.86f);
}
/* you have asked the robot for one: what it is doing about it, and how far it is */
void bigo_barista_draw_line(const BigoRun *r, float y) {
    const BigoBarista *b = &r->barista; if (!b->at || !b->ordered || b->cup == BARISTA_CUP_OUT) return;
    int mine = b->clip == BARISTA_BREW && b->busy; float part = mine ? (float)b->tick / (float)bigo_barista_brew_ticks() : 0.0f; if (part > 1) part = 1;
    gh_text_c(barista_word(mine ? b->step : 0, b->waits), 640.0f, y + 16.0f, 1.9f, b->waits ? 1.0f : GOLD_[0], b->waits ? 0.42f : GOLD_[1], b->waits ? 0.32f : GOLD_[2]);
    gh_rect(520.0f, y, 240.0f, 6.0f, 0.05f, 0.04f, 0.03f, 0.75f); gh_rect(521.0f, y + 1.0f, 238.0f * part, 4.0f, 0.35f, 0.92f, 0.84f, 0.95f);
}
/* a student you look at from near by: who it is, what they are up to, and how they are: six needs, green when there is nothing wanting */
char *stu_name(int); char *stu_subject(int); char *stu_need_word(int);
int bigo_campus_draw_student(const BigoRun *r, const ServerState *s, const BigoCity *c, float y, unsigned now_ms) {
    static int was; static unsigned since, last; static float shown; const PlayerState *h = &s->players[0]; const BigoCampus *q = r->campus.on ? bigo_campus(c) : NULL; if (!q || h->in_vehicle || r->phase != BIGO_PHASE_PLAY) { was = 0; return 0; }
    float u, v, au, av, a = h->yaw * 0.0174533f; bigo_campus_uv(q, h->x, h->z, &u, &v); bigo_campus_uv(q, h->x - sinf(a), h->z - cosf(a), &au, &av); int at = bigo_campus_gaze(&r->campus, u, v, h->y - bigo_campus_y(c), au - u, av - v);
    float dt = (float)(now_ms - last) * 0.001f; last = now_ms; if (dt > 0.1f) dt = 0.1f; if (at && at != was) { was = at; since = now_ms; } shown += (at && now_ms - since > 220u ? dt * 5.0f : -dt * 2.5f); shown = shown < 0 ? 0 : shown > 1 ? 1 : shown; if (!was || shown <= 0.01f) return 0;
    const CampusMind *m = &r->campus.mind[was - 1]; const CampusFolk *f = &r->campus.folk[CAMPUS_EXTRAS + was - 1]; if (f->state == CAMPUS_GONE) { was = 0; return 0; } float k = shown; char b[96], w[64]; const float W = 360.0f, x0 = 460.0f; const char *say = bigo_campus_says(&r->campus, was - 1, now_ms);
    gh_rect(x0, y - 8.0f, W, 88.0f, 0.03f, 0.03f, 0.045f, 0.72f * k); gh_rect(x0, y + 78.0f, W, 2.0f, GOLD_[0], GOLD_[1], GOLD_[2], 0.8f * k);
    snprintf(b, sizeof b, "%s", stu_name(m->name)); gh_text(b, x0 + 14.0f, y + 56.0f, 2.3f, GOLD_[0] * k, GOLD_[1] * k, GOLD_[2] * k); const char *sub = tr(stu_subject(m->subject)); gh_text(sub, x0 + W - 14.0f - gh_text_w(sub, 1.4f), y + 59.0f, 1.4f, 0.62f * k, 0.64f * k, 0.68f * k);
    const char *doing = tr(bigo_campus_doing(&r->campus, was - 1)); if (m->with) { snprintf(w, sizeof w, "%s, WITH %s", doing, stu_name(r->campus.mind[m->with - 1].name)); doing = w; } gh_text(doing, x0 + 14.0f, y + 36.0f, gh_fit(doing, 1.6f, W - 28.0f), 0.94f * k, 0.94f * k, 0.92f * k);
    for (int e = 0; e < STU_NEEDS; e++) { float x = x0 + 14.0f + 56.0f * (float)e, full = 1.0f - (float)m->need[e] * 0.001f; gh_rect(x, y + 16.0f, 50.0f, 7.0f, 0.16f, 0.16f, 0.19f, 0.95f * k); gh_rect(x + 1.0f, y + 17.0f, 48.0f * full, 5.0f, full > 0.5f ? 2.0f * (1.0f - full) * 0.95f + 0.1f : 0.95f, full > 0.5f ? 0.80f : 0.25f + 1.1f * full, 0.24f, k); const char *n = tr(stu_need_word(e)); gh_text_c(n, x + 25.0f, y + 1.0f, gh_fit(n, 1.1f, 52.0f), 0.60f * k, 0.62f * k, 0.66f * k); }
    if (say) { say = tr(say); float size = gh_fit(say, 1.7f, 520.0f), tw = gh_text_w(say, size); gh_rect(x0, y + 86.0f, tw + 24.0f, 28.0f, 0.97f, 0.97f, 0.94f, 0.92f * k); gh_text(say, x0 + 12.0f, y + 93.0f, size, 0.08f, 0.08f, 0.10f); }
    return 1;
}
/* the university on the map: a gold ring with a dot in it, before the HELIX' doors. On the rim until you have eaten there (STORY) */
void bigo_campus_draw_map(const BigoRun *r, const BigoCity *c) {
    const BigoCampus *q = bigo_campus(c); if (!q) return; const CampusHouse *h = bigo_campus_house(CAMPUS_HELIX); float x, z; bigo_campus_at(q, (h->u0 + h->u1) * 0.5f, h->v1 + 8.0f, &x, &z);
    int far_ = r->story.on && !(r->story.did & BIGO_DID_LUNCH); gh_map_dot(x, z, 5.2f, GOLD_[0], GOLD_[1], GOLD_[2], far_); gh_map_dot(x, z, 3.4f, 0.10f, 0.07f, 0.04f, far_); gh_map_dot(x, z, 1.8f, GOLD_[0], GOLD_[1], GOLD_[2], far_);
}
/* before a picture: what it is called, on the plate beside it */
void bigo_campus_draw_plate(const BigoRun *r, const ServerState *s, const BigoCity *c, float y, unsigned now_ms) {
    static int was = -1; static unsigned since; static CampusThing th[CAMPUS_THINGS_MAX]; const PlayerState *h = &s->players[0]; const BigoCampus *q = r->campus.on ? bigo_campus(c) : NULL; int at = -1, hs, st, i, j; if (!q || h->in_vehicle || r->phase != BIGO_PHASE_PLAY) { was = -1; return; }
    float u, v, au, av, yaw = h->yaw * 0.0174533f, best = 15.0f; bigo_campus_uv(q, h->x, h->z, &u, &v); bigo_campus_uv(q, h->x - sinf(yaw), h->z - cosf(yaw), &au, &av); hs = bigo_campus_in(u, v, h->y - bigo_campus_y(c), &st, &i, &j);
    if (hs >= 0) {
        static const float FX[4] = { 0, 1, 0, -1 }, FZ[4] = { 1, 0, -1, 0 }; const CampusHouse *k = bigo_campus_house(hs); int n = bigo_campus_things(hs, st, th, CAMPUS_THINGS_MAX);
        for (int e = 0; e < n; e++) if (th[e].what == 'P' && th[e].face < 4) {      /* it hangs on the wall behind its cell */
            float pu = k->u0 + ((float)th[e].i + 0.5f) * CAMPUS_CELL - FX[th[e].face] * 3.2f - u, pv = k->v0 + ((float)th[e].j + 0.5f) * CAMPUS_CELL - FZ[th[e].face] * 3.2f - v, d = hypotf(pu, pv);
            if (d < best && d > 0.1f && (pu * (au - u) + pv * (av - v)) / d > 0.86f && -(pu * FX[th[e].face] + pv * FZ[th[e].face]) / d > 0.3f) { best = d; at = bigo_campus_picture(hs, st, th[e].i, th[e].j); }
        }
    }
    if (at != was) { was = at; since = now_ms; } if (at < 0) return; float a = (float)(now_ms - since) / 350.0f; if (a > 1) a = 1; char b[64]; snprintf(b, sizeof b, "NEWELL COLLECTION, NO. %d", at + 1); const char *w = campus_picture_name(at);
    gh_text_c(w, 640.0f, y + 20.0f, 2.2f, GOLD_[0] * a, GOLD_[1] * a, GOLD_[2] * a); gh_text_c(b, 640.0f, y, 1.4f, 0.72f * a, 0.72f * a, 0.70f * a);
}
/* the room you are in, for under the map; NULL: you are not in one of its houses */
const char *bigo_campus_room(const BigoRun *r, const ServerState *s, const BigoCity *c) {
    const BigoCampus *q = r->campus.on ? bigo_campus(c) : NULL; if (!q) return NULL; float u, v; int st, i, j; bigo_campus_uv(q, s->players[0].x, s->players[0].z, &u, &v);
    int h = bigo_campus_in(u, v, s->players[0].y - bigo_campus_y(c), &st, &i, &j); if (h < 0) return NULL; const char *w = campus_storey_name(h, st); return w && *w ? w : campus_house_name(h);
}

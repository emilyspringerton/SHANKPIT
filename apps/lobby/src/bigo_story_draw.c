/* bigo_story_draw.c -- see bigo_story_draw.h. */
#include "bigo_story_draw.h"
#include "pad_menu.h"
#include "bigo_client.h"
#include "bigo_job_draw.h"
#include "game_hud.h"
#include "../../../packages/simulation/day_night_clock.h"
#include "../../../packages/world/bigo_lots.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

int story_men_eyes(int phase, int what);

static const float GOLD[3] = { 1.0f, 0.82f, 0.2f }, CASH[3] = { 0.45f, 0.92f, 0.45f }, BAD[3] = { 1.0f, 0.36f, 0.28f };

/* 1234567 -> "$1,234,567" */
static const char *dollars(int v, char *out, size_t n) {
    char d[16]; int len = snprintf(d, sizeof d, "%d", v < 0 ? -v : v), k = 0;
    if (v < 0 && k < (int)n - 1) out[k++] = '-';
    if (k < (int)n - 1) out[k++] = '$';
    for (int i = 0; i < len && k < (int)n - 2; i++) { if (i && (len - i) % 3 == 0) out[k++] = ','; out[k++] = d[i]; }
    out[k] = 0;
    return out;
}

/* what The Men carry: a spanner, leaning. s: half its length */
void bigo_story_wrench(float x, float y, float s, float r, float g, float b, float a) {
    float c = 0.7071f, w = s * 0.17f;
    #define P(U, V) glVertex2f(x + ((U) - (V)) * c, y + ((U) + (V)) * c)      /* u along the handle, v across it */
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS); P(-s * 0.95f, -w); P(s * 0.38f, -w); P(s * 0.38f, w); P(-s * 0.95f, w); glEnd();
    glBegin(GL_TRIANGLE_STRIP);                                            /* the jaw: most of a ring, open at the far end */
    for (int i = 0; i <= 18; i++) { float t = 0.62f + (float)i / 18.0f * (6.2832f - 1.24f); P(s * 0.62f + cosf(t) * s * 0.42f, sinf(t) * s * 0.42f); P(s * 0.62f + cosf(t) * s * 0.17f, sinf(t) * s * 0.17f); }
    glEnd();
    glBegin(GL_TRIANGLE_FAN); P(-s * 0.92f, 0); for (int i = 0; i <= 14; i++) { float t = (float)i * 0.4488f; P(-s * 0.92f + cosf(t) * w * 1.25f, sinf(t) * w * 1.25f); } glEnd();
    #undef P
}

void bigo_story_draw_top(const BigoRun *r, const ServerState *s, unsigned now_ms) {
    const BigoStory *t = &r->story; char b[24];
    int m = day_night_clock_minute_of_day(&s->story_clock);
    snprintf(b, sizeof b, "%02d:%02d", m / 60, m % 60);
    gh_panel(560, 672, 160, 34);
    gh_text_c(b, 640, 678, 3.0f, 1.0f, 1.0f, 1.0f);
    if (!t->stars && (!t->star_ms || now_ms - t->star_ms > 1500u)) return;
    int fresh = now_ms - t->star_ms < 1600u, blink = (now_ms / 180u) & 1u;
    for (int k = 0; k < 5; k++) {
        float x = 640.0f + (float)(k - 2) * 38.0f, y = 646.0f;
        int on = k < t->stars;
        bigo_story_wrench(x + 1.5f, y - 1.5f, 15.0f, 0, 0, 0, 0.8f);
        if (!on) bigo_story_wrench(x, y, 15.0f, 0.26f, 0.26f, 0.30f, 0.85f);
        else if ((t->blind || fresh) && blink) bigo_story_wrench(x, y, 15.0f, 0.95f, 0.95f, 0.98f, 1.0f);          /* they are looking, not seeing: it is about to cool */
        else bigo_story_wrench(x, y, 15.0f, GOLD[0], GOLD[1], GOLD[2], 1.0f);
    }
    if (t->stars > 0) {      /* what They know, which is what to do about it */
        const char *say = t->blind ? "THEY ARE LOOKING FOR YOU: KEEP OUT OF SIGHT" : "THEY SEE YOU"; float w = gh_text_w(say, 1.8f);
        gh_rect(630.0f - w * 0.5f, 608, w + 20.0f, 21, 0.03f, 0.03f, 0.04f, 0.72f);
        gh_text_c(say, 640, 612, 1.8f, 1.0f, t->blind ? 0.80f : 0.36f, t->blind ? 0.30f : 0.28f);
    }
}

float bigo_story_draw_track(const BigoRun *r, unsigned now_ms, float y) {
    const BigoStory *t = &r->story; char b[48], d[24]; int n = 0;
    y -= 16.0f;                                                              /* (the map says where you are up there) */
    snprintf(b, sizeof b, "DAY %d", t->day);
    dollars(t->money, d, sizeof d);
    gh_text_r(d, GH_TRACK_X + GH_TRACK_W, y, 3.4f, CASH[0], CASH[1], CASH[2]);
    y -= 20.0f;
    if (t->money_ms && now_ms - t->money_ms < 2200u) {
        d[0] = t->money_plus > 0 ? '+' : 0; dollars(t->money_plus, d + (t->money_plus > 0), sizeof d - 1);
        const float *c = t->money_plus > 0 ? CASH : BAD;
        gh_text_r(d, GH_TRACK_X + GH_TRACK_W, y, 2.0f, c[0], c[1], c[2]);
    }
    gh_text(b, GH_TRACK_X + 4.0f, y, 1.6f, 0.85f, 0.85f, 0.9f);
    y -= 26.0f;
    {   const char *title = NULL, *say = bigo_job_todo(r, &title);
        if (say) { y = gh_track_head(title ? title : "THINGS TO DO", "", y); y = gh_track_line(say, "", y, 0.86f, 0.72f, 1.0f); if (title) y -= 5.0f; else n = 1; }
    }
    /* what there is to do, until you have done it */
    static const struct { int bit; const char *say; } todo[] = {
        { BIGO_DID_FARE, "DRIVE A FARE: STOP IN A RING" }, { BIGO_DID_GUN, "BUY A GUN AT A PARTY STORE" }, { BIGO_DID_LOST, "LOSE THE MEN" }, { BIGO_DID_SLEPT, "SLEEP IN YOUR OWN BED" }, { BIGO_DID_SWAM, "SWIM IN THE SEA: GO EAST" }, { BIGO_DID_DUG, "DIG UP TREASURE ON AN ISLAND" }, { BIGO_DID_LUNCH, "HAVE LUNCH AT NEWELL UNIVERSITY" }, { BIGO_DID_SHIP, "TAKE THE WHEEL OF A SHIP" } };
    for (int k = 0; k < 8; k++) if (!(t->did & todo[k].bit)) {
        if (!n++) y = gh_track_head("THINGS TO DO", "", y);
        y = gh_track_line(todo[k].say, "", y, 0.92f, 0.92f, 0.86f);
    }
    return y - (n ? 5.0f : 0.0f);
}

/* where it is on the screen, and when it was: a finger on it presses it. On a tablet it is higher, clear of the shield button */
static struct { float x, y, w, h; unsigned at; } g_prompt;
int bigo_story_prompt_at(float x, float y, unsigned now_ms) { return g_prompt.at && now_ms - g_prompt.at < 250u && x >= g_prompt.x - 14.0f && x <= g_prompt.x + g_prompt.w + 14.0f && y >= g_prompt.y - 14.0f && y <= g_prompt.y + g_prompt.h + 14.0f; }
int bigo_story_at_machine = 0;      /* city_arcade.h: you stand at a machine in an arcade, and E is for that */
void bigo_story_draw_prompt(const BigoRun *r, const ServerState *s, unsigned now_ms) {
    const BigoStory *t = &r->story; char b[64]; if (bigo_story_at_machine) return;
    if (t->at == BIGO_AT_NOWHERE || s->players[0].in_vehicle) return;
    if (t->at == BIGO_AT_BED) { if (t->stars) snprintf(b, sizeof b, "NOT WHILE THEY ARE LOOKING FOR YOU"); else snprintf(b, sizeof b, "SLEEP UNTIL %02d:00", bigo_story_sleep_to(s)); }
    else if (t->at == BIGO_AT_JOB) snprintf(b, sizeof b, "%s", "KNOCK");
    else snprintf(b, sizeof b, "%s", t->sign == BIGO_SIGN_PARTY ? "SEE WHAT IS UNDER THE COUNTER" : "SEE WHAT THEY HAVE");
    bigo_story_prompt(b, now_ms);
}
/* E, and what it does here */
void bigo_story_prompt(const char *b, unsigned now_ms) {
    float w = gh_text_w(b, 2.2f), x = 640.0f - (w + 46.0f) * 0.5f, y = bigo_client_touch ? 246.0f : 172.0f, h = bigo_client_touch ? 48.0f : 36.0f, m = (h - 36.0f) * 0.5f;
    g_prompt.x = x - 12.0f; g_prompt.y = y; g_prompt.w = w + 70.0f; g_prompt.h = h; g_prompt.at = now_ms ? now_ms : 1u;
    if (bigo_client_key_held == 'e') gh_rect(g_prompt.x - 3.0f, y - 3.0f, g_prompt.w + 6.0f, h + 6.0f, GOLD[0], GOLD[1], GOLD[2], 1.0f);
    gh_panel(x - 12.0f, y, w + 70.0f, h);
    if (pad_menu_kind()) gh_text_c(pad_sign(3), x + 13.0f, y + m + 10.0f, 2.3f, 1, 1, 1);
    else { gh_rect(x, y + m + 6.0f, 26, 24, GOLD[0], GOLD[1], GOLD[2], 1.0f); gh_text_c("E", x + 13.0f, y + m + 10.0f, 2.4f, 0.05f, 0.04f, 0.02f); }
    gh_text(b, x + 38.0f, y + m + 11.0f, 2.2f, 1, 1, 1);
}

/* ---- the map ---- */
/* what is worth driving to round here: looked up when you get to another block */
typedef struct { float x, z; int sign; } Door;
static Door g_door[24]; static int g_doors, g_dx = 1 << 30, g_dz; static unsigned g_dseed;
static void doors_look(const BigoCity *c, int hx, int hz) {
    if (hx == g_dx && hz == g_dz && c->seed == g_dseed) return;
    g_dx = hx; g_dz = hz; g_dseed = c->seed; g_doors = 0;
    for (int n = 0; n < 121 && g_doors < 24; n++) {
        static BigoStrip q;
        if (!bigo_block_strip(c, hx - 5 + n % 11, hz - 5 + n / 11, &q)) continue;
        for (int k = 0; k < q.shops && g_doors < 24; k++) {
            if (q.shop[k].sign != BIGO_SIGN_PARTY && q.shop[k].sign != BIGO_SIGN_FOOD && q.shop[k].sign != BIGO_SIGN_PETROL) continue;
            Door *d = &g_door[g_doors++];
            bigo_frame_at(&q.shop[k].at, q.shop[k].u, q.shop[k].v + 4.0f, &d->x, &d->z); d->sign = q.shop[k].sign;
        }
    }
}
void bigo_story_draw_map(const BigoRun *r, const ServerState *s, const BigoCity *c, unsigned now_ms) {
    const BigoStory *t = &r->story; const PlayerState *h = &s->players[0];
    if (t->stars > 0) {      /* where They look for you, and what each of them sees: go round it */
        int ph = (int)day_night_clock_phase(&s->story_clock); float reach = (float)story_men_eyes(ph, h->in_vehicle ? 1 : h->crouching ? 2 : 0), g = t->blind ? 0.72f : 0.25f;
        if (t->blind) gh_map_look(t->last_x, t->last_z, 0, 180.0f, 46.0f, 1.0f, 0.72f, 0.20f, 0.16f + 0.06f * sinf((float)now_ms * 0.006f));
        for (int i = 1; i < MAX_CLIENTS; i++) if (s->players[i].active && s->players[i].state != STATE_DEAD && bigo_run_target_kind(s, i) == 4) gh_map_look(s->players[i].x, s->players[i].z, s->players[i].yaw, s->players[i].in_vehicle ? 180.0f : 80.0f, reach, 1.0f, g, 0.20f, 0.42f);
    }
    doors_look(c, c->cbx, c->cbz);
    int party = -1; float bd = 1e18f;
    for (int k = 0; k < g_doors; k++) {
        const Door *d = &g_door[k]; float dx = d->x - r->hx, dz = d->z - r->hz, d2 = dx * dx + dz * dz;
        if (d->sign == BIGO_SIGN_PARTY) { if (d2 < bd) { bd = d2; party = k; } gh_map_dot(d->x, d->z, 4.4f, 1.0f, 0.25f, 0.68f, 0); }
        else gh_map_dot(d->x, d->z, 4.0f, CASH[0], CASH[1], CASH[2], 0);
        gh_map_dot(d->x, d->z, 1.6f, 0.06f, 0.06f, 0.08f, 0);
    }
    if (party >= 0) { gh_map_dot(g_door[party].x, g_door[party].z, 4.4f, 1.0f, 0.25f, 0.68f, 1); gh_map_dot(g_door[party].x, g_door[party].z, 1.6f, 0.06f, 0.06f, 0.08f, 1); }    /* the nearest, on the rim if it is far */
    float w = 1.0f + 0.12f * sinf((float)now_ms * 0.004f);
    gh_map_dot(t->home_x, t->home_z, 6.0f * w, 0.30f, 0.72f, 1.0f, 1); gh_map_dot(t->home_x, t->home_z, 3.0f, 1, 1, 1, 1);                 /* home */
}

/* ---- the counter ---- */
#define CARD_W 330.0f
#define CARD_H 250.0f
#define CARD_Y 290.0f
#define OUT_W 300.0f
#define OUT_Y 150.0f
#define OUT_H 64.0f
static int shelf_n(const BigoStory *t) { int n = 0; while (n < BIGO_SHELF && t->shelf[n] >= 0) n++; return n; }
static float card_x(const BigoStory *t, int k) { int n = shelf_n(t); return 640.0f + ((float)k - (float)(n - 1) * 0.5f) * 372.0f; }
const char *bigo_story_good_name(int g) {
    static const char *const gun[MAX_WEAPONS] = { "KNIFE", "MAGNUM", "RIFLE", "SHOTGUN", "SNIPER RIFLE", "KATANA", "ROCKET LAUNCHER", "BOW", "HAMMER", "SPRAY CAN" };
    return g == BIGO_GOOD_FOOD ? "SOMETHING TO EAT" : g == BIGO_GOOD_ARMOUR ? "ARMOUR" : g == BIGO_GOOD_REPAIR ? "FIX YOUR CAR" : g == BIGO_GOOD_PAINT ? "NEW PAINT" : g >= BIGO_GOOD_GUN && g < BIGO_GOOD_GUN + MAX_WEAPONS ? gun[g - BIGO_GOOD_GUN] : "";
}
static const char *good_say(int g) {
    switch (g) {
    case BIGO_GOOD_FOOD: return "ALL YOUR HEALTH BACK";
    case BIGO_GOOD_ARMOUR: return "A FULL SHIELD";
    case BIGO_GOOD_REPAIR: return "THE LAST ONE YOU DROVE, LIKE NEW";
    case BIGO_GOOD_PAINT: return "THEY STOP LOOKING FOR THE CAR, AND YOU";
    case BIGO_GOOD_GUN + WPN_SHOTGUN: return "CLOSE UP, ONCE";
    case BIGO_GOOD_GUN + WPN_AR: return "THIRTY ROUNDS, AND FAST";
    case BIGO_GOOD_GUN + WPN_SNIPER: return "FROM THE NEXT STREET";
    case BIGO_GOOD_GUN + WPN_KATANA: return "TO THE BEAT OF THE MUSIC";
    case BIGO_GOOD_GUN + WPN_MISSILE: return "HOLD THE RIGHT BUTTON TO FLY";
    default: return "";
    }
}
static int in(float x, float y, float cx, float y0, float w, float h) { return fabsf(x - cx) <= w * 0.5f + 12.0f && y >= y0 - 14.0f && y <= y0 + h + 14.0f; }
int bigo_story_choice_at(const BigoRun *r, float x, float y) {
    if (r->phase != BIGO_PHASE_SHOP) return 0;
    for (int k = 0; k < shelf_n(&r->story); k++) if (in(x, y, card_x(&r->story, k), CARD_Y, CARD_W, CARD_H)) return '1' + k;
    return in(x, y, 640.0f, OUT_Y, OUT_W, OUT_H) ? 27 : 0;
}
int bigo_story_choices(const BigoRun *r, int *keys, int most) { int n = 0; for (; n < shelf_n(&r->story) && n < most - 1; n++) keys[n] = '1' + n; keys[n++] = 27; return n; }
static void box(float x, float y, float w, float h, float r, float g, float b, float a, int held) {
    const float e = held ? 6.0f : 2.0f; if (held) { r = GOLD[0]; g = GOLD[1]; b = GOLD[2]; a = 1.0f; }
    gh_rect(x - e, y - e, w + 2 * e, h + 2 * e, r, g, b, a);
    gh_rect(x, y, w, h, held ? 0.17f : 0.05f, held ? 0.15f : 0.05f, 0.08f, 1.0f);
}
const char *bigo_shop_name(int);
void bigo_story_draw_shop(const BigoRun *r, const ServerState *s, unsigned now_ms) {
    const BigoStory *t = &r->story; char b[48], d[24]; (void)s;
    gh_rect(0, 0, 1280, 720, 0.0f, 0.0f, 0.02f, 0.62f);
    gh_text_c(t->sign == BIGO_SIGN_PARTY && r->isles.at ? "THE SMUGGLER" : t->sign == BIGO_SIGN_PARTY ? "PARTY STORE" : t->sign == BIGO_SIGN_FOOD ? "SUPERMARKET" : t->sign == BIGO_SIGN_PETROL ? "PETROL" : t->what >= 0 ? bigo_shop_name(t->what) : "CORNER SHOP", 640, 636, 5.0f, GOLD[0], GOLD[1], GOLD[2]);
    gh_text_c(dollars(t->money, d, sizeof d), 640, 586, 3.4f, CASH[0], CASH[1], CASH[2]);
    for (int k = 0; k < shelf_n(t); k++) {
        int g = t->shelf[k], price = bigo_story_price(g), can = t->money >= price, held = bigo_client_key_held == '1' + k;
        float cx = card_x(t, k), top = CARD_Y + CARD_H, jolt = t->no_ms && t->no_ms_good == k && now_ms - t->no_ms < 320u ? 6.0f * sinf((float)(now_ms - t->no_ms) * 0.08f) : 0.0f;
        cx += jolt;
        box(cx - CARD_W * 0.5f, CARD_Y, CARD_W, CARD_H, can ? GOLD[0] : 0.35f, can ? GOLD[1] : 0.33f, can ? GOLD[2] : 0.36f, 0.9f, held);
        if (pad_menu_kind()) snprintf(b, sizeof b, "%s", held ? pad_sign(0) : ""); else snprintf(b, sizeof b, "%d", k + 1);
        gh_text_c(b, cx, top - 40.0f, 3.0f, GOLD[0], GOLD[1], GOLD[2]);
        gh_text_c(bigo_story_good_name(g), cx, top - 94.0f, gh_fit(bigo_story_good_name(g), 2.8f, CARD_W - 20.0f), 1, 1, 1);
        gh_text_c(good_say(g), cx, top - 138.0f, gh_fit(good_say(g), 1.7f, CARD_W - 20.0f), 0.82f, 0.86f, 0.92f);
        const float *c = can ? CASH : BAD;
        gh_text_c(dollars(price, d, sizeof d), cx, CARD_Y + 28.0f, 3.6f, c[0], c[1], c[2]);
    }
    if (t->no_ms && now_ms - t->no_ms < 2600u && t->no_ms_good >= 0 && t->no_ms_good < BIGO_SHELF && t->shelf[t->no_ms_good] >= 0) {      /* why not */
        int g = t->shelf[t->no_ms_good], price = bigo_story_price(g);
        if (t->money < price) snprintf(b, sizeof b, "YOU ARE $%d SHORT", price - t->money); else snprintf(b, sizeof b, "%s", g == BIGO_GOOD_FOOD ? "YOU ARE NOT HUNGRY" : "YOUR SHIELD IS FULL");
        gh_text_c(b, 640, 246, 2.8f, BAD[0], BAD[1], BAD[2]);
    }
    int out = bigo_client_key_held == 27;
    box(640.0f - OUT_W * 0.5f, OUT_Y, OUT_W, OUT_H, GOLD[0] * 0.7f, GOLD[1] * 0.7f, GOLD[2] * 0.7f, 0.9f, out);
    gh_text_c("LEAVE", 640, OUT_Y + 24.0f, 2.8f, 1, 1, 1);
    if (pad_menu_kind()) gh_text(pad_sign(1), 640.0f - OUT_W * 0.5f + 14.0f, OUT_Y + OUT_H * 0.5f - 9.0f, 2.6f, 1, 1, 1);
    else if (!bigo_client_touch) gh_text_c("PRESS 1 2 OR 3 TO BUY   E TO LEAVE", 640, 100, 2.0f, 0.9f, 0.9f, 0.95f);
}

/* ---- they got you ---- */
void bigo_story_draw_dead(const BigoRun *r, unsigned now_ms) {
    unsigned ms = now_ms - r->end_ms; float k = ms > 900u ? 1.0f : (float)ms / 900.0f, dark = ms > 2600u ? 1.0f : 0.55f + 0.45f * (float)ms / 2600.0f;
    gh_rect(0, 0, 1280, 720, 0.03f, 0.0f, 0.02f, dark * k);
    if (ms > 500u) gh_text_c(r->hp_men ? "THE MEN CAPPED THE LINE" : "YOU DIED", 640, 420, 5.0f, BAD[0], BAD[1], BAD[2]);
    if (ms > 1500u) gh_text_c("THEY ARE WASHING IT OFF THE STREET", 640, 350, 2.2f, 0.85f, 0.85f, 0.9f);
    if (ms > 2500u) gh_text_c("08:00. YOU WAKE UP AT HOME", 640, 306, 2.2f, 1, 1, 1);
}

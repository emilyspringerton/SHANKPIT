/* apps/lobby/src/hero_you.h -- THE BIG O, seen from outside: bigo_bodies.c's body for him, posed from what he is doing. Included once, by main.c.
 *
 * In his own city he has a body as the rest of it has. Any other skin you picked is still that skin.
 *
 * As big as they are, too (humanoid.h): his eyes are where yours are. Before 2026-12-30 he was drawn 7 tall round an eye at 2.59, and from inside he
 * stood in the floor to the waist.
 *
 * His own frame, as everywhere in bigo_bodies.c: feet at the origin, +z where he faces, +x to his LEFT, in his units: times HUMANOID_SIZE is the world. */
#define YOU_FEET HU(0.2f)
static float g_you_up;      /* how far he has pulled himself up on what he is behind (world units): some of it is taller than he is */
static int hero_is_tall(const PlayerState *p) {
    return g_bigo_active && p->id == local_state.players[lobby_cv_pid()].id && !p->is_bot && clamp_skin_id(g_selected_skin) == SKIN_BAT && !apoc_on();
}
static float you_turn(float from, float to, float k) { float d = to - from; while (d > 180.0f) d -= 360.0f; while (d < -180.0f) d += 360.0f; return from + d * k; }
int clothes_staff(int);   /* clothes_rules.c */
/* what he has on: what you put on him in the phone's WARDROBE; in a run being watched, what he had on in it */
static int you_wear(void) { return g_tape.on ? g_tape.h.clothes : g_story_phone.costume; }
static int wardrobe_shows(void) { return !g_bigo_active || apoc_on() ? 0 : clamp_skin_id(g_selected_skin) == SKIN_BAT ? 2 : 1; }
/* the WARDROBE's advice (bigo_clothes.h): what comes of putting that on, now */
static int wardrobe_known(int wears) { return wardrobe_shows() == 2 && !g_bigo.cozy.on && bigo_clothes_known(&g_bigo, wears); }
static void wardrobe_says(int wears, float x, float y) {
    unsigned now = SDL_GetTicks(); const char *a = NULL, *b = NULL; int would = bigo_clothes_would(&g_bigo, wears, now), staff = clothes_staff(wears); float c[3] = { 0.55f, 0.66f, 0.78f };
    if (g_bigo.cozy.on) return;
    if (bigo_clothes_hunted(&g_bigo, now) && wears == g_bigo.clothes.wears) { a = "THIS IS WHAT THEY LOOK FOR"; c[0] = 1.0f; c[1] = 0.55f; c[2] = 0.25f; }
    else if (would == BIGO_CLOTHES_LOSE) { a = "PUT IT ON NOW"; b = "AND THEY LOSE YOU"; c[0] = 0.45f; c[1] = 1.0f; c[2] = 0.50f; }
    else if (would == BIGO_CLOTHES_SEEN) { a = "THEY WOULD SEE YOU CHANGE"; b = "GET OUT OF SIGHT FIRST"; c[0] = 1.0f; c[1] = 0.55f; c[2] = 0.25f; }
    else if (wardrobe_known(wears)) { a = "THE MEN KNOW IT"; b = "UNTIL TOMORROW"; c[0] = 1.0f; c[1] = 0.55f; c[2] = 0.25f; }
    else if (staff) { a = "THE UNIVERSITY'S GUARDS"; b = "TAKE YOU FOR STAFF IN IT"; }
    else if (g_bigo.story.on) { a = "IF THE MEN ARE AFTER YOU:"; b = "CHANGE OUT OF THEIR SIGHT"; }
    glColor3f(c[0], c[1], c[2]); if (a) draw_string(a, x, y, 2.0f); if (b) draw_string(b, x, y - 22.0f, 2.0f);
}
/* where his body faces (degrees, as PlayerState.yaw): the way he looks; with his back to a wall, away from it; over a wall, over it */
static float you_yaw(const PlayerState *p) {
    static float at; static unsigned ms; const CoverState *c = &p->cover; float want = p->yaw, dt; unsigned now = SDL_GetTicks();
    if (p->rides) want = g_bigo.skate.head;      /* where the board goes (skate_view.h) */
    else if (c->climb) want = c->climb_yaw;
    else if (c->on == COVER_COMING) want = atan2f(c->nx, c->nz) * 57.29578f;
    else if (c->on && !c->outward) want = you_turn(atan2f(-c->nx, -c->nz) * 57.29578f + (c->kind == 2 && c->way ? -35.0f * (float)c->way : 0.0f), p->yaw, clamp01f(c->out * 1.6f));
    dt = (float)(now - ms) * 0.001f; ms = now;
    if (!c->on && !c->climb && dt < 0.3f && fabsf(you_turn(0, want - at, 1)) < 2.0f) at = want;
    at = dt > 0.3f ? want : you_turn(at, want, fminf(1.0f, dt * (c->on || c->climb ? 14.0f : 22.0f)));
    return at;
}
static void you_in(const PlayerState *p, float yaw, const float w[3], float o[3]) {      /* a place in the world, in his frame */
    float a = yaw * 0.0174533f, x = w[0] - p->x, z = w[2] - p->z; o[0] = (-x * cosf(a) + z * sinf(a)) / HUMANOID_SIZE; o[1] = (w[1] - (p->y + YOU_FEET + g_you_up)) / HUMANOID_SIZE; o[2] = (-x * sinf(a) - z * cosf(a)) / HUMANOID_SIZE;
}
static float out_of(const CoverState *c) { return c->outward ? 1.0f : c->out; }
static void draw_player_skin_you(PlayerState *p, float yaw, float draw_pitch, float draw_recoil) {
    const CoverState *c = &p->cover; int dead = p->state == STATE_DEAD, w = p->current_weapon, two = w == WPN_AR || w == WPN_SHOTGUN || w == WPN_SNIPER || w == WPN_MISSILE || w == WPN_HAMMER;
    if (p->rides && !dead) { skate_draw_you(p, yaw, draw_pitch); return; }
    BigoBodyPose b; memset(&b, 0, sizeof b); b.framed = 1; g_you_up = 0.0f;
    if (c->on && !dead) { float gun_y = EYE_HEIGHT + c->reach[1] - HU(5.05f); if (gun_y > 0.0f) g_you_up = gun_y * out_of(c); }
    b.id = p->id; b.x = p->x; b.y = p->y; b.z = p->z; b.now_ms = SDL_GetTicks(); b.pitch = draw_pitch; b.dead = dead; b.airborne = !p->on_ground && !dead && !c->on; b.scale = 1.0f; b.light = 0.95f; b.look = you_wear();
    float a = yaw * 0.0174533f, pr = draw_pitch * 0.0174533f, turn = (p->yaw - yaw) * 0.0174533f, out = c->on ? c->out : 0.0f, grip[3] = { -0.52f, 4.05f, two ? 1.40f : 1.15f }, along[3], up[3];
    along[0] = sinf(turn) * cosf(pr); along[1] = sinf(pr); along[2] = cosf(turn) * cosf(pr);
    float shift[2] = { 0, 0 }, gun = 1.0f;
    if (p->crouching && !c->on && !dead) { b.drop = 1.55f; b.bend = 10.0f; grip[1] -= 1.45f; }
    if (c->running && !c->on && !dead) { b.drop = 0.35f; b.bend = 26.0f; grip[0] += 0.25f; grip[1] -= 0.75f; grip[2] -= 0.15f; }      /* flat out */
    if (c->on && !dead) {
        float low = c->kind == 1 ? (c->top - p->y > HUMANOID_TALL ? 0.60f : 2.72f) : 0.10f,      /* he need not kneel behind what is taller than he is */
               gy = (EYE_HEIGHT + c->reach[1] - YOU_FEET - g_you_up) / HUMANOID_SIZE, high = 5.05f - gy; high = high < 0.0f ? 0.0f : high > 2.6f ? 2.6f : high;
        float want[3] = { p->x + c->reach[0], p->y + EYE_HEIGHT + c->reach[1], p->z + c->reach[2] }, g[3]; you_in(p, yaw, want, g);
        if (c->outward) { b.drop = c->kind == 1 ? 2.0f : 0.0f; b.bend = 8.0f; grip[1] -= b.drop * 0.95f; }
        else {
            b.drop = low + (high - low) * out; b.bend = (c->kind == 1 ? 17.0f : -2.0f) * (1.0f - out) + 7.0f * out;
            shift[0] = c->gun[0] * 0.80f * out; shift[1] = c->gun[2] * 0.80f * out;      /* (a smaller man has to step farther out to have his gun there) */
            if (c->way == 1 || c->way == -1) b.roll = 11.0f * (float)c->way * out * -1.0f;
            float tuck[3] = { -0.30f, 4.35f - b.drop, 0.74f }, tup[3] = { 0.12f, 0.95f, 0.25f };                       /* held up against his chest */
            float aim[3] = { -0.52f, gy - 0.05f, two ? 1.45f : 1.30f };
            if (c->shot == 1) { grip[0] = g[0] * 0.92f; grip[1] = g[1]; grip[2] = g[2] - 0.35f; two = 0; }                 /* only the arm goes out */
            else for (int i = 0; i < 3; i++) { grip[i] = tuck[i] + (aim[i] - tuck[i]) * out; along[i] = tup[i] + (along[i] - tup[i]) * out; }
            float l = sqrtf(along[0] * along[0] + along[1] * along[1] + along[2] * along[2]); for (int i = 0; i < 3; i++) along[i] /= l > 0.01f ? l : 1.0f;
            float look = p->yaw - yaw; while (look > 180) look -= 360; while (look < -180) look += 360; b.turn = (look > 75 ? 75 : look < -75 ? -75 : look) * (1.0f - out);
        }
    }
    if (c->climb && !dead) {
        float t = c->climb_at, rx = c->nz, rz = -c->nx, edge[3] = { c->lip[0], c->top + 0.08f, c->lip[2] }; b.airborne = 1; gun = 0.0f;
        if (c->climb == 1) {      /* a hand on it, and the legs go by beside him */
            float k = sinf(t * 3.14159f), at[3] = { edge[0] + rx * 0.5f, edge[1], edge[2] + rz * 0.5f }; b.fold = k; b.roll = 30.0f * k; b.bend = 22.0f * k; b.hands = t > 0.12f && t < 0.80f ? 1 : 0; you_in(p, yaw, at, b.hand[0]);
        } else if (t < 0.80f) {      /* both hands on the edge, and up between them */
            float in[2] = { -c->nx * 1.15f, -c->nz * 1.15f };
            for (int h = 0; h < 2; h++) { float s = h ? -0.62f : 0.62f, at[3] = { edge[0] + in[0] + rx * s, edge[1], edge[2] + in[1] + rz * s }; you_in(p, yaw, at, b.hand[h]); if (b.hand[h][1] < 0.4f) b.hand[h][1] = 0.4f; }
            b.hands = 3; b.bend = 10.0f + 20.0f * t; if (t > 0.45f) b.fold = (t - 0.45f) * 1.6f;
        }
    }
    int sword = w == WPN_KATANA; if (sword && !dead && gun > 0) { float e[3]; b.blade = 1; sword_body_grip(p, 4.3f, b.grip, b.along, e); gun = 0; if (!g_sword_out) { InkGunPose g = gun_pose(0.0f); g.legend = p->sword.legend; float o[3], d[3]; sword_body_grip(p, 4.3f, o, d, e); glPushMatrix(); sword_frame(o, d, e, 1.18f); ink_gun_draw(WPN_KATANA, &g); glPopMatrix(); } }
    float bow_edge[3]; int bow = w == WPN_BOW && !dead && gun > 0 && !(c->on && !c->outward && out < 0.5f);
    if (bow) { b.hands = 3; bow_body_pose(p, b.drop * 0.95f, along, grip, along, bow_edge, b.hand); }
    else if (!dead && gun > 0) {
        float back = clamp01f(draw_recoil) * 0.28f, len = w == WPN_MAGNUM || w == WPN_SPRAYCAN ? 0.10f : w == WPN_HAMMER ? 0.9f : 0.82f; for (int i = 0; i < 3; i++) grip[i] -= along[i] * back;
        b.hands = 1; memcpy(b.hand[0], grip, sizeof grip);
        if (two || (w == WPN_MAGNUM && c->shot != 1)) { b.hands = 3; for (int i = 0; i < 3; i++) b.hand[1][i] = grip[i] + along[i] * len; if (w == WPN_MAGNUM) { b.hand[1][0] += 0.16f; b.hand[1][1] -= 0.16f; } }
    }
    for (int h = 0; h < 2; h++) {      /* no arm is longer than an arm */
        const float s[3] = { h ? 1.08f : -1.08f, 5.15f - b.drop, 0 }; float d[3], l = 0; for (int i = 0; i < 3; i++) { d[i] = b.hand[h][i] - s[i]; l += d[i] * d[i]; } l = sqrtf(l);
        if (l > 2.7f) for (int i = 0; i < 3; i++) b.hand[h][i] = s[i] + d[i] * 2.7f / l;
    }
    glPushMatrix(); glTranslatef(0, g_you_up, 0); glScalef(HUMANOID_SIZE, HUMANOID_SIZE, HUMANOID_SIZE);
    if (shift[0] != 0.0f || shift[1] != 0.0f) { float at[3] = { p->x + shift[0], p->y + YOU_FEET + g_you_up, p->z + shift[1] }, o[3]; you_in(p, yaw, at, o); glTranslatef(o[0], 0, o[2]); if (!c->on || c->shot != 1) { } }
    bigo_body_draw(BIGO_BODY_YOU, &b);
    if (!dead && gun > 0) {
        InkGunPose g = gun_pose(draw_recoil); if (p->is_shooting > 0) g.flash = clamp01f((float)p->is_shooting / 5.0f);
        up[0] = 0; up[1] = -1; up[2] = 0; if (fabsf(along[1]) > 0.9f) { up[1] = 0; up[2] = 1; }      /* (sword_frame wants the edge: down) */
        if (bow) { g.draw = bow_drawn(p); g.nock = bow_nocking(p); g.flash = 0; memcpy(up, bow_edge, sizeof up); }
        glPushMatrix(); sword_frame(grip, along, up, w == WPN_KNIFE ? 1.1f : 1.0f); ink_gun_draw(w, &g); glPopMatrix();
    }
    glPopMatrix();
    (void)a;
}

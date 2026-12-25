/* apps/lobby/src/bow_client.h -- the bow as you see it: in your hands, in somebody else's, its arrows in the air and in the walls.
 * Included once, by main.c, after sword_client.h. What a bow does is physics.h's bow_tick and local_game.h's arrow_fly; here is
 * only what it looks like, all of it from one number: how far it is drawn (PlayerState.sword.seen, bow_drawn_pm).
 *
 * The three things an archer does: DRAW, HOLD at half draw (right button) or full, LOOSE and nock the next. */
#ifndef SHANKPIT_BOW_CLIENT_H
#define SHANKPIT_BOW_CLIENT_H

#define BOW_CLICK_MS ((unsigned)(bow_full_ticks() + 3) * 1000u / 60u)      /* seen from afar a click is a pull of the trigger: this long */
static float g_bow_held = 0;      /* how far the bow in the hands being drawn is drawn, for draw_gun_model */
static float bow_drawn(const PlayerState *p) { return p->current_weapon == WPN_BOW && p->state != STATE_DEAD ? (float)bow_drawn_pm(p->sword.seen) * 0.001f : 0.0f; }
/* 0 the arrow is on the string .. 1 the hand has just gone for one. Others do not get your cooldown: for them it is there */
static float bow_nocking(const PlayerState *p) {
    if (p->reload_timer > 0) return 1.0f;
    float k = (float)p->attack_cooldown / (float)bow_nock_ticks(); return k < 0 ? 0 : k > 1 ? 1 : k;
}
/* yours. At rest it lies across you, low; half drawn it comes up; at full draw the string is by your cheek and you look along the arrow */
static void bow_view_pose(const PlayerState *p, InkGunPose *g) {
    static float seen = 0, up = 0; static unsigned ms = 0;
    unsigned now = SDL_GetTicks(); float dt = (float)(now - ms) * 0.001f, d = bow_drawn(p); ms = now;
    if (dt > 0.25f) { seen = d; up = d > 0 ? 1.0f : 0.0f; }
    float quick = d < seen - 0.3f ? 60.0f : 24.0f;                       /* let go: the string is there at once */
    seen += (d - seen) * fminf(1.0f, dt * quick);
    float want = d > 0 || p->recoil_anim > 0.25f ? 1.0f : 0.0f; up += (want - up) * fminf(1.0f, dt * (want > up ? 14.0f : 5.0f));
    g->draw = seen; g->nock = bow_nocking(p); g->flash = 0;
    float s = up * up * (3.0f - 2.0f * up), full = seen > 0.5f ? (seen - 0.5f) * 2.0f : 0.0f, shake = full > 0.96f ? 0.004f * sinf((float)now * 0.021f) : 0.0f;
    g->push[0] += -0.34f * (1.0f - s) + 0.05f * full + shake;
    g->push[1] += -0.50f * (1.0f - s) + 0.03f * full + 0.6f * shake;
    g->push[2] += 0.10f * s - 0.62f * full - 0.10f * p->recoil_anim;       /* the bow arm straightens as the string comes back: the hand on it stays out of your eye */
    g->tip = 6.0f * (1.0f - s) - 5.0f * p->recoil_anim;
    g->turn = -16.0f * (1.0f - s);
    g->roll = 62.0f * (1.0f - s) + 15.0f * s;
}
/* anybody else's, seen from outside. Their frame as in bigo_bodies.c (+z where they face, +x to their left): where the bow is, which way
 * it looks and which way is up on it; hand[0] is the right, on the string, hand[1] the left, on the grip */
static void bow_body_pose(const PlayerState *p, float drop, const float aim[3], float at[3], float along[3], float edge[3], float hand[2][3]) {
    float d = bow_drawn(p), k = d * 2.6f; k = k > 1 ? 1 : k; if (p->recoil_anim > 0.25f && d <= 0) k = 1.0f; k = k * k * (3 - 2 * k);
    const float low[3] = { 0.98f, 2.95f, 0.95f }, down[3] = { -0.45f, -0.35f, 0.82f }, side[3] = { -0.75f, -0.62f, -0.2f };
    float shoulder[3] = { 0.20f, 4.40f, 0.10f };
    for (int i = 0; i < 3; i++) {
        at[i] = low[i] + (shoulder[i] + aim[i] * 1.95f - low[i]) * k; along[i] = down[i] + (aim[i] - down[i]) * k;
        edge[i] = side[i] * (1.0f - k) + (i == 0 ? -0.22f : i == 1 ? -1.0f : 0.0f) * k;
    }
    float l = sqrtf(along[0] * along[0] + along[1] * along[1] + along[2] * along[2]); for (int i = 0; i < 3; i++) along[i] /= l > 0.01f ? l : 1.0f;
    at[1] -= drop;
    float back = 0.46f + 0.30f * d + 1.12f * d;                            /* as ink_guns.c's string */
    for (int i = 0; i < 3; i++) { hand[1][i] = at[i]; hand[0][i] = at[i] - along[i] * back * 0.92f; }
    if (k < 1) { const float rest[3] = { -0.62f, 3.05f - drop, 0.75f }; for (int i = 0; i < 3; i++) hand[0][i] = rest[i] + (hand[0][i] - rest[i]) * k; }
}
/* how far it is drawn, under the crosshair: half is the notch, and it is white when there is no more in it */
static void bow_hud(const PlayerState *p) {
    float d = bow_drawn(p), x = 610.0f, w = 60.0f, y = 330.0f; if (d <= 0.0f) return;
    glDisable(GL_TEXTURE_2D); glColor4f(0, 0, 0, 0.55f); glRectf(x - 2, y - 2, x + w + 2, y + 6);
    if (d >= 0.999f) glColor3f(1, 1, 1); else glColor3f(1.0f, 0.78f, 0.25f);
    glRectf(x, y, x + w * d, y + 4); glColor3f(0.05f, 0.05f, 0.05f); glRectf(x + w * 0.5f - 0.5f, y, x + w * 0.5f + 0.5f, y + 4);
}

/* ---- arrows ---- */
#define ARROWS_IN_WALLS 48
#define ARROW_STAYS_MS 20000u
typedef struct { float x, y, z, d[3]; int scene; unsigned ms; } ArrowIn;
static void arrow_at(float x, float y, float z, const float d[3], float back) {
    float pitch = asinf(d[1] > 1 ? 1 : d[1] < -1 ? -1 : d[1]) * 57.29578f, yaw = atan2f(d[0], d[2]) * 57.29578f;
    glPushMatrix(); glTranslatef(x, y, z); glRotatef(yaw, 0, 1, 0); glRotatef(-pitch, 1, 0, 0); glTranslatef(0, 0, -back); glScalef(0.92f, 0.92f, 0.92f); ink_arrow(0.95f); glPopMatrix();
}
static ArrowIn g_arrows_in[ARROWS_IN_WALLS]; static int g_arrow_in;
static void arrows_clear(void) { memset(g_arrows_in, 0, sizeof g_arrows_in); }
static void arrow_sticks(float x, float y, float z, const float d[3], int scene) {
    const PlayerState *me = &local_state.players[lobby_cv_pid()]; audio_play_arrow(x, y, z, me->x, me->y, me->z, cam_yaw * 0.0174533f);
    g_arrows_in[g_arrow_in] = (ArrowIn){ x, y, z, { d[0], d[1], d[2] }, scene, SDL_GetTicks() }; g_arrow_in = (g_arrow_in + 1) % ARROWS_IN_WALLS;
}
static void arrows_draw(void) {
    ArrowIn *in = g_arrows_in; static unsigned ms;
    unsigned now = SDL_GetTicks(), dt = now - ms; ms = now; if (dt > 100) dt = 100;
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        Projectile *q = &local_state.projectiles[i]; int mine = q->weapon == WPN_BOW, stuck = 0;
        if (mine && q->active && app_state == STATE_GAME_NET) {      /* the server flies them and does not say where: your own goes the same way here, for the eye only */
            float n = (float)dt * 0.06f, hx, hy, hz, nx, ny, nz; q->vy -= q->gravity * n;
            float tx = q->x + q->vx * n, ty = q->y + q->vy * n, tz = q->z + q->vz * n;
            if (trace_map(q->x, q->y, q->z, tx, ty, tz, &hx, &hy, &hz, &nx, &ny, &nz)) { q->x = hx; q->y = hy; q->z = hz; q->active = 0; stuck = 1; }
            else { q->x = tx; q->y = ty; q->z = tz; if (ty < -100 || fabsf(tx) > 4000 || fabsf(tz) > 4000) q->active = 0; }
        }
        if (mine && !q->active && (stuck || q->bounces_left == ARROW_STUCK)) {      /* (from near by it is in the wall before it was ever seen to fly) */
            q->bounces_left = 0;
            float l = sqrtf(q->vx * q->vx + q->vy * q->vy + q->vz * q->vz);
            if (l > 0.001f) { const float d[3] = { q->vx / l, q->vy / l, q->vz / l }; arrow_sticks(q->x, q->y, q->z, d, q->scene_id); }
        }
        if (!mine || !q->active || q->scene_id != local_state.scene_id) continue;
        float l = sqrtf(q->vx * q->vx + q->vy * q->vy + q->vz * q->vz); if (l < 0.001f) continue;
        const float d[3] = { q->vx / l, q->vy / l, q->vz / l }; arrow_at(q->x, q->y, q->z, d, 2.2f);
    }
    for (int k = 0; k < ARROWS_IN_WALLS; k++) if (in[k].ms && now - in[k].ms < ARROW_STAYS_MS && in[k].scene == local_state.scene_id) arrow_at(in[k].x, in[k].y, in[k].z, in[k].d, 1.95f);
}
#endif

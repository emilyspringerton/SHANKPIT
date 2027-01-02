/* apps/lobby/src/skate_view.h -- the skateboard (packages/simulation/bigo_skate.h) as you see and hear it: him on it, the camera behind him, the sparks,
 * the sounds, the words. Included once, by main.c, after cover_view.h (whose row of keys and whose camera's elbow-room it uses) and before hero_you.h.
 *
 * The board is GF's (skateboard_mesh.h). He is bigo_bodies.c's, with his left foot forward: his own frame is turned a quarter and more from the board's. In
 * any other skin you only get the board under you. */
#include "skateboard_mesh.h"

int skate_push_ms(void); int skate_kick_ms(void); int skate_flip_ticks(void); int skate_sketchy_ticks(void); char *skate_hint(int); int skate_hints(void); int skate_most_mu(void); int skate_wind_ticks(void);
#define SKATE_M (1.0f / 0.5995f)         /* a metre, in units: he is 1.74 m, and HUMANOID_TALL */
#define SKATE_BIG 0.84f                  /* GF's is a shark's: this much of it */
#define SKATE_DECK (0.1208f * SKATE_BIG * SKATE_M)      /* the top of it, over what it rolls on */

static struct { float on, side, land, crouch, lean, up, look; int fp, forced, base_tp, in_air; unsigned land_ms, mouse_ms, roll_ms, grind_ms, ms; float cam_was, spare; int sw, vert; unsigned turn_ms; int was_sw; float swing; } g_skv;
static int skate_on(void) { return g_bigo_active && !g_tape.on && g_bigo.skate.on && app_state == STATE_GAME_LOCAL; }
static int skate_view_on(void) { return g_skv.on > 0.0f; }
static int skate_view_hides_you(void) { return g_skv.on > 0.0f && g_skv.fp && g_skv.on < 0.42f; }
static float clampf_(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static float skate_toward(float v, float to, float k) { return v + (to - v) * (k > 1.0f ? 1.0f : k); }

/* ---- the camera: behind him, and it comes round after him. The mouse may still look elsewhere, for a while ------------------------------------------- */
static void skate_view_frame(PlayerState *p, float dt) {
    const int on = skate_on(); const BigoSkate *k = &g_bigo.skate; const unsigned now = SDL_GetTicks();
    g_skv.on += on ? dt * 3.2f : -dt * 4.5f; g_skv.on = g_skv.on < 0 ? 0 : g_skv.on > 1 ? 1 : g_skv.on; if (g_skv.on <= 0) { g_skv.cam_was = cam_yaw; return; }
    g_skv.fp = !p->third_person; g_skv.base_tp = p->third_person; g_skv.forced = 1; p->third_person = 1; if (!on) return;
    float by_hand = cam_yaw - g_skv.cam_was; while (by_hand > 180) by_hand -= 360; while (by_hand < -180) by_hand += 360; if (fabsf(by_hand) > 0.04f) g_skv.mouse_ms = now;
    if (now - g_skv.mouse_ms > 650u && (g_skv.fp || !g_cv.opt_follow) && !g_paused && !bigo_run_paused(&g_bigo)) {
        /* (in the air he may turn as he likes: the eye stays behind the way you go) */
        const int up = k->air > 2 && !k->grind && !k->vert && p->vx * p->vx + p->vz * p->vz > 0.01f; float d = (up ? atan2f(-p->vx, -p->vz) * 57.29578f : k->head - k->slip + (k->v < -0.15f && !k->grind ? 180.0f : 0.0f)) - cam_yaw; while (d > 180) d -= 360; while (d < -180) d += 360;
        if (k->sw != g_skv.sw || (g_skv.vert && !k->vert)) g_skv.turn_ms = now; g_skv.sw = k->sw; g_skv.vert = k->vert;      /* (he has turned round: so does the eye, and not at the speed he crawls off the wall) */
        const float rate = fmaxf(clamp01f(fabsf(k->v) * 1.6f + fabsf(k->steer) * 0.6f), now - g_skv.turn_ms < 1100u ? 0.9f : 0.0f); cam_yaw = norm_yaw_deg(cam_yaw + d * fminf(1.0f, dt * 3.4f * rate)); if (g_skv.fp) cam_pitch = skate_toward(cam_pitch, -6.0f, dt * 1.6f * rate);
    }
    g_skv.cam_was = cam_yaw; g_cv_aim_yaw = k->head; g_cv.body_yaw_mdeg = ((int)lroundf(k->head * 1000.0f) % 360000 + 360000) % 360000;      /* (under a free cursor the game's own camera follows that) */
}
/* (far enough back, and low enough in the picture's middle, that his feet and the board are over the row of keys. From the eyes, where you were; a camera the wheel has pulled out stays where you have it) */
static void skate_view_mix(const PlayerState *p, float yaw, float pitch, float *x, float *y, float *z) {
    if (!skate_view_on() || !g_skv.fp) return;
    const float a = yaw * 0.0174533f, b = (pitch - 4.0f) * 0.0174533f, f[3] = { -sinf(a) * cosf(b), sinf(b), -cosf(a) * cosf(b) }, back = 7.0f + 1.6f * clamp01f(fabsf(g_bigo.skate.v)) + g_skv.spare, s[3] = { p->x, p->y + 1.45f, p->z }, k = cov_ease(g_skv.on); float e[3];
    for (int i = 0; i < 3; i++) e[i] = s[i] - f[i] * back;
    cov_clip(s, e);
    *x = (e[0] - p->x) * k; *y = EYE_HEIGHT + (e[1] - p->y - EYE_HEIGHT) * k; *z = (e[2] - p->z) * k;
}
static int skate_view_fov(int usual) { return skate_on() && usual > 50 ? usual + (int)(9.0f * clamp01f((fabsf(g_bigo.skate.v) - 0.6f) * 1.1f)) : usual; }

/* ---- the board, in the frame it rolls in: nose +z, its wheels' ground at y 0 --------------------------------------------------------------------------------- */
static void skate_board(float light, float roll) {      /* roll: degrees round its long axis, in the middle of a flip */
    static float lit[SKATEBOARD_TRIS][3]; static int have;
    if (!have) { have = 1; for (int i = 0; i < SKATEBOARD_TRIS; i++) { const float *v = SKATEBOARD[i].v, a[3] = { v[3] - v[0], v[4] - v[1], v[5] - v[2] }, b[3] = { v[6] - v[0], v[7] - v[1], v[8] - v[2] }; float n[3] = { a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0] }, l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]) + 1e-9f; for (int c = 0; c < 3; c++) lit[i][c] = n[c] / l; } }
    const float r = roll * 0.0174533f, c = cosf(r), s = sinf(r), u[3] = { s, c, 0 };      /* which way is up, for it */
    glPushMatrix(); glTranslatef(0, 0.07f, 0); glRotatef(roll, 0, 0, 1); glTranslatef(0, -0.07f, 0); glScalef(SKATE_BIG * SKATE_M, SKATE_BIG * SKATE_M, SKATE_BIG * SKATE_M);
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT); glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE);
    glBegin(GL_TRIANGLES);
    for (int i = 0; i < SKATEBOARD_TRIS; i++) { const float *v = SKATEBOARD[i].v, *q = SKATEBOARD_RGB[SKATEBOARD[i].c], d = lit[i][0] * u[0] + lit[i][1] * u[1], g = light * (0.80f + 0.24f * d + 0.05f * lit[i][0]); glColor3f(q[0] * g, q[1] * g, q[2] * g); for (int j = 0; j < 9; j += 3) glVertex3f(v[j], v[j + 1], v[j + 2]); }
    glEnd(); glPopAttrib(); glPopMatrix();
}

/* ---- him on it. The matrix is at his feet, turned so that +z is where the board goes ------------------------------------------------------------------------- */
static int you_wear(void);
static void skate_pose(const PlayerState *p, float *pitch, float *flip, BigoBodyPose *b, float *face) {
    const BigoSkate *k = &g_bigo.skate; const unsigned now = SDL_GetTicks(); float dt = (float)(now - g_skv.ms) * 0.001f; g_skv.ms = now; if (dt > 0.25f || dt < 0) dt = 0.25f;
    const float fast = clamp01f(fabsf(k->v)), T = (float)now * 0.001f; const int air = k->air > 2 && !k->grind; g_skv.spare = skate_toward(g_skv.spare, k->vert ? 4.5f + 0.25f * k->over : 0.0f, dt * 3.0f);
    if (!air && g_skv.in_air) g_skv.land_ms = now;
    g_skv.in_air = air; const float since = (float)(now - g_skv.land_ms) * 0.001f, squash = g_skv.land_ms && since < 0.42f ? sinf(3.14159f * powf(since / 0.42f, 0.55f)) : 0;
    /* the tail goes down and the nose comes up, and it levels out under him */
    const float up = (float)k->air; *pitch = k->popped && air && !k->vert ? (up < 6 ? 30.0f * up / 6.0f : up < 15 ? 30.0f * (15.0f - up) / 9.0f : -3.0f) : 0; *flip = k->flip ? 360.0f * (float)k->flip / (float)skate_flip_ticks() : 0;
    /* a foot down: behind him, and back on */
    /* a push: the back foot steps off and ahead, sweeps back along the ground, and swings up on to the tail again. All of him goes with it */
    const float kick = k->push ? (float)(k->push * 16) / (float)skate_kick_ms() : 9.0f, sweep = clamp01f((kick - 0.20f) / 0.66f), wind = k->wind ? (float)k->wind / (float)skate_wind_ticks() : 0.0f; const int pushing = kick < 1.18f;
    g_skv.side = skate_toward(g_skv.side, pushing ? 1.0f : 0.0f, dt * 13.0f); g_skv.lean = skate_toward(g_skv.lean, k->steer * (0.35f + 0.65f * fast), dt * 9.0f);
    const float low = k->vert ? (k->vair ? 1.9f : 1.6f - 0.9f * sinf(2.0f * k->arc)) + 0.6f * wind : k->wind && !air ? 1.0f + 1.15f * wind : k->slide ? 1.55f : g_skv.side > 0.3f ? 0.85f + 0.65f * sinf(3.14159f * sweep) : k->sketchy ? 1.5f : k->grind ? 1.25f : air ? (k->popped ? 1.15f : 0.8f) : p->in_fwd < -0.1f ? 1.3f : 0.55f + 0.35f * fast * (1.0f - g_skv.side); g_skv.crouch = skate_toward(g_skv.crouch, low + 1.1f * squash, dt * 14.0f);
    g_skv.up = skate_toward(g_skv.up, k->flip ? 0.62f : 0.0f, dt * 16.0f);
    b->drop = g_skv.crouch; b->splay = 14.0f * (1.0f - 0.55f * g_skv.side); *face = -72.0f + 42.0f * g_skv.side; b->turn = -*face * 0.82f - 14.0f * g_skv.lean;
    /* on to the other foot: nothing of him jumps. His feet stay where they were and he looks over his other shoulder; the little that is left of it he shifts */
    if (k->sw != g_skv.was_sw) { g_skv.was_sw = k->sw; g_skv.swing = 1.0f; }
    g_skv.swing = skate_toward(g_skv.swing, 0.0f, dt * 9.0f); *face -= 36.0f * g_skv.swing; b->turn = b->turn * (1.0f - 2.0f * g_skv.swing);
    b->bend = 7.0f + 9.0f * (g_skv.crouch - 0.5f) + 13.0f * g_skv.side; b->bend += 11.0f * g_skv.side * sinf(3.14159f * sweep) + 15.0f * wind; b->roll = k->slide ? (k->slip > 0 ? 1.0f : -1.0f) * 13.0f * clamp01f(fabsf(k->slip) / 60.0f) + 1.5f * sinf(T * 31.0f) : k->sketchy ? 13.0f * sinf(T * 23.0f) * (float)k->sketchy / (float)skate_sketchy_ticks() : 1.5f * sinf(T * 2.1f);
    if (g_skv.side > 0.02f) {
        const float d = SKATE_DECK / HUMANOID_SIZE, ahead = kick < 0.20f ? 0.4f + 9.5f * kick : kick < 0.86f ? 2.3f - 5.7f * sweep : -3.4f + 9.0f * (kick - 0.86f), lift = kick < 0.20f ? 0.9f * sinf(3.14159f * kick / 0.20f) : kick < 0.86f ? 0.0f : 1.5f * clamp01f((kick - 0.86f) / 0.2f);
        b->feet = 1; b->foot[0][0] = (d - lift) * g_skv.side; b->foot[0][1] = clampf_(ahead, -3.4f, 2.3f) * g_skv.side;
    }
    /* arms out: a little rolling, all the way on an edge and in the air */
    const float wide = k->slide ? 1.0f : k->grind ? 1.0f : air ? 0.92f : k->sketchy ? 1.0f : 0.30f + 0.20f * fast, sway = (k->grind || k->sketchy ? 0.30f * sinf(T * 7.0f) : 0.07f * sinf(T * 1.9f)) + 0.35f * g_skv.lean, sh = 5.0f - b->drop;
    b->hands = 3; for (int h = 0; h < 2; h++) { const float s = h ? 1.0f : -1.0f; b->hand[h][0] = s * (1.30f + 1.35f * wide); b->hand[h][1] = sh - 1.75f + 2.0f * wide + s * sway - 0.2f * g_skv.side; b->hand[h][2] = 0.45f - 0.15f * wide + g_skv.side * s * 1.9f * (1.0f - 2.0f * sweep) - 1.5f * wind; b->hand[h][1] -= 0.9f * wind; }
}
static void skate_sparks(float light) {      /* where the trucks are, and only if it goes */
    const BigoSkate *k = &g_bigo.skate; if (!k->grind || k->v < 0.2f) return; (void)light; const unsigned now = SDL_GetTicks();
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT); glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE); glDepthMask(GL_FALSE); glBegin(GL_TRIANGLES);
    for (int i = 0; i < 26; i++) {
        unsigned h = ((unsigned)i * 2654435761u) ^ ((now / 190u + (unsigned)i / 3u) * 40503u); h ^= h >> 13; h *= 2246822519u; h ^= h >> 15; const float q = (float)((now + (unsigned)i * 37u) % 190u) / 190.0f, sx = ((float)(h & 255u) / 255.0f - 0.5f), sy = (float)(h >> 8 & 255u) / 255.0f, sz = (float)(h >> 16 & 255u) / 255.0f, a = (1.0f - q) * 0.95f;
        const float x = sx * (0.25f + 1.5f * q), y = 0.04f + (0.9f * sy + 0.3f) * q - 1.5f * q * q, z = (i & 1 ? 0.42f : -0.42f) - q * (0.6f + 2.2f * sz) * (0.5f + k->v), w = 0.035f + 0.03f * sy; glColor4f(1.0f, 0.62f + 0.3f * sz, 0.22f, a); glVertex3f(x - w, y, z); glVertex3f(x + w, y, z); glVertex3f(x, y + 0.5f * w, z - 0.34f * (1.0f - 0.5f * q));
    }
    glEnd(); glPopAttrib();
}
static void skate_dust(float light) {      /* and what its wheels tear up when it goes sideways */
    const BigoSkate *k = &g_bigo.skate; if (!k->slide || k->v < 0.15f) return; const unsigned now = SDL_GetTicks(); const int hard = k->ground == SKATE_ON_HARD; const float w = k->slip * 0.0174533f, bx = sinf(w), bz = -cosf(w);      /* (back along the way it goes, in the board's own frame) */
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT); glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); glBegin(GL_TRIANGLES);
    for (int i = 0; i < 22; i++) {
        unsigned h = ((unsigned)i * 2654435761u) ^ ((now / 420u + (unsigned)i / 4u) * 40503u); h ^= h >> 13; h *= 2246822519u; h ^= h >> 15; const float q = (float)((now + (unsigned)i * 53u) % 420u) / 420.0f, a = (float)(h & 255u) / 255.0f - 0.5f, e = (float)(h >> 8 & 255u) / 255.0f, r = 0.16f + 0.62f * q, back = (0.4f + 4.2f * e) * q * (0.5f + k->v);
        const float x = bx * back + a * 0.9f, y = 0.12f + 0.9f * q * e, z = (i & 1 ? 0.9f : -0.9f) + bz * back + a * 0.5f; if (hard) glColor4f(0.80f * light, 0.79f * light, 0.76f * light, 0.30f * (1.0f - q)); else glColor4f(0.74f * light, 0.63f * light, 0.44f * light, 0.42f * (1.0f - q));
        for (int f = 0; f < 6; f++) { const float t0 = 1.0472f * (float)f, t1 = t0 + 1.0472f; glVertex3f(x, y, z); glVertex3f(x + cosf(t0) * r, y + sinf(t0) * r * 0.7f, z); glVertex3f(x + cosf(t1) * r, y + sinf(t1) * r * 0.7f, z); }
    }
    glEnd(); glPopAttrib();
}
static void skate_frame(void) {      /* as the ground lies, and leaning into the corner */
    const BigoSkate *k = &g_bigo.skate; if (k->vert) { glTranslatef(0, -HU(0.2f), 0); glRotatef(-k->arc * 57.29578f, 1, 0, 0); glRotatef(-k->nose, 0, 1, 0); return; }      /* (on a wall he stands out from it, and turns on that) */
    glTranslatef(0, -HU(0.2f) + (k->grind ? -0.05f : k->air ? 0.0f : k->tilt * k->v), 0);      /* (a body is a tick's way behind the slope it is on) */
     glRotatef(-atanf(k->tilt) * 57.29578f, 1, 0, 0); glRotatef(-atanf(k->bank) * 57.29578f * 0.8f + 15.0f * g_skv.lean, 0, 0, 1);
}
static void skate_draw_you(PlayerState *p, float yaw, float pitch_) {
    BigoBodyPose b; memset(&b, 0, sizeof b); float pitch, flip, face; (void)yaw; (void)pitch_; b.framed = 1; b.id = p->id; b.now_ms = SDL_GetTicks(); b.scale = 1.0f; b.light = 0.95f; b.look = you_wear(); skate_pose(p, &pitch, &flip, &b, &face);
    glPushMatrix(); skate_frame();
    glPushMatrix(); glTranslatef(0, 0.10f * clamp01f(pitch / 30.0f), -0.42f * clamp01f(pitch / 30.0f)); glRotatef(-pitch, 1, 0, 0); glTranslatef(0, 0, 0.42f * clamp01f(pitch / 30.0f)); skate_board(0.95f, flip); glPopMatrix(); skate_sparks(0.95f); skate_dust(0.95f);
    glTranslatef(0, SKATE_DECK + HU(g_skv.up), 0); glPushAttrib(GL_POLYGON_BIT); if (g_bigo.skate.sw) { glScalef(-1, 1, 1); glFrontFace(GL_CW); } glRotatef(face, 0, 1, 0);      /* (switch is the same man in a mirror) */
    glScalef(HUMANOID_SIZE, HUMANOID_SIZE, HUMANOID_SIZE); bigo_body_draw(BIGO_BODY_YOU, &b); glPopAttrib(); glPopMatrix();
}
/* in another skin: the board, and he stands on it as he stands */
static void skate_draw_under(const PlayerState *p) {
    BigoBodyPose b; float pitch, flip, face; memset(&b, 0, sizeof b); skate_pose(p, &pitch, &flip, &b, &face); glPushMatrix(); glTranslatef(0, 0.02f, 0); skate_frame(); glRotatef(-pitch, 1, 0, 0); skate_board(0.95f, flip); glPopMatrix(); skate_sparks(0.95f); skate_dust(0.95f);
}

/* ---- what it sounds like ------------------------------------------------------------------------------------------------------------------------------------------ */
static void skate_heard(const PlayerState *p) {
    BigoSkate *k = &g_bigo.skate; const unsigned now = SDL_GetTicks(); const int h = k->heard; k->heard = 0; if (!g_bigo_active || g_tape.on) return;
    #define SKS(kind, gain) audio_play_skate(kind, gain, p->x, p->y, p->z, p->x, p->y, p->z, 0.0f)
    const float v = fabsf(k->v); if (h & SKATE_HEARD_ON) SKS(5, 0.7f); if (h & SKATE_HEARD_OFF) SKS(4, 0.4f); if (h & SKATE_HEARD_PUSH) SKS(3, 0.8f); if (h & SKATE_HEARD_POP) SKS(4, 1.0f); if (h & SKATE_HEARD_FLIP) SKS(6, 0.9f); if (h & SKATE_HEARD_CATCH) SKS(4, 0.35f);
    if (h & SKATE_HEARD_GRIND) SKS(7, 1.0f); else if (h & SKATE_HEARD_LAND) SKS(5, k->ground >= SKATE_ON_PATH ? 1.0f : 0.5f); if (h & SKATE_HEARD_BUMP) SKS(5, 0.8f); if (h & (SKATE_HEARD_SKETCHY | SKATE_HEARD_SLIDE)) SKS(3, 1.0f);
    if (!skate_on() || g_paused || bigo_run_paused(&g_bigo)) return;
    if (k->grind) { if (now - g_skv.grind_ms > 128u) { g_skv.grind_ms = now; SKS(2, 0.35f + 0.65f * clamp01f(v)); } }
    else if (k->slide) { if (now - g_skv.grind_ms > 120u) { g_skv.grind_ms = now; SKS(3, 0.25f + 0.55f * clamp01f(v)); SKS(1, 0.9f * clamp01f(v)); } }
    else if (!k->air && v > 0.05f && now - g_skv.roll_ms > 148u) { g_skv.roll_ms = now; SKS(k->ground == SKATE_ON_HARD ? 0 : 1, (k->ground == SKATE_ON_SAND ? 0.4f : 1.0f) * clamp01f(0.15f + v * 0.85f)); }
    #undef SKS
}

/* ---- and says ------------------------------------------------------------------------------------------------------------------------------------------------------- */
static void skate_hud(const PlayerState *p, int touch) {
    const BigoSkate *k = &g_bigo.skate; if (p->state != STATE_ALIVE || bigo_run_paused(&g_bigo) || g_tape.on) return;
    if (!skate_on()) {      /* it is there from the first morning: until you have been on it, it says so */
        const BigoCozy *c = &g_bigo.cozy; if (touch || (k->did & 1) || k->on_ms || c->asleep_ms || c->line || c->work || p->in_vehicle || p->swims || SDL_GetTicks() - g_bigo.start_ms < 5000u || g_bigo.isles.a || g_bigo.isles.b) return;
        const CovHint h = { pad_menu_kind() ? pad_sign(10) : "H", skate_word(5) }; gh_begin(); cov_hints(&h, 1, 132.0f); gh_end(); return;
    }
    char b[200]; float fade; const int how = bigo_skate_says(k, SDL_GetTicks(), b, (int)sizeof b, &fade); gh_begin();
    if (how) { const float z = gh_fit(b, how == 2 ? 3.0f : 2.6f, 760), w = gh_text_w(b, z); gh_rect(640 - w * 0.5f - 14, 592, w + 28, 38, 0.06f, 0.05f, 0.04f, 0.50f * fade); gh_text(b, 640 - w * 0.5f, 604, z, how == 3 ? 0.95f : how == 2 ? 1.0f : 0.98f, how == 3 ? 0.45f : how == 2 ? 0.80f : 0.95f, how == 3 ? 0.35f : how == 2 ? 0.38f : 0.88f); }
    if (!touch) {      /* what you have not done yet, and how to get off it */
        const int pad = pad_menu_kind() != 0; CovHint h[3]; int n = 0;
        if (!(k->did & 1)) h[n++] = (CovHint){ pad ? "STICK" : "W", skate_hint(0) }; else if (!(k->did & 32)) h[n++] = (CovHint){ pad ? pad_sign(2) : "CLICK", skate_hint(5) }; else if (!(k->did & 2)) h[n++] = (CovHint){ pad ? pad_sign(0) : "SPACE", skate_hint(1) }; else if (!(k->did & 4)) h[n++] = (CovHint){ pad ? pad_sign(0) : "SPACE", skate_hint(2) }; else if (!(k->did & 8)) h[n++] = (CovHint){ pad ? "STICK" : "A D", skate_hint(3) }; else if (!(k->did & 64)) h[n++] = (CovHint){ pad ? "STICK" : "A D", skate_hint(6) }; else if (!(k->did & 16)) h[n++] = (CovHint){ pad ? "STICK" : "S + A D", skate_hint(4) };
        if (n) { h[n++] = (CovHint){ pad ? pad_sign(10) : "H", "STEP OFF" }; cov_hints(h, n, g_bigo.isles.at && SDL_GetTicks() - g_bigo.isles.at_ms < 3500u ? 505.0f : 560.0f); }
    }
    gh_end();
}

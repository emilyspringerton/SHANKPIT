/* apps/lobby/src/cover_view.h -- behind cover, and climbing, as you see it: the camera over your shoulder, the sights, the prompts, the sounds.
 * Included once, by main.c, before its third-person camera (which asks cover_view_mix). What happens is packages/simulation/cover.c; every number is
 * PARENA cover_rules.prn. docs2/specs/COVER_AND_CLIMBING.md.
 *
 * Whatever view you play in, cover is over the shoulder: the camera swings out behind you as your back hits the wall, on the side you can lean out of,
 * comes in close when you aim, and goes back into your eyes (or to where the wheel had it) when you leave. */
int cover_view_back_cu(int); int cover_view_side_cu(int); int cover_view_up_cu(int, int); int cover_view_fov(int); int cover_view_ms(void);
int run_ms(void); int run_again_pct(void); int run_thumb_ms(void); int run_view_fov(void); int run_view_low_cu(void);
int phys_solid_ray(const float o[3], const float d[3], float *t, float n[3]);

static struct { float on, aim, climb, side, up, run, stride; int fp, forced, base_tp, took, overs, ups, left_it, known, seen; unsigned near_ms, taught_ms; } g_cov = { .side = 1.0f };

static float cov_ease(float t) { return t * t * (3.0f - 2.0f * t); }
/* the over-the-shoulder camera is there, or on its way */
static int cover_view_on(void) { return g_cov.on > 0.0f; }
static int cover_view_fov_now(int usual) { return g_cov.aim > 0.5f && g_cov.on > 0.5f && usual > 50 ? cover_view_fov(1) : usual > 50 ? usual + (int)((float)(run_view_fov() - 75) * g_cov.run + 0.5f) : usual; }
/* flat out: the head goes down, and from side to side with your feet */
static float run_view_low(void) { return g_cov.run * ((float)run_view_low_cu() * 0.01f + 0.16f * fabsf(sinf(g_cov.stride))); }
/* your body is not in the way of your own eyes, on the way back into them */
static int cover_view_hides_you(void) { return g_cov.on > 0.0f && g_cov.fp && g_cov.on < 0.42f; }

/* once a frame, before the camera is placed */
static void cover_view_frame(const PlayerState *p, float yaw, float dt) {
    const CoverState *c = &p->cover; float k = dt * 1000.0f / (float)cover_view_ms();
    g_cov.run += ((c->running && p->state == STATE_ALIVE && !p->in_vehicle ? 1.0f : 0.0f) - g_cov.run) * fminf(1.0f, dt * 9.0f); if (g_cov.run < 0.004f) g_cov.run = 0.0f;
    if (p->on_ground) g_cov.stride += dt * 11.0f; if (g_cov.stride > 628.3185f) g_cov.stride -= 628.3185f;
    int on = (c->on || c->climb) && p->state == STATE_ALIVE && !p->in_vehicle;
    g_cov.on += on ? k : -k; g_cov.on = g_cov.on < 0 ? 0 : g_cov.on > 1 ? 1 : g_cov.on;
    if (g_cov.on <= 0.0f) { g_cov.aim = g_cov.climb = g_cov.up = 0; return; }
    k = fminf(1.0f, dt * 11.0f);
    g_cov.aim += ((c->on && c->shot == 2 ? 1.0f : 0.0f) - g_cov.aim) * k; g_cov.climb += ((c->climb ? 1.0f : 0.0f) - g_cov.climb) * k;
    if (c->on) {
        float a = yaw * 0.0174533f, rx = c->nz, rz = -c->nx, same = cosf(a) * rx - sinf(a) * rz >= 0.0f ? 1.0f : -1.0f, look = -sinf(a) * rx - cosf(a) * rz;      /* its right end is on the right of the picture, or, looking away from it, on the left */
        float want = c->way == 1 || c->way == -1 ? (float)c->way * same : look * same > 0.2f ? 1.0f : look * same < -0.2f ? -1.0f : g_cov.side >= 0 ? 1.0f : -1.0f;
        g_cov.side += (want - g_cov.side) * fminf(1.0f, dt * 7.0f);
        g_cov.up = c->kind == 1 ? c->top - p->y : 0.0f;
    }
}
static void cov_clip(const float a[3], float b[3]) {      /* from a to b, stopping short of whatever is in between */
    float d[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, n[3], t, l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    if (l < 0.01f || !phys_solid_ray(a, d, &t, n)) return;
    t -= 0.40f / l; if (t < 0.04f) t = 0.04f;
    for (int i = 0; i < 3; i++) b[i] = a[i] + d[i] * t;
}
/* where the camera is, from p's feet: mixed into (x, y, z), which is where it would be anyway */
static void cover_view_mix(const PlayerState *p, float yaw, float pitch, float *x, float *y, float *z) {
    if (g_cov.on <= 0.0f) return;
    const CoverState *c = &p->cover; int kind = c->on ? c->kind : 2; float A = g_cov.aim, C = g_cov.climb;
#define COV(f) (((float)(f(0)) * (1 - A) + (float)(f(1)) * A) * (1 - C) + (float)(f(2)) * C)
    const float near_ = 0.01f / HUMANOID_PHI, back_ = 0.0086f;      /* (these were for a body 7 tall. Not all the way in: what he hides behind is as big as it was, and the camera looks over it down to him) */
    float back = COV(cover_view_back_cu) * back_, side = COV(cover_view_side_cu) * near_ * g_cov.side;
#undef COV
    float up = (((float)cover_view_up_cu(0, kind) * (1 - A) + (float)cover_view_up_cu(1, kind) * A) * (1 - C) + (float)cover_view_up_cu(2, kind) * C) * near_;
    if (up < g_cov.up + 0.7f) up = g_cov.up + 0.7f;                    /* over what you hide behind */
    float a = yaw * 0.0174533f, b = pitch * 0.0174533f, f[3] = { -sinf(a) * cosf(b), sinf(b), -cosf(a) * cosf(b) };
    float o[3] = { p->x, p->y + up, p->z }, s[3], e[3];
    s[0] = o[0] + cosf(a) * side + c->gun[0] * 0.55f; s[1] = o[1]; s[2] = o[2] - sinf(a) * side + c->gun[2] * 0.55f; cov_clip(o, s);
    for (int i = 0; i < 3; i++) e[i] = s[i] - f[i] * back;
    cov_clip(s, e);
    float k = cov_ease(g_cov.on);
    *x += (e[0] - p->x - *x) * k; *y += (e[1] - p->y - *y) * k; *z += (e[2] - p->z - *z) * k;
}
/* what the trigger would send its shots from: the crosshair is on what they hit */
static void cover_view_eye(const PlayerState *p, float at[3]) {
    int out = p->cover.on == COVER_HELD && !p->cover.outward && p->cover.way;
    at[0] = p->x + (out ? p->cover.reach[0] : 0.0f); at[1] = p->y + EYE_HEIGHT + (out ? p->cover.reach[1] : 0.0f); at[2] = p->z + (out ? p->cover.reach[2] : 0.0f);
}

/* ---- sounds ------------------------------------------------------------------------------------------------------------------------------------------ */
static void cover_heard(const PlayerState *p, float yaw) {
    const CoverState *c = &p->cover; float a = yaw * 0.0174533f; unsigned now = SDL_GetTicks();
#define COV_SAY(field, kind, gain) if (c->field != g_cov.field) { if (g_cov.known && c->field > g_cov.field) audio_play_cover(kind, gain, p->x, p->y, p->z, p->x, p->y, p->z, a); g_cov.field = c->field; }
    COV_SAY(took, 0, 0.75f) COV_SAY(left_it, 1, 0.5f) COV_SAY(overs, 2, 0.7f) COV_SAY(ups, 3, 0.7f)
#undef COV_SAY
    g_cov.known = 1;
    if (c->on == COVER_HELD) { g_cov.seen++; g_cov.taught_ms = now; }
    if (!c->on && !c->climb && (c->near_kind || c->near_climb)) { if (!g_cov.near_ms) g_cov.near_ms = now ? now : 1u; } else g_cov.near_ms = 0;
}

/* ---- on the screen ----------------------------------------------------------------------------------------------------------------------------------- */
static const char *cover_key_name(void) {
    if (pad_menu_kind()) return pad_sign(9);
    int key = kb_host_get(KB_COVER, 1); const char *s = key ? SDL_GetScancodeName((SDL_Scancode)kb_key_scan(key)) : ""; return s && s[0] ? s : "C";
}
/* the button for it on glass, and the prompt everywhere: a shield with the way in, or the way out */
#define COV_BTN_X 850.0f
#define COV_BTN_Y 430.0f
#define COV_BTN_R 40.0f
static int cover_button_there(const PlayerState *p) { return p->state == STATE_ALIVE && !p->in_vehicle && (p->cover.on == COVER_HELD || (g_cov.near_ms && p->cover.near_kind)); }
static int cover_button_at(const PlayerState *p, float x, float y) {
    float dx = x - COV_BTN_X, dy = y - COV_BTN_Y, r = COV_BTN_R + 12.0f; return cover_button_there(p) && dx * dx + dy * dy < r * r;
}
static void cov_ring(float x, float y, float r, float from, float to, float red, float g, float b, float a) {
    glColor4f(red, g, b, a); glBegin(GL_LINE_STRIP); for (int i = 0; i <= 20; i++) { float t = from + (to - from) * (float)i / 20.0f; glVertex2f(x + cosf(t) * r, y + sinf(t) * r); } glEnd();
}
/* the sights, behind cover. 1: drawn, the usual ones stay out */
static int cover_sights(const PlayerState *p) {
    const CoverState *c = &p->cover; const float x = 640, y = 360;
    if (c->climb) return 1;
    if (c->on != COVER_HELD || c->outward) return 0;
    glPushAttrib(GL_ENABLE_BIT | GL_LINE_BIT | GL_COLOR_BUFFER_BIT); glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glLineWidth(2.0f);
    if (!c->way) {      /* no shot from here */
        glColor4f(1.0f, 0.25f, 0.2f, 0.85f); glBegin(GL_LINES); glVertex2f(x - 7, y - 7); glVertex2f(x + 7, y + 7); glVertex2f(x - 7, y + 7); glVertex2f(x + 7, y - 7); glEnd();
    } else {
        float out = c->out, r = 26.0f - 15.0f * out, a = 0.55f + 0.40f * out;                /* wide, for a blind shot; it closes as you come out */
        glColor4f(1, 1, 1, a); glBegin(GL_LINES);
        for (int i = 0; i < 4; i++) { float t = (float)i * 1.5707963f, dx = cosf(t), dy = sinf(t); glVertex2f(x + dx * r, y + dy * r); glVertex2f(x + dx * (r + 7), y + dy * (r + 7)); }
        glEnd();
        if (out > 0.5f) { glPointSize(3.0f); glBegin(GL_POINTS); glVertex2f(x, y); glEnd(); }
        else {      /* the way you would come out */
            float w = c->way == 2 ? 1.5707963f : c->way * (g_cov.side * (float)c->way >= 0 ? 1 : -1) > 0 ? 0.0f : 3.1415927f; cov_ring(x, y, r + 14.0f, w - 0.5f, w + 0.5f, 1.0f, 0.62f, 0.2f, 0.9f);
        }
    }
    glPopAttrib();
    return 1;
}
/* keys and what they do, in one row under the sights */
typedef struct { const char *key, *say; } CovHint;
static void cov_hints(const CovHint *h, int n, float y) {
    float w = 0, x; for (int i = 0; i < n; i++) w += gh_text_w(h[i].key, 1.6f) + gh_text_w(h[i].say, 1.6f) + 34.0f;
    x = 640.0f - w * 0.5f; gh_rect(x - 4.0f, y - 7.0f, w, 26.0f, 0, 0, 0, 0.55f);
    for (int i = 0; i < n; i++) {
        float kw = gh_text_w(h[i].key, 1.6f) + 10.0f; gh_rect(x, y - 4.0f, kw, 20.0f, 0.95f, 0.75f, 0.30f, 0.92f);
        gh_text(h[i].key, x + 5.0f, y + 1.0f, 1.6f, 0.05f, 0.05f, 0.05f); gh_text(h[i].say, x + kw + 6.0f, y + 1.0f, 1.6f, 1.0f, 1.0f, 1.0f); x += kw + 24.0f + gh_text_w(h[i].say, 1.6f);
    }
}
/* what is left of your breath, under the sights, while there is not all of it */
static void run_breath(const PlayerState *p) {
    const CoverState *c = &p->cover; if (c->spent < 0.02f || c->on || c->climb) return;
    const float w = 132.0f, x = 640.0f - w * 0.5f, y = 322.0f; int out = !c->running && c->spent * 100.0f > (float)(100 - run_again_pct());
    gh_rect(x - 2, y - 2, w + 4, 8, 0, 0, 0, 0.45f); if (out) gh_rect(x, y, w * (1.0f - c->spent), 4, 1.0f, 0.35f, 0.25f, 0.9f); else gh_rect(x, y, w * (1.0f - c->spent), 4, 1.0f, 1.0f, 1.0f, c->running ? 0.95f : 0.55f);
}
static const char *run_key_name(void) { int key = kb_host_get(KB_BOOST, 1); const char *s = key ? SDL_GetScancodeName((SDL_Scancode)kb_key_scan(key)) : ""; return !s || !s[0] || strstr(s, "Shift") ? "SHIFT" : s; }
/* hot: somebody is after you: then what there is to hide behind is always worth a word; otherwise only till you know */
static void cover_hud(const PlayerState *p, int hot, int touch, int held_key) {
    const CoverState *c = &p->cover; unsigned now = SDL_GetTicks(); if (p->state != STATE_ALIVE || p->in_vehicle) return;
    int novice = c->took < 4 && !(g_bigo_active && g_bigo.campus.on && (g_bigo.campus.shop || g_bigo.campus.gold_at || g_bigo.campus.riding)) /* (there is something else to press here) */, waited = g_cov.near_ms && now - g_cov.near_ms > (hot ? 120u : 450u);
    gh_begin(); run_breath(p);
    if (!touch) {
        const float row = p->current_weapon == WPN_KNIFE || p->current_weapon == WPN_HAMMER ? 156.0f : 212.0f; CovHint h[3]; int n = 0;
        if (c->on == COVER_HELD && c->took <= 5 && !c->outward) {
            if (!c->way) h[n++] = (CovHint){ "A D", "GO TO ITS END" }; else { h[n++] = (CovHint){ "RIGHT MOUSE", "LEAN OUT" }; if (p->current_weapon != WPN_BOW) h[n++] = (CovHint){ "LEFT MOUSE", "BLIND FIRE" }; }
            if (c->kind == 1) h[n++] = (CovHint){ "SPACE", "OVER IT" };
        } else if (!c->on && waited && c->near_kind && (hot || novice)) h[n++] = (CovHint){ cover_key_name(), "TAKE COVER" };
        else if (!c->on && waited && c->near_climb && c->overs + c->ups < 4) h[n++] = (CovHint){ "SPACE", c->near_climb == 1 ? "OVER IT" : "CLIMB" };
        else if (!c->on && hot && c->runs < 3 && p->on_ground && !c->running && p->vx * p->vx + p->vz * p->vz > 0.2f) h[n++] = (CovHint){ run_key_name(), "RUN" };
        if (n) cov_hints(h, n, row);
    } else if (cover_button_there(p)) {
        const float x = COV_BTN_X, y = COV_BTN_Y, r = COV_BTN_R; float k = held_key == 'c' ? 0.55f : c->on ? 0.42f : 0.26f;
        glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND);
        glColor4f(c->on ? 1.0f : 0.95f, 0.75f, 0.3f, k); glBegin(GL_TRIANGLE_FAN); glVertex2f(x, y); for (int i = 0; i <= 28; i++) { float t = (float)i * 6.2831853f / 28.0f; glVertex2f(x + cosf(t) * r, y + sinf(t) * r); } glEnd();
        glLineWidth(3.0f); glColor4f(1, 1, 1, 0.92f);                      /* somebody down behind a wall */
        glBegin(GL_LINES); glVertex2f(x + 4, y - 15); glVertex2f(x + 4, y + 12); glVertex2f(x + 16, y - 15); glVertex2f(x + 16, y + 12); glVertex2f(x + 4, y + 12); glVertex2f(x + 16, y + 12);
        if (!c->on) { glVertex2f(x - 24, y - 2); glVertex2f(x - 6, y - 2); glVertex2f(x - 13, y + 5); glVertex2f(x - 6, y - 2); glVertex2f(x - 13, y - 9); glVertex2f(x - 6, y - 2); }
        else { glVertex2f(x - 4, y - 2); glVertex2f(x - 22, y - 2); glVertex2f(x - 15, y + 5); glVertex2f(x - 22, y - 2); glVertex2f(x - 15, y - 9); glVertex2f(x - 22, y - 2); }
        glEnd();
        if (novice) gh_text_c(c->on ? "LET GO" : "TAKE COVER", x, y - r - 16.0f, 1.5f, 1.0f, 0.9f, 0.6f);
    }
    gh_end();
}

/* sword_client.h -- the sword on the screen and in the ears (packages/simulation/sword.h fights it). Included once, by main.c.
 *
 * Your own blade, everybody else's, the air it cuts, sparks and blood, the SWING TIMER under the crosshair and the four sides
 * round it. The poses are the simulation's (sword_pose.h), so what is drawn is what hits. A recording and a networked player
 * bring one byte of theirs (SwordState.seen): sword_follow plays the rest from it. */
#ifndef SHANKPIT_SWORD_CLIENT_H
#define SHANKPIT_SWORD_CLIENT_H

/* ---- the drawing --------------------------------------------------------------------------------------------------------------- */
/* the model's +z along the blade, its edge (-y) along `edge`, its guard at o */
static void sword_frame(const float o[3], const float z[3], const float edge[3], float s) {
    float y[3] = { -edge[0], -edge[1], -edge[2] }, x[3], d = y[0] * z[0] + y[1] * z[1] + y[2] * z[2], l;
    for (int i = 0; i < 3; i++) y[i] -= z[i] * d;
    l = sqrtf(y[0] * y[0] + y[1] * y[1] + y[2] * y[2]);
    if (l < 0.05f) { y[0] = -z[1]; y[1] = z[0]; y[2] = 0; l = sqrtf(y[0] * y[0] + y[1] * y[1]); if (l < 0.05f) { y[0] = 1; l = 1; } }
    for (int i = 0; i < 3; i++) y[i] /= l;
    x[0] = y[1] * z[2] - y[2] * z[1]; x[1] = y[2] * z[0] - y[0] * z[2]; x[2] = y[0] * z[1] - y[1] * z[0];
    float m[16] = { x[0] * s, x[1] * s, x[2] * s, 0, y[0] * s, y[1] * s, y[2] * s, 0, z[0] * s, z[1] * s, z[2] * s, 0, o[0], o[1], o[2], 1 };
    glMultMatrixf(m);
}
typedef struct { float r[3], u[3], f[3]; } SwordAxes;            /* right, up and forward of whoever holds it, in the matrix as it stands */
static void sword_turned(const SwordAxes *a, const float v[3], float o[3]) { for (int i = 0; i < 3; i++) o[i] = a->r[i] * v[0] + a->u[i] * v[1] + a->f[i] * v[2]; }
/* where the hands are and which way the blade goes. `hold`: how far from the shoulders the guard is held */
static void sword_at(const SwordAxes *a, const float base[3], const SwordPose *q, float hold, float push, float o[3], float d[3], float e[3]) {
    float v[3];
    sword_blade_dir(q, v); sword_turned(a, v, d); sword_turned(a, q->edge, e);
    for (int i = 0; i < 3; i++) o[i] = base[i] + d[i] * hold + a->f[i] * q->in * push;
}
/* the air behind a cut: the way the blade came, brightest where it is */
static void sword_trail(const SwordAxes *a, const float base[3], const SwordState *w, float hold, float push, float r0, float r1) {
    if (w->phase != SWORD_CUT || w->len < 1) return;
    float f1 = ((float)w->t) / (float)w->len, gold = w->grade == 2 ? 1.0f : 0.0f, lit[3], own = w->legend ? 1.0f : 0.0f;
    bigo_blade_rgb(w->legend, &lit[0], &lit[1], &lit[2]);
    r1 = r0 + (r1 - r0) * (1.0f + ((float)legend_reach_pct(w->legend, w->grade) * 0.01f - 1.0f) * 1.25f);      /* MIKAZUKI's crescent */
    if (f1 > 1) f1 = 1;
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT | GL_LIGHTING_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_ALPHA_TEST); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE); glDepthMask(GL_FALSE); glShadeModel(GL_SMOOTH);
    glBegin(GL_TRIANGLE_STRIP);
    for (int k = 0; k <= 14; k++) {
        float f = f1 - (float)k * 0.026f, o[3], d[3], e[3], c = 1.0f - (float)k / 14.0f;
        SwordPose q;
        if (f < 0) break;
        sword_cut_pose(w->side, f, &q); sword_at(a, base, &q, hold, push, o, d, e);
        c = c * c * sinf(3.14159f * (0.12f + 0.88f * f1) * 0.96f);
        glColor4f(own ? lit[0] : 0.55f + 0.45f * gold, own ? lit[1] : 0.75f + 0.05f * gold, own ? lit[2] : 1.0f - 0.75f * gold, 0.0f); glVertex3f(o[0] + d[0] * r0, o[1] + d[1] * r0, o[2] + d[2] * r0);
        glColor4f(own ? lit[0] : 0.85f + 0.15f * gold, own ? lit[1] : 0.93f - 0.05f * gold, own ? lit[2] : 1.0f - 0.55f * gold, (own ? 0.95f : 0.75f) * c); glVertex3f(o[0] + d[0] * r1, o[1] + d[1] * r1, o[2] + d[2] * r1);
    }
    glEnd();
    glPopAttrib();
}
/* yours, in the first person: the matrix is the eye's (-z forward). bob and dip as every weapon has them */
static void sword_view_draw(const PlayerState *p, float bob, float dash) {
    static const SwordAxes eye = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, -1 } };
    const SwordState *w = &p->sword;
    SwordPose q; sword_pose(w, 0, &q);
    float f = w->len > 0 ? (float)w->t / (float)w->len : 1.0f, rest = 0, o[3], d[3], e[3];
    if (f > 1) f = 1;
    if (w->phase == SWORD_REST) rest = 1; else if (w->phase == SWORD_WIND) rest = (1 - f) * (1 - f); else if (w->phase == SWORD_RECOVER) rest = f * f; else if (w->phase == SWORD_REEL) rest = 0.7f;
    if (w->phase == SWORD_READY) { q.yaw += 0.012f * sinf((float)w->t * 0.31f); q.pitch += 0.010f * sinf((float)w->t * 0.43f); }
    if (dash > 0) { q.yaw = 0.05f; q.pitch = 0.10f; q.in = 1.0f; q.edge[0] = 0; q.edge[1] = -1; q.edge[2] = 0; rest = 0; }
    float base[3] = { 0.10f + 0.36f * rest, -0.60f - 0.32f * rest + bob * 0.4f, -0.80f - 0.06f * rest + bob * 0.3f };
    if (w->phase == SWORD_CUT && w->side <= SWORD_RIGHT) base[1] += 0.26f * sinf(3.14159f * f);      /* across the picture, not along the bottom of it */
    if (rest > 0) { q.yaw -= 0.45f * rest; q.pitch += 0.16f * rest; }
    sword_at(&eye, base, &q, 0.42f, 0.30f, o, d, e);
    if (o[2] > -0.42f) o[2] = -0.42f - (o[2] + 0.42f) * 0.25f;       /* wound up, the hands stay where you can see them */
    InkGunPose g = gun_pose(0.0f);
    g.hands = 2; g.legend = w->legend;
    {   /* the arms come up from under the picture, whichever way the hands have gone */
        static const float from[2][3] = { { 0.62f, -1.25f, 0.10f }, { -0.42f, -1.30f, 0.10f } };
        for (int i = 0; i < 2; i++) { float h[3], back = i ? 0.50f : 0.17f; for (int k = 0; k < 3; k++) h[k] = o[k] - d[k] * back; ink_gun_arm(h, from[i], 0.42f, g.light); }
    }
    glPushMatrix(); sword_frame(o, d, e, 0.66f); ink_gun_draw(WPN_KATANA, &g); glPopMatrix();
    sword_trail(&eye, base, w, 0.42f, 0.30f, 0.45f, 1.56f);
}
/* somebody else's. The matrix is their body's: feet at the origin, +z forward, so their right is -x. up: how high their shoulders are.
 * grip gets where the guard is, for whoever draws arms to it */
static void sword_body_axes(float pitch_deg, SwordAxes *a) {
    float b = pitch_deg * 0.0174533f, s = sinf(b), c = cosf(b);
    *a = (SwordAxes){ { -1, 0, 0 }, { 0, c, -s }, { 0, s, c } };
}
static void sword_body_grip(const PlayerState *p, float up, float o[3], float d[3], float e[3]) {
    SwordAxes a; SwordPose q; const float base[3] = { 0, up, 0.25f };
    sword_body_axes(clamp_pitch_deg(p->pitch), &a); sword_pose(&p->sword, 0, &q);
    sword_at(&a, base, &q, 1.35f, 0.55f, o, d, e);
}
static void sword_body_draw(const PlayerState *p, float up) {
    float o[3], d[3], e[3]; const float base[3] = { 0, up, 0.25f };
    SwordAxes a;
    sword_body_axes(clamp_pitch_deg(p->pitch), &a);
    sword_body_grip(p, up, o, d, e);
    InkGunPose g = gun_pose(0.0f); g.legend = p->sword.legend;
    glPushMatrix(); sword_frame(o, d, e, 1.18f); ink_gun_draw(WPN_KATANA, &g); glPopMatrix();
    sword_trail(&a, base, &p->sword, 1.35f, 0.55f, 0.9f, 2.8f);
}

/* ---- what flies off it ------------------------------------------------------------------------------------------------------------ */
#define SWORD_BITS 160
static struct { float x, y, z, vx, vy, vz, s; unsigned t0, ms; unsigned char blood; } g_sword_bits[SWORD_BITS];
static struct { float x, y, z, dx, dy, dz; unsigned t0; int gold; } g_sword_marks[12];
static unsigned g_sword_bit_n, g_sword_mark_n, g_sword_said_ms;
static int g_sword_said;                                         /* what the timer says: 1 GOOD, 2 PERFECT, 3 PARRY, 4 GUARD BROKEN, 5 GUARDED */
static float sword_rnd(void) { static unsigned r = 77u; r = r * 1664525u + 1013904223u; return (float)(r >> 8 & 0xffff) / 32768.0f - 1.0f; }
static void sword_spray(float x, float y, float z, float dx, float dy, float dz, int n, int blood, float speed) {
    for (int i = 0; i < n; i++) {
        int k = (int)(g_sword_bit_n++ % SWORD_BITS);
        float v = speed * (0.4f + 0.6f * fabsf(sword_rnd()));
        g_sword_bits[k].x = x; g_sword_bits[k].y = y; g_sword_bits[k].z = z;
        g_sword_bits[k].vx = dx * v + sword_rnd() * speed * 0.45f; g_sword_bits[k].vy = dy * v + (0.35f + sword_rnd()) * speed * 0.35f; g_sword_bits[k].vz = dz * v + sword_rnd() * speed * 0.45f;
        g_sword_bits[k].s = (blood ? 0.10f : 0.05f) * (0.6f + fabsf(sword_rnd())); g_sword_bits[k].blood = (unsigned char)blood;
        g_sword_bits[k].t0 = SDL_GetTicks(); g_sword_bits[k].ms = blood ? 520u : 330u;
    }
}
/* what the simulation says happened since last asked, and every swing there is to hear (an AI's, a recording's, a stranger's) */
static void sword_heard(void) {
    static unsigned at; static unsigned char was[MAX_CLIENTS];
    const PlayerState *me = &local_state.players[lobby_cv_pid()];
    float ly = cam_yaw * 0.0174533f;
    if (g_sword.ev_n - at > SWORD_EVENTS) at = g_sword.ev_n - SWORD_EVENTS;
    for (; at != g_sword.ev_n; at++) {
        const SwordEvent *e = &g_sword.ev[at % SWORD_EVENTS];
        int mine = e->by == me->id;
        #define SAY(k, g) audio_play_sword(k, g, e->x, e->y, e->z, me->x, me->y, me->z, ly)
        switch (e->kind) {
        case SWORD_EV_SWING: if (mine && e->damage) { SAY(5, e->damage == 2 ? 0.9f : 0.45f); g_sword_said = e->damage; g_sword_said_ms = SDL_GetTicks(); } break;   /* on the beat */
        case SWORD_EV_FLESH: {
            int m = (int)(g_sword_mark_n++ % 12u);
            SAY(1, 1.0f); sword_spray(e->x, e->y, e->z, e->dx, e->dy, e->dz, e->damage > 90 ? 16 : 9, 1, 9.0f);
            g_sword_marks[m].x = e->x; g_sword_marks[m].y = e->y; g_sword_marks[m].z = e->z; g_sword_marks[m].dx = e->dx; g_sword_marks[m].dy = e->dy; g_sword_marks[m].dz = e->dz;
            g_sword_marks[m].t0 = SDL_GetTicks(); g_sword_marks[m].gold = mine && me->sword.grade == 2;
            break; }
        case SWORD_EV_GUARDED: case SWORD_EV_PARRY:
            SAY(e->kind == SWORD_EV_PARRY ? 3 : 2, 1.0f); sword_spray(e->x, e->y, e->z, -e->dx, 0.3f, -e->dz, e->kind == SWORD_EV_PARRY ? 26 : 12, 0, 15.0f);
            if (e->on == me->id) { g_sword_said = e->kind == SWORD_EV_PARRY ? 3 : 5; g_sword_said_ms = SDL_GetTicks(); }
            break;
        case SWORD_EV_WALL: SAY(4, e->damage ? 0.9f : 0.4f); sword_spray(e->x, e->y, e->z, e->dx, e->dy, e->dz, e->damage ? 10 : 6, 0, 11.0f); break;   /* damage: it stopped there */
        case SWORD_EV_BROKEN: SAY(6, 1.0f); if (e->on == me->id) { g_sword_said = 4; g_sword_said_ms = SDL_GetTicks(); } break;
        case SWORD_EV_KEPT: SAY(2, 0.7f); sword_spray(e->x, e->y, e->z, 0, 0.4f, 0, 6, 0, 9.0f); break;
        default: break;
        }
        #undef SAY
    }
    for (int i = 0; i < MAX_CLIENTS; i++) {
        const PlayerState *p = &local_state.players[i];
        unsigned char now = (unsigned char)(p->active && p->current_weapon == WPN_KATANA && p->state != STATE_DEAD && p->sword.phase == SWORD_CUT ? 1 + (p->sword.cuts & 63) : 0);
        if (now && now != was[i]) audio_play_sword(0, i == me->id ? 0.8f : 1.0f, p->x, p->y + 4.0f, p->z, me->x, me->y, me->z, ly);
        was[i] = now;
    }
}
/* the ones whose sword is not worked out here: play their byte on */
static void sword_follow(int not_me) {
    static unsigned last; unsigned now = SDL_GetTicks(); static float owed;
    owed += (float)(now - last) / (float)SWORD_TICK_MS; last = now;
    if (owed > 8) owed = 8;
    int n = (int)owed; owed -= (float)n;
    for (int i = 0; i < MAX_CLIENTS; i++) {
        SwordState *w = &local_state.players[i].sword;
        if (i == not_me || !local_state.players[i].active) continue;
        sword_unpack(w, w->seen); w->npc = witness_ai_role_for_player(i) == WITNESS_AI_ROLE_THE_MEN;   /* he stands as his kind stand */
        for (int k = 0; k < n && (w->len <= 0 || w->t < w->len); k++) w->t++;
    }
}
/* the world's own matrix */
static void sword_fx_draw(void) {
    unsigned now = SDL_GetTicks(); int any = 0;
    for (int i = 0; i < SWORD_BITS && !any; i++) any = g_sword_bits[i].ms && now - g_sword_bits[i].t0 < g_sword_bits[i].ms;
    for (int i = 0; i < 12 && !any; i++) any = g_sword_marks[i].t0 && now - g_sword_marks[i].t0 < 150u;
    if (!any) return;
    float mv[16]; glGetFloatv(GL_MODELVIEW_MATRIX, mv);
    const float rx = mv[0], ry = mv[4], rz = mv[8], ux = mv[1], uy = mv[5], uz = mv[9];
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glDisable(GL_ALPHA_TEST); glDepthMask(GL_FALSE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_QUADS);
    for (int i = 0; i < SWORD_BITS; i++) {
        unsigned age = now - g_sword_bits[i].t0;
        if (!g_sword_bits[i].ms || age >= g_sword_bits[i].ms) continue;
        float t = (float)age * 0.001f, k = 1.0f - (float)age / (float)g_sword_bits[i].ms, s = g_sword_bits[i].s * (g_sword_bits[i].blood ? 1.0f : 0.5f + 0.5f * k), x = g_sword_bits[i].x + g_sword_bits[i].vx * t, y = g_sword_bits[i].y + g_sword_bits[i].vy * t - 11.0f * t * t, z = g_sword_bits[i].z + g_sword_bits[i].vz * t;
        if (g_sword_bits[i].blood) glColor4f(0.42f, 0.03f, 0.03f, 0.9f * (k > 0.4f ? 1.0f : k * 2.5f)); else glColor4f(1.0f, 0.70f + 0.25f * k, 0.25f + 0.5f * k, k);
        glVertex3f(x - (rx + ux) * s, y - (ry + uy) * s, z - (rz + uz) * s); glVertex3f(x + (rx - ux) * s, y + (ry - uy) * s, z + (rz - uz) * s);
        glVertex3f(x + (rx + ux) * s, y + (ry + uy) * s, z + (rz + uz) * s); glVertex3f(x - (rx - ux) * s, y - (ry - uy) * s, z - (rz - uz) * s);
    }
    glEnd();
    glBlendFunc(GL_SRC_ALPHA, GL_ONE); glDisable(GL_DEPTH_TEST);
    glBegin(GL_TRIANGLES);
    for (int i = 0; i < 12; i++) {                               /* the cut itself: a stroke of light across them */
        unsigned age = now - g_sword_marks[i].t0;
        if (!g_sword_marks[i].t0 || age >= 150u) continue;
        float k = 1.0f - (float)age / 150.0f, l = 2.1f, *m = &g_sword_marks[i].x, dx = g_sword_marks[i].dx, dy = g_sword_marks[i].dy, dz = g_sword_marks[i].dz, w = 0.11f * k;
        float a = dx * rx + dy * ry + dz * rz, b = dx * ux + dy * uy + dz * uz, n = sqrtf(a * a + b * b); if (n < 0.05f) { a = 1; b = 0; n = 1; } a /= n; b /= n;
        float sx = rx * a + ux * b, sy = ry * a + uy * b, sz = rz * a + uz * b, tx = (-rx * b + ux * a) * w, ty = (-ry * b + uy * a) * w, tz = (-rz * b + uz * a) * w;
        glColor4f(1.0f, g_sword_marks[i].gold ? 0.85f : 1.0f, g_sword_marks[i].gold ? 0.45f : 1.0f, k);
        glVertex3f(m[0] - sx * l, m[1] - sy * l, m[2] - sz * l); glVertex3f(m[0] + tx, m[1] + ty, m[2] + tz); glVertex3f(m[0] - tx, m[1] - ty, m[2] - tz);
        glVertex3f(m[0] + sx * l, m[1] + sy * l, m[2] + sz * l); glVertex3f(m[0] + tx, m[1] + ty, m[2] + tz); glVertex3f(m[0] - tx, m[1] - ty, m[2] - tz);
    }
    glEnd();
    glPopAttrib();
}

/* ---- the swing timer and the sides, 1280 x 720 with y up ----------------------------------------------------------------------------- */
static void sword_quad(float x0, float y0, float x1, float y1, float r, float g, float b, float a) { glColor4f(r, g, b, a); glRectf(x0, y0, x1, y1); }
/* a chevron on a side of the crosshair, pointing out */
static void sword_chevron(int side, float out, float size, float r, float g, float b, float a) {
    static const float D[4][2] = { { -1, 0 }, { 1, 0 }, { 0, 1 }, { 0, -1 } };
    float dx = D[side][0], dy = D[side][1], cx = 640 + dx * out, cy = 360 + dy * out, w = size * 0.42f;
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    for (int k = -1; k <= 1; k += 2) {
        float ox = -dy * (float)k, oy = dx * (float)k;
        glVertex2f(cx + dx * size * 0.5f, cy + dy * size * 0.5f); glVertex2f(cx + dx * (size * 0.5f - w), cy + dy * (size * 0.5f - w));
        glVertex2f(cx + ox * size - dx * (size * 0.5f + w * 0.4f), cy + oy * size - dy * (size * 0.5f + w * 0.4f)); glVertex2f(cx + ox * size - dx * (size * 0.5f - w * 0.6f), cy + oy * size - dy * (size * 0.5f - w * 0.6f));
    }
    glEnd();
}
static void sword_hud(const PlayerState *p, unsigned now_ms) {
    if (!g_phys_sword_hook || !p || p->current_weapon != WPN_KATANA || p->state == STATE_DEAD || p->in_vehicle || !p->sword.live) return;
    const SwordState *w = &p->sword;
    unsigned ago = SDL_GetTicks() - g_sword_said_ms;
    glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDisable(GL_CULL_FACE);
    /* the timer: it fills with the music, and the line is the beat. The gold behind the line is near enough, the bright gold dead on */
    int at = 0, period = sword_timer(p, now_ms, &at);
    if (period > 0) {
        const float W = 236, x0 = 640 - W * 0.5f, y0 = 262, h = 11;
        static int late, early, good_late, good_early;            /* the rule's own edges (sword-timer-grade) */
        if (!late) for (int d = 1; d < 400; d++) { if (sword_timer_grade(d)) late = d; if (sword_timer_grade(-d)) early = d; if (sword_timer_grade(d) == 2) good_late = d; if (sword_timer_grade(-d) == 2) good_early = d; }
        float per = W / (float)period, line = x0 + W - (float)late * per;
        /* time runs left to right and the line stands near the end: past it the bar has the late part still to go */
        float x = x0 + (float)((at + (period - late)) % period) * per;
        sword_quad(x0 - 3, y0 - 3, x0 + W + 3, y0 + h + 3, 0.03f, 0.03f, 0.05f, 0.62f);
        sword_quad(line - (float)early * per, y0, x0 + W, y0 + h, 0.55f, 0.42f, 0.12f, 0.55f);
        sword_quad(line - (float)good_early * per, y0, line + (float)good_late * per, y0 + h, 1.0f, 0.80f, 0.25f, 0.65f);
        sword_quad(x0, y0 + 3, x, y0 + h - 3, 0.62f, 0.80f, 1.0f, 0.80f);
        int near_line = at < 90 || at > period - 40;
        sword_quad(line - 1.5f, y0 - 6, line + 1.5f, y0 + h + 6, 1, 1, 1, near_line ? 1.0f : 0.75f);
        sword_quad(x - 1.5f, y0 - 1, x + 1.5f, y0 + h + 1, 1, 1, 1, 0.95f);
        if (near_line) sword_quad(x0 - 3, y0 - 3, x0 + W + 3, y0 + h + 3, 1.0f, 0.9f, 0.5f, 0.16f);
    }
    if (ago < 620u && g_sword_said) {
        static const char *const SAID[6] = { "", "GOOD", "PERFECT  +1 SLASH", "PARRY", "GUARD BROKEN", "GUARDED" };
        static const float RGB_[6][3] = { { 1, 1, 1 }, { 0.95f, 0.80f, 0.40f }, { 1.0f, 0.88f, 0.30f }, { 0.55f, 0.95f, 1.0f }, { 1.0f, 0.35f, 0.25f }, { 0.80f, 0.86f, 0.95f } };
        float k = ago < 380u ? 1.0f : 1.0f - (float)(ago - 380u) / 240.0f, size = 2.0f + (g_sword_said == 2 || g_sword_said == 3 ? 0.7f : 0.0f) * (ago < 90u ? 1.6f - (float)ago / 150.0f : 1.0f);
        glColor4f(RGB_[g_sword_said][0], RGB_[g_sword_said][1], RGB_[g_sword_said][2], k);
        { const char *t = tr(SAID[g_sword_said]); draw_string(t, 640.0f - 0.5f * lang_width(t, size), 294.0f, size); }
    }
    /* how tired the guard is */
    if (w->tired > 1500) { float f = (float)w->tired / 100000.0f; if (f > 1) f = 1; sword_quad(558, 246, 722, 251, 0.03f, 0.03f, 0.05f, 0.6f); sword_quad(559, 247, 559 + 162 * (1 - f), 250, 0.35f + 0.65f * f, 0.85f - 0.55f * f, 0.95f - 0.75f * f, 0.9f); }
    /* the sides: yours white (a guard blue); red is where a blade is about to come from, and where to guard */
    int winding = w->phase == SWORD_WIND || w->phase == SWORD_READY, who = 0; float left = 0;
    for (int s = 0; s < 4; s++) {
        int on = (winding || w->phase == SWORD_CUT || w->phase == SWORD_GUARD) && w->side == s;
        if (w->phase == SWORD_GUARD) sword_chevron(s, 34, on ? 13 : 8, 0.45f, 0.80f, 1.0f, on ? 0.95f : w->side == SWORD_MIDDLE ? 0.45f : 0.22f);
        else sword_chevron(s, 34, on ? 13 : 8, 1, 1, on && winding && w->grade == 2 ? 0.4f : 1, on ? 0.95f : 0.20f);
    }
    int come = sword_incoming(local_state.players, p, &left, &who);
    if (come >= 0 && come < 4) { float a = left > 0 ? 0.55f + 0.45f * (1 - left) : 0.75f + 0.25f * sinf((float)now_ms * 0.03f); sword_chevron(come, 62.0f + 22.0f * left, 20, 1.0f, 0.20f, 0.12f, a); }
    /* the first few cuts of a sitting: how it is done */
    static int cuts_seen, last_cuts; if (w->cuts != last_cuts) { cuts_seen++; last_cuts = w->cuts; }
    if (cuts_seen < 14) {
#ifdef SHANKPIT_TOUCH
        static const char *const HOW[2] = { "HIT FIRE AS THE BAR MEETS THE LINE: +1 SLASH", "DRAG AS YOU PRESS: THE SIDE YOU CUT FROM    SHIELD BUTTON: GUARD" };
#else
        static const char *const HOW[2] = { "CLICK AS THE BAR MEETS THE LINE: +1 SLASH", "MOVE AS YOU CLICK: THE SIDE YOU CUT FROM    RIGHT MOUSE: GUARD    HOLD: WAIT" };
#endif
        glColor4f(0.95f, 0.93f, 0.85f, 0.9f);
        for (int i = period > 0 ? 0 : 1; i < 2; i++) { const char *t = tr(HOW[i]); draw_string(t, 640.0f - 0.5f * lang_width(t, 1.5f), 226.0f - 0.15f * (float)(lang_pitch(lang_get()) + 6) * (float)i, 1.5f); }
    }
    glDisable(GL_BLEND);
}
#endif

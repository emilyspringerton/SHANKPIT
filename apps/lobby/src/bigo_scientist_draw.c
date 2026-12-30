/* bigo_scientist_draw.c -- see bigo_scientist_draw.h.
 *
 * The founder's own model (scientist_rigged.glb and the scientist.py it is made by, 2026-12-26), taken in by GOLDENBAND: 22 bones, twelve plain colours,
 * a coat whose skirt goes with the legs. What he is about he shows: his legs walk, and from the hips up he does something else. He holds his hand out at
 * whoever he means to hit (the ray comes out of it), throws both arms up when he raises somebody, and looks at who it is about. His goggles and his gloves
 * have the colour of his strain, as his horde has. */
#include "bigo_scientist_draw.h"
#include "rig_model.h"
#include "../../../packages/simulation/bigo_rivals.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <string.h>

enum { IDLE = 0, WALK, RUN, BEHIND, AIM, LOOSE, ARMS, DEATH, HOP, CLIPS };
static const char *const NAME[CLIPS] = { "idle_stand", "walk", "run", "idle_check_behind", "bow_half_draw", "bow_loose", "attack2", "death", "hop" };
static const float SECS[CLIPS] = { 4.0f, 1.0f, 0.6f, 5.0f, 3.0f, 1.1f, 1.2f, 2.6f, 0.7f };
#define S HU(3.25f)        /* units to a metre of him: as tall as everybody else */
static RigModel M;
static struct { int spine, chest, neck, head, leg[6], lens, glove; } K;

int bigo_scientist_ready(void) {
    if (M.tried) return M.ready;
    if (!rig_load(&M, "assets/goldenband/scientist/scientist", NAME, CLIPS)) return 0;
    static const char *const LEG[6] = { "thigh_L", "shin_L", "foot_L", "thigh_R", "shin_R", "foot_R" };
    K.spine = rig_bone(&M, "spine"); K.chest = rig_bone(&M, "chest"); K.neck = rig_bone(&M, "neck"); K.head = rig_bone(&M, "head"); K.lens = rig_ink(&M, "lens"); K.glove = rig_ink(&M, "glove");
    for (int i = 0; i < 6; i++) K.leg[i] = rig_bone(&M, LEG[i]);
    return 1;
}
static float wrap(float a) { while (a > 180.0f) a -= 360.0f; while (a < -180.0f) a += 360.0f; return a; }
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }

int bigo_scientist_draw(const BigoRun *r, const ServerState *s, const PlayerState *p, float heading, const float mark[3], const float rim[4], unsigned now) {
    static struct { int slot, clip, was, hp; unsigned hurt_ms; float x, z, v, t, was_t, mix, aim, look, nod; unsigned at; } G[BIGO_RIVALS_MAX]; static RigPose a, b;
    int seat = bigo_rival_seat_of(r, p->id); if (seat < 0 || !bigo_scientist_ready()) return 0;
    const BigoRival *v = &r->rivals[seat]; int dead = v->dead_ms || p->state == STATE_DEAD; float eye[16], far_m, dt;
    glPushMatrix(); glTranslatef(p->x, p->y + HU(3.0f), p->z); glGetFloatv(GL_MODELVIEW_MATRIX, eye); glPopMatrix(); far_m = sqrtf(eye[12] * eye[12] + eye[13] * eye[13] + eye[14] * eye[14]);
    if (far_m > 460.0f || eye[14] > 8.0f) return 1;
    /* what he is doing */
    if (G[seat].slot != p->id || now - G[seat].at > 500u) { memset(&G[seat], 0, sizeof G[0]); G[seat].slot = p->id; G[seat].x = p->x; G[seat].z = p->z; G[seat].mix = 1.0f; G[seat].at = now; G[seat].hp = p->health; }
    if (p->health < G[seat].hp) G[seat].hurt_ms = now ? now : 1u;
    G[seat].hp = p->health;
    dt = clampf((float)(now - G[seat].at) * 0.001f, 0.0f, 0.1f); G[seat].at = now;
    if (dt > 0) { float dx = p->x - G[seat].x, dz = p->z - G[seat].z, w = clampf(sqrtf(dx * dx + dz * dz) / dt, 0, 80); G[seat].v += (w - G[seat].v) * clampf(dt * 9.0f, 0, 1); G[seat].x = p->x; G[seat].z = p->z; }
    float pace = G[seat].v, rate = 1.0f; unsigned rayed = v->ray_ms ? now - v->ray_ms : 99999u, raised = v->raise_ms ? now - v->raise_ms : 99999u;
    int want = dead ? DEATH : pace < 1.5f ? (v->plan != BIGO_PLAN_HUNT && (now / 6000u + (unsigned)seat) % 4u == 0u ? BEHIND : IDLE) : pace < 11.0f ? WALK : RUN;
    if (want != G[seat].clip) { G[seat].was = G[seat].clip; G[seat].was_t = G[seat].t; G[seat].clip = want; G[seat].t = 0; G[seat].mix = 0; }
    if (want == WALK) rate = clampf(pace / (1.25f * S), 0.6f, 2.2f); else if (want == RUN) rate = clampf(pace / (3.6f * S), 0.8f, 2.1f);
    G[seat].t += dt * rate; G[seat].mix = clampf(G[seat].mix + dt / 0.16f, 0, 1);
    if (dead) G[seat].t = v->dead_ms ? clampf((float)(now - v->dead_ms) * 0.0012f, 0, SECS[DEATH] - 0.04f) : SECS[DEATH] - 0.04f; else G[seat].t = fmodf(G[seat].t, SECS[want]);
    rig_sample(&M, G[seat].clip, G[seat].t / SECS[G[seat].clip] * 360.0f, &a);
    if (want == RUN) for (int i = 0; i < 6; i++) if (i % 3 != 2) rig_wider(&a, K.leg[i], 1.0f + 0.35f * clampf((pace - 11.0f) / 25.0f, 0, 1));
    if (G[seat].mix < 1.0f) { float k = G[seat].mix; rig_sample(&M, G[seat].was, G[seat].was_t / SECS[G[seat].was] * 360.0f, &b); rig_mix(&M, &b, &a, k * k * (3.0f - 2.0f * k)); a = b; }
    /* who it is about */
    int foe = v->order >= 0 && v->order < MAX_CLIENTS ? v->order : 0; const PlayerState *q = &s->players[foe]; float dx = q->x - p->x, dz = q->z - p->z, m = sqrtf(dx * dx + dz * dz), off = wrap(atan2f(dx, dz) * 57.29578f - heading);
    int aims = !dead && ((v->plan == BIGO_PLAN_HUNT && m < 80.0f) || rayed < 1100u), minds = !dead && want != BEHIND && m < 120.0f && fabsf(off) < 150.0f;
    G[seat].aim += ((aims && fabsf(off) < 125.0f ? 1.0f : 0.0f) - G[seat].aim) * clampf(dt * 8.0f, 0, 1);
    G[seat].look += ((minds ? clampf(off, -96.0f, 96.0f) : 0.0f) - G[seat].look) * clampf(dt * 8.0f, 0, 1);
    G[seat].nod += ((minds ? clampf(atan2f(q->y - p->y, m > 1 ? m : 1) * 57.29578f, -40, 50) : 0.0f) - G[seat].nod) * clampf(dt * 8.0f, 0, 1);
    if (G[seat].aim > 0.01f) { rig_sample(&M, rayed < 620u ? LOOSE : AIM, rayed < 620u ? (float)rayed / 1000.0f / SECS[LOOSE] * 360.0f : fmodf((float)now * 0.001f, SECS[AIM]) / SECS[AIM] * 360.0f, &b); rig_over(&M, &a, &b, K.spine, G[seat].aim); }
    if (!dead && raised < 900u) {      /* get up */
        float u = (float)raised / 900.0f; rig_sample(&M, ARMS, (0.10f + 0.20f * u) / SECS[ARMS] * 360.0f, &b); rig_over(&M, &a, &b, K.spine, sinf(u * 3.14159f)); 
    }
    if (!dead) { rig_turn(&a, K.spine, G[seat].look * 0.34f, 0); rig_turn(&a, K.chest, G[seat].look * 0.30f, G[seat].nod * 0.5f * G[seat].aim); rig_turn(&a, K.neck, G[seat].look * 0.14f, G[seat].nod * 0.2f); rig_turn(&a, K.head, G[seat].look * 0.20f, G[seat].nod * (0.5f - 0.2f * G[seat].aim)); }

    RigInk ink; rig_ink_plain(&ink); ink.yaw = heading; ink.dim = dead ? 0.82f : 1.0f; ink.hurt = G[seat].hurt_ms && now - G[seat].hurt_ms < 90u ? 0.45f : 0.0f; float glove[3] = { mark[0], mark[1], mark[2] };
    if (K.lens >= 0) { ink.paint[K.lens] = mark; ink.glow = dead ? -1 : K.lens; }
    if (K.glove >= 0) { if (rayed < 220u && !dead) for (int i = 0; i < 3; i++) glove[i] += (1.0f - glove[i]) * (1.0f - (float)rayed / 220.0f); ink.paint[K.glove] = glove; }
    if (far_m < 300.0f) { ink.line_m = 0.0065f + 0.00022f * far_m; if (ink.line_m > 0.05f) ink.line_m = 0.05f; if (rim[3] > 0 && !dead) { ink.line_m *= 1.7f; for (int i = 0; i < 3; i++) ink.line[i] = rim[i]; } }
    float sink = dead && v->dead_ms ? (float)(now - v->dead_ms) * 0.001f - 6.6f : 0.0f;
    rig_begin(); glPushMatrix(); glTranslatef(p->x, p->y - (sink > 0 ? sink * 0.9f : 0.0f), p->z); glRotatef(heading, 0, 1, 0); glScalef(S, S, S);
    rig_draw(&M, &a, &ink); glPopMatrix(); rig_end();
    return 1;
}

int bigo_scientist_stands(int slot, float x, float y, float z, float heading, float pace, int talk, float look, unsigned now) {
    static struct { int clip, was; float t, was_t, mix, talk; unsigned at; } G[40]; static RigPose a, b; if (slot < 0 || slot >= 40 || !bigo_scientist_ready()) return 0;
    float eye[16], far_m, dt; glPushMatrix(); glTranslatef(x, y + HU(3.0f), z); glGetFloatv(GL_MODELVIEW_MATRIX, eye); glPopMatrix(); far_m = sqrtf(eye[12] * eye[12] + eye[13] * eye[13] + eye[14] * eye[14]); if (far_m > 260.0f || eye[14] > 8.0f) return 1;
    if (now - G[slot].at > 500u) { memset(&G[slot], 0, sizeof G[0]); G[slot].mix = 1.0f; G[slot].at = now; G[slot].t = (float)(slot * 37 % 40) * 0.1f; }
    dt = clampf((float)(now - G[slot].at) * 0.001f, 0.0f, 0.1f); G[slot].at = now; int want = pace < 1.5f ? IDLE : pace < 19.0f ? WALK : RUN; float rate = want == WALK ? clampf(pace / (1.25f * S), 0.6f, 3.0f) : want == RUN ? clampf(pace / (3.6f * S), 0.8f, 2.1f) : 1.0f;
    if (want != G[slot].clip) { G[slot].was = G[slot].clip; G[slot].was_t = G[slot].t; G[slot].clip = want; G[slot].t = 0; G[slot].mix = 0; }
    G[slot].t = fmodf(G[slot].t + dt * rate, SECS[want]); G[slot].mix = clampf(G[slot].mix + dt / 0.16f, 0, 1); G[slot].talk += ((talk ? 1.0f : 0.0f) - G[slot].talk) * clampf(dt * 5.0f, 0, 1);
    rig_sample(&M, want, G[slot].t / SECS[want] * 360.0f, &a); if (G[slot].mix < 1.0f) { float k = G[slot].mix; rig_sample(&M, G[slot].was, G[slot].was_t / SECS[G[slot].was] * 360.0f, &b); rig_mix(&M, &b, &a, k * k * (3.0f - 2.0f * k)); a = b; }
    if (G[slot].talk > 0.01f) { float t = 0.5f + 0.5f * sinf((float)now * 0.0031f + (float)slot); rig_sample(&M, AIM, (0.2f + 0.5f * t) * 360.0f, &b); rig_over(&M, &a, &b, K.spine, G[slot].talk * (0.25f + 0.45f * t)); }      /* a hand that goes with it */
    rig_turn(&a, K.neck, look * 0.4f, 0); rig_turn(&a, K.head, look * 0.6f, talk ? 5.0f * sinf((float)now * 0.006f) : 0);
    RigInk ink; rig_ink_plain(&ink); ink.yaw = heading; static const float LENS[4][3] = { { 0.55f, 0.75f, 0.85f }, { 0.80f, 0.70f, 0.40f }, { 0.60f, 0.82f, 0.62f }, { 0.78f, 0.60f, 0.70f } }, GLOVE[3] = { 0.82f, 0.84f, 0.86f }; if (K.lens >= 0) ink.paint[K.lens] = LENS[slot & 3]; if (K.glove >= 0) ink.paint[K.glove] = GLOVE;
    if (far_m < 200.0f) ink.line_m = 0.0065f + 0.00022f * far_m;
    rig_begin(); glPushMatrix(); glTranslatef(x, y, z); glRotatef(heading, 0, 1, 0); glScalef(S, S, S); rig_draw(&M, &a, &ink); glPopMatrix(); rig_end(); return 1;
}

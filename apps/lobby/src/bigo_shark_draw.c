/* bigo_shark_draw.c -- see bigo_shark_draw.h.
 *
 * The founder's own model (tigershark_rigged.glb, 2026-12-26), taken in by GOLDENBAND: 25 bones, ten plain colours. The simulation says which clip and how far
 * into it (bigo_shark.c shows()); here the clip becomes a pose, its head turns to you, its tail swings against the turn. In the water it lies down on its
 * belly, arms along its sides and the tail straight out behind, and a wave goes through it from the chest to the feet: no clip does that. */
#include "bigo_shark_draw.h"
#include "rig_model.h"
#include "bigo_client.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>

static const char *const NAME[SHARK_CLIPS] = { "idle_stand", "walk", "run", "hop", "jump", "jump_flip", "climb", "sneak1", "attack1", "attack2", "attack3", "idle_check_behind", "death" };
static RigModel M;
static struct { int eye, gill, spine, chest, neck, head, jaw, tail[2], leg[6], arm[2]; } K;

int bigo_sharks_ready(void) {
    if (M.tried) return M.ready;
    if (!rig_load(&M, "assets/goldenband/shark/shark", NAME, SHARK_CLIPS)) return 0;
    static const char *const LEG[6] = { "thigh_L", "shin_L", "foot_L", "thigh_R", "shin_R", "foot_R" };
    K.eye = rig_ink(&M, "eye"); K.gill = rig_ink(&M, "gill"); K.spine = rig_bone(&M, "spine"); K.chest = rig_bone(&M, "chest"); K.neck = rig_bone(&M, "neck"); K.head = rig_bone(&M, "head"); K.jaw = rig_bone(&M, "jaw");
    K.tail[0] = rig_bone(&M, "tail1"); K.tail[1] = rig_bone(&M, "tail2"); K.arm[0] = rig_bone(&M, "upperarm_L"); K.arm[1] = rig_bone(&M, "upperarm_R");
    for (int i = 0; i < 6; i++) K.leg[i] = rig_bone(&M, LEG[i]);
    return 1;
}
static void one(const BigoShark *d, float far_m, unsigned now) {
    static RigPose p, b; static const float wild_eye[3] = { 1.0f, 0.22f, 0.10f }, soft[3] = { 1.0f, 0.48f, 0.36f }; const float S = bigo_shark_scale(); int dead = d->state == BIGO_SHARK_DEAD; float t = (float)now * 0.001f, w = d->prone; RigInk ink; rig_ink_plain(&ink);
    rig_sample(&M, d->clip, d->phase, &p);
    if (d->mix < 1.0f) { rig_sample(&M, d->was_clip, d->was_phase, &b); float k = d->mix; rig_mix(&M, &b, &p, k * k * (3.0f - 2.0f * k)); p = b; }
    if (d->swing != 1.0f) for (int i = 0; i < 6; i++) if (i % 3 != 2) rig_wider(&p, K.leg[i], d->swing);
    rig_turn(&p, K.spine, d->look * 0.20f, 0); rig_turn(&p, K.chest, d->look * 0.20f, 0); rig_turn(&p, K.neck, d->look * 0.26f, d->nod * 0.35f); rig_turn(&p, K.head, d->look * 0.34f, d->nod * 0.55f);
    if (d->clip == SHARK_CLIP_BITE && !dead) {      /* it is a head and a half taller than whoever it bites: down to them */
        float s = d->phase / 360.0f, k = s < 0.26f ? 0.0f : s < 0.40f ? (s - 0.26f) / 0.14f : s < 0.66f ? 1.0f : (1.0f - s) / 0.34f; rig_turn(&p, K.spine, 0, -17.0f * k); rig_turn(&p, K.chest, 0, -15.0f * k); rig_turn(&p, K.neck, 0, 14.0f * k); rig_turn(&p, K.jaw, 0, -14.0f * (s < 0.36f ? k : 0.0f));
    }
    if (w > 0) {
        float beat = t * (2.4f + d->v * 0.16f) + (float)d->slot, big = (dead ? 0.0f : 5.0f + d->v * 0.11f) * w;
        rig_turn(&p, K.neck, 0, 34.0f * w); rig_turn(&p, K.head, 0, 36.0f * w); rig_turn(&p, K.jaw, 0, d->act == SHARK_STRIKES ? -26.0f * w : 0);
        rig_tilt(&p, K.chest, -0.5f * big * sinf(beat)); rig_tilt(&p, K.spine, -0.7f * big * sinf(beat - 0.5f)); rig_tilt(&p, K.neck, 0.6f * big * sinf(beat));
        for (int i = 0; i < 2; i++) { rig_tilt(&p, K.leg[i * 3], 1.5f * big * sinf(beat - 1.2f) + (i ? 4.0f : -4.0f) * w); rig_tilt(&p, K.leg[i * 3 + 1], 1.2f * big * sinf(beat - 1.9f)); rig_turn(&p, K.leg[i * 3 + 2], 0, -58.0f * w); }
        rig_turn(&p, K.tail[0], 0, 74.0f * w); rig_tilt(&p, K.tail[0], 1.8f * big * sinf(beat - 1.5f)); rig_tilt(&p, K.tail[1], 2.2f * big * sinf(beat - 2.2f));
    }
    float wag = (1.0f - w) * (dead ? 0.0f : 7.0f * sinf(t * (d->v > 1.0f ? 9.0f : 2.2f) + (float)d->slot) - d->lean * 0.8f); rig_turn(&p, K.tail[0], wag, 0); rig_turn(&p, K.tail[1], wag * 1.5f, 0);
    if (d->state == BIGO_SHARK_LIVE && d->roar_ms && now - d->roar_ms < 700u && d->clip != SHARK_CLIP_BITE) rig_turn(&p, K.jaw, 0, -24.0f * sinf((float)(now - d->roar_ms) / 700.0f * 3.14159f));

    float tip = 90.0f * w - d->pitch; ink.yaw = d->yaw; ink.lies = tip; ink.hurt = d->hurt_ms && now - d->hurt_ms < 90u ? 0.45f : 0.0f; ink.dim = dead ? 0.80f : 1.0f; ink.glow = dead ? -1 : K.eye;
    if ((d->wild || d->sea) && !dead && K.eye >= 0) ink.paint[K.eye] = wild_eye;
    if (d->act == SHARK_PROWL && !dead && K.gill >= 0) ink.paint[K.gill] = soft;      /* now */
    if (far_m < 300.0f) { ink.line_m = 0.007f + 0.00024f * far_m; if (ink.line_m > 0.055f) ink.line_m = 0.055f; }
    float sink = dead && w < 0.5f ? (float)(int)(now - d->dead_ms) * 0.001f - 13.0f : 0.0f;
    glPushMatrix(); glTranslatef(d->x, d->y - (sink > 0 ? sink * 1.4f : 0.0f), d->z); glRotatef(d->yaw, 0, 1, 0);
    glTranslatef(0, 0.92f * S, 0); glRotatef(tip, 1, 0, 0); glRotatef(d->lean * w + d->roll, 0, 1, 0); glRotatef(-d->lean * (1.0f - w), 0, 0, 1); glTranslatef(0, -0.92f * S, 0); glScalef(S, S, S);
    rig_draw(&M, &p, &ink);
    glPopMatrix();
}
static float away(float x, float y, float z, float *ahead) { float eye[16]; glPushMatrix(); glTranslatef(x, y, z); glGetFloatv(GL_MODELVIEW_MATRIX, eye); glPopMatrix(); *ahead = eye[14]; return sqrtf(eye[12] * eye[12] + eye[13] * eye[13] + eye[14] * eye[14]); }
void bigo_sharks_draw(const BigoRun *r, unsigned now_ms) {
    int any = 0; for (int k = 0; k < BIGO_SHARKS_MAX; k++) any |= r->sharks.one[k].state;
    if (!any || !bigo_sharks_ready()) return;
    rig_begin();
    for (int k = 0; k < BIGO_SHARKS_MAX; k++) {
        const BigoShark *d = &r->sharks.one[k]; float ahead, far_m; if (!d->state) continue;
        far_m = away(d->x, d->y + 4.0f, d->z, &ahead); if (far_m > 460.0f || ahead > 12.0f) continue;
        one(d, far_m, now_ms);
    }
    rig_end();
}
void bigo_sharks_draw_ground(const BigoRun *r, unsigned now_ms) {
    for (int k = 0; k < BIGO_SHARKS_MAX; k++) {
        const BigoShark *d = &r->sharks.one[k]; if (d->state != BIGO_SHARK_LIVE) continue;
        if (d->ring_ms && (int)(d->land_ms - now_ms) > -60) {      /* where it comes down: the ring closes in on it */
            float all = (float)(int)(d->land_ms - d->ring_ms), left = all > 0 ? (float)(int)(d->land_ms - now_ms) / all : 0, rad = 6.5f, in; left = left < 0 ? 0 : left > 1 ? 1 : left; in = rad * left;
            glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT); glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
            for (int pass = 0; pass < 3; pass++) {
                float a0 = pass == 0 ? 0.0f : pass == 1 ? rad - 0.55f : in, a1 = pass == 0 ? rad : pass == 1 ? rad : in + 0.4f; glColor4f(1.0f, 0.16f + 0.5f * left, 0.08f, pass == 0 ? 0.10f + 0.24f * (1.0f - left) : 0.85f);
                glBegin(GL_TRIANGLE_STRIP);
                for (int i = 0; i <= 32; i++) { float t = (float)i / 32.0f * 6.2831853f, cs = cosf(t), sn = sinf(t); for (int e = 0; e < 2; e++) { float q = e ? a1 : a0, x = d->ring_x + cs * q, z = d->ring_z + sn * q; glVertex3f(x, d->ring_y + 0.16f + bigo_client_lie(x, z, d->ring_x, d->ring_z), z); } }
                glEnd();
            }
            glPopAttrib();
        }
    }
}
void bigo_sharks_draw_wake(const BigoRun *r, const BigoCity *c) {
    for (int k = 0; k < BIGO_SHARKS_MAX; k++) {
        const BigoShark *d = &r->sharks.one[k];
        if (d->state == BIGO_SHARK_LIVE && d->move == SHARK_SWIMS && d->under < 2.6f && c && r->sea.on) {      /* the water its fin cuts */
            float a = d->yaw * 0.0174533f, fx = sinf(a), fz = cosf(a), show = (2.6f - d->under) / 1.3f, len = 5.0f + d->v * 0.32f, S = bigo_shark_scale(); show = show > 1 ? 1 : show;
            glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT); glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
            for (int s = -1; s <= 1; s += 2) {
                glBegin(GL_TRIANGLE_STRIP);
                for (int i = 0; i <= 8; i++) { float u = (float)i / 8.0f, back = 0.45f * S - u * len, side = (0.25f + u * len * 0.26f) * (float)s, wide = 0.25f + 0.9f * u; for (int e = 0; e < 2; e++) { float sd = side + (float)(e * s) * wide, x = d->x + fx * back + fz * sd, z = d->z + fz * back - fx * sd; glColor4f(0.90f, 0.96f, 1.0f, (e ? 0.0f : 0.60f) * (1.0f - u) * show); glVertex3f(x, bigo_sea_y(&r->sea, c, x, z) + (e ? 0.05f : 0.14f + 0.55f * (1.0f - u) * (1.0f - u)), z); } }
                glEnd();
            }
            glPopAttrib();
        }
    }
}

void bigo_shark_swims(float x, float y, float z, float yaw, float lean, float speed, unsigned now_ms) {
    static BigoShark d; if (!bigo_sharks_ready()) return;
    d.state = BIGO_SHARK_LIVE; d.x = x; d.y = y - 0.92f * bigo_shark_scale(); d.z = z; d.yaw = yaw; d.lean = lean; d.v = speed; d.prone = 1.0f; d.mix = 1.0f; d.swing = 1.0f; d.phase = (float)(now_ms % 4000u) * 0.09f; d.sea = 0; d.slot = 7;
    float ahead, far_m = away(x, y, z, &ahead); if (far_m > 260.0f || ahead > 14.0f) return; rig_begin(); one(&d, far_m, now_ms); rig_end();
}

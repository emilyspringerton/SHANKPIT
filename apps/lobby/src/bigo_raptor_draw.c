/* bigo_raptor_draw.c -- see bigo_raptor_draw.h.
 *
 * The founder's own raptor (velociraptor_rigged.glb, 2026-12-25), taken in by GOLDENBAND (`gbtool import --gltf --all-clips`): its 29 bones and its thirteen
 * clips. Its hide is no longer drawn: since it is a robot that runs on its own motors it looks like one (raptor_shell.c, 2026-12-28), plate by plate on those
 * same bones. Where its trunk, legs and tail are is GOLDENBAND physics (BigoRaptorPose: gbiped.h's joints, whose links sit at these same
 * bones and are not turned against each other in the model's bind pose, so a bone is its bind turn carried along). Its spine, neck, arms and jaw are the
 * clip the simulation names, its head turns to you and stays level; up a wall the clip has all of it (rig_model.h does the rest). */
#include "bigo_raptor_draw.h"
#include "raptor_shell.h"
#include "rig_model.h"
#include "../../../packages/goldenband/gpose.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <string.h>

static const char *const NAME[RAPTOR_CLIPS] = { "idle_stand", "walk", "run", "hop", "jump", "climb", "sneak1", "sneak2", "attack1", "attack2", "attack3", "idle_check_behind", "death" };
static RigModel M;
static struct { int neck1, neck2, head, jaw, hips, tail3, limb[10], up[10]; float bind[10][4], bind_up[10][4]; } K;      /* limb: the bones physics moves, up: what each hangs on */

/* a o b, turns as x y z w */
static void then(const float a[4], const float b[4], float o[4]) {
    const float r[4] = { a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0], a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2] };
    memcpy(o, r, sizeof r);
}
/* how a bone is turned in the bind pose: its inverse bind matrix, columns, is that turned back */
static void bound(int bone, float q[4]) {
    const float *m = M.skel.joints[bone].inverse_bind, r[3][3] = { { m[0], m[1], m[2] }, { m[4], m[5], m[6] }, { m[8], m[9], m[10] } }; float t = r[0][0] + r[1][1] + r[2][2], s;      /* (r: transposed, so the turn itself) */
    if (t > 0) { s = sqrtf(t + 1) * 2; q[3] = s / 4; q[0] = (r[2][1] - r[1][2]) / s; q[1] = (r[0][2] - r[2][0]) / s; q[2] = (r[1][0] - r[0][1]) / s; }
    else { int i = r[1][1] > r[0][0] ? 1 : 0, j, k; if (r[2][2] > r[i][i]) i = 2; j = (i + 1) % 3; k = (i + 2) % 3; s = sqrtf(r[i][i] - r[j][j] - r[k][k] + 1) * 2; q[i] = s / 4; q[3] = (r[k][j] - r[j][k]) / s; q[j] = (r[j][i] + r[i][j]) / s; q[k] = (r[k][i] + r[i][k]) / s; }
}
/* the robot's x (ahead), y (left) and z (up) are the model's z, x and y */
static void about(char axis, float a, float q[4]) { q[0] = q[1] = q[2] = 0; q[axis == 'x' ? 2 : axis == 'y' ? 0 : 1] = sinf(a * 0.5f); q[3] = cosf(a * 0.5f); }

int bigo_raptors_ready(void) {
    if (M.tried) return M.ready;
    if (!rig_load(&M, "assets/goldenband/raptor/raptor", NAME, RAPTOR_CLIPS)) return 0;
    static const char *const LIMB[10] = { "thigh_L", "shin_L", "foot_L", "toes_L", "thigh_R", "shin_R", "foot_R", "toes_R", "tail1", "tail2" };
    K.neck1 = rig_bone(&M, "neck1"); K.neck2 = rig_bone(&M, "neck2"); K.head = rig_bone(&M, "head"); K.jaw = rig_bone(&M, "jaw"); K.hips = rig_bone(&M, "hips"); K.tail3 = rig_bone(&M, "tail3");
    for (int i = 0; i < 10; i++) { K.limb[i] = rig_bone(&M, LIMB[i]); if (K.limb[i] < 0 || K.hips < 0) { M.ready = 0; return 0; } K.up[i] = M.skel.joints[K.limb[i]].parent_index; bound(K.limb[i], K.bind[i]); bound(K.up[i], K.bind_up[i]); }
    if (!raptor_shell_ready(&M.skel)) { M.ready = 0; return 0; }
    return 1;
}

/* legs and tail as physics has them, so much of the way from the clip; and the hips back where the model has them: its trunk's turn is the whole pose's */
static void limbs(const BigoRaptorPose *at, float k, RigPose *p) {
    const float *q = at->q; const float h = K.limb[8] >= 0 ? k : 0;
    for (int i = 0; i < 10; i++) {
        float t[4], a[4], *w = p->q + K.limb[i] * 4, back[4] = { -K.bind_up[i][0], -K.bind_up[i][1], -K.bind_up[i][2], K.bind_up[i][3] }; const float *leg = q + (i < 4 ? 0 : 6);
        if (i >= 8) { about('z', q[12 + (i - 8) * 2], t); about('y', q[13 + (i - 8) * 2], a); then(t, a, t); }
        else if (i % 4 == 0) { about('x', leg[0], t); about('z', leg[1], a); then(t, a, t); about('y', leg[2], a); then(t, a, t); }
        else about('y', leg[2 + i % 4], t);
        then(back, t, t); then(t, K.bind[i], t);
        float s = w[0] * t[0] + w[1] * t[1] + w[2] * t[2] + w[3] * t[3] < 0 ? -1.0f : 1.0f, l = 0; for (int c = 0; c < 4; c++) { w[c] = w[c] * (1 - h) + t[c] * s * h; l += w[c] * w[c]; } l = 1.0f / sqrtf(l > 1e-9f ? l : 1.0f); for (int c = 0; c < 4; c++) w[c] *= l;
    }
    float *w = p->q + K.hips * 4, l = 0; const float *rest = M.skel.joints[K.hips].rest_rotation, *home = M.skel.joints[K.hips].rest_translation; float s = w[0] * rest[0] + w[1] * rest[1] + w[2] * rest[2] + w[3] * rest[3] < 0 ? -1.0f : 1.0f;
    for (int c = 0; c < 4; c++) { w[c] = w[c] * (1 - k) + rest[c] * s * k; l += w[c] * w[c]; } l = 1.0f / sqrtf(l > 1e-9f ? l : 1.0f); for (int c = 0; c < 4; c++) w[c] *= l;
    for (int c = 0; c < 3; c++) p->t[K.hips * 3 + c] += (home[c] - p->t[K.hips * 3 + c]) * k;
}
static void one(const BigoRaptor *d, int number, float far_m, unsigned now) {
    static RigPose p, b; static float skin[RIG_BONES_MAX][16]; const float S = bigo_raptor_scale(); int dead = d->state == BIGO_RAPTOR_DEAD; RaptorLook look; memset(&look, 0, sizeof look);
    rig_sample(&M, d->clip, d->phase, &p);
    if (d->mix < 1.0f) { rig_sample(&M, d->was_clip, d->was_phase, &b); rig_mix(&M, &b, &p, d->mix * d->mix * (3.0f - 2.0f * d->mix)); p = b; }
    limbs(&d->at, d->limbs, &p);
    if (!dead) {
        const float cry = look.call = d->call_ms && now - d->call_ms < 700u ? sinf((float)(now - d->call_ms) / 700.0f * 3.14159f) : 0.0f; const float level = d->limbs * (d->pitch < -50 ? -50 : d->pitch > 50 ? 50 : d->pitch), up = d->nod * 0.33f - level * 0.30f + 13.0f * cry;
        rig_turn(&p, K.neck1, d->look * 0.30f, up); rig_turn(&p, K.neck2, d->look * 0.30f, up); rig_turn(&p, K.head, d->look * 0.40f, up * 0.8f);
        if (K.jaw >= 0 && (cry > 0 || d->move == RAPTOR_LEAP || d->act == RAPTOR_CHARGE)) rig_turn(&p, K.jaw, 0, -26.0f * (cry > 0.55f ? cry : d->move == RAPTOR_LEAP ? 1.0f : 0.45f));
        if (K.tail3 >= 0) { const float *q = d->at.q; rig_turn(&p, K.tail3, q[14] * 40.0f * d->limbs, q[15] * 30.0f * d->limbs); }      /* the tail's last bone goes on as the one before it does */
    }
    else {      /* nothing holds its neck up any more */
        const float t = (float)(now - d->dead_ms) / 650.0f, k = t >= 1 ? 1.0f : t * t, level = 1.0f - 2.0f * (d->at.qx * d->at.qx + d->at.qy * d->at.qy), down = -k * (level > 0 ? level : 0);
        rig_turn(&p, K.neck1, 0, 34.0f * down); rig_turn(&p, K.neck2, 0, 20.0f * down); rig_turn(&p, K.head, 16.0f * k, 4.0f * down); if (K.jaw >= 0) rig_turn(&p, K.jaw, 0, -20.0f * k);
    }
    look.dead = dead; look.dead_ms = d->dead_ms; look.now_ms = now; look.hit = d->hurt_ms && now - d->hurt_ms < 90u; look.left = d->max_hp > 0 ? (float)d->hp / (float)d->max_hp : 1.0f; look.number = number; look.far_m = far_m; look.scale = S;
    look.hot = d->act == RAPTOR_CHARGE || d->act == RAPTOR_PREY || d->act == RAPTOR_BAIT || d->move == RAPTOR_LEAP || d->move == RAPTOR_TEARS ? 1.0f : d->act == RAPTOR_ROAM ? 0.0f : 0.45f; look.work = d->v > 60.0f ? 1.0f : d->v / 60.0f;
    float sink = dead ? (float)(int)(now - d->dead_ms) * 0.001f - 13.3f : 0.0f; const float *hips = M.skel.joints[K.hips].rest_translation, *q = &d->at.qx;
    /* the robot's axes in the city: its x is the city's x, its y the city's -z, its z the city's up. Columns: the model's x, y, z */
    const float X[3] = { 1 - 2 * (q[1] * q[1] + q[2] * q[2]), 2 * (q[0] * q[1] + q[2] * q[3]), 2 * (q[0] * q[2] - q[1] * q[3]) }, Y[3] = { 2 * (q[0] * q[1] - q[2] * q[3]), 1 - 2 * (q[0] * q[0] + q[2] * q[2]), 2 * (q[1] * q[2] + q[0] * q[3]) }, Z[3] = { 2 * (q[0] * q[2] + q[1] * q[3]), 2 * (q[1] * q[2] - q[0] * q[3]), 1 - 2 * (q[0] * q[0] + q[1] * q[1]) };
    const float m[16] = { Y[0], Y[2], -Y[1], 0, Z[0], Z[2], -Z[1], 0, X[0], X[2], -X[1], 0, 0, 0, 0, 1 };
    glPushMatrix(); glTranslatef(d->at.x, d->at.y - (sink > 0 ? sink * 1.1f : 0.0f), d->at.z); glMultMatrixf(m); glScalef(S, S, S); glTranslatef(-hips[0], -hips[1], -hips[2]);
    gpose_compute_skin_matrices(&M.skel, p.q, p.t, skin); raptor_shell_draw((const float (*)[16])skin, &look);
    glPopMatrix();
}

void bigo_raptors_draw(const BigoRun *r, unsigned now_ms) {
    int any = 0; for (int k = 0; k < BIGO_RAPTORS_MAX; k++) any |= r->raptors.one[k].state;
    if (!any || !bigo_raptors_ready()) return;
    for (int k = 0; k < BIGO_RAPTORS_MAX; k++) {
        const BigoRaptor *d = &r->raptors.one[k]; if (!d->state) continue;
        float eye[16], far_m; glPushMatrix(); glTranslatef(d->x, d->y + 3.0f, d->z); glGetFloatv(GL_MODELVIEW_MATRIX, eye); glPopMatrix();
        far_m = sqrtf(eye[12] * eye[12] + eye[13] * eye[13] + eye[14] * eye[14]); if (far_m > 460.0f || eye[14] > 10.0f) continue;
        one(d, k, far_m, now_ms);
    }
}

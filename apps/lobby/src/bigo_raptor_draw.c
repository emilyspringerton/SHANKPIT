/* bigo_raptor_draw.c -- see bigo_raptor_draw.h.
 *
 * The founder's own model (velociraptor_rigged.glb, 2026-12-25), taken in by GOLDENBAND (`gbtool import --gltf --all-clips`): 29 bones, 368 faces in six
 * plain colours, thirteen clips. The simulation says which clip and how far into it; here the clip becomes a pose (gband.c), one runs into the next, the
 * head turns to you, the tail swings against the turn, and the pose becomes a skin (gpose.c). The pen line round it is the same skin once more, a little
 * fatter and black, behind. */
#include "bigo_raptor_draw.h"
#include "../../../packages/goldenband/gband.h"
#include "../../../packages/goldenband/gmesh.h"
#include "../../../packages/goldenband/gpose.h"
#include "../../../packages/goldenband/gseq.h"
#include "../../../packages/goldenband/gskel.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define VERTS_MAX 1800
#define BONES_MAX 32
#define INKS_MAX 12
#define DIR "assets/goldenband/raptor/raptor"
static const char *const NAME[RAPTOR_CLIPS] = { "idle_stand", "walk", "run", "hop", "jump", "climb", "sneak1", "sneak2", "attack1", "attack2", "attack3", "idle_check_behind", "death" };

typedef struct { GBClip c; short at[256]; } Clip;           /* at: which of a pose's numbers a channel is: bone * 7 + 0..3 the turn, 4..6 the place */
static struct { int tried, ready; GSkel skel; GMesh skin, line; Clip clip[RAPTOR_CLIPS]; float ink[INKS_MAX][3]; int inks, eye; unsigned char of[VERTS_MAX]; int neck1, neck2, head, jaw, tail[3], leg[6]; } K;

static int load(void) {
    static GSeqClip q; char a[200], b[200];
    if (!gskel_init(DIR ".gskel", &K.skel) || !gmesh_init(DIR ".gmesh", &K.skin) || !gmesh_init(DIR ".gmesh", &K.line)) return 0;
    if (K.skel.joint_count > BONES_MAX || K.skin.index_count > VERTS_MAX) return 0;
    FILE *f = fopen(DIR ".gmat", "rb"); if (!f) return 0;
    while (K.inks < INKS_MAX && fgets(a, sizeof a, f)) { float c[3]; if (a[0] == '#' || sscanf(a, "%199s %f %f %f", b, &c[0], &c[1], &c[2]) != 4) continue; if (!strcmp(b, "eye")) K.eye = K.inks; for (int i = 0; i < 3; i++) K.ink[K.inks][i] = powf(c[i], 1.0f / 2.2f); K.inks++; }
    fclose(f); if (!K.inks) return 0;
    for (uint32_t i = 0; i < K.skin.index_count; i++) { int m = (int)K.skin.vertices[K.skin.indices[i]].uv[0]; K.of[i] = (unsigned char)(m < 0 || m >= K.inks ? 0 : m); }
    /* for the line round it: the faces that meet in a point push it out the same way */
    for (uint32_t i = 0; i < K.line.vertex_count; i++) {
        float n[3] = { 0, 0, 0 }, l; const float *p = K.skin.vertices[i].position;
        for (uint32_t j = 0; j < K.skin.vertex_count; j++) { const float *o = K.skin.vertices[j].position; if (fabsf(p[0] - o[0]) + fabsf(p[1] - o[1]) + fabsf(p[2] - o[2]) < 1e-4f) for (int c = 0; c < 3; c++) n[c] += K.skin.vertices[j].normal[c]; }
        l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); if (l > 1e-4f) for (int c = 0; c < 3; c++) K.line.vertices[i].normal[c] = n[c] / l;
    }
    for (int k = 0; k < RAPTOR_CLIPS; k++) {
        snprintf(a, sizeof a, DIR "_%s.gband", NAME[k]); snprintf(b, sizeof b, DIR "_%s.gband.json", NAME[k]);
        if (!gseq_clip_load(a, b, &q) || q.channel_count > 256) return 0;
        K.clip[k].c = q.clip;
        for (uint32_t i = 0; i < q.channel_count; i++) {
            char *dot = strrchr(q.channel_names[i], '.'); int bone = -1, part = -1; static const char *const PART[7] = { "qx", "qy", "qz", "qw", "tx", "ty", "tz" };
            if (dot) { *dot = 0; bone = gskel_find_joint(&K.skel, q.channel_names[i]); for (int c = 0; c < 7; c++) if (!strcmp(dot + 1, PART[c])) part = c; }
            K.clip[k].at[i] = (short)(bone >= 0 && part >= 0 ? bone * 7 + part : -1);
        }
        memset(&q, 0, sizeof q);                            /* (its numbers are K's now) */
    }
    static const char *const LEG[6] = { "thigh_L", "shin_L", "foot_L", "thigh_R", "shin_R", "foot_R" }; static const char *const TAIL[3] = { "tail1", "tail2", "tail3" };
    K.neck1 = gskel_find_joint(&K.skel, "neck1"); K.neck2 = gskel_find_joint(&K.skel, "neck2"); K.head = gskel_find_joint(&K.skel, "head"); K.jaw = gskel_find_joint(&K.skel, "jaw");
    for (int i = 0; i < 6; i++) K.leg[i] = gskel_find_joint(&K.skel, LEG[i]);
    for (int i = 0; i < 3; i++) K.tail[i] = gskel_find_joint(&K.skel, TAIL[i]);
    return 1;
}
int bigo_raptors_ready(void) {
    if (!K.tried) { K.tried = 1; K.ready = load(); if (!K.ready) fprintf(stderr, "[raptor] no raptor in assets/goldenband/raptor: you will not see them coming\n"); }
    return K.ready;
}

/* ---- a pose ----------------------------------------------------------------------------------------------------------------------------------------- */
typedef struct { float q[BONES_MAX * 4], t[BONES_MAX * 3]; } Pose;
static void unit(float q[4]) { float l = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]); if (l < 1e-6f) { q[0] = q[1] = q[2] = 0; q[3] = 1; return; } for (int i = 0; i < 4; i++) q[i] /= l; }
static void times(const float a[4], const float b[4], float o[4]) {
    float r[4] = { a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0], a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2] }; memcpy(o, r, sizeof r);
}
static void turned(Pose *p, int bone, float yaw, float pitch) {      /* further, after what the clip does: yaw to its left, pitch up, degrees */
    if (bone < 0) return;
    float a = yaw * 0.00872665f, b = -pitch * 0.00872665f, y[4] = { 0, sinf(a), 0, cosf(a) }, x[4] = { sinf(b), 0, 0, cosf(b) }, e[4]; times(y, x, e); times(e, p->q + bone * 4, p->q + bone * 4); unit(p->q + bone * 4);
}
static void sample(int clip, float deg, Pose *p) {
    const Clip *c = &K.clip[clip < 0 || clip >= RAPTOR_CLIPS ? 0 : clip]; float v[256], at = (deg < 0 ? deg + 360.0f : deg) / 360.0f * (float)(c->c.duration_ticks - 1); uint32_t k = at > 0 ? (uint32_t)at : 0, last = c->c.duration_ticks - 1; if (k > last) k = last;
    for (uint32_t j = 0; j < K.skel.joint_count; j++) { memcpy(p->q + j * 4, K.skel.joints[j].rest_rotation, 16); memcpy(p->t + j * 3, K.skel.joints[j].rest_translation, 12); }
    gb_blend(&c->c, k, k < last ? k + 1 : last, at - (float)k, v);
    for (uint32_t i = 0; i < c->c.num_channels; i++) { int a = c->at[i]; if (a < 0) continue; if (a % 7 < 4) p->q[a / 7 * 4 + a % 7] = v[i]; else p->t[a / 7 * 3 + a % 7 - 4] = v[i]; }
    for (uint32_t j = 0; j < K.skel.joint_count; j++) unit(p->q + j * 4);
}
static void mixed(Pose *a, const Pose *b, float k) {      /* a, on its way to b */
    for (uint32_t j = 0; j < K.skel.joint_count; j++) {
        float *p = a->q + j * 4; const float *q = b->q + j * 4; float s = p[0] * q[0] + p[1] * q[1] + p[2] * q[2] + p[3] * q[3] < 0 ? -1.0f : 1.0f;
        for (int i = 0; i < 4; i++) p[i] = p[i] * (1 - k) + q[i] * s * k;
        unit(p); for (int i = 0; i < 3; i++) a->t[j * 3 + i] += (b->t[j * 3 + i] - a->t[j * 3 + i]) * k;
    }
}
static void wider(Pose *p, int bone, float k) {      /* the same swing, k times as far */
    if (bone < 0 || k == 1.0f) return;
    float *q = p->q + bone * 4, s = q[3] < 0 ? -1.0f : 1.0f, w = q[3] * s > 1 ? 1 : q[3] * s, half = acosf(w), sn = sinf(half); if (sn < 1e-4f) return;
    float h = half * k; if (h > 1.45f) h = 1.45f; float m = sinf(h) / sn * s; q[0] *= m; q[1] *= m; q[2] *= m; q[3] = cosf(h);
}

static float g_flat[VERTS_MAX * 6], g_fat[VERTS_MAX * 6], g_xyz[VERTS_MAX * 3]; static unsigned char g_rgb[VERTS_MAX * 4];
static void one(const BigoRaptor *d, float far_m, unsigned now) {
    static Pose p, b; float skin[BONES_MAX][16]; const float S = bigo_raptor_scale(); int dead = d->state == BIGO_RAPTOR_DEAD, n = (int)K.skin.index_count;
    sample(d->clip, d->phase, &p);
    if (d->clip == RAPTOR_CLIP_RUN) for (int i = 0; i < 6; i++) wider(&p, K.leg[i], i % 3 == 2 ? 1.0f + (d->swing - 1.0f) * 0.4f : d->swing);
    if (d->mix < 1.0f) { sample(d->was_clip, d->was_phase, &b); mixed(&b, &p, d->mix * d->mix * (3.0f - 2.0f * d->mix)); p = b; }
    if (!dead) {
        float cry = d->call_ms && now - d->call_ms < 700u ? sinf((float)(now - d->call_ms) / 700.0f * 3.14159f) : 0.0f, up = d->nod * 0.33f + (d->clip == RAPTOR_CLIP_RUN ? 4.0f : 0.0f) + 13.0f * cry, sway = sinf((float)now * 0.0042f + (float)d->slot * 1.7f) * (d->v > 8.0f ? 4.0f : 9.0f);
        turned(&p, K.neck1, d->look * 0.30f, up); turned(&p, K.neck2, d->look * 0.30f, up); turned(&p, K.head, d->look * 0.40f, up * 0.8f);
        if (K.jaw >= 0 && (cry > 0 || d->move == RAPTOR_LEAP || d->act == RAPTOR_CHARGE)) turned(&p, K.jaw, 0, -26.0f * (cry > 0.55f ? cry : d->move == RAPTOR_LEAP ? 1.0f : 0.45f));
        for (int i = 0; i < 3; i++) turned(&p, K.tail[i], -d->lean * 0.42f + sway * (0.5f + 0.5f * (float)i), 0);
    }
    gpose_compute_skin_matrices(&K.skel, p.q, p.t, skin);
    gpose_skin_mesh(&K.skin, (const float (*)[16])skin, g_flat);
    float a = d->yaw * 0.0174533f, sun[3] = { 0.32f, 0.88f, 0.34f }, lx = sun[0] * cosf(a) - sun[2] * sinf(a), lz = sun[0] * sinf(a) + sun[2] * cosf(a), hurt = d->hurt_ms && now - d->hurt_ms < 90u ? 0.45f : 0.0f, dim = dead ? 0.78f : 1.0f;
    for (int i = 0; i < n; i++) {
        const float *q = g_flat + i * 6; int m = K.of[i]; float up = q[3] * lx + q[4] * sun[1] + q[5] * lz, k = (0.70f + 0.34f * (up > 0 ? up : up * 0.55f)) * 1.12f * dim; if (m == K.eye && !dead) k = 1.25f;
        memcpy(g_xyz + i * 3, q, 12); for (int c = 0; c < 3; c++) { float v = K.ink[m][c] * k; v += (1.0f - v) * hurt; g_rgb[i * 4 + c] = (unsigned char)(v > 1 ? 255 : v * 255.0f); } g_rgb[i * 4 + 3] = 255;
    }
    float sink = dead ? (float)(int)(now - d->dead_ms) * 0.001f - 13.3f : 0.0f;
    glPushMatrix(); glTranslatef(d->x, d->y - (sink > 0 ? sink * 1.1f : 0.0f), d->z); glRotatef(d->yaw, 0, 1, 0);
    glTranslatef(0, 0.55f * S, 0); glRotatef(-d->pitch, 1, 0, 0); glRotatef(-d->lean, 0, 0, 1); glTranslatef(0, -0.55f * S, 0); glScalef(S, S, S);
    glEnableClientState(GL_VERTEX_ARRAY);
    if (far_m < 260.0f) {
        gpose_skin_mesh(&K.line, (const float (*)[16])skin, g_fat); float w = 0.0065f + 0.00022f * far_m; if (w > 0.05f) w = 0.05f;
        for (int i = 0; i < n; i++) for (int c = 0; c < 3; c++) g_fat[i * 3 + c] = g_fat[i * 6 + c] + g_fat[i * 6 + 3 + c] * w;      /* (in place: it only ever reads ahead) */
        glEnable(GL_CULL_FACE); glCullFace(GL_FRONT); glColor3f(0.035f, 0.04f, 0.035f); glVertexPointer(3, GL_FLOAT, 0, g_fat); glDrawArrays(GL_TRIANGLES, 0, n); glCullFace(GL_BACK); glDisable(GL_CULL_FACE);
    }
    glEnableClientState(GL_COLOR_ARRAY); glVertexPointer(3, GL_FLOAT, 0, g_xyz); glColorPointer(4, GL_UNSIGNED_BYTE, 0, g_rgb); glDrawArrays(GL_TRIANGLES, 0, n);
    glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
    glPopMatrix();
}

void bigo_raptors_draw(const BigoRun *r, unsigned now_ms) {
    int any = 0; for (int k = 0; k < BIGO_RAPTORS_MAX; k++) any |= r->raptors.one[k].state;
    if (!any || !bigo_raptors_ready()) return;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT | GL_POLYGON_BIT); glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D); glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST); glDisable(GL_CULL_FACE); glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE);
    for (int k = 0; k < BIGO_RAPTORS_MAX; k++) {
        const BigoRaptor *d = &r->raptors.one[k]; if (!d->state) continue;
        float eye[16], far_m; glPushMatrix(); glTranslatef(d->x, d->y + 3.0f, d->z); glGetFloatv(GL_MODELVIEW_MATRIX, eye); glPopMatrix();
        far_m = sqrtf(eye[12] * eye[12] + eye[13] * eye[13] + eye[14] * eye[14]); if (far_m > 460.0f || eye[14] > 10.0f) continue;
        one(d, far_m, now_ms);
    }
    glPopAttrib();
}

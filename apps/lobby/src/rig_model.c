/* rig_model.c -- see rig_model.h. */
#include "rig_model.h"
#include "../../../packages/goldenband/gpose.h"
#include "../../../packages/goldenband/gseq.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

static int load(RigModel *m, const char *base, const char *const *name, int names) {
    static GSeqClip q; char a[220], b[220];
    snprintf(a, sizeof a, "%s.gskel", base); if (!gskel_init(a, &m->skel)) return 0;
    snprintf(a, sizeof a, "%s.gmesh", base); if (!gmesh_init(a, &m->skin) || !gmesh_init(a, &m->line)) return 0;
    if (m->skel.joint_count > RIG_BONES_MAX || m->skin.index_count > RIG_VERTS_MAX || names > RIG_CLIPS_MAX) return 0;
    snprintf(a, sizeof a, "%s.gmat", base); FILE *f = fopen(a, "rb"); if (!f) return 0;
    while (m->inks < RIG_INKS_MAX && fgets(a, sizeof a, f)) {
        float c[3]; if (a[0] == '#' || sscanf(a, "%199s %f %f %f", b, &c[0], &c[1], &c[2]) != 4) continue;
        snprintf(m->ink_name[m->inks], sizeof m->ink_name[0], "%.15s", b); for (int i = 0; i < 3; i++) m->ink[m->inks][i] = powf(c[i] < 0 ? 0 : c[i], 1.0f / 2.2f); m->inks++;
    }
    fclose(f); if (!m->inks) return 0;
    for (uint32_t i = 0; i < m->skin.index_count; i++) { int k = (int)m->skin.vertices[m->skin.indices[i]].uv[0]; m->of[i] = (unsigned char)(k < 0 || k >= m->inks ? 0 : k); }
    /* for the line round it: the faces that meet in a point push it out the same way (not the two sides of one cloth: a coat and its lining) */
    for (uint32_t i = 0; i < m->line.vertex_count; i++) {
        float n[3] = { 0, 0, 0 }, l; const float *p = m->skin.vertices[i].position, *me = m->skin.vertices[i].normal;
        for (uint32_t j = 0; j < m->skin.vertex_count; j++) { const float *o = m->skin.vertices[j].position, *w = m->skin.vertices[j].normal; if (fabsf(p[0] - o[0]) + fabsf(p[1] - o[1]) + fabsf(p[2] - o[2]) < 1e-4f && me[0] * w[0] + me[1] * w[1] + me[2] * w[2] > -0.6f) for (int c = 0; c < 3; c++) n[c] += m->skin.vertices[j].normal[c]; }
        l = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]); if (l > 1e-4f) for (int c = 0; c < 3; c++) m->line.vertices[i].normal[c] = n[c] / l;
    }
    for (int k = 0; k < names; k++) {
        snprintf(a, sizeof a, "%s_%s.gband", base, name[k]); snprintf(b, sizeof b, "%s_%s.gband.json", base, name[k]);
        if (!gseq_clip_load(a, b, &q) || q.channel_count > 256) return 0;
        m->clip[k].c = q.clip;
        for (uint32_t i = 0; i < q.channel_count; i++) {
            char *dot = strrchr(q.channel_names[i], '.'); int bone = -1, part = -1; static const char *const PART[7] = { "qx", "qy", "qz", "qw", "tx", "ty", "tz" };
            if (dot) { *dot = 0; bone = gskel_find_joint(&m->skel, q.channel_names[i]); for (int c = 0; c < 7; c++) if (!strcmp(dot + 1, PART[c])) part = c; }
            m->clip[k].at[i] = (short)(bone >= 0 && part >= 0 ? bone * 7 + part : -1);
        }
        memset(&q, 0, sizeof q);                            /* (its numbers are the model's now) */
    }
    m->clips = names;
    return 1;
}
int rig_load(RigModel *m, const char *base, const char *const *name, int names) {
    if (!m->tried) { m->tried = 1; m->ready = load(m, base, name, names); if (!m->ready) fprintf(stderr, "[rig] %s is not there, or not whole\n", base); }
    return m->ready;
}
int rig_bone(const RigModel *m, const char *name) { return gskel_find_joint(&m->skel, name); }
int rig_ink(const RigModel *m, const char *name) { for (int i = 0; i < m->inks; i++) if (!strcmp(m->ink_name[i], name)) return i; return -1; }

/* ---- a pose ----------------------------------------------------------------------------------------------------------------------------------------- */
static void unit(float q[4]) { float l = sqrtf(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]); if (l < 1e-6f) { q[0] = q[1] = q[2] = 0; q[3] = 1; return; } for (int i = 0; i < 4; i++) q[i] /= l; }
static void times(const float a[4], const float b[4], float o[4]) {
    float r[4] = { a[3] * b[0] + a[0] * b[3] + a[1] * b[2] - a[2] * b[1], a[3] * b[1] - a[0] * b[2] + a[1] * b[3] + a[2] * b[0], a[3] * b[2] + a[0] * b[1] - a[1] * b[0] + a[2] * b[3], a[3] * b[3] - a[0] * b[0] - a[1] * b[1] - a[2] * b[2] };
    memcpy(o, r, sizeof r);
}
void rig_turn(RigPose *p, int bone, float yaw, float pitch) {
    if (bone < 0) return;
    float a = yaw * 0.00872665f, b = -pitch * 0.00872665f, y[4] = { 0, sinf(a), 0, cosf(a) }, x[4] = { sinf(b), 0, 0, cosf(b) }, e[4]; times(y, x, e); times(e, p->q + bone * 4, p->q + bone * 4); unit(p->q + bone * 4);
}
void rig_tilt(RigPose *p, int bone, float deg) {
    if (bone < 0) return;
    float a = -deg * 0.00872665f, z[4] = { 0, 0, sinf(a), cosf(a) }; times(z, p->q + bone * 4, p->q + bone * 4); unit(p->q + bone * 4);
}
void rig_sample(const RigModel *m, int clip, float deg, RigPose *p) {
    const RigClip *c = &m->clip[clip < 0 || clip >= m->clips ? 0 : clip]; float v[256], at = (deg < 0 ? deg + 360.0f : deg) / 360.0f * (float)(c->c.duration_ticks - 1); uint32_t k = at > 0 ? (uint32_t)at : 0, last = c->c.duration_ticks - 1;
    if (k > last) k = last;
    for (uint32_t j = 0; j < m->skel.joint_count; j++) { memcpy(p->q + j * 4, m->skel.joints[j].rest_rotation, 16); memcpy(p->t + j * 3, m->skel.joints[j].rest_translation, 12); }
    gb_blend(&c->c, k, k < last ? k + 1 : last, at - (float)k, v);
    for (uint32_t i = 0; i < c->c.num_channels; i++) { int a = c->at[i]; if (a < 0) continue; if (a % 7 < 4) p->q[a / 7 * 4 + a % 7] = v[i]; else p->t[a / 7 * 3 + a % 7 - 4] = v[i]; }
    for (uint32_t j = 0; j < m->skel.joint_count; j++) unit(p->q + j * 4);
}
static void joint(RigPose *a, const RigPose *b, uint32_t j, float k) {
    float *p = a->q + j * 4; const float *q = b->q + j * 4; float s = p[0] * q[0] + p[1] * q[1] + p[2] * q[2] + p[3] * q[3] < 0 ? -1.0f : 1.0f;
    for (int i = 0; i < 4; i++) p[i] = p[i] * (1 - k) + q[i] * s * k;
    unit(p); for (int i = 0; i < 3; i++) a->t[j * 3 + i] += (b->t[j * 3 + i] - a->t[j * 3 + i]) * k;
}
void rig_mix(const RigModel *m, RigPose *a, const RigPose *b, float k) { for (uint32_t j = 0; j < m->skel.joint_count; j++) joint(a, b, j, k); }
void rig_over(const RigModel *m, RigPose *a, const RigPose *b, int bone, float k) {
    unsigned char in[RIG_BONES_MAX] = { 0 }; if (bone < 0 || k <= 0) return;
    for (uint32_t j = 0; j < m->skel.joint_count; j++) { int up = m->skel.joints[j].parent_index; in[j] = (int)j == bone || (up >= 0 && in[up]); if (in[j]) joint(a, b, j, k); }      /* (a parent comes before its children) */
}
void rig_wider(RigPose *p, int bone, float k) {
    if (bone < 0 || k == 1.0f) return;
    float *q = p->q + bone * 4, s = q[3] < 0 ? -1.0f : 1.0f, w = q[3] * s > 1 ? 1 : q[3] * s, half = acosf(w), sn = sinf(half); if (sn < 1e-4f) return;
    float h = half * k; if (h > 1.45f) h = 1.45f; float m = sinf(h) / sn * s; q[0] *= m; q[1] *= m; q[2] *= m; q[3] = cosf(h);
}

/* ---- on the screen ------------------------------------------------------------------------------------------------------------------------------------ */
void rig_ink_plain(RigInk *k) { memset(k, 0, sizeof *k); k->dim = 1.0f; k->glow = -1; k->line[0] = 0.035f; k->line[1] = 0.04f; k->line[2] = 0.035f; }
void rig_begin(void) {
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT | GL_POLYGON_BIT);
    glDisable(GL_LIGHTING); glDisable(GL_TEXTURE_2D); glDisable(GL_BLEND); glDisable(GL_ALPHA_TEST); glDisable(GL_CULL_FACE); glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE);
}
void rig_end(void) { glPopAttrib(); }
void rig_draw(const RigModel *m, const RigPose *p, const RigInk *ink) {
    static float flat[RIG_VERTS_MAX * 6], fat[RIG_VERTS_MAX * 6], xyz[RIG_VERTS_MAX * 3]; static unsigned char rgb[RIG_VERTS_MAX * 4];
    float skin[RIG_BONES_MAX][16]; int n = (int)m->skin.index_count;
    gpose_compute_skin_matrices(&m->skel, p->q, p->t, skin);
    gpose_skin_mesh(&m->skin, (const float (*)[16])skin, flat);
    float a = ink->yaw * 0.0174533f, sun[3] = { 0.32f, 0.88f, 0.34f }, lx = sun[0] * cosf(a) - sun[2] * sinf(a), lz = sun[0] * sinf(a) + sun[2] * cosf(a), ly = sun[1];
    if (ink->lies != 0) { float b = ink->lies * 0.0174533f, y = ly * cosf(b) + lz * sinf(b); lz = lz * cosf(b) - ly * sinf(b); ly = y; }
    for (int i = 0; i < n; i++) {
        const float *q = flat + i * 6; int c_ = m->of[i]; const float *c0 = ink->paint[c_] ? ink->paint[c_] : m->ink[c_];
        float up = q[3] * lx + q[4] * ly + q[5] * lz, k = (0.70f + 0.34f * (up > 0 ? up : up * 0.55f)) * 1.12f * ink->dim; if (c_ == ink->glow) k = 1.25f;
        memcpy(xyz + i * 3, q, 12); for (int c = 0; c < 3; c++) { float v = c0[c] * k; v += (1.0f - v) * ink->hurt; rgb[i * 4 + c] = (unsigned char)(v > 1 ? 255 : v < 0 ? 0 : v * 255.0f); } rgb[i * 4 + 3] = 255;
    }
    glEnableClientState(GL_VERTEX_ARRAY);
    if (ink->line_m > 0) {
        gpose_skin_mesh(&m->line, (const float (*)[16])skin, fat);
        for (int i = 0; i < n; i++) for (int c = 0; c < 3; c++) fat[i * 3 + c] = fat[i * 6 + c] + fat[i * 6 + 3 + c] * ink->line_m;      /* (in place: it only ever reads ahead) */
        glEnable(GL_CULL_FACE); glCullFace(GL_FRONT); glColor3f(ink->line[0], ink->line[1], ink->line[2]); glVertexPointer(3, GL_FLOAT, 0, fat); glDrawArrays(GL_TRIANGLES, 0, n); glCullFace(GL_BACK); glDisable(GL_CULL_FACE);
    }
    glEnableClientState(GL_COLOR_ARRAY); glVertexPointer(3, GL_FLOAT, 0, xyz); glColorPointer(4, GL_UNSIGNED_BYTE, 0, rgb); glDrawArrays(GL_TRIANGLES, 0, n);
    glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
}

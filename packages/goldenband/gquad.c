// gquad.c — see gquad.h.
#include "gquad.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "gquad_rules.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define FADE 10
static Bytes buf(const float *f, int floats) { Bytes b; b.data = (void *)f; b.len = floats * 4; return b; }
#define MODEL(m) buf(m, 704)
#define STATE(q) buf((q)->s, 128)
#define WORK(q) buf((q)->w, 1088)

// ---------------------------------------------------------------- the kit

static void full_inertia(const double pq[4], const double pm[3], float out[6]) {
    double R[3][3], I[3][3] = {{0}};
    for (int c = 0; c < 3; c++) {
        double e[3] = {c == 0, c == 1, c == 2}, v[3];
        grb_quat_rotate(pq, e, v);
        for (int r = 0; r < 3; r++) R[r][c] = v[r];
    }
    for (int i = 0; i < 3; i++)
        for (int j = 0; j < 3; j++)
            for (int a = 0; a < 3; a++) I[i][j] += R[i][a] * pm[a] * R[j][a];
    out[0] = (float)I[0][0]; out[1] = (float)I[1][1]; out[2] = (float)I[2][2];
    out[3] = (float)I[0][1]; out[4] = (float)I[0][2]; out[5] = (float)I[1][2];
}

static int build_model(GQuadKit *k) {
    const GRobot *r = &k->robot;
    float *m = k->model;
    memset(m, 0, sizeof k->model);
    if (!r->floating || r->joint_count != GQUAD_JOINTS || r->foot_count != 4 || r->point_count - r->foot_count > 24) return 0;
    m[0] = (float)r->base_mass;
    for (int i = 0; i < 3; i++) m[1 + i] = (float)r->base_com[i];
    full_inertia(r->base_principal_quat, r->base_principal_moments, m + 4);
    for (int j = 0; j < GQUAD_JOINTS; j++) {
        const GRobotJoint *q = &r->joints[j];
        float *g = m + 16 + 32 * j;
        // The rules know legs of a roll joint and two pitch joints, unturned in their parents; say so if a robot is different.
        int want_parent = j % 3 ? j - 1 : -1, along = j % 3 ? 1 : 0;
        if (q->parent != want_parent || q->axis[along] < 0.999 || fabs(q->origin_quat[3]) < 0.999999) return 0;
        for (int i = 0; i < 3; i++) { g[i] = (float)q->origin_xyz[i]; g[5 + i] = (float)q->com[i]; }
        g[3] = (float)along; g[4] = (float)q->mass;
        full_inertia(q->principal_quat, q->principal_moments, g + 8);
        const GRobotServo *v = &q->servo;
        const double rest[14] = {q->lower, q->upper, v->armature, q->damping, v->torque_same, v->torque_opposite, v->speed_knee, v->speed_free,
                                 v->friction_static, v->friction_dynamic, v->friction_speed, v->kp, v->kd, v->home};
        for (int i = 0; i < 14; i++) g[14 + i] = (float)rest[i];
        k->home[j] = v->home;
    }
    for (int leg = 0; leg < 4; leg++) {
        const GRobotPoint *p = &r->points[leg];
        if (p->link != leg * 3 + 2) return 0;
        for (int i = 0; i < 3; i++) m[400 + 8 * leg + i] = (float)p->xyz[i];
        m[403 + 8 * leg] = (float)p->radius;
    }
    // The ground: a stiff rubber foot on something hard. 74 kg on four feet sinks 4 mm.
    const float world[11] = {9.81f, 50000.f, 350.f, 20000.f, 120.f, 0.8f, 1500.f, 15.f, (float)(r->point_count - 4), 600.f, 0.05f};
    memcpy(m + 432, world, sizeof world);
    for (uint32_t i = 4; i < r->point_count; i++) {
        float *g = m + 448 + 8 * (i - 4);
        g[0] = (float)(r->points[i].link + 1);
        for (int a = 0; a < 3; a++) g[1 + a] = (float)r->points[i].xyz[a];
        g[4] = (float)r->points[i].radius;
    }
    memcpy(k->limp, m, sizeof k->limp);
    for (int j = 0; j < GQUAD_JOINTS; j++) { k->limp[16 + 32 * j + 25] = 0.f; k->limp[16 + 32 * j + 26] = 1.5f; }
    return 1;
}

static void foot_places(const GQuadKit *k, const float *angles, double z[4]) {
    static float s[128], w[1088];
    memset(s, 0, sizeof s);
    s[6] = 1.f;
    memcpy(s + 13, angles, 12 * sizeof(float));
    gbq_frames_(MODEL(k->model), buf(s, 128), buf(w, 1088));
    for (int leg = 0; leg < 4; leg++) {
        const float *l = w + 64 * (leg * 3 + 3), *f = k->model + 400 + 8 * leg;
        z[leg] = l[11] + l[2] * f[0] + l[5] * f[1] + l[8] * f[2] - f[3];
    }
}

// Which feet the clip means to have on the ground: those at the height of its lowest.
static void read_steps(GQuadKit *k) {
    for (int c = 0; c < GQUAD_CLIPS; c++) {
        double low = 0, z[4];
        for (uint32_t t = 0; t < k->clip[c].duration_ticks; t++) { foot_places(k, gb_sample(&k->clip[c], t), z); for (int l = 0; l < 4; l++) if (z[l] < low) low = z[l]; }
        for (uint32_t t = 0; t < k->clip[c].duration_ticks && t < 256; t++) {
            foot_places(k, gb_sample(&k->clip[c], t), z);
            for (int l = 0; l < 4; l++) k->down[c][t][l] = z[l] < low + 0.012;
        }
        if (c == GQUAD_CLIP_STAND) k->stand_height = -low;
    }
}

int gquad_kit_load(GQuadKit *k, const char *dir) {
    static const char *const clips[GQUAD_CLIPS] = {"stand", "walk", "trot", "run", "leap", "step"}, *const nets[GQUAD_NETS] = {"go", "leap", "rise"};
    char path[512];
    memset(k, 0, sizeof *k);
    snprintf(path, sizeof path, "%s/dog.grobot", dir);
    if (!grobot_init(path, &k->robot) || !build_model(k)) return 0;
    for (int i = 0; i < GQUAD_CLIPS; i++) {
        snprintf(path, sizeof path, "%s/dog_%s.gband", dir, clips[i]);
        if (!gb_init(path, &k->clip[i]) || k->clip[i].num_channels != GQUAD_JOINTS || k->clip[i].duration_ticks > 256 || !gb_verify(&k->clip[i])) { gquad_kit_free(k); return 0; }
    }
    read_steps(k);
    int all = 1;
    for (int i = 0; i < GQUAD_NETS; i++) {
        snprintf(path, sizeof path, "%s/dog_%s.gpolicy", dir, nets[i]);
        GPolNet *n = &k->net[i];
        k->has_net[i] = gpol_load(path, n) && n->eyes == GQUAD_EYES && n->out == GQUAD_JOINTS && !memcmp(n->robot_hash, k->robot.spec_hash, 32);
        all = all && k->has_net[i];
    }
    k->ready = all;
    return all;
}

void gquad_kit_free(GQuadKit *k) {
    for (int i = 0; i < GQUAD_CLIPS; i++) gb_free(&k->clip[i]);
    k->ready = 0;
}

void gquad_kit_vary(const GQuadKit *k, float m[704], double strength, double grip, double mass) {
    memcpy(m, k->model, sizeof k->model);
    m[0] *= (float)mass;
    for (int i = 4; i < 10; i++) m[i] *= (float)mass;
    m[437] *= (float)grip;
    for (int j = 0; j < GQUAD_JOINTS; j++) { m[16 + 32 * j + 18] *= (float)strength; m[16 + 32 * j + 19] *= (float)strength; }
}

void gquad_leg_left(const GQuadKit *k, float m[704], int leg, double left) {
    for (int j = leg * 3; j < leg * 3 + 3; j++) for (int i = 18; i < 20; i++) m[16 + 32 * j + i] = (float)(k->model[16 + 32 * j + i] * left);
}

// ---------------------------------------------------------------- one robot

static void axes_of(const GQuad *q, double X[3], double Y[3], double Z[3]) {
    double x = q->s[3], y = q->s[4], z = q->s[5], w = q->s[6];
    X[0] = 1 - 2 * (y * y + z * z); X[1] = 2 * (x * y + z * w); X[2] = 2 * (x * z - y * w);
    Y[0] = 2 * (x * y - z * w); Y[1] = 1 - 2 * (x * x + z * z); Y[2] = 2 * (y * z + x * w);
    Z[0] = 2 * (x * z + y * w); Z[1] = 2 * (y * z - x * w); Z[2] = 1 - 2 * (x * x + y * y);
}

double gquad_yaw(const GQuad *q) { double X[3], Y[3], Z[3]; axes_of(q, X, Y, Z); return atan2(X[1], X[0]); }

double gquad_speed(const GQuad *q) {
    double X[3], Y[3], Z[3];
    axes_of(q, X, Y, Z);
    double l = hypot(X[0], X[1]);
    return l > 1e-6 ? (q->s[7] * X[0] + q->s[8] * X[1]) / l : 0;
}

static void start(GQuad *q, GQuadSkill skill) { q->skill = skill; q->t = 0; q->upright = 0; }

void gquad_place(const GQuadKit *k, GQuad *q, double x, double y, double z, double yaw) {
    memset(q, 0, sizeof *q);
    q->s[0] = (float)x; q->s[1] = (float)y; q->s[2] = (float)(z + k->stand_height);
    q->s[5] = (float)sin(yaw / 2); q->s[6] = (float)cos(yaw / 2);
    const float *stand = gb_sample(&k->clip[GQUAD_CLIP_STAND], 0);
    memcpy(q->s + 13, stand, 12 * sizeof(float));
    memcpy(q->s + 49, stand, 12 * sizeof(float));
    memcpy(q->ref, stand, sizeof q->ref);
    for (int l = 0; l < 4; l++) { q->s[104 + 4 * l + 2] = 1.f; q->s[104 + 4 * l + 3] = (float)z; q->ref_down[l] = 1; }
    q->s[122] = 1.f; q->s[123] = (float)z;
    q->up = 1; q->height = k->stand_height; q->ground_n[2] = 1;
    gbq_frames_(MODEL(k->model), STATE(q), WORK(q));
}

void gquad_want(GQuad *q, double ahead, double left, double turn) { q->want[0] = ahead; q->want[1] = left; q->want[2] = turn; }

int gquad_leap(GQuad *q, double metres) {
    if (q->skill != GQUAD_GO || q->up < 0.8) return 0;
    double v = q->leap_speed = gquad_speed(q);
    q->leap = metres < gbg_leap_least(v) ? gbg_leap_least(v) : metres > gbg_leap_most(v) ? gbg_leap_most(v) : metres;
    start(q, GQUAD_LEAP);
    return 1;
}
void gquad_limp(GQuad *q) { if (q->skill != GQUAD_LIMP) start(q, GQUAD_LIMP); }
void gquad_rise(GQuad *q) { start(q, GQUAD_RISE); }

void gquad_shift(GQuad *q, double dx, double dy, double dz) {
    const double d[3] = {dx, dy, dz};
    for (int i = 0; i < 3; i++) { q->s[i] += (float)d[i]; for (int l = 0; l < 4; l++) q->s[72 + 8 * l + i] += (float)d[i]; }
    for (int l = 0; l < 5; l++) { float *g = q->s + 104 + 4 * l; g[3] += (float)(g[0] * dx + g[1] * dy + g[2] * dz); }
}

// A blow is over long before a tick is: spread over one, as a force on the trunk and the turn it gives.
void gquad_shove(const GQuadKit *k, GQuad *q, const double J[3], const double at[3]) {
    (void)k;
    double r[3], f[3];
    for (int i = 0; i < 3; i++) { r[i] = at[i] - q->s[i]; f[i] = J[i] * gbg_ticks(); }
    for (int i = 0; i < 3; i++) q->s[61 + i] += (float)f[i];
    q->s[64] += (float)(r[1] * f[2] - r[2] * f[1]);
    q->s[65] += (float)(r[2] * f[0] - r[0] * f[2]);
    q->s[66] += (float)(r[0] * f[1] - r[1] * f[0]);
}

void gquad_eyes(const GQuadKit *k, const GQuad *q, float e[GQUAD_EYES]) {
    double X[3], Y[3], Z[3];
    axes_of(q, X, Y, Z);
    const double *ax[3] = {X, Y, Z};
    memset(e, 0, GQUAD_EYES * sizeof *e);
    for (int i = 0; i < 3; i++) {
        e[i] = (float)-ax[i][2];
        for (int a = 0; a < 3; a++) { e[3 + i] += (float)(ax[i][a] * q->s[10 + a]); e[6 + i] += (float)(ax[i][a] * q->s[7 + a]); }
        e[9 + i] = q->skill == GQUAD_GO ? (float)q->eased[i] : 0.f;
    }
    for (int j = 0; j < 12; j++) { e[12 + j] = q->s[13 + j] - (float)k->home[j]; e[24 + j] = q->s[25 + j]; e[36 + j] = q->last[j]; }
    if (q->skill == GQUAD_GO) {
        if (q->gait) { e[48] = (float)sin(2 * M_PI * q->cycle); e[49] = (float)cos(2 * M_PI * q->cycle); }
        e[50 + q->gait] = 1.f;
    }
    e[54] = (float)(q->height - k->stand_height);
    for (int l = 0; l < 4; l++) e[55 + l] = q->s[72 + 8 * l + 3];
    for (int a = 0; a < 3; a++) { e[59] += (float)(X[a] * q->ground_n[a]); e[60] += (float)(Y[a] * q->ground_n[a]); }
    if (q->skill == GQUAD_LEAP) { e[61] = (float)q->t / (float)gbg_leap_ticks(); e[62] = (float)(q->leap / 7.0); }
    if (q->skill == GQUAD_RISE) e[61] = (float)fmin(1.0, (double)q->t / gbg_rise_ticks());
    e[63] = 1.f;
    for (int i = 0; i < GQUAD_EYES; i++) {
        float v = e[i] * (float)gbg_eye_scale(i);
        e[i] = v > 5.f ? 5.f : v < -5.f ? -5.f : v; // NaN-free by construction; a robot flung hard still sees numbers it knows
    }
}

static void clip_at(const GBClip *c, double cycle, float out[12], uint32_t *tick) {
    double p = cycle * c->duration_ticks;
    uint32_t a = (uint32_t)p % c->duration_ticks;
    gb_blend(c, a, (a + 1) % c->duration_ticks, (float)(p - floor(p)), out);
    *tick = a;
}

// A gait's clip for this speed. The walk begins on the spot: feet up and down, no stride (a dog turning where it stands).
static void gait_at(const GQuadKit *k, int gait, double speed, double cycle, float out[12], uint32_t *tick) {
    clip_at(&k->clip[gait], cycle, out, tick);
    double u = gbg_stride(gait, speed);
    if (u >= 1) return;
    float spot[12];
    uint32_t t;
    clip_at(&k->clip[GQUAD_CLIP_STEP], cycle, spot, &t);
    for (int j = 0; j < 12; j++) out[j] = spot[j] + (out[j] - spot[j]) * (float)u;
}

static void next_ref(const GQuadKit *k, GQuad *q) {
    uint32_t t;
    if (q->skill == GQUAD_GO) {
        q->eased[0] = gbg_ease(q->eased[0], q->want[0], fabs(q->want[0]) > fabs(q->eased[0]) ? gbg_speed_up() : gbg_slow_down());
        q->eased[1] = gbg_ease(q->eased[1], q->want[1], 0.05);
        double turn = gbg_turn_most(q->eased[0]), want = q->want[2] > turn ? turn : q->want[2] < -turn ? -turn : q->want[2];
        q->eased[2] = gbg_ease(q->eased[2], want, 0.25);
        int g = gbg_gait(q->gait, hypot(q->eased[0], q->eased[1]), q->eased[2]);
        if (g != q->gait) { q->was_gait = q->gait; q->gait = g; q->fade = FADE; }
        q->cycle += gbg_hz(q->gait, hypot(q->eased[0], q->eased[1])) / gbg_ticks();
        q->cycle -= floor(q->cycle);
        double v = hypot(q->eased[0], q->eased[1]);
        gait_at(k, q->gait, v, q->cycle, q->ref, &t);
        memcpy(q->ref_down, k->down[q->gait][t], 4);
        if (q->fade > 0) {
            float old[12]; uint32_t o;
            gait_at(k, q->was_gait, v, q->cycle, old, &o);
            for (int j = 0; j < 12; j++) q->ref[j] += (old[j] - q->ref[j]) * (float)q->fade / FADE;
            q->fade--;
        }
    } else if (q->skill == GQUAD_LEAP) {
        const GBClip *c = &k->clip[GQUAD_CLIP_LEAP];
        t = (uint32_t)q->t < c->duration_ticks ? (uint32_t)q->t : c->duration_ticks - 1;
        memcpy(q->ref, gb_sample(c, t), sizeof q->ref);
        memcpy(q->ref_down, k->down[GQUAD_CLIP_LEAP][t], 4);
    } else {
        memcpy(q->ref, gb_sample(&k->clip[GQUAD_CLIP_STAND], 0), sizeof q->ref);
        memset(q->ref_down, 1, 4);
    }
}

static void feel_ground(const GQuadKit *k, GQuad *q, GQuadGround ground, void *ctx) {
    for (int l = 0; l < 5; l++) { // four feet, then the trunk
        double z = 0, n[3] = {0, 0, 1}, x = q->s[0], y = q->s[1];
        if (l < 4) {
            const float *c = q->w + 64 * (l * 3 + 3), *f = k->model + 400 + 8 * l;
            x += c[9] + c[0] * f[0] + c[3] * f[1] + c[6] * f[2];
            y += c[10] + c[1] * f[0] + c[4] * f[1] + c[7] * f[2];
        }
        if (ground) ground(ctx, x, y, &z, n);
        float *g = q->s + 104 + 4 * l;
        for (int i = 0; i < 3; i++) g[i] = (float)n[i];
        g[3] = (float)(n[0] * x + n[1] * y + n[2] * z);
        if (l == 4) { memcpy(q->ground_n, n, sizeof q->ground_n); q->height = q->s[2] - z; }
    }
}

void gquad_act(const GQuadKit *k, const float *model, GQuad *q, const float a[12], GQuadGround ground, void *ctx) {
    next_ref(k, q);
    for (int j = 0; j < 12; j++) {
        float v = a ? a[j] : 0.f;
        v = v > 1.f ? 1.f : v < -1.f ? -1.f : v;
        if (!(v == v)) v = 0.f;
        q->last[j] = v;
        q->s[49 + j] = q->ref[j] + v * (float)(q->skill == GQUAD_RISE ? gbg_rise_reach(j % 3) : gbg_reach(j % 3));
    }
    float was[4];
    for (int l = 0; l < 4; l++) was[l] = q->s[72 + 8 * l + 3];
    feel_ground(k, q, ground, ctx);
    const float *m = q->skill == GQUAD_LIMP ? k->limp : model ? model : k->model;
    gbq_step_(MODEL(m), STATE(q), WORK(q), 1.0 / (gbg_ticks() * gbg_substeps()), gbg_substeps());
    memset(q->s + 61, 0, 6 * sizeof(float));
    gbq_frames_(MODEL(m), STATE(q), WORK(q));
    double X[3], Y[3], Z[3];
    axes_of(q, X, Y, Z);
    q->up = Z[0] * q->ground_n[0] + Z[1] * q->ground_n[1] + Z[2] * q->ground_n[2];
    q->height = (q->s[0] * q->ground_n[0] + q->s[1] * q->ground_n[1] + q->s[2] * q->ground_n[2] - q->s[123]) / (q->ground_n[2] > 0.3 ? q->ground_n[2] : 0.3);
    for (int l = 0; l < 4; l++) { q->load[l] = q->s[72 + 8 * l + 4]; q->step[l] = was[l] < 0.5f && q->s[72 + 8 * l + 3] > 0.5f; }
    q->t++;
}

void gquad_tick(const GQuadKit *k, const float *model, GQuad *q, GQuadGround ground, void *ctx) {
    float x[GQUAD_EYES + 2 * GPOL_MAX_LAYER + GQUAD_JOINTS], a[12] = {0};
    if (q->skill != GQUAD_LIMP && k->has_net[q->skill]) {
        gquad_eyes(k, q, x);
        gpol_run(&k->net[q->skill], x, a);
    }
    gquad_act(k, model, q, a, ground, ctx);
    switch (q->skill) {
    case GQUAD_GO:
        if (gbg_down(q->up, q->height)) start(q, GQUAD_RISE);
        break;
    case GQUAD_LEAP:
        if (q->t >= gbg_leap_ticks()) { start(q, gbg_down(q->up, q->height) ? GQUAD_RISE : GQUAD_GO); q->gait = q->was_gait = GQUAD_CLIP_TROT; q->fade = 0; q->eased[0] = fmax(0, fmin(gquad_speed(q), gbg_top_speed())); q->eased[1] = q->eased[2] = 0; }
        break;
    case GQUAD_RISE:
        q->upright = gbg_upright(q->up, q->height) ? q->upright + 1 : 0;
        if (q->upright >= gbg_up_again()) { start(q, GQUAD_GO); q->gait = q->was_gait = 0; q->fade = 0; memset(q->eased, 0, sizeof q->eased); }
        break;
    default: break;
    }
}

void gquad_look(const GQuadKit *k, GQuad *q) { gbq_frames_(MODEL(k->model), STATE(q), WORK(q)); }
void gquad_link(const GQuad *q, int l, double pos[3], double axes[9]) {
    const float *r = q->w + 64 * l;
    for (int i = 0; i < 3; i++) pos[i] = (double)q->s[i] + r[9 + i];
    for (int i = 0; i < 9; i++) axes[i] = r[i];
}

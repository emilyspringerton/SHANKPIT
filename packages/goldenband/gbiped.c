// gbiped.c — see gbiped.h.
#include "gbiped.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "gquad_rules.h"

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define FADE 10
#define CHANNELS (GBIPED_JOINTS + 4) // the angles, then: left foot down, right foot down, hip height, lean
#define J GBIPED_JOINTS
enum { ANGLE = 128, SPEED = 148, TORQUE = 168, TARGET = 188 };
static Bytes buf(const float *f, int floats) { Bytes b; b.data = (void *)f; b.len = floats * 4; return b; }
#define MODEL(m) buf(m, GBIPED_MODEL)
#define STATE(q) buf((q)->s, GBIPED_STATE)
#define WORK(q) buf((q)->w, GBIPED_WORK)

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

static int build_model(GBipedKit *k) {
    // The rules (biped_gait.prn: reach, eyes, mirror) know these joints, in this order; a robot that is different says so here.
    static const int parent[J] = {-1, 0, 1, 2, 3, 4, -1, 6, 7, 8, 9, 10, -1, 12, 13, 14}, axis[J] = {0, 2, 1, 1, 1, 1, 0, 2, 1, 1, 1, 1, 2, 1, 2, 1}, foot[4] = {4, 5, 10, 11};
    const GRobot *r = &k->robot;
    float *m = k->model;
    memset(m, 0, sizeof k->model);
    if (!r->floating || r->joint_count != J || r->foot_count != 4 || r->point_count - r->foot_count > 24) return 0;
    m[0] = (float)r->base_mass;
    for (int i = 0; i < 3; i++) m[1 + i] = (float)r->base_com[i];
    full_inertia(r->base_principal_quat, r->base_principal_moments, m + 4);
    m[10] = J;
    for (int j = 0; j < J; j++) {
        const GRobotJoint *q = &r->joints[j];
        float *g = m + 704 + 32 * j;
        if (q->parent != parent[j] || q->axis[axis[j]] < 0.999 || fabs(q->origin_quat[3]) < 0.999999) return 0;
        for (int i = 0; i < 3; i++) { g[i] = (float)q->origin_xyz[i]; g[5 + i] = (float)q->com[i]; }
        g[3] = (float)axis[j]; g[4] = (float)q->mass; g[28] = (float)(q->parent + 1);
        full_inertia(q->principal_quat, q->principal_moments, g + 8);
        const GRobotServo *v = &q->servo;
        const double rest[14] = {q->lower, q->upper, v->armature, q->damping, v->torque_same, v->torque_opposite, v->speed_knee, v->speed_free,
                                 v->friction_static, v->friction_dynamic, v->friction_speed, v->kp, v->kd, v->home};
        for (int i = 0; i < 14; i++) g[14 + i] = (float)rest[i];
        k->home[j] = v->home;
    }
    for (int f = 0; f < 4; f++) {
        const GRobotPoint *p = &r->points[f];
        if (p->link != foot[f]) return 0;
        for (int i = 0; i < 3; i++) m[400 + 8 * f + i] = (float)p->xyz[i];
        m[403 + 8 * f] = (float)p->radius; m[404 + 8 * f] = (float)(p->link + 1);
    }
    // The ground: gquad's, for less than half the weight on half the feet; claws hold better than rubber.
    const float world[11] = {9.81f, 40000.f, 130.f, 16000.f, 55.f, 1.0f, 900.f, 9.f, (float)(r->point_count - 4), 350.f, 0.05f};
    memcpy(m + 432, world, sizeof world);
    for (uint32_t i = 4; i < r->point_count; i++) {
        float *g = m + 448 + 8 * (i - 4);
        g[0] = (float)(r->points[i].link + 1);
        for (int a = 0; a < 3; a++) g[1 + a] = (float)r->points[i].xyz[a];
        g[4] = (float)r->points[i].radius;
        // How light it is there, turning about its joint alone: that is all an explicit step has to push against. (tree_dyn.prn, gbt-body-down)
        if (r->points[i].link >= 0) {
            const GRobotJoint *q = &r->joints[r->points[i].link];
            const float *b = m + 704 + 32 * r->points[i].link;
            const double *x = r->points[i].xyz, h = 1.0 / (gbb_ticks() * gbb_substeps());
            double reach = x[0] * x[0] + x[1] * x[1] + x[2] * x[2], turn = b[9] + q->mass * (q->com[0] * q->com[0] + q->com[2] * q->com[2]) + q->servo.armature;
            double weight = turn / fmax(reach, 1e-3), soft = 0.7 * weight / (h * fmax(world[2], world[9]));
            g[5] = (float)(weight > q->mass * 40 || soft > 1 ? 1 : soft);
        }
    }
    memcpy(k->limp, m, sizeof k->limp);
    for (int j = 0; j < J; j++) { float *g = k->limp + 704 + 32 * j; g[25] = j >= 12 ? 3.f : 0.f; g[26] = j >= 12 ? .5f : .9f; }
    return 1;
}

static double lowest(const GBipedKit *k, const float *angles) {
    static float s[GBIPED_STATE], w[GBIPED_WORK];
    double low = 0;
    memset(s, 0, sizeof s);
    s[6] = 1.f;
    memcpy(s + ANGLE, angles, J * sizeof(float));
    gbt_frames_(MODEL(k->model), buf(s, GBIPED_STATE), buf(w, GBIPED_WORK));
    for (int f = 0; f < 4; f++) {
        const float *p = k->model + 400 + 8 * f, *l = w + gbt_rec((int)p[4]);
        double z = l[11] + l[2] * p[0] + l[5] * p[1] + l[8] * p[2] - p[3];
        if (z < low) low = z;
    }
    return low;
}

static void read_stances(GBipedKit *k) {
    for (int c = 0; c < GBIPED_CLIPS; c++) {
        double all = 0;
        for (int f = 0; f < 2; f++) {
            double x = 0, y = 0, n = k->clip[c].duration_ticks;
            for (uint32_t t = 0; t < k->clip[c].duration_ticks; t++) if (gb_sample(&k->clip[c], t)[J + f] > 0.5f) { x += cos(2 * M_PI * (t + .5) / n); y += sin(2 * M_PI * (t + .5) / n); all += .5 / n; }
            k->mid[c][f] = atan2(y, x) / (2 * M_PI);
        }
        k->duty[c] = all;
    }
    k->stand_height = -lowest(k, gb_sample(&k->clip[GBIPED_CLIP_STAND], 0));
}

int gbiped_kit_load(GBipedKit *k, const char *dir) {
    static const char *const clips[GBIPED_CLIPS] = {"stand", "walk", "run", "sprint", "sneak", "tuck", "reach"}, *const nets[GBIPED_NETS] = {"go", "rise"};
    char path[512];
    memset(k, 0, sizeof *k);
    snprintf(path, sizeof path, "%s/raptor.grobot", dir);
    if (!grobot_init(path, &k->robot) || !build_model(k)) return 0;
    for (int i = 0; i < GBIPED_CLIPS; i++) {
        snprintf(path, sizeof path, "%s/raptor_%s.gband", dir, clips[i]);
        if (!gb_init(path, &k->clip[i]) || k->clip[i].num_channels != CHANNELS || !k->clip[i].duration_ticks || !gb_verify(&k->clip[i])) { gbiped_kit_free(k); return 0; }
    }
    read_stances(k);
    int all = 1;
    for (int i = 0; i < GBIPED_NETS; i++) {
        snprintf(path, sizeof path, "%s/raptor_%s.gpolicy", dir, nets[i]);
        GPolNet *n = &k->net[i];
        k->has_net[i] = gpol_load(path, n) && n->eyes == GBIPED_EYES && n->out == GBIPED_ANSWERS && !memcmp(n->robot_hash, k->robot.spec_hash, 32);
        all = all && k->has_net[i];
    }
    k->ready = all;
    return all;
}

void gbiped_kit_free(GBipedKit *k) {
    for (int i = 0; i < GBIPED_CLIPS; i++) gb_free(&k->clip[i]);
    k->ready = 0;
}

void gbiped_kit_vary(const GBipedKit *k, float m[GBIPED_MODEL], double strength, double grip, double mass) {
    memcpy(m, k->model, sizeof k->model);
    m[0] *= (float)mass;
    for (int i = 4; i < 10; i++) m[i] *= (float)mass;
    m[437] *= (float)grip;
    for (int j = 0; j < J; j++) { m[704 + 32 * j + 18] *= (float)strength; m[704 + 32 * j + 19] *= (float)strength; }
}
void gbiped_leg_left(const GBipedKit *k, float m[GBIPED_MODEL], int leg, double left) {
    for (int j = leg * 6; j < leg * 6 + 6; j++) for (int i = 18; i < 20; i++) m[704 + 32 * j + i] = (float)(k->model[704 + 32 * j + i] * left);
}

// ---------------------------------------------------------------- one robot

static void axes_of(const GBiped *q, double X[3], double Y[3], double Z[3]) {
    double x = q->s[3], y = q->s[4], z = q->s[5], w = q->s[6];
    X[0] = 1 - 2 * (y * y + z * z); X[1] = 2 * (x * y + z * w); X[2] = 2 * (x * z - y * w);
    Y[0] = 2 * (x * y - z * w); Y[1] = 1 - 2 * (x * x + z * z); Y[2] = 2 * (y * z + x * w);
    Z[0] = 2 * (x * z + y * w); Z[1] = 2 * (y * z - x * w); Z[2] = 1 - 2 * (x * x + y * y);
}
double gbiped_yaw(const GBiped *q) { double X[3], Y[3], Z[3]; axes_of(q, X, Y, Z); return atan2(X[1], X[0]); }
double gbiped_speed(const GBiped *q) {
    double X[3], Y[3], Z[3];
    axes_of(q, X, Y, Z);
    double l = hypot(X[0], X[1]);
    return l > 1e-6 ? (q->s[7] * X[0] + q->s[8] * X[1]) / l : 0;
}

static void start(GBiped *q, GBipedSkill skill) { q->skill = skill; q->t = 0; q->upright = 0; q->air = 0; }

void gbiped_place(const GBipedKit *k, GBiped *q, double x, double y, double z, double yaw) {
    memset(q, 0, sizeof *q);
    q->s[0] = (float)x; q->s[1] = (float)y; q->s[2] = (float)(z + k->stand_height);
    q->s[5] = (float)sin(yaw / 2); q->s[6] = (float)cos(yaw / 2);
    const float *stand = gb_sample(&k->clip[GBIPED_CLIP_STAND], 0);
    memcpy(q->s + ANGLE, stand, J * sizeof(float));
    memcpy(q->s + TARGET, stand, J * sizeof(float));
    memcpy(q->ref, stand, sizeof q->ref);
    q->ref_height = k->stand_height; q->ref_down[0] = q->ref_down[1] = 1;
    for (int f = 0; f < 4; f++) { q->s[104 + 4 * f + 2] = 1.f; q->s[104 + 4 * f + 3] = (float)z; }
    q->s[122] = 1.f; q->s[123] = (float)z;
    q->up = 1; q->height = k->stand_height; q->ground_n[2] = 1; q->down[0] = q->down[1] = 1;
    gbt_frames_(MODEL(k->model), STATE(q), WORK(q));
}

void gbiped_want(GBiped *q, double ahead, double left, double turn) { q->want[0] = ahead; q->want[1] = left; q->want[2] = turn; }

void gbiped_launch(GBiped *q, const double v[3]) {
    for (int i = 0; i < 3; i++) q->s[7 + i] = (float)v[i];
    for (int f = 0; f < 4; f++) q->s[72 + 8 * f + 3] = 0.f; // it lets go of the ground
    for (int i = 0; i < 3; i++) q->s[10 + i] *= .15f; // and pushes off square: what spin it goes up with it has till it is down again
    for (int j = 0; j < J; j++) q->s[SPEED + j] *= .4f;
    if (q->skill != GBIPED_GO) start(q, GBIPED_GO);
    q->air = 1;
    q->cycle = q->cycle < 0.25 || q->cycle > 0.75 ? 0.5 : 0.0; // down on the other foot than the one it goes off
}
void gbiped_limp(GBiped *q) { if (q->skill != GBIPED_LIMP) start(q, GBIPED_LIMP); }
void gbiped_rise(GBiped *q) { start(q, GBIPED_RISE); }

void gbiped_shift(GBiped *q, double dx, double dy, double dz) {
    const double d[3] = {dx, dy, dz};
    for (int i = 0; i < 3; i++) { q->s[i] += (float)d[i]; for (int f = 0; f < 4; f++) q->s[72 + 8 * f + i] += (float)d[i]; }
    for (int f = 0; f < 5; f++) { float *g = q->s + 104 + 4 * f; g[3] += (float)(g[0] * dx + g[1] * dy + g[2] * dz); }
}

// A blow is over long before a tick is: spread over one, as a force on the trunk and the turn it gives.
void gbiped_shove(GBiped *q, const double I[3], const double at[3]) {
    double r[3], f[3];
    for (int i = 0; i < 3; i++) { r[i] = at[i] - q->s[i]; f[i] = I[i] * gbb_ticks(); }
    for (int i = 0; i < 3; i++) q->s[61 + i] += (float)f[i];
    q->s[64] += (float)(r[1] * f[2] - r[2] * f[1]);
    q->s[65] += (float)(r[2] * f[0] - r[0] * f[2]);
    q->s[66] += (float)(r[0] * f[1] - r[1] * f[0]);
}

void gbiped_eyes(const GBipedKit *k, const GBiped *q, float e[GBIPED_EYES]) {
    double X[3], Y[3], Z[3];
    axes_of(q, X, Y, Z);
    const double *ax[3] = {X, Y, Z};
    memset(e, 0, GBIPED_EYES * sizeof *e);
    for (int i = 0; i < 3; i++) {
        e[i] = (float)-ax[i][2];
        for (int a = 0; a < 3; a++) { e[3 + i] += (float)(ax[i][a] * q->s[10 + a]); e[6 + i] += (float)(ax[i][a] * q->s[7 + a]); }
        e[9 + i] = q->skill == GBIPED_GO ? (float)q->eased[i] : 0.f;
    }
    for (int j = 0; j < J; j++) { e[12 + j] = q->s[ANGLE + j] - (float)k->home[j]; e[28 + j] = q->s[SPEED + j]; }
    for (int j = 0; j < GBIPED_ANSWERS; j++) e[44 + j] = q->last[j];
    if (q->skill == GBIPED_GO) {
        if (q->gait) { e[58] = (float)sin(2 * M_PI * q->cycle); e[59] = (float)cos(2 * M_PI * q->cycle); }
        e[60 + q->gait] = 1.f;
        if (q->air) { e[72] = 1.f; e[73] = (float)q->land_in; }
    } else e[74] = (float)(q->t % gbb_rise_ticks()) / gbb_rise_ticks();
    e[65] = (float)(q->height - k->stand_height);
    for (int f = 0; f < 4; f++) e[66 + f] = q->s[72 + 8 * f + 3];
    for (int a = 0; a < 3; a++) { e[70] += (float)(X[a] * q->ground_n[a]); e[71] += (float)(Y[a] * q->ground_n[a]); }
    e[79] = 1.f;
    for (int i = 0; i < GBIPED_EYES; i++) {
        float v = e[i] * (float)gbb_eye_scale(i);
        e[i] = v > 5.f ? 5.f : v < -5.f ? -5.f : v;
    }
}

// out: the angles, and the clip's own hip height and lean after them
static void clip_at(const GBClip *c, double cycle, float out[CHANNELS]) {
    double p = cycle * c->duration_ticks;
    uint32_t a = (uint32_t)p % c->duration_ticks;
    gb_blend(c, a, (a + 1) % c->duration_ticks, (float)(p - floor(p)), out);
}

// A gait's clip for this speed: strides grow and shrink about how it stands (a raptor turning on the spot lifts its feet and puts them down)
static void gait_at(const GBipedKit *k, int gait, double speed, double cycle, float out[CHANNELS]) {
    clip_at(&k->clip[gait], cycle, out);
    double u = gbb_stride(gait, speed);
    if (u == 1) return;
    // only the hips' swing carries it forward: about the middle of the clip's own
    const GBClip *c = &k->clip[gait];
    float mean = 0;
    for (uint32_t t = 0; t < c->duration_ticks; t++) mean += .5f * (gb_sample(c, t)[2] + gb_sample(c, t)[8]);
    mean /= (float)c->duration_ticks;
    out[2] = mean + (out[2] - mean) * (float)u;
    out[8] = mean + (out[8] - mean) * (float)u;
}

static void next_ref(const GBipedKit *k, GBiped *q) {
    float r[CHANNELS];
    if (q->skill != GBIPED_GO) {
        memcpy(r, gb_sample(&k->clip[GBIPED_CLIP_STAND], 0), sizeof r);
        if (q->skill == GBIPED_RISE) { // legs under it, then push
            const float *tuck = gb_sample(&k->clip[GBIPED_CLIP_TUCK], 0), a = (float)gbb_rise_tuck(q->t % gbb_rise_ticks());
            for (int j = 0; j < 12; j++) r[j] += (tuck[j] - r[j]) * a;
        }
        memcpy(q->ref, r, sizeof q->ref);
        q->ref_height = k->stand_height; q->ref_lean = r[J + 3]; q->ref_down[0] = q->ref_down[1] = 1;
        return;
    }
    double most = gbb_turn_most(q->eased[0]), turn = q->want[2] > most ? most : q->want[2] < -most ? -most : q->want[2];
    q->eased[0] = gbb_ease(q->eased[0], q->want[0], fabs(q->want[0]) > fabs(q->eased[0]) ? gbb_speed_up() : gbb_slow_down());
    q->eased[1] = gbb_ease(q->eased[1], q->want[1], 0.08);
    q->eased[2] = gbb_ease(q->eased[2], turn, 0.35);
    double v = hypot(q->eased[0], q->eased[1]);
    int g = gbb_gait(q->gait, v, q->eased[2], q->low);
    if (g != q->gait && !q->air) { q->was_gait = q->gait; q->gait = g; q->fade = FADE; }
    if (!q->air) q->cycle += gbb_hz(q->gait, v, q->eased[2]) / gbb_ticks();
    q->cycle -= floor(q->cycle);
    gait_at(k, q->gait, v, q->cycle, r);
    if (q->fade > 0) {
        float old[CHANNELS];
        gait_at(k, q->was_gait, v, q->cycle, old);
        for (int j = 0; j < CHANNELS; j++) r[j] += (old[j] - r[j]) * (float)q->fade / FADE;
        q->fade--;
    }
    double duty = q->gait ? fmin(k->duty[q->gait], gbb_duty(q->gait, v)) : 1;
    for (int f = 0; f < 2; f++) {
        double p = q->cycle - k->mid[q->gait][f]; p -= floor(p + .5);
        q->ref_down[f] = q->gait == 0 || fabs(p) < duty / 2;
        if (q->gait) r[6 * f + 1] += (float)gbb_toe_in(q->eased[2], gbb_hz(q->gait, v, q->eased[2]), duty, p);
    }
    if (q->air) {
        const float *tuck = gb_sample(&k->clip[GBIPED_CLIP_TUCK], 0), *reach = gb_sample(&k->clip[GBIPED_CLIP_REACH], 0);
        float a = (float)gbb_tucked(q->land_in), b = (float)gbb_stretched(q->land_in) * (v > 1.5 ? .5f : 1.f);
        for (int j = 0; j < CHANNELS; j++) { r[j] += (reach[j] - r[j]) * b; r[j] += (tuck[j] - r[j]) * a; }
        q->ref_down[0] = q->ref_down[1] = 0;
    }
    memcpy(q->ref, r, sizeof q->ref);
    q->ref_height = r[J + 2]; q->ref_lean = r[J + 3];
}

static void feel_ground(const GBipedKit *k, GBiped *q, GBipedGround ground, void *ctx) {
    for (int f = 0; f < 5; f++) { // ball and toe of each foot, then the trunk
        double z = 0, n[3] = {0, 0, 1}, x = q->s[0], y = q->s[1];
        if (f < 4) {
            const float *p = k->model + 400 + 8 * f, *c = q->w + gbt_rec((int)p[4]);
            x += c[9] + c[0] * p[0] + c[3] * p[1] + c[6] * p[2];
            y += c[10] + c[1] * p[0] + c[4] * p[1] + c[7] * p[2];
        }
        if (ground) ground(ctx, x, y, &z, n);
        float *g = q->s + 104 + 4 * f;
        for (int i = 0; i < 3; i++) g[i] = (float)n[i];
        g[3] = (float)(n[0] * x + n[1] * y + n[2] * z);
        if (f == 4) { memcpy(q->ground_n, n, sizeof q->ground_n); q->height = q->s[2] - z; }
    }
}

void gbiped_act(const GBipedKit *k, const float *model, GBiped *q, const float a[GBIPED_ANSWERS], GBipedGround ground, void *ctx) {
    next_ref(k, q);
    for (int j = 0; j < J; j++) {
        float v = a && j < GBIPED_ANSWERS ? a[j] : 0.f;
        v = v > 1.f ? 1.f : v < -1.f ? -1.f : v;
        if (!(v == v)) v = 0.f;
        if (j < GBIPED_ANSWERS) q->last[j] = v;
        q->s[TARGET + j] = q->ref[j] + (j < GBIPED_ANSWERS ? v * (float)(q->skill == GBIPED_RISE ? gbb_rise_reach(j) : gbb_reach(j)) : 0.f);
    }
    feel_ground(k, q, ground, ctx);
    const float *m = q->skill == GBIPED_LIMP ? k->limp : model ? model : k->model;
    gbt_step_(MODEL(m), STATE(q), WORK(q), 1.0 / (gbb_ticks() * gbb_substeps()), gbb_substeps());
    memset(q->s + 61, 0, 6 * sizeof(float));
    gbt_frames_(MODEL(m), STATE(q), WORK(q));
    double X[3], Y[3], Z[3];
    axes_of(q, X, Y, Z);
    q->up = Z[0] * q->ground_n[0] + Z[1] * q->ground_n[1] + Z[2] * q->ground_n[2];
    q->height = (q->s[0] * q->ground_n[0] + q->s[1] * q->ground_n[1] + q->s[2] * q->ground_n[2] - q->s[123]) / (q->ground_n[2] > 0.3 ? q->ground_n[2] : 0.3);
    for (int f = 0; f < 2; f++) {
        int now = q->s[72 + 16 * f + 3] > 0.5f || q->s[80 + 16 * f + 3] > 0.5f;
        q->step[f] = now && !q->down[f];
        q->down[f] = now;
    }
    if (q->skill == GBIPED_GO) {
        if (q->air) { q->air++; if (q->air > 4 && (q->down[0] || q->down[1] || q->s[124] > 1.f)) q->air = 0; }
        else if (!q->down[0] && !q->down[1] && q->height > k->stand_height + 0.32) q->air = 1; // off an edge
        q->land_in = q->air ? gbb_land_in(q->s[9], q->height - k->stand_height) : 0;
    }
    q->t++;
}

void gbiped_tick(const GBipedKit *k, const float *model, GBiped *q, GBipedGround ground, void *ctx) {
    float x[GBIPED_EYES + 2 * GPOL_MAX_LAYER + GBIPED_ANSWERS], a[GBIPED_ANSWERS] = {0};
    if (q->skill != GBIPED_LIMP && k->has_net[q->skill]) {
        gbiped_eyes(k, q, x);
        gpol_run(&k->net[q->skill], x, a);
    }
    gbiped_act(k, model, q, a, ground, ctx);
    if (q->skill == GBIPED_GO && !q->air && gbb_down(q->up, q->height)) start(q, GBIPED_RISE);
    else if (q->skill == GBIPED_RISE) {
        q->upright = gbb_upright(q->up, q->height) ? q->upright + 1 : 0;
        if (q->upright >= gbb_up_again()) { start(q, GBIPED_GO); q->gait = q->was_gait = 0; q->fade = 0; memset(q->eased, 0, sizeof q->eased); }
    }
}

void gbiped_look(const GBipedKit *k, GBiped *q) { gbt_frames_(MODEL(k->model), STATE(q), WORK(q)); }
void gbiped_link(const GBiped *q, int l, double pos[3], double axes[9]) {
    const float *r = q->w + gbt_rec(l);
    for (int i = 0; i < 3; i++) pos[i] = (double)q->s[i] + r[9 + i];
    for (int i = 0; i < 9; i++) axes[i] = r[i];
}

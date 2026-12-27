// garm.c -- see garm.h.
#include "garm.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int load_policy(const char *path, const GArmKit *k, GArmClip *c) {
    unsigned char h[4 + 20 + 96];
    uint32_t hdr[5];
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    int ok = fread(h, 1, sizeof h, f) == sizeof h && !memcmp(h, "GPOL", 4);
    memcpy(hdr, h + 4, sizeof hdr);
    size_t n = ok ? (size_t)hdr[1] * hdr[2] : 0;
    ok = ok && hdr[0] == 1 && (int)hdr[2] == c->env.act_dim && hdr[3] <= GRL_MAX_HARMONICS && (int)hdr[1] == 2 * c->env.act_dim + 2 * (int)hdr[3] + 1
        && !memcmp(h + 24, k->robot.spec_hash, 32) && !memcmp(h + 56, c->clip.content_hash, 32);
    ok = ok && fread(c->pol.w, sizeof(double), n, f) == n;
    fclose(f);
    if (!ok) return 0;
    c->pol.obs_dim = (int)hdr[1];
    c->pol.act_dim = (int)hdr[2];
    c->env.harmonics = (int)hdr[3];
    c->env.obs_dim = (int)hdr[1];
    return !memcmp(h + 88, c->env.reward_id, 32);
}

static void load_events(const char *path, GArmClip *c) {
    char line[128];
    FILE *f = fopen(path, "r");
    if (!f) return;
    while (fgets(line, sizeof line, f) && c->events < GARM_EVENTS) {
        GArmEvent *e = &c->event[c->events];
        if (sscanf(line, "%d %23s %lf", &e->tick, e->name, &e->value) == 3 && strcmp(e->name, "load")) c->events++;
    }
    fclose(f);
}

int garm_kit_load(GArmKit *k, const char *dir, const char *name, const char *const *clips, int n) {
    char path[512], names[GROBOT_MAX_JOINTS][64];
    memset(k, 0, sizeof *k);
    snprintf(path, sizeof path, "%s/%s.grobot", dir, name);
    if (n > GARM_CLIPS || !grobot_init(path, &k->robot)) return 0;
    grl_profile_default(&k->prof);
    snprintf(path, sizeof path, "%s/%s_profile.txt", dir, name);
    if (!grl_profile_load(path, &k->prof)) return 0;
    for (int i = 0; i < n; i++) {
        GArmClip *c = &k->clip[i];
        snprintf(path, sizeof path, "%s/%s_%s.gband", dir, name, clips[i]);
        if (!gb_init(path, &c->clip)) return 0;
        k->clips = i + 1;
        if (!gb_verify(&c->clip) || c->clip.duration_ticks > GARM_TICKS) return 0;
        snprintf(path, sizeof path, "%s/%s_%s.gband.json", dir, name, clips[i]);
        int nch = grl_manifest_channels(path, names, GROBOT_MAX_JOINTS);
        if (nch != (int)c->clip.num_channels || !grl_env_init(&c->env, &k->robot, &c->clip, names, nch, &k->prof, 3)) return 0;
        snprintf(path, sizeof path, "%s/%s_%s.events", dir, name, clips[i]);
        load_events(path, c);
        if (grl_load_events(path, c->loads, (int)c->clip.duration_ticks) > 0) grl_env_loads(&c->env, c->loads);
        snprintf(path, sizeof path, "%s/%s_%s.gpolicy", dir, name, clips[i]);
        c->has_pol = load_policy(path, k, c);
        k->pols += c->has_pol;
    }
    return k->ready = 1;
}

void garm_kit_free(GArmKit *k) {
    for (int i = 0; i < k->clips; i++) gb_free(&k->clip[i].clip);
    memset(k, 0, sizeof *k);
}

static void bind(const GArmKit *k, GArm *a, int clip) {
    const GrlEnv *c = &k->clip[clip].env;
    a->env.robot = c->robot;
    a->env.clip = c->clip;
    a->env.prof = c->prof;
    a->env.loads = c->loads;
    a->env.harmonics = c->harmonics;
    a->env.obs_dim = c->obs_dim;
    a->env.act_dim = c->act_dim;
    memcpy(a->env.chan, c->chan, sizeof a->env.chan);
    a->clip = clip;
    a->tick = a->done = 0;
}

void garm_start(const GArmKit *k, GArm *a, int clip, int tick) {
    double q[GROBOT_MAX_JOINTS];
    int last = (int)k->clip[clip].clip.duration_ticks - 1;
    memset(a, 0, sizeof *a);
    bind(k, a, clip);
    grl_env_start(&a->env, 0);
    a->carried = GARM_BLEND;
    a->tick = tick < 0 ? 0 : tick > last ? last : tick;
    grl_reference(&a->env, a->tick, q, NULL);
    grobot_set_state(&a->env.world, &k->robot, &a->env.inst, q, NULL);
    for (int i = 0; i < 24; i++) garm_tick(k, a, 1); // it settles against its own weight
}

static double left(int t) { // of the last clip's pose, so long after: 1 .. 0, gently at both ends
    double u = (double)t / GARM_BLEND;
    return u >= 1.0 ? 0.0 : 1.0 - u * u * (3.0 - 2.0 * u);
}

void garm_play(const GArmKit *k, GArm *a, int clip) {
    double was[GROBOT_MAX_JOINTS], is[GROBOT_MAX_JOINTS];
    grl_reference(&a->env, a->tick, was, NULL);
    for (int j = 0; j < a->env.act_dim; j++) was[j] += a->carry[j] * left(a->carried);
    bind(k, a, clip);
    grl_reference(&a->env, 0, is, NULL);
    for (int j = 0; j < a->env.act_dim; j++) a->carry[j] = was[j] - is[j];
    a->carried = 0;
}

int garm_tick(const GArmKit *k, GArm *a, int wait) {
    const GArmClip *c = &k->clip[a->clip];
    int last = (int)c->clip.duration_ticks - 1, n = a->env.act_dim, to = wait || a->tick >= last ? a->tick : a->tick + 1;
    double act[GROBOT_MAX_JOINTS], more[GROBOT_MAX_JOINTS] = {0}, q[GROBOT_MAX_JOINTS], qd[GROBOT_MAX_JOINTS], p[GROBOT_MAX_JOINTS][3], r[GROBOT_MAX_JOINTS][4], hand[3], tip[3];
    const double o[3] = {0, 0, 0}, id[4] = {0, 0, 0, 1};
    a->env.load = c->env.loads ? c->loads[to] : 0.0;
    if (a->carried < GARM_BLEND) a->carried++;
    for (int j = 0; j < n; j++) more[j] = a->lean[j] + a->carry[j] * left(a->carried);
    grl_env_step(&a->env, c->has_pol ? &c->pol : NULL, a->tick, to, more, act, q, qd);
    a->tick = to;
    a->torque = 0.0;
    for (int j = 0; j < n; j++) {
        double t = fabs(a->env.world.joints[a->env.inst.joint[j]].applied_torque) / k->robot.joints[j].effort;
        if (t > a->torque) a->torque = t;
    }
    grobot_fk(&k->robot, o, id, q, p, r);
    int h = k->robot.tcp_joint;
    if (h >= 0) {
        grb_quat_rotate(r[h], k->robot.tcp_xyz, tip);
        grobot_tcp(&a->env.world, &k->robot, &a->env.inst, hand);
        a->off = sqrt(pow(hand[0] - p[h][0] - tip[0], 2) + pow(hand[1] - p[h][1] - tip[1], 2) + pow(hand[2] - p[h][2] - tip[2], 2));
    }
    return a->done = a->tick >= last;
}

void garm_shove(GArm *a, int joint, const double impulse[3], const double at[3]) {
    if (joint < 0 || joint >= a->env.act_dim) return;
    GrbBody *b = &a->env.world.bodies[a->env.inst.body[joint]];
    double r[3], t[3], inv[4], l[3], w[3];
    for (int i = 0; i < 3; i++) { b->vel[i] += impulse[i] * b->inv_mass; r[i] = at[i] - b->pos[i]; }
    t[0] = r[1] * impulse[2] - r[2] * impulse[1]; t[1] = r[2] * impulse[0] - r[0] * impulse[2]; t[2] = r[0] * impulse[1] - r[1] * impulse[0];
    grb_quat_conj(b->rot, inv);
    grb_quat_rotate(inv, t, l);
    for (int i = 0; i < 3; i++) l[i] *= b->inv_inertia[i];
    grb_quat_rotate(b->rot, l, w);
    for (int i = 0; i < 3; i++) b->omega[i] += w[i];
}

void garm_frames(const GArmKit *k, const GArm *a, double pos[][3], double rot[][4]) {
    const double o[3] = {0, 0, 0}, id[4] = {0, 0, 0, 1};
    double q[GROBOT_MAX_JOINTS];
    for (int j = 0; j < a->env.act_dim; j++) q[j] = a->env.world.joints[a->env.inst.joint[j]].angle;
    grobot_fk(&k->robot, o, id, q, pos, rot);
}

void garm_hand(const GArmKit *k, const GArm *a, double pos[3], double rot[4]) {
    double p[GROBOT_MAX_JOINTS][3], r[GROBOT_MAX_JOINTS][4], t[3];
    int h = k->robot.tcp_joint;
    garm_frames(k, a, p, r);
    grb_quat_rotate(r[h], k->robot.tcp_xyz, t);
    for (int i = 0; i < 3; i++) pos[i] = p[h][i] + t[i];
    memcpy(rot, r[h], sizeof(double) * 4);
}

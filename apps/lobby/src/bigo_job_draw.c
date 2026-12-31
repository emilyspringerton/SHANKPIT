/* bigo_job_draw.c -- see bigo_job_draw.h. */
#include "bigo_job_draw.h"
#include "bigo_counsel_draw.h"
#include "bigo_bodies.h"
#include "bigo_client.h"
#include "bigo_taxi_draw.h"
#include "game_hud.h"

#include <math.h>
#include <stdio.h>

int job_count(void); int job_num(int, int); char *job_name(int); char *job_say(int); int job_who(int); char *job_who_name(int); char *job_goal(int, int); int job_ask_ms(void);

static const float k_ink[3] = { 0.80f, 0.55f, 1.0f };                  /* what is hers is violet: nobody else's marks are */
#define INK k_ink

int bigo_job_case(const BigoRun *r) { return r->story.on && r->story.job.on; }
/* what the tracker says about it; NULL: there is nothing to do for anybody */
const char *bigo_job_todo(const BigoRun *r, const char **title) {
    const BigoJob *j = &r->story.job;
    if (!r->story.on || j->state < 0 || j->next >= job_count()) return NULL;
    *title = j->on || r->story.lab || (r->story.counsel.open && j->state > 0) ? job_name(j->next) : NULL;
    return job_goal(j->next, j->state);
}

void bigo_job_draw_world(const BigoRun *r, const BigoCity *c, unsigned now_ms) {
    const BigoJob *j = &r->story.job; float turn = (float)(now_ms % 62832u) * 0.004f;
    (void)c;
    if (!r->story.on || !j->placed) return;
    bigo_counsel_draw_world(r, now_ms);
    if (j->who) {
        float dx = r->hx - j->who_x, dz = r->hz - j->who_z, d = sqrtf(dx * dx + dz * dz), yaw = j->who_yaw;
        if (d < 60.0f && d > 0.5f) yaw = atan2f(dx, dz) * 57.2958f;      /* she has seen you already */
        if (d < 420.0f) {
            BigoBodyPose q = { .id = MAX_CLIENTS + 32 + BIGO_FARES_MAX, .x = j->who_x, .y = j->who_y, .z = j->who_z, .now_ms = now_ms, .scale = 1.0f, .light = 1.0f, .look = !j->on && j->state == 0 };
            glPushMatrix(); glTranslatef(j->who_x, j->who_y, j->who_z); glRotatef(yaw, 0, 1, 0); bigo_body_draw(BIGO_BODY_HANA, &q); glPopMatrix();
            glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        if (j->state == 0 && !r->story.counsel.open) {
            bigo_mark_ring(j->who_x, j->who_y, j->who_z, 4.0f, 2.0f, INK, 0.70f, turn);
            bigo_mark_stone(j->who_x, j->who_y + HUMANOID_MARK(11.0f) + 0.7f * sinf(turn * 1.3f), j->who_z, 1.0f, turn * 0.8f, INK);
            if (d > 30.0f) bigo_mark_column(j->who_x, j->who_y + 12.0f, j->who_z, 0.8f, 90.0f, INK, 0.30f);
        }
    }
    int shell = r->story.counsel.open && r->story.counsel.stage == BIGO_GUNN_SHELL; const float *ink = shell ? bigo_counsel_ink : INK;
    if ((j->on && !r->lab.depth) || shell) {
        float dx = r->hx - j->door_x, dz = r->hz - j->door_z, far_ = (sqrtf(dx * dx + dz * dz) - 14.0f) / 30.0f; far_ = far_ < 0 ? 0 : far_ > 1 ? 1 : far_;      /* and none of it when you are there */
        bigo_mark_ring(j->door_x, j->door_y, j->door_z, 4.0f, 2.5f, ink, 0.25f + 0.50f * far_, turn);
        if (far_ > 0) bigo_mark_column(j->door_x, j->door_y + 13.0f, j->door_z, 1.4f, 170.0f, ink, 0.36f * far_);
    }
}

void bigo_job_draw_map(const BigoRun *r, const BigoCity *c, unsigned now_ms) {
    const BigoJob *j = &r->story.job; float beat = 1.2f * sinf((float)now_ms * 0.008f);
    if (!r->story.on || !j->placed || r->taxi.riding) return;
    if (r->story.counsel.open) { bigo_counsel_draw_map(r, c, now_ms); return; }
    if (j->on && !j->way_side) { gh_map_dot(j->door_x, j->door_z, 6.0f + beat, INK[0], INK[1], INK[2], 1); gh_map_dot(j->door_x, j->door_z, 2.6f, 1, 1, 1, 1); }
    else if (j->on) {
        float px[BIGO_TAXI_WAY], pz[BIGO_TAXI_WAY]; int n = c && c->built ? bigo_taxi_way(c, r->hx, r->hz, r->taxi.at_wheel ? r->taxi.yaw : 999.0f, j->way_x, j->way_z, px, pz, BIGO_TAXI_WAY, NULL) : 0;
        gh_map_way(px, pz, n, 7.0f, 0, 0, 0); gh_map_way(px, pz, n, 4.0f, INK[0], INK[1], INK[2]);
        gh_map_dot(j->door_x, j->door_z, 6.0f + beat, INK[0], INK[1], INK[2], 1); gh_map_dot(j->door_x, j->door_z, 2.6f, 1, 1, 1, 1);
    } else if (r->story.lab) { float x, y, z; if (bigo_lab_where(r, c, &x, &y, &z)) { gh_map_dot(x, z, 6.0f + beat, INK[0], INK[1], INK[2], 1); gh_map_dot(x, z, 2.6f, 1, 1, 1, 1); }
    } else if (j->state == 0 && j->who) { gh_map_dot(j->who_x, j->who_z, 6.0f + beat, INK[0], INK[1], INK[2], 1); gh_map_dot(j->who_x, j->who_z, 2.6f, 1, 1, 1, 1); }
}

void bigo_job_draw_hud(const BigoRun *r, const BigoCity *c, const GLdouble mv[16], const GLdouble pr[16], unsigned now_ms) {
    const BigoJob *j = &r->story.job; char b[64];
    if (!r->story.on || !j->placed) return;
    if (r->story.counsel.open) bigo_counsel_draw_hud(r, c, mv, pr, now_ms);
    else if (r->phase == BIGO_PHASE_PLAY && !r->taxi.riding) {
        float far_ = sqrtf((r->hx - j->who_x) * (r->hx - j->who_x) + (r->hz - j->who_z) * (r->hz - j->who_z));      /* (from farther off she is only a dot on the map) */
        float lx, ly, lz; int lab = r->story.lab && (!j->on || r->lab.depth) && bigo_lab_where(r, c, &lx, &ly, &lz);
        if (lab) { if (hypotf(r->hx - lx, r->hz - lz) > 9.0f) bigo_mark_way(c, mv, pr, r->hx, r->hz, 999.0f, lx, ly, lz, INK, now_ms); }
        else if (j->on && (r->hx - j->door_x) * (r->hx - j->door_x) + (r->hz - j->door_z) * (r->hz - j->door_z) > 14.0f * 14.0f) bigo_mark_way(c, mv, pr, r->hx, r->hz, r->taxi.at_wheel ? r->taxi.yaw : 999.0f, j->way_x, j->door_y + 12.0f, j->way_z, INK, now_ms);
        else if (!j->on && j->state == 0 && j->who && far_ > 26.0f && far_ < 170.0f) bigo_mark_way(c, mv, pr, r->hx, r->hz, 999.0f, j->who_x, j->who_y + 14.0f, j->who_z, INK, now_ms);
    }
    /* you looked: everything goes white, and comes back */
    if (j->flash_ms && now_ms - j->flash_ms < 1100u) { float a = 1.0f - (float)(now_ms - j->flash_ms) / 1100.0f; gh_rect(0, 0, 1280, 720, 1, 1, 1, a * a); }
    /* what is said, over what E is for: who, and the words. What you are about to do goes before it */
    int asks = j->on && j->ask_ms && now_ms - j->ask_ms < (unsigned)job_ask_ms();
    if (asks) { const char *s = "SHE SAID DON'T. AGAIN TO LOOK INSIDE"; float w = gh_text_w(s, 2.2f); gh_rect(622.0f - w * 0.5f, 218, w + 36.0f, 36, 0.05f, 0.0f, 0.02f, 0.78f); gh_text_c(s, 640, 229, 2.2f, 1.0f, 0.45f, 0.35f); }
    else if (j->say_n > 0 || (r->story.counsel.paid_ms && now_ms - r->story.counsel.paid_ms > 3000u && now_ms - r->story.counsel.paid_ms < 15000u)) {
        int wrote = j->say_n <= 0, his = wrote || job_who(j->say) == 4; const float *ink = his ? bigo_counsel_ink : k_ink;      /* (a letter: it is on your phone, too) */
        const char *s = wrote ? bigo_counsel_letter(r) : job_say(j->say), *who = wrote ? "A MESSAGE ON YOUR PHONE" : job_who_name(job_who(j->say)); unsigned ms = now_ms - (wrote ? r->story.counsel.paid_ms + 3000u : j->say_ms);
        float size = gh_fit(s, 2.6f, 620.0f), w = gh_text_w(s, size), a = ms < 140u ? (float)ms / 140.0f : 1.0f, wide = w > 160.0f ? w : 160.0f;
        gh_rect(640.0f - wide * 0.5f - 18.0f, 214, wide + 36.0f, 58, 0.02f, 0.01f, 0.04f, 0.72f * a); gh_rect(640.0f - wide * 0.5f - 18.0f, 214, 4, 58, ink[0], ink[1], ink[2], a);
        gh_text_c(who, 640, 252, 1.6f, ink[0], ink[1], ink[2]); gh_text_c(s, 640, 224, size, 1, 1, 1);
    }
    /* how it ended */
    if (j->end && now_ms - j->end_ms < 9000u && now_ms - j->end_ms > (j->end == BIGO_JOB_PAID ? 3300u : 1500u)) {
        const char *how = j->end == BIGO_JOB_PAID ? "DELIVERED" : j->end == BIGO_JOB_CHECKED ? "YOU LOOKED" : j->end == BIGO_JOB_SLEPT ? "ROCKET LAUNCHER: 0" : "THEY TOOK IT"; const float *ink = j->end == BIGO_JOB_SLEPT ? bigo_counsel_ink : k_ink;
        gh_text_c(job_name(j->end_job), 640, 584, 4.0f, ink[0], ink[1], ink[2]);
        if (j->end == BIGO_JOB_SLEPT && j->end_pay) { snprintf(b, sizeof b, "DONE   +$%d", j->end_pay); how = b; }
        if (j->end == BIGO_JOB_PAID) { snprintf(b, sizeof b, "DELIVERED   +$%d", j->end_pay); how = b; }
        gh_text_c(how, 640, 554, 2.4f, 1, 1, 1);
    }
}

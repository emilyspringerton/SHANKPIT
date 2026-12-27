/* race_client.c -- BEDROCK RACERS in the lobby client. See race_client.h for the contract and main.c's calls.
 * Founder real-time, 2026-12-19: "OK LETS MAKE A FULL POLISHED GAME IN THE GAME ENGINE ... a full adoption of the name
 * bedrock racers as a game mode within shankpit os ... be sure to include sounds ... i want to race a real rally car
 * with gears and everything". The server owns the race; this file is what it looks, sounds and feels like. */
#include "race_client.h"
#include "street_car_draw.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "../../../packages/simulation/race_track.h"
#include "../../../packages/audio/audio.h"

void draw_string(const char *str, float x, float y, float size);   /* main.c: the 5x7 turtle font */

/* PARENA: rally_audio_rules.c */
int rally_audio_fire_hz_milli(int rpm);
int rally_audio_voices(void);
int rally_audio_engine_gain_pm(int own, int dist, int throttle_pm);
int rally_audio_bright_pm(int throttle_pm, int rpm);
int rally_audio_limiter(int rpm);
int rally_audio_skid_gain_pm(int slip, int kmh);
int rally_audio_skid_hz(int surface);
int rally_audio_pop_gain_pm(int throttle_pm, int gear_up);
int rally_audio_beep_hz(int light);
int rally_audio_beep_ms(int light);
int rally_audio_finish_hz(int i);
int rally_audio_finish_ms(int i);
/* PARENA: race_rules.c */
int race_cab_near(int dx_cm, int dy_cm, int dz_cm);
int race_menu_bots_default(void);
int race_menu_bots_max(void);
int race_menu_port(void);
int race_cam_dist_cu(int kmh);
int race_cam_height_cu(int kmh);
int race_cam_aim_ahead_cu(void);
int race_cam_aim_height_cu(void);
int race_cam_follow_milli(void);
int race_mode_count(void);
int rally_redline_rpm(void);
int rally_limiter_rpm(void);
/* PARENA: level_manager_rules.c (the BRAWLPIT cabinet's pulse, shared so the two machines breathe together) */
int lm_arcade_pulse(int t);

static const char *const k_mode_names[4] = { "CIRCUIT", "ELIMINATION", "TIME TRIAL", "PRACTICE" };
static const char *const k_mode_blurb[4] = {
    "FIRST TO THE FLAG AFTER THE LAPS", "LAST PLACE IS OUT EVERY LAP", "THREE MINUTES - BEST LAP WINS",
    "OPEN TRACK - NO CLOCK - LEARN THE LINE" };

/* ---------------------------------------------------------------------------------------------------------------- */
/* state                                                                                                            */
static NetRaceState g_rs;
static int g_have = 0;
static unsigned int g_rx_ms = 0;
static int g_my_id = -1;
static RaceTrack g_trk;
static int g_trk_id = -1;
static float (*g_ground)(float x, float z) = 0;

void race_client_set_ground(float (*fn)(float x, float z)) { g_ground = fn; }
static float ground_at(float x, float z) { return g_ground ? g_ground(x, z) : 0.0f; }

static const NetRaceCar *row_for_player(int pid) {
    if (!g_have) return NULL;
    for (int k = 0; k < g_rs.car_count; k++) if (g_rs.cars[k].player_id == pid) return &g_rs.cars[k];
    return NULL;
}
static const NetRaceCar *mine(void) { return row_for_player(g_my_id); }

void race_client_on_packet(const unsigned char *buf, int len, int my_client_id, unsigned int now_ms) {
    if (len < (int)sizeof(NetRaceState)) return;
    memcpy(&g_rs, buf, sizeof g_rs);
    if (g_rs.car_count > NET_RACE_MAX_CARS) g_rs.car_count = NET_RACE_MAX_CARS;
    g_have = 1;
    g_rx_ms = now_ms;
    g_my_id = my_client_id;
    if (g_trk_id != g_rs.track) {
        if (race_track_load(&g_trk, g_rs.track)) g_trk_id = g_rs.track;
    }
}

int race_client_active(unsigned int now_ms) { return g_have && g_trk_id >= 0 && now_ms - g_rx_ms < 2000; }

int race_client_my_buggy(void) {
    const NetRaceCar *m = mine();
    return (m && m->buggy_id != 255) ? m->buggy_id : -1;
}

/* ---------------------------------------------------------------------------------------------------------------- */
/* input                                                                                                            */
static float g_last_throttle = 0.0f;
static float g_last_clutch = 0.0f;   /* the pedal this client is asking for, 0..1 (the dash draws it) */

void race_client_drive_input(const Uint8 *k, SDL_GameController *pad, float *fwd, float *str, int *jump, int *reload) {
    float thr = 0.0f, brk = 0.0f, st = 0.0f;
    int hb = 0, rs = 0;
    if (k) {
        if (k[SDL_SCANCODE_W] || k[SDL_SCANCODE_UP]) thr = 1.0f;
        if (k[SDL_SCANCODE_S] || k[SDL_SCANCODE_DOWN]) brk = 1.0f;
        if (k[SDL_SCANCODE_A] || k[SDL_SCANCODE_LEFT]) st -= 1.0f;
        if (k[SDL_SCANCODE_D] || k[SDL_SCANCODE_RIGHT]) st += 1.0f;
        if (k[SDL_SCANCODE_SPACE]) hb = 1;
        if (k[SDL_SCANCODE_R]) rs = 1;
    }
    if (pad) {
        float rt = (float)SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERRIGHT) / 32767.0f;
        float lt = (float)SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_TRIGGERLEFT) / 32767.0f;
        float lx = (float)SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX) / 32767.0f;
        if (rt > 0.05f && rt > thr) thr = rt;
        if (lt > 0.05f && lt > brk) brk = lt;
        if (fabsf(lx) > 0.12f) st += (lx > 0 ? 1.0f : -1.0f) * (fabsf(lx) - 0.12f) / 0.88f;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_A)) hb = 1;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_Y)) rs = 1;
    }
    if (st > 1.0f) st = 1.0f;
    if (st < -1.0f) st = -1.0f;
    *fwd = thr - brk;
    *str = st;
    *jump = hb;
    *reload = rs;
    g_last_throttle = thr;
}

int race_client_cmd_buttons(const Uint8 *k, SDL_GameController *pad) {
    int b = 0;
    /* the clutch: C held is the pedal floored; a pad's right stick pulled back is an analog pedal, X floors it */
    float cl = 0.0f;
    if (k && k[SDL_SCANCODE_C]) cl = 1.0f;
    if (pad) {
        float ry = (float)SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_RIGHTY) / 32767.0f;
        if (ry > 0.1f) { float a = (ry - 0.1f) / 0.85f; if (a > cl) cl = a > 1.0f ? 1.0f : a; }
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_X)) cl = 1.0f;
    }
    g_last_clutch = cl;
    b |= (int)((unsigned)(cl * 15.0f + 0.5f) << BTN_CLUTCH_SHIFT);
    if (k && (k[SDL_SCANCODE_E] || k[SDL_SCANCODE_LSHIFT])) b |= BTN_GEAR_UP;
    if (k && (k[SDL_SCANCODE_Q] || k[SDL_SCANCODE_LCTRL])) b |= BTN_GEAR_DOWN;
    if (pad && SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)) b |= BTN_GEAR_UP;
    if (pad && SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_LEFTSHOULDER)) b |= BTN_GEAR_DOWN;
    return b;
}

/* the chase camera (rules: PARENA race-cam-*): rides the car as drawn (b is the extrapolated own buggy), centred behind
   it; its heading follows the car's on a spring. 1 = eye/aim/yaw written. */
static int chase_cam(const BuggyState *b, int kmh, int ground, unsigned int now_ms, float eye[3], float aim[3], float *cam_yaw_out);
int race_client_chase_cam(const BuggyState *b, unsigned int now_ms, float eye[3], float aim[3], float *cam_yaw_out) {
    const NetRaceCar *m = mine();
    if (!race_client_active(now_ms)) b = NULL;
    return chase_cam(b, m ? m->kmh_x10 / 10 : 0, 1, now_ms, eye, aim, cam_yaw_out);
}
/* the same camera on a street car (BIG_O): no race, no track ground */
int street_car_size(int kind, int what); int street_car_top_cu(int kind);   /* PARENA street_car_rules.prn */
int fleet_cam(int kind, int what); int fleet_voice_pm(int kind); int fleet_voice_pct(int kind);
int race_client_street_cam(const BuggyState *b, int kmh, unsigned int now_ms, float eye[3], float aim[3], float *cam_yaw_out) {
    if (!chase_cam(b, kmh, 0, now_ms, eye, aim, cam_yaw_out)) return 0;
    if (b->boat > 1) {      /* a vessel: as far back and as high as it takes to see over it (PARENA fleet-cam) */
        float r = -*cam_yaw_out * (3.14159265f / 180.0f), back = (float)fleet_cam(b->boat, 0), ahead = (float)fleet_cam(b->boat, 2); eye[0] -= sinf(r) * back; eye[2] += cosf(r) * back; eye[1] += (float)fleet_cam(b->boat, 1); aim[0] += sinf(r) * ahead; aim[2] -= cosf(r) * ahead; aim[1] += (float)fleet_cam(b->boat, 3); return 1;
    }
    if (b->street > 5) {      /* a long or a tall one: further back, and over its roof */
        float r = -*cam_yaw_out * (3.14159265f / 180.0f), back = (float)(street_car_size(b->street, 0) - 430) * 0.013f, up = (float)(street_car_top_cu(b->street) - 390) * 0.009f;
        if (street_car_size(b->street, 3) > 0) { back += 12.0f; up += 7.0f; }
        if (back > 0) { eye[0] -= sinf(r) * back; eye[2] += cosf(r) * back; }
        if (up > 0) { eye[1] += up + back * 0.12f; aim[1] += up * 0.75f; }
    }
    return 1;
}
static int chase_cam(const BuggyState *b, int kmh, int ground, unsigned int now_ms, float eye[3], float aim[3], float *cam_yaw_out) {
    static float cy = 0.0f;
    static unsigned int last_ms = 0;
    static int have = 0;
    if (!b || !b->active) { have = 0; return 0; }
    if (have && now_ms - last_ms > 1000u) have = 0;           /* a new drive: start behind the car */
    float dt = have ? (float)(now_ms - last_ms) * 0.001f : 0.0f;
    if (dt > 0.25f) dt = 0.25f;
    last_ms = now_ms;
    if (!have) { cy = b->yaw; have = 1; }
    float d = fmodf(b->yaw - cy + 540.0f, 360.0f) - 180.0f;
    if (fabsf(d) > 120.0f) cy = b->yaw;                       /* reset / respawn: no long swing round */
    else cy += d * (1.0f - expf(-(float)race_cam_follow_milli() * 0.001f * dt));
    cy = fmodf(cy + 360.0f, 360.0f);
    float dist = race_cam_dist_cu(kmh) * 0.01f, h = race_cam_height_cu(kmh) * 0.01f;
    float r = -cy * (3.14159265f / 180.0f), fx = sinf(r), fz = -cosf(r);
    eye[0] = b->x - fx * dist;
    eye[2] = b->z - fz * dist;
    eye[1] = b->y + h;
    float g = ground ? ground_at(eye[0], eye[2]) + 1.5f : eye[1];   /* never under a crest */
    if (eye[1] < g) eye[1] = g;
    float ahead = race_cam_aim_ahead_cu() * 0.01f;
    aim[0] = b->x + fx * ahead;
    aim[2] = b->z + fz * ahead;
    aim[1] = b->y + race_cam_aim_height_cu() * 0.01f;
    *cam_yaw_out = cy;
    return 1;
}

int race_client_chase_yaw(float *yaw) {
    const NetRaceCar *m = mine();
    if (!m || m->buggy_id == 255) return 0;
    *yaw = m->yaw;
    return 1;
}

/* ---------------------------------------------------------------------------------------------------------------- */
/* audio                                                                                                            */
static int g_prev_phase = -1, g_prev_light = -1, g_prev_status = -1, g_prev_lap = -1;
static int g_prev_gear[MAX_CLIENTS];
static int g_audio_live = 0;
static unsigned int g_go_ms = 0;

void race_client_audio_silence(void) {
    if (!g_audio_live) return;
    for (int v = 0; v < 4; v++) audio_set_engine(v, 0, 0.0f, 0.0f, 0.0f, 0.0f, 600, 0);
    g_audio_live = 0;
    g_prev_phase = g_prev_light = g_prev_status = g_prev_lap = -1;
}

static float pan_from(float lx, float lz, float lyaw, float x, float z) {
    float r = -lyaw * (3.14159265f / 180.0f);
    float dx = x - lx, dz = z - lz, d = sqrtf(dx * dx + dz * dz);
    if (d < 1.0f) return 0.0f;
    float p = (dx * cosf(r) + dz * sinf(r)) / d;     /* + = to the right of the listener's nose */
    return p * 0.8f;
}

int street_car_voice_pm(int kind);   /* PARENA */
/* one street car's engine and tyres (BIG_O): voice 0, the race's own synth. NULL = nobody is driving */
void race_client_street_audio(const BuggyState *b, int kmh) {
    static int live = 0;
    if (!b) { if (live) { audio_set_engine(0, 0, 0.0f, 0.0f, 0.0f, 0.0f, 600, 0); live = 0; } return; }
    live = 1;
    int thr = (int)(g_last_throttle * 1000.0f), rpm = (int)b->rpm;
    audio_set_engine(0, (int)((long long)rally_audio_fire_hz_milli(rpm) * (b->boat ? fleet_voice_pm(b->boat) : street_car_voice_pm(b->street)) / 1000), rally_audio_engine_gain_pm(1, 0, thr) * 0.001f * (b->boat ? (float)fleet_voice_pct(b->boat) * 0.01f : 1.0f),
                     rally_audio_bright_pm(thr, rpm) * 0.001f, 0.0f, (b->boat ? 0.0f : rally_audio_skid_gain_pm((int)(b->slip * 255.0f), kmh) * 0.001f),
                     rally_audio_skid_hz(b->surface), rally_audio_limiter(rpm));
}

void race_client_audio(unsigned int now_ms, float throttle_input) {
    if (!race_client_active(now_ms)) { race_client_audio_silence(); return; }
    (void)throttle_input;
    g_audio_live = 1;
    const NetRaceCar *me = mine();
    float lx = 0, lz = 0, lyaw = 0;
    if (me) { lx = me->x; lz = me->z; lyaw = me->yaw; }
    else if (g_trk.n) race_track_point_at(&g_trk, 0.0f, &lx, &lz, &lyaw);

    /* the lights and the flag */
    if (g_rs.phase == RACE_PHASE_COUNTDOWN && g_rs.light != g_prev_light && g_rs.light >= 1 && g_rs.light <= 3)
        audio_play_tone(rally_audio_beep_hz(g_rs.light), rally_audio_beep_ms(g_rs.light), 0.55f);
    if (g_rs.phase == RACE_PHASE_RACING && g_prev_phase == RACE_PHASE_COUNTDOWN) {
        audio_play_tone(rally_audio_beep_hz(0), rally_audio_beep_ms(0), 0.6f);
        g_go_ms = now_ms;
    }
    if (me) {
        if (g_prev_status == RACE_CAR_RACING && me->status == RACE_CAR_FINISHED)
            for (int i = 0; i < 4; i++) audio_play_tone(rally_audio_finish_hz(i), rally_audio_finish_ms(i), 0.5f);
        else if (g_prev_status == RACE_CAR_RACING && me->status == RACE_CAR_OUT) {
            audio_play_tone(330, 220, 0.5f);
            audio_play_tone(220, 500, 0.5f);
        } else if (g_prev_lap >= 0 && me->lap > g_prev_lap && me->status == RACE_CAR_RACING)
            audio_play_tone(880, 110, 0.35f);
        g_prev_status = me->status;
        g_prev_lap = me->lap;
    }
    g_prev_phase = g_rs.phase;
    g_prev_light = g_rs.light;

    /* engines: voice 0 is yours, the rest the nearest rivals in earshot */
    int order[NET_RACE_MAX_CARS], n = 0;
    float dist[NET_RACE_MAX_CARS];
    for (int k = 0; k < g_rs.car_count; k++) {
        const NetRaceCar *c = &g_rs.cars[k];
        if (c->buggy_id == 255 || c == me) continue;
        float dx = c->x - lx, dz = c->z - lz;
        dist[n] = sqrtf(dx * dx + dz * dz);
        order[n++] = k;
    }
    for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++)
        if (dist[b] < dist[a]) { float t = dist[a]; dist[a] = dist[b]; dist[b] = t; int o = order[a]; order[a] = order[b]; order[b] = o; }
    int voices = rally_audio_voices();
    if (voices > 4) voices = 4;
    for (int v = 0; v < voices; v++) {
        const NetRaceCar *c = NULL;
        int own = 0;
        float d = 0.0f;
        if (v == 0 && me && me->buggy_id != 255) { c = me; own = 1; }
        else {
            int idx = v - ((me && me->buggy_id != 255) ? 1 : 0);
            if (idx >= 0 && idx < n) { c = &g_rs.cars[order[idx]]; d = dist[idx]; }
        }
        if (!c) { audio_set_engine(v, 0, 0.0f, 0.0f, 0.0f, 0.0f, 600, 0); continue; }
        int braking = (c->flags & RACE_CARF_BRAKING) != 0;
        int thr = own ? (int)(g_last_throttle * 1000.0f) : (braking ? 0 : (c->rpm > 3200 ? 850 : 450));
        if (c->flags & RACE_CARF_HELD && !own) thr = 300;
        int kmh = c->kmh_x10 / 10;
        float gain = rally_audio_engine_gain_pm(own, (int)d, thr) * 0.001f;
        if ((c->flags & RACE_CARF_STALLED) && !(c->flags & RACE_CARF_CRANKING)) gain = 0.0f;   /* a dead engine */
        float bright = rally_audio_bright_pm(thr, c->rpm) * 0.001f;
        float pan = own ? 0.0f : pan_from(lx, lz, lyaw, c->x, c->z);
        float skid = rally_audio_skid_gain_pm(c->slip, kmh) * 0.001f;
        if (!own) skid *= gain * 1.6f;
        audio_set_engine(v, rally_audio_fire_hz_milli(c->rpm), gain, bright, pan, skid,
                         rally_audio_skid_hz(c->surface), rally_audio_limiter(c->rpm));
        int pid = c->player_id;
        if (pid < MAX_CLIENTS) {
            if (g_prev_gear[pid] > 0 && g_prev_gear[pid] != 255 && c->gear != 255 && c->gear > g_prev_gear[pid]) {
                int pg = rally_audio_pop_gain_pm(thr, 1);
                if (pg > 0) audio_engine_pop(v, pg * 0.001f * (own ? 1.0f : gain * 1.5f));
            }
            g_prev_gear[pid] = c->gear;
        }
    }
}

/* ---------------------------------------------------------------------------------------------------------------- */
/* drawing helpers                                                                                                  */
static void box3(float cx, float cy, float cz, float w, float h, float d, float r, float g, float b) {
    float x0 = cx - w * 0.5f, x1 = cx + w * 0.5f, y0 = cy - h * 0.5f, y1 = cy + h * 0.5f, z0 = cz - d * 0.5f, z1 = cz + d * 0.5f;
    glBegin(GL_QUADS);
    glColor3f(r * 0.85f, g * 0.85f, b * 0.85f);
    glVertex3f(x0, y0, z1); glVertex3f(x1, y0, z1); glVertex3f(x1, y1, z1); glVertex3f(x0, y1, z1);
    glColor3f(r * 0.55f, g * 0.55f, b * 0.55f);
    glVertex3f(x0, y0, z0); glVertex3f(x0, y1, z0); glVertex3f(x1, y1, z0); glVertex3f(x1, y0, z0);
    glColor3f(r * 0.65f, g * 0.65f, b * 0.65f);
    glVertex3f(x0, y0, z0); glVertex3f(x0, y0, z1); glVertex3f(x0, y1, z1); glVertex3f(x0, y1, z0);
    glColor3f(r * 0.72f, g * 0.72f, b * 0.72f);
    glVertex3f(x1, y0, z0); glVertex3f(x1, y1, z0); glVertex3f(x1, y1, z1); glVertex3f(x1, y0, z1);
    glColor3f(r, g, b);
    glVertex3f(x0, y1, z1); glVertex3f(x1, y1, z1); glVertex3f(x1, y1, z0); glVertex3f(x0, y1, z0);
    glColor3f(r * 0.35f, g * 0.35f, b * 0.35f);
    glVertex3f(x0, y0, z1); glVertex3f(x0, y0, z0); glVertex3f(x1, y0, z0); glVertex3f(x1, y0, z1);
    glEnd();
}

static void text2d(const char *s, float x, float y, float size, float r, float g, float b) {
    glColor3f(0.0f, 0.0f, 0.0f);
    draw_string(s, x + size * 0.7f, y - size * 0.7f, size);
    glColor3f(r, g, b);
    draw_string(s, x, y, size);
}
static float text_w(const char *s, float size) { return (float)strlen(s) * 6.0f * size; }
static void text2d_c(const char *s, float cx, float y, float size, float r, float g, float b) {
    text2d(s, cx - text_w(s, size) * 0.5f, y, size, r, g, b);
}
static void rect2d(float x, float y, float w, float h, float r, float g, float b, float a) {
    glColor4f(r, g, b, a);
    glBegin(GL_QUADS);
    glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
    glEnd();
}
static void fmt_time(char *out, size_t n, unsigned int ms) {
    if (!ms) { snprintf(out, n, "--:--.---"); return; }
    snprintf(out, n, "%u:%02u.%03u", ms / 60000u, (ms / 1000u) % 60u, ms % 1000u);
}
static const char *ordinal(int p) {
    static char b[8];
    const char *suf = (p % 10 == 1 && p != 11) ? "ST" : (p % 10 == 2 && p != 12) ? "ND" : (p % 10 == 3 && p != 13) ? "RD" : "TH";
    snprintf(b, sizeof b, "%d%s", p, suf);
    return b;
}

/* race liveries, by player id: body, stripe (a car in the street has its own: PARENA street-paint-pm, whose first eight are these) */
static const float k_livery[8][6] = {
    {0.08f, 0.22f, 0.62f, 0.95f, 0.78f, 0.10f},   /* blue/yellow */
    {0.85f, 0.12f, 0.10f, 0.95f, 0.95f, 0.95f},   /* red/white */
    {0.95f, 0.95f, 0.95f, 0.10f, 0.45f, 0.85f},   /* white/blue */
    {0.10f, 0.10f, 0.12f, 0.95f, 0.45f, 0.05f},   /* black/orange */
    {0.12f, 0.55f, 0.22f, 0.95f, 0.95f, 0.95f},   /* green/white */
    {0.95f, 0.55f, 0.05f, 0.10f, 0.10f, 0.12f},   /* orange/black */
    {0.45f, 0.15f, 0.65f, 0.95f, 0.85f, 0.25f},   /* purple/gold */
    {0.80f, 0.80f, 0.20f, 0.10f, 0.25f, 0.65f},   /* yellow/blue */
};

/* ---------------------------------------------------------------------------------------------------------------- */
/* the rally car model (inside draw_buggy_entity's transform: +z is the nose, +x the car's LEFT, ground at y -2.2)  */
int race_client_draw_car(const BuggyState *b, unsigned int now_ms) {
    int racing = race_client_active(now_ms);
    if (!b || (!racing && !b->susp)) return 0;
    if (!racing) { street_car_draw(b, now_ms); return 1; }   /* susp: a street car (BIG_O), no race behind it. Its paint is its own */
    const NetRaceCar *row = racing && b->occupant_player_id >= 0 ? row_for_player(b->occupant_player_id) : NULL;
    int liv = (b->occupant_player_id >= 0 ? b->occupant_player_id : b->id) & 7;
    const float *L = k_livery[liv];
    int braking = row && (row->flags & RACE_CARF_BRAKING) != 0;
    int mine_car = row && row->player_id == g_my_id;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    /* wheels (front pair steers) */
    const float wy = -1.15f, wx = 1.72f, wzf = 2.55f, wzr = -2.45f;
    for (int i = 0; i < 4; i++) {
        float x = (i & 1) ? wx : -wx, z = (i & 2) ? wzr : wzf;
        glPushMatrix();
        glTranslatef(x, wy, z);
        if (!(i & 2)) glRotatef(b->steer * 24.0f, 0.0f, 1.0f, 0.0f);   /* b->steer + = left; the nose is +z, +x the car's left */
        box3(0.0f, 0.0f, 0.0f, 0.62f, 2.0f, 2.0f, 0.09f, 0.09f, 0.1f);
        box3((i & 1) ? 0.33f : -0.33f, 0.0f, 0.0f, 0.06f, 1.1f, 1.1f, 0.72f, 0.72f, 0.75f);   /* the rim */
        glPopMatrix();
    }
    /* body: lower shell, bonnet, cabin, roof, spoiler */
    box3(0.0f, -0.55f, 0.1f, 3.6f, 1.3f, 8.2f, L[0], L[1], L[2]);                  /* shell */
    box3(0.0f, -0.62f, 4.12f, 3.5f, 0.75f, 0.25f, 0.12f, 0.12f, 0.13f);           /* front bumper */
    box3(0.0f, -0.62f, -3.98f, 3.5f, 0.85f, 0.3f, 0.12f, 0.12f, 0.13f);           /* rear bumper */
    box3(0.0f, 0.18f, 2.55f, 3.4f, 0.2f, 2.9f, L[0] * 0.95f, L[1] * 0.95f, L[2] * 0.95f);   /* bonnet */
    box3(0.0f, 0.18f, 2.55f, 0.9f, 0.24f, 2.95f, L[3], L[4], L[5]);               /* bonnet stripe */
    box3(0.0f, 0.75f, -0.85f, 3.2f, 1.3f, 3.9f, 0.08f, 0.1f, 0.14f);             /* glasshouse */
    box3(0.0f, 1.45f, -0.95f, 3.0f, 0.14f, 3.3f, L[0], L[1], L[2]);               /* roof */
    box3(0.0f, 1.54f, -0.95f, 0.9f, 0.06f, 3.3f, L[3], L[4], L[5]);               /* roof stripe */
    box3(0.0f, 1.2f, -3.55f, 3.5f, 0.1f, 0.85f, L[3] * 0.8f, L[4] * 0.8f, L[5] * 0.8f);   /* the rally wing */
    box3(-1.45f, 0.75f, -3.45f, 0.1f, 0.85f, 0.4f, 0.1f, 0.1f, 0.1f);
    box3(1.45f, 0.75f, -3.45f, 0.1f, 0.85f, 0.4f, 0.1f, 0.1f, 0.1f);
    box3(-1.82f, -0.45f, 0.1f, 0.05f, 0.5f, 6.6f, L[3], L[4], L[5]);              /* door stripes */
    box3(1.82f, -0.45f, 0.1f, 0.05f, 0.5f, 6.6f, L[3], L[4], L[5]);
    box3(-1.05f, -1.3f, -3.85f, 0.7f, 0.9f, 0.06f, 0.05f, 0.05f, 0.05f);          /* mud flaps */
    box3(1.05f, -1.3f, -3.85f, 0.7f, 0.9f, 0.06f, 0.05f, 0.05f, 0.05f);
    /* lights: the rally light pod on the bonnet, headlights, tails (bright on the brakes) */
    for (int i = 0; i < 4; i++) box3(-1.05f + i * 0.7f, 0.42f, 3.75f, 0.42f, 0.42f, 0.2f, 1.0f, 0.97f, 0.82f);
    box3(-1.25f, -0.35f, 4.22f, 0.8f, 0.32f, 0.05f, 0.95f, 0.95f, 0.85f);
    box3(1.25f, -0.35f, 4.22f, 0.8f, 0.32f, 0.05f, 0.95f, 0.95f, 0.85f);
    float tl = braking ? 1.0f : 0.45f;
    box3(-1.3f, -0.25f, -4.15f, 0.75f, 0.32f, 0.05f, tl, 0.05f * tl, 0.05f * tl);
    box3(1.3f, -0.25f, -4.15f, 0.75f, 0.32f, 0.05f, tl, 0.05f * tl, 0.05f * tl);
    if (braking) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE);
        glDepthMask(GL_FALSE);
        glColor4f(1.0f, 0.1f, 0.05f, 0.35f);
        glBegin(GL_QUADS);
        glVertex3f(-1.9f, -0.7f, -4.25f); glVertex3f(1.9f, -0.7f, -4.25f); glVertex3f(1.9f, 0.2f, -4.25f); glVertex3f(-1.9f, 0.2f, -4.25f);
        glEnd();
        glDepthMask(GL_TRUE);
        glDisable(GL_BLEND);
    }
    /* the race number on the roof, and a marker over your own car */
    if (row) {
        char num[8];
        snprintf(num, sizeof num, "%d", row->player_id);
        glPushMatrix();
        glTranslatef(0.0f, 1.6f, -0.95f);
        glRotatef(-90.0f, 1.0f, 0.0f, 0.0f);
        glRotatef(180.0f, 0.0f, 0.0f, 1.0f);
        float k = 0.22f, w = text_w(num, k);
        glColor3f(0.05f, 0.05f, 0.05f);
        draw_string(num, -w * 0.5f, -0.8f, k);
        glPopMatrix();
    }
    if (mine_car && (g_rs.phase <= RACE_PHASE_COUNTDOWN)) {
        float bob = 0.3f * sinf((float)now_ms * 0.006f);
        box3(0.0f, 4.2f + bob, 0.0f, 0.6f, 0.6f, 0.6f, 1.0f, 0.85f, 0.1f);
    }
    glPopAttrib();
    return 1;
}

/* ---------------------------------------------------------------------------------------------------------------- */
/* the track: the start gantry and the edge posts                                                                   */
void race_client_draw_world(unsigned int now_ms) {
    if (!race_client_active(now_ms) || g_trk.n < 3) return;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_CULL_FACE);
    float hw = g_trk.half_w;
    /* edge posts every 40 units: red/white, on both sides, a reflector band at the top */
    int i = 0;
    for (float s = 20.0f; s < g_trk.total; s += 40.0f, i++) {
        float x, z, yaw;
        race_track_point_at(&g_trk, s, &x, &z, &yaw);
        float r = -yaw * (3.14159265f / 180.0f), rx = cosf(r), rz = sinf(r);
        for (int side = -1; side <= 1; side += 2) {
            float px = x + rx * (hw + 4.0f) * side, pz = z + rz * (hw + 4.0f) * side;
            float gy = ground_at(px, pz);
            int red = (i & 1);
            box3(px, gy + 1.5f, pz, 0.6f, 3.0f, 0.6f, red ? 0.85f : 0.92f, red ? 0.12f : 0.92f, red ? 0.1f : 0.9f);
            box3(px, gy + 2.85f, pz, 0.66f, 0.3f, 0.66f, 1.0f, 0.75f, 0.1f);
        }
    }
    /* the start/finish gantry over point 0, and a chequered line on the ground */
    float x0, z0, y0;
    race_track_point_at(&g_trk, 0.0f, &x0, &z0, &y0);
    float r = -y0 * (3.14159265f / 180.0f), rx = cosf(r), rz = sinf(r), fx = sinf(r), fz = -cosf(r);
    float gy = ground_at(x0, z0);
    float span = hw + 8.0f;
    box3(x0 + rx * span, gy + 9.0f, z0 + rz * span, 2.0f, 18.0f, 2.0f, 0.2f, 0.2f, 0.22f);
    box3(x0 - rx * span, gy + 9.0f, z0 - rz * span, 2.0f, 18.0f, 2.0f, 0.2f, 0.2f, 0.22f);
    glPushMatrix();
    glTranslatef(x0, gy, z0);
    glRotatef(180.0f - y0, 0.0f, 1.0f, 0.0f);      /* local +z along the track, +x across it (to the left) */
    box3(0.0f, 17.0f, 0.0f, span * 2.0f + 2.0f, 4.0f, 1.2f, 0.08f, 0.08f, 0.1f);
    /* the banner: two chequer rows, an orange board between them */
    box3(0.0f, 17.0f, 0.0f, span * 2.0f, 1.9f, 1.35f, 1.0f, 0.55f, 0.08f);
    for (int c = 0; c < 24; c++) {
        float cx = -span + (span * 2.0f) * ((float)c + 0.5f) / 24.0f;
        int dark = c & 1;
        box3(cx, 18.4f, 0.0f, span * 2.0f / 24.0f, 0.9f, 1.3f, dark ? 0.05f : 0.95f, dark ? 0.05f : 0.95f, dark ? 0.05f : 0.95f);
        box3(cx, 15.6f, 0.0f, span * 2.0f / 24.0f, 0.9f, 1.3f, dark ? 0.95f : 0.05f, dark ? 0.95f : 0.05f, dark ? 0.95f : 0.05f);
    }
    /* the line itself: 2 rows of chequers across the road, just above the ground */
    for (int row = 0; row < 2; row++)
        for (int c = 0; c < 16; c++) {
            float cx = -hw + (hw * 2.0f) * ((float)c + 0.5f) / 16.0f, cz = -1.0f + row * 2.0f;
            int dark = (c + row) & 1;
            float wx = x0 - rx * cx + fx * cz, wz = z0 - rz * cx + fz * cz;
            float h = ground_at(wx, wz) - gy + 0.12f;
            box3(cx, h, cz, hw * 2.0f / 16.0f, 0.06f, 2.0f, dark ? 0.06f : 0.95f, dark ? 0.06f : 0.95f, dark ? 0.06f : 0.95f);
        }
    glPopMatrix();
    (void)fx; (void)fz;
    glPopAttrib();
}

/* ---------------------------------------------------------------------------------------------------------------- */
/* the HUD                                                                                                          */
/* the course map: the whole track, turned so the start line's direction of travel points up (left on the map is left
   off the line), your car an arrow showing where it points, the rest coloured dots, the start/finish a chequer bar.
   Founder 2026-12-19: "it needs a mini map for the course". Placed clear of the phone's touch stick and buttons. */
static void draw_minimap(float x, float y, float size) {
    if (g_trk.n < 3) return;
    float sx0, sz0, syaw;
    race_track_point_at(&g_trk, 0.0f, &sx0, &sz0, &syaw);
    float rr = -syaw * (3.14159265f / 180.0f);
    float fx = sinf(rr), fz = -cosf(rr), rx = cosf(rr), rz = sinf(rr);   /* travel direction and its right, at the line */
    /* map coordinates: u = along the right of the start, v = along the travel direction (up) */
    float u[64], v[64];
    int n = g_trk.n < 64 ? g_trk.n : 64;
    float minu = 1e9f, maxu = -1e9f, minv = 1e9f, maxv = -1e9f;
    for (int i = 0; i < n; i++) {
        u[i] = g_trk.x[i] * rx + g_trk.z[i] * rz;
        v[i] = g_trk.x[i] * fx + g_trk.z[i] * fz;
        minu = fminf(minu, u[i]); maxu = fmaxf(maxu, u[i]); minv = fminf(minv, v[i]); maxv = fmaxf(maxv, v[i]);
    }
    float span = fmaxf(maxu - minu, maxv - minv), k = (size - 28.0f) / (span > 1.0f ? span : 1.0f);
    float cu = (minu + maxu) * 0.5f, cv = (minv + maxv) * 0.5f;
#define MU(wx, wz) (x + size * 0.5f + (((wx) * rx + (wz) * rz) - cu) * k)
#define MV(wx, wz) (y + size * 0.5f + (((wx) * fx + (wz) * fz) - cv) * k)
    rect2d(x, y, size, size, 0.02f, 0.03f, 0.06f, 0.78f);
    /* the road: a wide band with a pale centre line */
    glLineWidth(11.0f);
    glColor4f(0.48f, 0.44f, 0.40f, 1.0f);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < n; i++) glVertex2f(MU(g_trk.x[i], g_trk.z[i]), MV(g_trk.x[i], g_trk.z[i]));
    glEnd();
    glLineWidth(2.0f);
    glColor4f(0.92f, 0.86f, 0.72f, 1.0f);
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < n; i++) glVertex2f(MU(g_trk.x[i], g_trk.z[i]), MV(g_trk.x[i], g_trk.z[i]));
    glEnd();
    glLineWidth(1.0f);
    /* the start/finish: a chequer bar across the road */
    {
        float mx = MU(sx0, sz0), my = MV(sx0, sz0);
        for (int c = 0; c < 4; c++) rect2d(mx - 8 + c * 4, my - 2, 4, 4, (c & 1) ? 0.05f : 1.0f, (c & 1) ? 0.05f : 1.0f, (c & 1) ? 0.05f : 1.0f, 1.0f);
    }
    /* rivals, then you on top */
    for (int pass = 0; pass < 2; pass++)
        for (int kk = 0; kk < g_rs.car_count; kk++) {
            const NetRaceCar *c = &g_rs.cars[kk];
            if (c->buggy_id == 255) continue;
            int me = c->player_id == g_my_id;
            if (me != pass) continue;
            const float *L = k_livery[c->player_id & 7];
            float px = MU(c->x, c->z), py = MV(c->x, c->z);
            if (!me) { rect2d(px - 5.0f, py - 5.0f, 10, 10, 0.0f, 0.0f, 0.0f, 1.0f); rect2d(px - 4.0f, py - 4.0f, 8, 8, L[0], L[1], L[2], 1.0f); continue; }
            /* your car: an arrow along its heading, in map space */
            float cr = -c->yaw * (3.14159265f / 180.0f);
            float hx = sinf(cr), hz = -cosf(cr);                       /* world heading */
            float au = hx * rx + hz * rz, av = hx * fx + hz * fz;      /* in map axes */
            float pu = -av, pv = au;                                   /* perpendicular */
            float L1 = 15.0f, W = 9.0f;
            glBegin(GL_TRIANGLES);
            glColor3f(1.0f, 1.0f, 1.0f);
            glVertex2f(px + au * (L1 + 2), py + av * (L1 + 2));
            glVertex2f(px - au * (L1 * 0.6f + 2) + pu * (W + 2), py - av * (L1 * 0.6f + 2) + pv * (W + 2));
            glVertex2f(px - au * (L1 * 0.6f + 2) - pu * (W + 2), py - av * (L1 * 0.6f + 2) - pv * (W + 2));
            glColor3f(L[0], L[1], L[2]);
            glVertex2f(px + au * L1, py + av * L1);
            glVertex2f(px - au * L1 * 0.6f + pu * W, py - av * L1 * 0.6f + pv * W);
            glVertex2f(px - au * L1 * 0.6f - pu * W, py - av * L1 * 0.6f - pv * W);
            glEnd();
        }
#undef MU
#undef MV
}

static int sorted_rows(const NetRaceCar **out) {
    int n = 0;
    for (int k = 0; k < g_rs.car_count; k++) if (g_rs.cars[k].status != RACE_CAR_WAITING) out[n++] = &g_rs.cars[k];
    for (int a = 0; a < n; a++) for (int b = a + 1; b < n; b++) {
        int pa = out[a]->position ? out[a]->position : 99, pb = out[b]->position ? out[b]->position : 99;
        if (pb < pa) { const NetRaceCar *t = out[a]; out[a] = out[b]; out[b] = t; }
    }
    return n;
}

static const char *car_name(const NetRaceCar *c, char *buf, size_t n) {
    if (c->player_id == g_my_id) snprintf(buf, n, "YOU");
    else snprintf(buf, n, "CAR %d", c->player_id);
    return buf;
}

static void draw_standings(float x, float y) {
    const NetRaceCar *rows[NET_RACE_MAX_CARS];
    int n = sorted_rows(rows);
    const NetRaceCar *lead = n ? rows[0] : NULL;
    rect2d(x - 10, y - n * 30.0f - 6, 330, n * 30.0f + 40, 0.0f, 0.0f, 0.0f, 0.42f);
    text2d(g_rs.mode == RACE_MODE_TIME_TRIAL || g_rs.mode == RACE_MODE_PRACTICE ? "BEST LAPS" : "STANDINGS", x, y + 8, 2.2f,
           1.0f, 0.75f, 0.2f);
    for (int i = 0; i < n; i++) {
        const NetRaceCar *c = rows[i];
        char nm[16], line[64], t[24];
        float yy = y - 28.0f * (i + 1);
        const float *L = k_livery[c->player_id & 7];
        rect2d(x, yy - 2, 10, 18, L[0], L[1], L[2], 1.0f);
        if (g_rs.mode == RACE_MODE_TIME_TRIAL || g_rs.mode == RACE_MODE_PRACTICE) fmt_time(t, sizeof t, c->best_lap_ms);
        else if (c->status == RACE_CAR_FINISHED) fmt_time(t, sizeof t, c->finish_ms);
        else if (c->status == RACE_CAR_OUT) snprintf(t, sizeof t, "OUT");
        else if (c->status == RACE_CAR_DNF) snprintf(t, sizeof t, "DNF");
        else if (lead && c != lead) {
            float gap = lead->dist - c->dist;
            if (g_trk.total > 0 && gap >= g_trk.total) snprintf(t, sizeof t, "+%d LAP", (int)(gap / g_trk.total));
            else snprintf(t, sizeof t, "+%.0fM", gap * 0.5f);
        } else snprintf(t, sizeof t, "LAP %d", c->lap + 1 > (g_rs.laps ? g_rs.laps : 99) ? g_rs.laps : c->lap + 1);
        snprintf(line, sizeof line, "%d %-6s", i + 1, car_name(c, nm, sizeof nm));
        int me = c->player_id == g_my_id;
        text2d(line, x + 18, yy, 2.4f, me ? 1.0f : 0.92f, me ? 0.9f : 0.92f, me ? 0.2f : 0.92f);
        text2d(t, x + 200, yy, 2.0f, 0.8f, 0.85f, 0.9f);
    }
}

static void draw_lights(int light, unsigned int now_ms) {
    /* five-lamp gantry style, three stages: red fills up 3-2-1, then all green */
    float cx = 640.0f, y = 520.0f;
    rect2d(cx - 200, y - 50, 400, 100, 0.03f, 0.03f, 0.04f, 0.85f);
    int lit = light >= 1 && light <= 3 ? 4 - light : 0;   /* 3 -> 1 lamp, 2 -> 2, 1 -> 3 */
    for (int i = 0; i < 3; i++) {
        float lx = cx - 120 + i * 120;
        float on = i < lit ? 1.0f : 0.12f;
        rect2d(lx - 34, y - 34, 68, 68, 0.15f, 0.15f, 0.16f, 1.0f);
        rect2d(lx - 28, y - 28, 56, 56, 0.95f * on, 0.06f * on, 0.04f * on, 1.0f);
    }
    (void)now_ms;
}

void race_client_hud(unsigned int now_ms) {
    if (!race_client_active(now_ms)) return;
    const NetRaceCar *me = mine();
    char b[128], t[32];
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_LINE_BIT);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, 1280, 0, 720, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();

    int mode = g_rs.mode < 4 ? g_rs.mode : 0;
    int racers = 0;
    for (int k = 0; k < g_rs.car_count; k++) if (g_rs.cars[k].status != RACE_CAR_WAITING) racers++;

    /* the title strip */
    snprintf(b, sizeof b, "BEDROCK RACERS  %s  %s", k_mode_names[mode], race_track_name(g_rs.track));
    text2d(b, 24, 690, 2.4f, 1.0f, 0.62f, 0.12f);

    if (g_rs.phase == RACE_PHASE_LOBBY || g_rs.phase == RACE_PHASE_GRID || g_rs.phase == RACE_PHASE_COUNTDOWN) {
        if (g_rs.phase == RACE_PHASE_LOBBY) {
            rect2d(340, 330, 600, 190, 0.0f, 0.0f, 0.0f, 0.55f);
            text2d_c("BEDROCK RACERS", 640, 480, 5.0f, 1.0f, 0.62f, 0.12f);
            snprintf(b, sizeof b, "%s - %s", k_mode_names[mode], race_track_name(g_rs.track));
            text2d_c(b, 640, 440, 3.0f, 0.95f, 0.95f, 0.95f);
            text2d_c(k_mode_blurb[mode], 640, 410, 2.0f, 0.8f, 0.85f, 0.9f);
            if (g_rs.phase_left_ms) snprintf(b, sizeof b, "%d ON THE GRID - STARTING IN %u", racers, (g_rs.phase_left_ms + 999) / 1000);
            else snprintf(b, sizeof b, "WAITING FOR RACERS (%d)", racers);
            text2d_c(b, 640, 370, 2.6f, 0.4f, 1.0f, 0.5f);
#ifdef __ANDROID__
            text2d_c("STICK STEERS  BIG BUTTON GAS  LOW BUTTON BRAKE  TOP BUTTON HANDBRAKE  F RESET", 640, 342, 1.6f, 0.75f, 0.75f, 0.8f);
#else
            text2d_c("W/S GAS BRAKE  A/D STEER  SPACE HANDBRAKE  E/Q GEARS  R RESET", 640, 342, 1.8f, 0.75f, 0.75f, 0.8f);
#endif
        } else if (g_rs.phase == RACE_PHASE_GRID) {
            text2d_c("GET READY", 640, 600, 5.0f, 1.0f, 0.9f, 0.3f);
            if (g_rs.laps) { snprintf(b, sizeof b, "%d LAPS", g_rs.laps); text2d_c(b, 640, 560, 3.0f, 0.95f, 0.95f, 0.95f); }
            draw_lights(4, now_ms);
        } else {
            draw_lights(g_rs.light, now_ms);
            snprintf(b, sizeof b, "%d", g_rs.light);
            if (g_rs.light >= 1 && g_rs.light <= 3) text2d_c(b, 640, 600, 7.0f, 1.0f, 0.25f, 0.2f);
        }
    }
    if (g_rs.phase == RACE_PHASE_RACING && now_ms - g_go_ms < 1300 && g_go_ms) {
        text2d_c("GO!", 640, 540, 10.0f, 0.3f, 1.0f, 0.35f);
    }

    /* racing (and on the grid): your own numbers */
    if (me && me->buggy_id != 255 && g_rs.phase != RACE_PHASE_RESULTS) {
        if (mode == RACE_MODE_CIRCUIT || mode == RACE_MODE_ELIMINATION) {
            snprintf(b, sizeof b, "%s", me->position ? ordinal(me->position) : "-");
            text2d(b, 24, 610, 7.0f, 1.0f, 1.0f, 1.0f);
            snprintf(b, sizeof b, "/%d", racers);
            text2d(b, 24 + text_w(me->position ? ordinal(me->position) : "-", 7.0f) + 6, 610, 3.5f, 0.85f, 0.85f, 0.9f);
        }
        int lap_show = me->lap + 1;
        if (g_rs.laps && lap_show > g_rs.laps) lap_show = g_rs.laps;
        if (g_rs.laps) snprintf(b, sizeof b, "LAP %d/%d", lap_show, g_rs.laps);
        else snprintf(b, sizeof b, "LAP %d", lap_show);
        text2d(b, 24, 560, 3.2f, 0.95f, 0.95f, 0.95f);
        fmt_time(t, sizeof t, g_rs.race_ms);
        snprintf(b, sizeof b, "TIME %s", t);
        text2d(b, 24, 528, 2.4f, 0.9f, 0.9f, 0.9f);
        fmt_time(t, sizeof t, me->last_lap_ms);
        snprintf(b, sizeof b, "LAST %s", t);
        text2d(b, 24, 502, 2.2f, 0.8f, 0.85f, 0.9f);
        fmt_time(t, sizeof t, me->best_lap_ms);
        snprintf(b, sizeof b, "BEST %s", t);
        text2d(b, 24, 478, 2.2f, 0.4f, 1.0f, 0.5f);
        if (mode == RACE_MODE_TIME_TRIAL && g_rs.phase == RACE_PHASE_RACING) {
            fmt_time(t, sizeof t, g_rs.phase_left_ms);
            snprintf(b, sizeof b, "SESSION %s", t);
            text2d(b, 24, 452, 2.2f, 1.0f, 0.8f, 0.3f);
        }
        if (mode == RACE_MODE_ELIMINATION && g_rs.phase == RACE_PHASE_RACING && me->status == RACE_CAR_RACING &&
            racers > 1 && ((now_ms / 300) & 1)) {
            int running = 0;
            for (int k = 0; k < g_rs.car_count; k++) if (g_rs.cars[k].status == RACE_CAR_RACING) running++;
            if (me->position >= running) text2d_c("LAST PLACE - DANGER", 640, 620, 3.5f, 1.0f, 0.2f, 0.15f);
        }
        if (me->status == RACE_CAR_OUT) text2d_c("ELIMINATED", 640, 600, 6.0f, 1.0f, 0.25f, 0.2f);
        if (me->status == RACE_CAR_FINISHED && g_rs.phase == RACE_PHASE_RACING) {
            snprintf(b, sizeof b, "FINISHED %s", ordinal(me->position));
            text2d_c(b, 640, 600, 6.0f, 1.0f, 0.9f, 0.3f);
            if (g_rs.phase_left_ms) {
                snprintf(b, sizeof b, "WAITING FOR THE FIELD  %u", (g_rs.phase_left_ms + 999) / 1000);
                text2d_c(b, 640, 560, 2.4f, 0.9f, 0.9f, 0.9f);
            }
        }
        if (me->flags & RACE_CARF_RECOVER) text2d_c("BACK ON TRACK", 640, 470, 3.0f, 1.0f, 0.8f, 0.3f);

        /* the dash: speed, gear, the rev bar */
        float dx = 880, dy = 30;
        rect2d(dx - 16, dy - 10, 400, 150, 0.0f, 0.0f, 0.0f, 0.55f);
        snprintf(b, sizeof b, "%3d", me->kmh_x10 / 10);
        text2d(b, dx, dy + 118, 7.0f, 1.0f, 1.0f, 1.0f);
        text2d("KM/H", dx + 132, dy + 118, 2.2f, 0.8f, 0.8f, 0.85f);
        if (me->gear == 0) snprintf(b, sizeof b, "R");
        else if (me->gear == 255) snprintf(b, sizeof b, "N");
        else snprintf(b, sizeof b, "%d", me->gear);
        text2d(b, dx + 300, dy + 118, 7.0f, 1.0f, 0.85f, 0.25f);
        text2d((me->flags & RACE_CARF_CLUTCH) ? "CLUTCH" : (me->flags & RACE_CARF_MANUAL) ? "MANUAL" : "AUTO",
               dx + 280, dy + 56, 1.8f, 0.75f, 0.8f, 0.9f);
        if (me->flags & RACE_CARF_CLUTCH) {
            /* the clutch pedal: a bar at the dash's left edge, amber across the bite */
            rect2d(dx - 40, dy, 14, 110, 0.1f, 0.1f, 0.1f, 0.7f);
            float c = g_last_clutch, bite = c > 0.18f && c < 0.72f;
            rect2d(dx - 40, dy, 14, 110.0f * c, bite ? 1.0f : 0.5f, bite ? 0.75f : 0.8f, bite ? 0.2f : 1.0f, 0.95f);
        }
        if (me->flags & RACE_CARF_STALLED) {
            if ((me->flags & RACE_CARF_CRANKING) && ((now_ms / 120) & 1)) text2d_c("CRANKING", 640, 430, 3.2f, 1.0f, 0.85f, 0.3f);
            else if (!(me->flags & RACE_CARF_CRANKING)) text2d_c("STALLED - CLUTCH IN (C) TO START", 640, 430, 3.2f, 1.0f, 0.35f, 0.25f);
        }
        float rpm = (float)me->rpm, maxr = 8000.0f, red = (float)rally_redline_rpm();
        int segs = 28;
        int limiting = me->rpm >= (unsigned short)(rally_limiter_rpm() - 80);
        for (int i = 0; i < segs; i++) {
            float at = maxr * (float)(i + 1) / segs;
            int on = rpm >= at - maxr / segs * 0.5f;
            float r = 0.2f, g = 0.9f, bl = 0.3f;
            if (at > red - 1400.0f) { r = 1.0f; g = 0.85f; bl = 0.1f; }
            if (at > red) { r = 1.0f; g = 0.15f; bl = 0.1f; }
            if (limiting && ((now_ms / 60) & 1)) { r = 0.3f; g = 0.5f; bl = 1.0f; }
            float a = on ? 1.0f : 0.15f;
            rect2d(dx + i * 8.8f, dy + 30, 6.5f, 10.0f + i * 0.55f, r * a, g * a, bl * a, 1.0f);
        }
        snprintf(b, sizeof b, "%d RPM", me->rpm);
        text2d(b, dx, dy + 18, 1.8f, 0.7f, 0.7f, 0.75f);
        if (me->slip > 150 && me->kmh_x10 > 250 && !(me->flags & RACE_CARF_WHEELSPIN))
            text2d("SLIDE", dx + 150, dy + 18, 1.8f, 1.0f, 0.6f, 0.2f);
        else if (me->flags & RACE_CARF_WHEELSPIN)
            text2d("WHEELSPIN", dx + 150, dy + 18, 1.8f, 1.0f, 0.4f, 0.2f);
    } else if (me && me->status == RACE_CAR_WAITING) {
        text2d_c("RACE IN PROGRESS - YOU ARE IN THE NEXT ONE", 640, 620, 2.8f, 1.0f, 0.85f, 0.3f);
    }

    if (g_rs.phase == RACE_PHASE_RACING || g_rs.phase == RACE_PHASE_COUNTDOWN || g_rs.phase == RACE_PHASE_GRID) {
        draw_standings(940, 640);
        draw_minimap(24, 218, 210);   /* left, above the phone's touch stick and under the lap times */
    }

    /* results */
    if (g_rs.phase == RACE_PHASE_RESULTS) {
        const NetRaceCar *rows[NET_RACE_MAX_CARS];
        int n = sorted_rows(rows);
        rect2d(260, 140, 760, 470, 0.0f, 0.0f, 0.0f, 0.72f);
        text2d_c("RESULTS", 640, 570, 5.5f, 1.0f, 0.62f, 0.12f);
        snprintf(b, sizeof b, "%s - %s", k_mode_names[mode], race_track_name(g_rs.track));
        text2d_c(b, 640, 535, 2.4f, 0.9f, 0.9f, 0.95f);
        text2d("POS  DRIVER      TIME        BEST LAP    PTS", 300, 500, 2.2f, 0.7f, 0.75f, 0.8f);
        for (int i = 0; i < n; i++) {
            const NetRaceCar *c = rows[i];
            char nm[16], tm[24], bl[24];
            if (c->status == RACE_CAR_FINISHED) fmt_time(tm, sizeof tm, c->finish_ms);
            else snprintf(tm, sizeof tm, "%s", c->status == RACE_CAR_OUT ? "OUT" : "DNF");
            fmt_time(bl, sizeof bl, c->best_lap_ms);
            snprintf(b, sizeof b, "%-4s %-10s  %-10s  %-10s  %d", ordinal(i + 1), car_name(c, nm, sizeof nm), tm, bl, c->points);
            int me2 = c->player_id == g_my_id;
            const float *L = k_livery[c->player_id & 7];
            rect2d(282, 466 - i * 34.0f - 2, 10, 20, L[0], L[1], L[2], 1.0f);
            text2d(b, 300, 466 - i * 34.0f, 2.3f, me2 ? 1.0f : 0.92f, me2 ? 0.9f : 0.92f, me2 ? 0.2f : 0.92f);
        }
        snprintf(b, sizeof b, "NEXT: %s IN %u", race_track_name(g_rs.next_track), (g_rs.phase_left_ms + 999) / 1000);
        text2d_c(b, 640, 165, 2.6f, 0.4f, 1.0f, 0.5f);
    }

    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glPopAttrib();
}

/* ---------------------------------------------------------------------------------------------------------------- */
/* the cabinet                                                                                                      */
#define RCAB_X 6.5f
#define RCAB_Z (-2.0f)    /* beside the BRAWLPIT machine (6.5, 1.0); at this one, F is BEDROCK RACERS */
#define RCAB_FACE_YAW (-90.0f)

static int g_cab_in_hub = 0, g_cab_anchored = 0, g_cab_near = 0;
static float g_cab_floor = 0.0f;
static int g_menu_open = 0, g_menu_row = 0, g_menu_mode = 0, g_menu_track = 0, g_menu_bots = -1;
static int g_launch_pending = 0;
static char g_cab_status[96] = "";
static unsigned int g_cab_status_ms = 0;
static RaceTrack g_attract;
static int g_attract_loaded = 0;

static int cmv(float v) { return v > 1000.0f ? 100000 : (v < -1000.0f ? -100000 : (int)lroundf(v * 100.0f)); }

int race_cabinet_near(void) { return g_cab_in_hub && g_cab_near; }

static void cab_face_text(const char *s, float cx, float cy, float z, float w, float r, float g, float b) {
    float units = (float)strlen(s) * 6.0f - 1.0f, k = w / units;
    glPushMatrix();
    glTranslatef(cx - w * 0.5f, cy + 3.5f * k, z);
    glScalef(k, k, 1.0f);
    glColor3f(r, g, b);
    draw_string(s, 0.0f, 0.0f, 1.0f);
    glPopMatrix();
}

static void cab_screen(unsigned int t) {
    const float sz = 0.215f, sw = 0.8f, sh = 0.62f, sy = 1.62f;
    box3(0.0f, sy, sz, sw, sh, 0.03f, 0.05f, 0.09f, 0.05f);
    if (!g_attract_loaded) g_attract_loaded = race_track_load(&g_attract, 0);
    if (g_attract_loaded) {
        /* attract mode: the stadium loop in miniature with three cars chasing round it */
        float minx = 1e9f, maxx = -1e9f, minz = 1e9f, maxz = -1e9f;
        for (int i = 0; i < g_attract.n; i++) {
            minx = fminf(minx, g_attract.x[i]); maxx = fmaxf(maxx, g_attract.x[i]);
            minz = fminf(minz, g_attract.z[i]); maxz = fmaxf(maxz, g_attract.z[i]);
        }
        float k = (sh - 0.16f) / fmaxf(maxx - minx, maxz - minz), cx = (minx + maxx) * 0.5f, cz = (minz + maxz) * 0.5f;
        glLineWidth(3.0f);
        glColor3f(0.75f, 0.55f, 0.3f);
        glBegin(GL_LINE_LOOP);
        for (int i = 0; i < g_attract.n; i++) glVertex3f(-(g_attract.x[i] - cx) * k, sy - 0.04f - (g_attract.z[i] - cz) * k, sz + 0.02f);
        glEnd();
        glLineWidth(1.0f);
        for (int c = 0; c < 3; c++) {
            float s = fmodf((float)t * (0.55f + 0.04f * c) + c * 300.0f, g_attract.total), x, z;
            race_track_point_at(&g_attract, s, &x, &z, NULL);
            const float *L = k_livery[c + 1];
            box3(-(x - cx) * k, sy - 0.04f - (z - cz) * k, sz + 0.03f, 0.04f, 0.04f, 0.01f, L[0], L[1], L[2]);
        }
    }
    cab_face_text("BEDROCK", 0.0f, sy + 0.21f, sz + 0.03f, 0.42f, 1.0f, 0.62f, 0.12f);
    if (((int)(t / 500)) & 1) cab_face_text("INSERT COIN", 0.0f, sy - 0.25f, sz + 0.03f, 0.42f, 1.0f, 1.0f, 1.0f);
}

void race_cabinet_draw_world(unsigned int now_ms, int in_hub, float hx, float hy, float hz) {
    if (!in_hub) { g_cab_in_hub = 0; g_cab_anchored = 0; g_cab_near = 0; return; }
    if (!g_cab_anchored) { g_cab_anchored = 1; g_cab_floor = hy; }
    g_cab_in_hub = 1;
    /* cabinet-relative offsets: the machine faces -x, so its "across" is z and its "out" is -x */
    g_cab_near = race_cab_near(cmv(hz - RCAB_Z), cmv(hy - g_cab_floor), cmv(-(hx - RCAB_X) - 1.2f));
    float p = (float)lm_arcade_pulse((int)now_ms) / 255.0f;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT | GL_POLYGON_BIT | GL_LINE_BIT);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_LIGHTING);
    glDisable(GL_CULL_FACE);
    glPushMatrix();
    glTranslatef(RCAB_X, g_cab_floor, RCAB_Z);
    glRotatef(RCAB_FACE_YAW, 0.0f, 1.0f, 0.0f);
    /* a sit-down racer: the seat box in front, the wheel, the pedals, the tall screen housing */
    box3(0.0f, 0.45f, 0.0f, 1.2f, 0.9f, 0.95f, 0.08f, 0.12f, 0.3f);
    box3(0.0f, 1.65f, -0.12f, 1.2f, 1.5f, 0.6f, 0.07f, 0.1f, 0.25f);
    box3(0.0f, 1.62f, 0.17f, 0.96f, 0.82f, 0.06f, 0.02f, 0.02f, 0.04f);
    box3(-0.61f, 1.2f, 0.0f, 0.03f, 2.4f, 0.9f, 1.0f, 0.55f, 0.08f);
    box3(0.61f, 1.2f, 0.0f, 0.03f, 2.4f, 0.9f, 1.0f, 0.55f, 0.08f);
    cab_screen(now_ms);
    glPushMatrix();                                  /* the wheel on its column */
    glTranslatef(0.0f, 1.05f, 0.5f);
    glRotatef(-35.0f, 1.0f, 0.0f, 0.0f);
    box3(0.0f, 0.0f, 0.0f, 0.12f, 0.12f, 0.35f, 0.2f, 0.2f, 0.22f);
    glRotatef(25.0f * sinf((float)now_ms * 0.0015f), 0.0f, 0.0f, 1.0f);
    box3(0.0f, 0.0f, 0.18f, 0.5f, 0.07f, 0.07f, 0.1f, 0.1f, 0.1f);
    box3(0.0f, 0.0f, 0.18f, 0.07f, 0.5f, 0.07f, 0.1f, 0.1f, 0.1f);
    box3(-0.25f, 0.0f, 0.18f, 0.07f, 0.45f, 0.07f, 0.12f, 0.12f, 0.12f);
    box3(0.25f, 0.0f, 0.18f, 0.07f, 0.45f, 0.07f, 0.12f, 0.12f, 0.12f);
    glPopMatrix();
    box3(0.32f, 1.02f, 0.45f, 0.08f, 0.22f, 0.08f, 0.75f, 0.75f, 0.8f);         /* the gear stick */
    box3(0.32f, 1.16f, 0.45f, 0.12f, 0.1f, 0.12f, 1.0f, 0.55f + 0.3f * p, 0.1f);
    box3(0.0f, 2.45f, 0.0f, 1.2f, 0.36f, 0.8f, 0.6f + 0.35f * p, 0.3f, 0.05f);   /* marquee */
    cab_face_text("BEDROCK RACERS", 0.0f, 2.47f, 0.402f, 1.05f, 1.0f, 1.0f, 1.0f);
    cab_face_text("RALLY", 0.0f, 2.36f, 0.402f, 0.4f, 0.2f, 0.25f, 0.45f);
    box3(0.38f, 0.78f, 0.485f, 0.12f, 0.08f, 0.03f, 0.1f, 0.55f + 0.45f * p, 0.2f);   /* ready light */
    glPopMatrix();
    glPopAttrib();
}

int race_cabinet_use(int in_hub, float hx, float hy, float hz) {
    (void)hx; (void)hy; (void)hz;
    if (!in_hub || !g_cab_anchored || !g_cab_near || g_menu_open) return 0;
    g_menu_open = 1;
    g_menu_row = 3;
    if (g_menu_bots < 0) g_menu_bots = race_menu_bots_default();
    return 1;
}

int race_menu_is_open(void) { return g_menu_open; }

int race_menu_key(SDL_Keycode k) {
    if (!g_menu_open) return 0;
    int dir = 0;
#ifdef __ANDROID__
    /* the touch stick is key STATE (W/A/S/D), not events: race_menu_poll steps the menu from it, so W/A/S/D events
       are ignored here (else a physical keyboard would step twice); the arrows and ENTER still work */
    if (k == SDLK_w || k == SDLK_a || k == SDLK_s || k == SDLK_d) return 1;
#endif
    if (k == SDLK_ESCAPE || k == SDLK_BACKSPACE) { g_menu_open = 0; return 1; }
    if (k == SDLK_UP || k == SDLK_w) { g_menu_row = (g_menu_row + 3) % 4; return 1; }
    if (k == SDLK_DOWN || k == SDLK_s) { g_menu_row = (g_menu_row + 1) % 4; return 1; }
    if (k == SDLK_LEFT || k == SDLK_a) dir = -1;
    if (k == SDLK_RIGHT || k == SDLK_d) dir = 1;
    if (dir) {
        if (g_menu_row == 0) g_menu_mode = (g_menu_mode + dir + race_mode_count()) % race_mode_count();
        if (g_menu_row == 1) g_menu_track = (g_menu_track + dir + race_track_count()) % race_track_count();
        if (g_menu_row == 2) {
            g_menu_bots += dir;
            if (g_menu_bots < 0) g_menu_bots = 0;
            if (g_menu_bots > race_menu_bots_max()) g_menu_bots = race_menu_bots_max();
        }
        return 1;
    }
    if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE || k == SDLK_f) {
        if (g_menu_row == 3 || k == SDLK_RETURN || k == SDLK_KP_ENTER) {
            g_launch_pending = 1;
            g_menu_open = 0;
            race_menu_set_status("STARTING THE RACE SERVER...");
        }
        return 1;
    }
    return 1;   /* the menu owns the keyboard while it is open */
}

void race_menu_poll(const Uint8 *keys, unsigned int now_ms) {
    static int held = 0;
    static unsigned int next_ms = 0;
    if (!g_menu_open || !keys) { held = 0; return; }
    SDL_Keycode k = 0;
    if (keys[SDL_SCANCODE_W]) k = SDLK_UP;
    else if (keys[SDL_SCANCODE_S]) k = SDLK_DOWN;
    else if (keys[SDL_SCANCODE_A]) k = SDLK_LEFT;
    else if (keys[SDL_SCANCODE_D]) k = SDLK_RIGHT;
    if (!k) { held = 0; return; }
    if (held != (int)k || now_ms >= next_ms) {          /* a step on the push, then one every 300 ms while held */
        next_ms = now_ms + (held == (int)k ? 300u : 450u);
        held = (int)k;
        race_menu_key(k);
    }
}

int race_menu_take_launch(int *mode, int *track, int *bots, int *port) {
    if (!g_launch_pending) return 0;
    g_launch_pending = 0;
    *mode = g_menu_mode;
    *track = g_menu_track;
    *bots = g_menu_bots < 0 ? race_menu_bots_default() : g_menu_bots;
    *port = race_menu_port();
    return 1;
}

void race_menu_set_status(const char *msg) {
    snprintf(g_cab_status, sizeof g_cab_status, "%s", msg ? msg : "");
    g_cab_status_ms = SDL_GetTicks();
}

void race_menu_hud(unsigned int now_ms) {
    if (!g_cab_in_hub) return;
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_COLOR_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, 1280, 0, 720, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    float pulse = 0.75f + 0.25f * ((float)lm_arcade_pulse((int)now_ms) / 255.0f);
    if (!g_menu_open && g_cab_near) text2d_c("F: PLAY BEDROCK RACERS", 640, 230, 3.0f, 1.0f * pulse, 0.65f * pulse, 0.15f);
    if (g_cab_status[0] && now_ms - g_cab_status_ms < 6000) text2d_c(g_cab_status, 640, 165, 2.2f, 1.0f, 0.85f, 0.7f);
    if (g_menu_open) {
        char b[96];
        rect2d(330, 180, 620, 380, 0.02f, 0.03f, 0.08f, 0.88f);
        rect2d(330, 520, 620, 40, 0.9f, 0.45f, 0.05f, 0.95f);
        text2d_c("BEDROCK RACERS", 640, 530, 4.0f, 1.0f, 1.0f, 1.0f);
        const char *labels[4] = { "MODE", "TRACK", "BOTS", "" };
        for (int r = 0; r < 4; r++) {
            float y = 460 - r * 62.0f;
            int sel = r == g_menu_row;
            if (sel) rect2d(350, y - 14, 580, 46, 1.0f, 0.6f, 0.1f, 0.22f);
            if (r == 0) snprintf(b, sizeof b, "<  %s  >", k_mode_names[g_menu_mode]);
            else if (r == 1) snprintf(b, sizeof b, "<  %s  >", race_track_name(g_menu_track));
            else if (r == 2) snprintf(b, sizeof b, "<  %d  >", g_menu_bots < 0 ? race_menu_bots_default() : g_menu_bots);
            else snprintf(b, sizeof b, "START RACE");
            if (r < 3) text2d(labels[r], 380, y, 2.6f, 0.7f, 0.75f, 0.85f);
            text2d_c(b, r < 3 ? 720 : 640, y, r < 3 ? 2.8f : 3.4f, sel ? 1.0f : 0.9f, sel ? 0.85f : 0.9f, sel ? 0.3f : 0.9f);
        }
        text2d_c(k_mode_blurb[g_menu_mode], 640, 245, 1.9f, 0.75f, 0.8f, 0.9f);
        text2d_c("ARROWS CHOOSE  ENTER START  ESC CLOSE", 640, 205, 1.9f, 0.6f, 0.65f, 0.75f);
    }
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glPopAttrib();
}

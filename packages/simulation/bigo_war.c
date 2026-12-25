/* bigo_war.c -- see bigo_war.h. */
#include "bigo_war.h"
#include <math.h>
#include <string.h>

extern int war_core_hp(void); extern int war_base_crossing(void); extern int war_wave_ms(void); extern int war_first_wave_ms(void);
extern int war_wave_size(int); extern int war_kills_per_extra(void); extern int war_wave_extra_max(void);
extern int war_strain_share_pct(int); extern int war_neutral_target(int); extern int war_neutral_gap_ms(void);
extern int war_neutral_strain_pct(void); extern int war_neutral_spread_units(void);
extern int war_unit_hp(void); extern int war_unit_speed_cu(void); extern int war_unit_bite(void); extern int war_core_bite(void);
extern int war_bite_ms(void); extern int war_reach_units(void); extern int war_sight_units(void); extern int war_max_ms(void);
extern int war_frost_ms(void); extern int war_frost_slow_pct(void); extern int war_rot_ms(void); extern int war_rot_tick_ms(void);
extern int war_rot_damage(void); extern int war_siege_units(void); extern int war_splice_room(void); extern int war_wave_hp_pct(int);
extern int bigo_strain_hp_pct(int); extern int bigo_strain_speed_pct(int); extern int bigo_strain_bite_pct(int);
extern int bigo_strain_weight(int, int); extern int bigo_dna_need(int); extern int bigo_dna_max(void);

enum { FROST = 1, ROT = 2, CLIMBER = 5 };

static unsigned war_rand(BigoWar *w) {
    unsigned r = w->rng; r ^= r << 13; r ^= r >> 17; r ^= r << 5;
    return w->rng = r ? r : 1u;
}
static int due(unsigned now, unsigned at) { return (int)(now - at) >= 0; }

static void ground(const BigoWar *w, WarUnit *u) {
    float y;
    if (w->city && bigo_city_floor_y(w->city, u->x, u->z, u->y, &y)) u->y = y;
    else if (!w->city) u->y = 0.0f;
}

static int spawn(BigoWar *w, int side, int strain, int hp_pct, float x, float z) {
    int i = 0;
    while (i < WAR_UNITS_MAX && w->units[i].alive) i++;
    if (i == WAR_UNITS_MAX && side != WAR_NEUTRAL)   /* full: a wave outranks the city's own */
        for (i = 0; i < WAR_UNITS_MAX && w->units[i].side != WAR_NEUTRAL; ) i++;
    if (i < WAR_UNITS_MAX) {
        WarUnit *u = &w->units[i];
        memset(u, 0, sizeof *u);
        u->alive = 1; u->side = side; u->strain = strain;
        u->hp = u->max_hp = war_unit_hp() * bigo_strain_hp_pct(strain) / 100 * hp_pct / 100;
        u->x = x; u->z = z; u->bite_ms = w->now_ms;
        ground(w, u);
        return i;
    }
    return -1;
}

void bigo_war_start(BigoWar *w, const BigoCity *city, unsigned seed, unsigned now_ms, WarBiteFn bite, void *user) {
    memset(w, 0, sizeof *w);
    w->seed = seed; w->rng = seed * 2654435761u + 1u; if (!w->rng) w->rng = 1u;
    w->city = city; w->bite = bite; w->user = user;
    w->start_ms = w->now_ms = now_ms;
    w->next_wave_ms = now_ms + (unsigned)war_first_wave_ms();
    w->next_neutral_ms = now_ms;
    w->winner = -1;
    float d = (float)war_base_crossing() * (float)(city ? city->pitch : 208);
    w->core_x[0] = -d; w->core_x[1] = d;
    w->side[0].core_hp = w->side[1].core_hp = war_core_hp();
}

int bigo_war_count(const BigoWar *w, int side) {
    int n = 0;
    for (int i = 0; i < WAR_UNITS_MAX; i++) n += w->units[i].alive && w->units[i].side == side;
    return n;
}

int bigo_war_next_wave(const BigoWar *w, int side, int out[WAR_STRAINS]) {
    const WarSide *s = &w->side[side];
    int extra = s->kills_banked / war_kills_per_extra();
    if (extra > war_wave_extra_max()) extra = war_wave_extra_max();
    int n = war_wave_size((int)((w->now_ms - w->start_ms) / 1000)) + extra;
    int want[WAR_STRAINS] = {0}, total = 0;
    memset(out, 0, sizeof(int) * WAR_STRAINS);
    for (int k = 1; k < WAR_STRAINS; k++) total += want[k] = war_strain_share_pct(s->spliced[k]);
    /* past 100 % the colours share the wave; a colour you have spliced is never rounded away while there is room */
    int left = n;
    for (int k = 1; k < WAR_STRAINS && left > 0; k++) {
        if (!want[k]) continue;
        int c = n * want[k] / (total > 100 ? total : 100);
        if (c < 1) c = 1;
        if (c > left) c = left;
        out[k] = c; left -= c;
    }
    out[0] = left;
    return n;
}

/* body `at` of this side's wave; 0 when the wave has no more */
static int send_one(BigoWar *w, int side, const int make[WAR_STRAINS], int at, int hp) {
    int k = 0, c = at;
    while (k < WAR_STRAINS && c >= make[k]) c -= make[k++];
    if (k == WAR_STRAINS) return 0;
    float dir = side == 0 ? 1.0f : -1.0f;   /* four abreast, from just in front of the core */
    if (spawn(w, side, k, hp, w->core_x[side] + dir * (10.0f + 4.0f * (float)(at / 4)), w->core_z[side] + 5.0f * ((float)(at % 4) - 1.5f)) >= 0) w->side[side].sent++;
    return 1;
}

/* both at once, body for body, so a full table is short of the same number on each side */
static void send_waves(BigoWar *w) {
    int make[2][WAR_STRAINS], hp = war_wave_hp_pct((int)((w->now_ms - w->start_ms) / 1000));
    for (int side = 0; side < 2; side++) {
        bigo_war_next_wave(w, side, make[side]);
        w->side[side].kills_banked %= war_kills_per_extra();   /* over the cap they are spent all the same: no hoarding */
        w->side[side].waves++;
    }
    for (int at = 0, more = 1; more; at++) more = send_one(w, 0, make[0], at, hp) | send_one(w, 1, make[1], at, hp);
}

static int roll_strain(BigoWar *w, int seconds) {
    if ((int)(war_rand(w) % 100u) >= war_neutral_strain_pct()) return 0;
    int total = 0;
    for (int k = 1; k < WAR_STRAINS; k++) total += bigo_strain_weight(k, seconds);
    if (total <= 0) return 0;
    int r = (int)(war_rand(w) % (unsigned)total);
    for (int k = 1; k < WAR_STRAINS; k++) if ((r -= bigo_strain_weight(k, seconds)) < 0) return k;
    return 0;
}

static void spawn_neutral(BigoWar *w, int seconds) {
    float spread = (float)war_neutral_spread_units(), half = w->city ? bigo_street_half(w->city, 0, 0) * 0.8f : 11.0f;
    /* two draws added: thickest in the middle, on the avenue or the cross street */
    float a = ((float)(war_rand(w) % 2001u) + (float)(war_rand(w) % 2001u)) / 2000.0f - 1.0f;
    float b = (float)(war_rand(w) % 2001u) / 1000.0f - 1.0f;
    int cross = (int)(war_rand(w) & 1u);
    spawn(w, WAR_NEUTRAL, roll_strain(w, seconds), 100, cross ? b * half : a * spread, cross ? a * spread : b * half);
}

/* the strand goes to the side whose PLAYER made the kill: a wave cannot farm for you */
static void harvest(WarSide *s, int strain) {
    if (strain <= 0 || strain >= WAR_STRAINS || s->spliced[strain] >= bigo_dna_max()) return;
    if (++s->dna[strain] >= bigo_dna_need(s->spliced[strain])) {
        s->dna[strain] = 0;
        if (s->spliced_n == war_splice_room()) {  /* full: the oldest makes room */
            s->spliced[s->order[0]]--;
            memmove(s->order, s->order + 1, sizeof(int) * (size_t)--s->spliced_n);
        }
        s->order[s->spliced_n++] = strain; s->spliced[strain]++;
    }
}

int bigo_war_hit(BigoWar *w, int i, int amount, int side) {
    if (w->over || i < 0 || i >= WAR_UNITS_MAX || amount <= 0 || side < 0 || side > 1) return 0;
    WarUnit *u = &w->units[i];
    if (!u->alive || u->side == side) return 0;
    if ((u->hp -= amount) > 0) return 0;
    WarSide *s = &w->side[side];
    harvest(s, u->strain);
    u->alive = 0; s->kills++; s->kills_banked++;
    return 1;
}

static void finish(BigoWar *w) {
    int a = w->side[0].core_hp, b = w->side[1].core_hp;
    w->over = 1; if (a == b) { a = w->side[0].kills; b = w->side[1].kills; }
    w->winner = a == b ? -1 : a > b ? 0 : 1;
}

void bigo_war_hit_core(BigoWar *w, int core_side, int amount) {
    if (w->over || core_side < 0 || core_side > 1 || amount <= 0) return;
    w->side[core_side].core_hp -= amount;
    if (w->side[core_side].core_hp < 0) w->side[core_side].core_hp = 0;
}

int bigo_war_sieged(const BigoWar *w, int core_side) {
    float r = (float)war_siege_units();
    for (int i = 0; i < WAR_UNITS_MAX; i++) {
        const WarUnit *u = &w->units[i];
        float dx = u->x - w->core_x[core_side], dz = u->z - w->core_z[core_side];
        if (u->alive && u->side == 1 - core_side && dx * dx + dz * dz < r * r) return 1;
    }
    return 0;
}
int bigo_war_shoot_core(BigoWar *w, int core_side, int amount) {
    if (w->over || core_side < 0 || core_side > 1 || !bigo_war_sieged(w, core_side)) return 0;
    bigo_war_hit_core(w, core_side, amount);
    return 1;
}

static void walk(BigoWar *w, WarUnit *u, float tx, float tz, float dt) {
    float gx = tx, gz = tz, wx, wz;
    /* CLIMBERs go straight, over whatever is there; everybody else keeps to the streets */
    if (w->city && u->strain != CLIMBER && bigo_city_route(w->city, u->x, u->y, u->z, tx, 1e9f, tz, &wx, &wz)) {
        gx = wx; gz = wz;
        /* the route aims at the middle of the street: keep your own place across it, or a wave becomes a single file */
        float half = bigo_street_half(w->city, 0, 0) * 0.8f;
        if (fabsf(gz - u->z) < half && fabsf(gx - u->x) > half) gz = u->z;
        else if (fabsf(gx - u->x) < half && fabsf(gz - u->z) > half) gx = u->x;
    }
    float dx = gx - u->x, dz = gz - u->z, d = sqrtf(dx * dx + dz * dz);
    if (d < 0.01f) return;
    float v = (float)war_unit_speed_cu() * 0.01f * (float)bigo_strain_speed_pct(u->strain) * 0.01f;
    if (!due(w->now_ms, u->frost_until_ms)) v *= 1.0f - (float)war_frost_slow_pct() * 0.01f;
    float step = v * dt; if (step > d) step = d;
    float ox = u->x, oz = u->z, y;
    u->x += dx / d * step; u->z += dz / d * step;
    if (w->city && u->strain != CLIMBER && bigo_city_street_y(w->city, ox, oz, &y)) {   /* slide along a corner, never through it */
        if (!bigo_city_street_y(w->city, u->x, u->z, &y)) {
            if (bigo_city_street_y(w->city, u->x, oz, &y)) u->z = oz;
            else if (bigo_city_street_y(w->city, ox, u->z, &y)) u->x = ox;
            else { u->x = ox; u->z = oz; }
        }
    }
    u->yaw = atan2f(dx, dz) * 57.29578f;
    ground(w, u);
}

static void think(BigoWar *w, int i, float dt) {
    WarUnit *u = &w->units[i];
    if (!due(w->now_ms, u->stun_until_ms)) return;
    float sight = (float)war_sight_units(), best = sight * sight;
    int foe = -1, hero = -1;
    for (int k = 0; k < WAR_UNITS_MAX; k++) {
        const WarUnit *v = &w->units[k];
        if (!v->alive || v->side == u->side) continue;
        float dx = v->x - u->x, dz = v->z - u->z, dy = v->y - u->y, d = dx * dx + dz * dz + dy * dy;
        if (d < best) { best = d; foe = k; }
    }
    for (int h = 0; h < WAR_HEROES_MAX; h++) {
        const WarHero *p = &w->heroes[h];
        if (!p->active || p->hidden || p->side == u->side) continue;
        float dx = p->x - u->x, dz = p->z - u->z, dy = p->y - u->y, d = dx * dx + dz * dz + dy * dy;
        if (d < best) { best = d; foe = -1; hero = h; }
    }
    int core = u->side < 2 ? 1 - u->side : -1, at_core = 0;
    float reach = (float)war_reach_units(), tx, tz;
    if (foe >= 0) { tx = w->units[foe].x; tz = w->units[foe].z; }
    else if (hero >= 0) { tx = w->heroes[hero].x; tz = w->heroes[hero].z; }
    else if (core >= 0) {
        tx = w->core_x[core]; tz = w->core_z[core];
        float dx = tx - u->x, dz = tz - u->z;
        best = dx * dx + dz * dz; reach = 12.0f;
        at_core = 1;
    } else return;                                /* the city's own stand about until somebody comes */
    if (best > reach * reach) { walk(w, u, tx, tz, dt); return; }
    if (!due(w->now_ms, u->bite_ms)) return;
    u->bite_ms = w->now_ms + (unsigned)war_bite_ms();
    int pct = bigo_strain_bite_pct(u->strain);
    if (at_core) { bigo_war_hit_core(w, core, war_core_bite() * pct / 100); return; }
    int dmg = war_unit_bite() * pct / 100;
    if (hero >= 0) { if (w->bite) w->bite(w->user, hero, dmg, u->strain); return; }
    WarUnit *v = &w->units[foe];
    v->hurt += dmg;
    v->hurt_frost |= u->strain == FROST; v->hurt_rot |= u->strain == ROT;
}

void bigo_war_tick(BigoWar *w, unsigned now_ms) {
    if (w->over) return;
    int ms = (int)(now_ms - w->now_ms);
    if (ms <= 0) return;
    if (ms > 100) ms = 100;                       /* a hitch is not a jump */
    w->now_ms = now_ms;
    int seconds = (int)((now_ms - w->start_ms) / 1000);
    if (due(now_ms, w->next_wave_ms)) { send_waves(w); w->next_wave_ms = now_ms + (unsigned)war_wave_ms(); }
    if (due(now_ms, w->next_neutral_ms)) {
        w->next_neutral_ms = now_ms + (unsigned)war_neutral_gap_ms();
        if (bigo_war_count(w, WAR_NEUTRAL) < war_neutral_target(seconds)) spawn_neutral(w, seconds);
    }
    for (int k = 0; k < WAR_UNITS_MAX; k++) {     /* from the other end every other tick: no side always moves first */
        int i = w->flip ? WAR_UNITS_MAX - 1 - k : k;
        if (w->units[i].alive) think(w, i, (float)ms * 0.001f);
    }
    w->flip ^= 1;
    for (int i = 0; i < WAR_UNITS_MAX; i++) {     /* and now it all lands at once */
        WarUnit *u = &w->units[i];
        if (!u->alive) continue;
        if (u->hurt_frost) u->frost_until_ms = now_ms + (unsigned)war_frost_ms();
        if (u->hurt_rot) {
            if (due(now_ms, u->rot_until_ms)) u->rot_ms = now_ms + (unsigned)war_rot_tick_ms();
            u->rot_until_ms = now_ms + (unsigned)war_rot_ms();
        }
        u->hp -= u->hurt;
        if (u->hp > 0 && !due(now_ms, u->rot_until_ms) && due(now_ms, u->rot_ms)) {
            u->hp -= war_rot_damage(); u->rot_ms = now_ms + (unsigned)war_rot_tick_ms();
        }
        u->hurt = u->hurt_frost = u->hurt_rot = 0;
        if (u->hp <= 0) u->alive = 0;   /* a wave's own kills feed nobody: only players do, or the winner would win more */
    }
    if (!w->side[0].core_hp || !w->side[1].core_hp || now_ms - w->start_ms >= (unsigned)war_max_ms()) finish(w);
}

/* ---- the wire --------------------------------------------------------------------------------------------------------- */
static void p16(unsigned char **p, int v) { (*p)[0] = (unsigned char)(v & 255); (*p)[1] = (unsigned char)((v >> 8) & 255); *p += 2; }
static int g16(const unsigned char **p) { int v = (*p)[0] | (*p)[1] << 8; *p += 2; return v; }
static int s16(int v) { return v > 32767 ? v - 65536 : v; }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

/* id | 128 over half health, side | strain << 2, yaw, then x, z, y in eighths of a unit */
int bigo_war_pack(const BigoWar *w, unsigned char *out, int cap) {
    int n = 0;
    for (int i = 0; i < WAR_UNITS_MAX; i++) n += w->units[i].alive;
    int len = WAR_WIRE_HEADER + n * WAR_WIRE_UNIT;
    if (len > cap) return 0;
    unsigned char *p = out;
    int left = (int)(w->next_wave_ms - w->now_ms);
    *p++ = 1; *p++ = (unsigned char)(w->over | (w->winner + 1) << 1);
    p16(&p, (int)((w->now_ms - w->start_ms) / 100)); p16(&p, clampi(left, 0, 65535)); *p++ = (unsigned char)n; *p++ = 0;
    for (int s = 0; s < 2; s++) {
        const WarSide *d = &w->side[s];
        p16(&p, d->core_hp); p16(&p, clampi(d->kills, 0, 65535)); *p++ = (unsigned char)clampi(d->kills_banked, 0, 255);
        for (int k = 1; k < WAR_STRAINS; k++) *p++ = (unsigned char)(d->dna[k] | d->spliced[k] << 4);
    }
    for (int i = 0; i < WAR_UNITS_MAX; i++) {
        const WarUnit *u = &w->units[i];
        if (!u->alive) continue;
        *p++ = (unsigned char)(i | (u->hp * 2 > u->max_hp ? 128 : 0)); *p++ = (unsigned char)(u->side | u->strain << 2);
        *p++ = (unsigned char)((int)floorf(u->yaw * 256.0f / 360.0f + 0.5f) & 255);
        p16(&p, clampi((int)lrintf(u->x * 8.0f), -32768, 32767)); p16(&p, clampi((int)lrintf(u->z * 8.0f), -32768, 32767));
        p16(&p, clampi((int)lrintf(u->y * 8.0f), -32768, 32767));
    }
    return len;
}

int bigo_war_unpack(BigoWar *w, const unsigned char *in, int len) {
    if (len < WAR_WIRE_HEADER || in[0] != 1 || in[6] > WAR_UNITS_MAX || len != WAR_WIRE_HEADER + in[6] * WAR_WIRE_UNIT) return 0;
    for (int k = 0; k < in[6]; k++) {             /* look before touching anything */
        const unsigned char *u = in + WAR_WIRE_HEADER + k * WAR_WIRE_UNIT;
        if ((u[1] & 3) > WAR_NEUTRAL || (u[1] >> 2) >= WAR_STRAINS) return 0;
    }
    const unsigned char *p = in + 1;
    w->over = *p & 1; w->winner = clampi((*p >> 1) - 1, -1, 1); p++;
    w->now_ms = w->start_ms + (unsigned)g16(&p) * 100u; w->next_wave_ms = w->now_ms + (unsigned)g16(&p);
    int n = *p++; p++;
    for (int s = 0; s < 2; s++) {
        WarSide *d = &w->side[s];
        d->core_hp = g16(&p); d->kills = g16(&p); d->kills_banked = *p++;
        for (int k = 1; k < WAR_STRAINS; k++) { d->dna[k] = *p & 15; d->spliced[k] = *p++ >> 4; }
    }
    for (int i = 0; i < WAR_UNITS_MAX; i++) w->units[i].alive = 0;
    while (n--) {
        WarUnit *u = &w->units[*p & 127];
        int half = *p++ & 128;
        u->alive = 1; u->side = *p & 3; u->strain = *p++ >> 2;
        u->max_hp = war_unit_hp() * bigo_strain_hp_pct(u->strain) / 100; u->hp = half ? u->max_hp : u->max_hp / 2;
        u->yaw = (float)*p++ * 360.0f / 256.0f;
        u->x = (float)s16(g16(&p)) / 8.0f; u->z = (float)s16(g16(&p)) / 8.0f; u->y = (float)s16(g16(&p)) / 8.0f;
    }
    return 1;
}

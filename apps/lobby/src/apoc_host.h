/* apps/lobby/src/apoc_host.h -- APOCALYPSE_CITY's host: start, tick, guns against the horde, keys. Included once, by main.c,
 * after BIG_O's own host (it stands in the same city: g_bigo_city, bigo_city_apply). The match is packages/simulation/apoc.c;
 * you are player 0, the rival is player 1, both in the ordinary physics. */
#ifndef SHANKPIT_APOC_HOST_H
#define SHANKPIT_APOC_HOST_H

static ApocMatch g_apoc;
int war_max_ms(void);   /* PARENA, bigo_war_rules.c */
int apoc_cooldown_ms(int hero, int k);   /* PARENA, apoc_rules.c */
static int g_apoc_active = 0, g_apoc_debug_core = 0;
#define APOC_ME 0
#define APOC_RIVAL_SLOT 1

static int apoc_on(void) { return g_apoc_active && local_state.game_mode == MODE_APOC && app_state == STATE_GAME_LOCAL; }
static int apoc_paused(void) { return apoc_on() && (!g_apoc.started || g_apoc.war.over); }   /* choosing a hero, or it is over */

static void apoc_hurt(ServerState *s, int slot, int by_slot, int amount, unsigned now_ms) {
    static PlayerState horde;             /* nobody's score */
    PlayerState *p = &s->players[slot];
    if (by_slot < 0) { memset(&horde, 0, sizeof horde); horde.id = -1; horde.team_id = -1; horde.x = p->x + 1.0f; horde.z = p->z; }
    katana_apply_damage(by_slot < 0 ? &horde : &s->players[by_slot], p, amount, by_slot < 0 ? 0 : 10, now_ms, 6000u);
}
static int apoc_clear(float x0, float y0, float z0, float x1, float y1, float z1) {
    float a, b, c, d, e, f;
    return !trace_map(x0, y0, z0, x1, y1, z1, &a, &b, &c, &d, &e, &f);
}

/* the hooks do not say who fired: a gun fires from its owner's eye, exactly */
static int apoc_shooter(float ox, float oy, float oz) {
    for (int h = 0; h < g_apoc.hero_count; h++) {
        const PlayerState *p = &local_state.players[g_apoc.heroes[h].slot];
        if (fabsf(p->x - ox) + fabsf(p->z - oz) < 0.01f && fabsf(p->y + EYE_HEIGHT - oy) < 0.01f) return g_apoc.heroes[h].slot;
    }
    return -1;
}
static void apoc_on_hitscan(float ox, float oy, float oz, float dx, float dy, float dz, int weapon) {
    if (weapon < 0 || weapon >= MAX_WEAPONS || WPN_STATS[weapon].dmg <= 0 || weapon == WPN_KATANA || weapon == WPN_HAMMER || weapon == WPN_MISSILE) return;
    int slot = apoc_shooter(ox, oy, oz), dmg = phys_shot_damage(weapon);
    if (slot < 0) return;
    float range = weapon == WPN_KNIFE ? 12.0f : 400.0f, hx, hy, hz, nx, ny, nz, at = 0.0f;
    if (trace_map(ox, oy, oz, ox + dx * range, oy + dy * range, oz + dz * range, &hx, &hy, &hz, &nx, &ny, &nz))
        range = sqrtf((hx - ox) * (hx - ox) + (hy - oy) * (hy - oy) + (hz - oz) * (hz - oz));
    if (weapon == WPN_SHOTGUN && apoc_shot(&g_apoc, &local_state, slot, ox, oy, oz, dx, dy, dz, range, 0, &at) && at > 25.0f)
        dmg = (int)((float)dmg * 25.0f / at);
    if (apoc_shot(&g_apoc, &local_state, slot, ox, oy, oz, dx, dy, dz, range, dmg, &at)) local_state.players[slot].hit_feedback = 10;
}
/* only you carry anything that explodes: the rival has a rifle */
static void apoc_on_blast(float x, float y, float z, float radius, int damage) { apoc_splash(&g_apoc, &local_state, 0, x, y, z, radius, damage); }

/* rockets, grenades and storm arrows fly through everything but the world: one that meets a body stops there */
static void apoc_projectiles(unsigned now_ms) {
    for (int i = 0; i < MAX_PROJECTILES; i++) {
        Projectile *q = &local_state.projectiles[i];
        if (!q->active || q->owner_id != 0) continue;
        float v = sqrtf(q->vx * q->vx + q->vy * q->vy + q->vz * q->vz), at = 0.0f;
        if (v < 0.001f) continue;
        float ux = q->vx / v, uy = q->vy / v, uz = q->vz / v, x = q->x - q->vx, y = q->y - q->vy, z = q->z - q->vz;
        if (!apoc_shot(&g_apoc, &local_state, 0, x, y, z, ux, uy, uz, v, 0, &at)) continue;
        q->active = 0;
        if (q->splash_radius > 0.0f) explode_splash(x + ux * at, y + uy * at, z + uz * at, q->scene_id, 0, q->damage, q->splash_radius, q->weapon, now_ms);
        else apoc_shot(&g_apoc, &local_state, 0, x, y, z, ux, uy, uz, v, q->damage, &at);
        local_state.players[0].hit_feedback = 10;
    }
}
/* the katana and the hammer swing without telling the world: what is within the arc */
static void apoc_swings(void) {
    static int was = 0;
    const PlayerState *p = &local_state.players[0];
    int swung = p->attack_cooldown > was && p->state != STATE_DEAD;
    was = p->attack_cooldown;
    if (!swung || (p->current_weapon != WPN_KATANA && p->current_weapon != WPN_HAMMER)) return;
    float r = -p->yaw * 0.0174533f;
    apoc_splash(&g_apoc, &local_state, 0, p->x + sinf(r) * 6.0f, p->y + 2.0f, p->z - cosf(r) * 6.0f, 8.0f, WPN_STATS[p->current_weapon].dmg);
}

static int lobby_start_apoc_mode(unsigned seed) {
    if (!seed) seed = (unsigned)time(NULL) ^ (SDL_GetTicks() * 2654435761u);
    {   const char *es = getenv("SHANKPIT_BIGO_SEED"); if (es && *es) seed = (unsigned)strtoul(es, NULL, 0); }
    bigo_leave();
    g_apoc_active = 0;
    local_init_match(1, MODE_APOC);
    bigo_city_init_kind(&g_bigo_city, seed, BIGO_KIND_DRY | 0xFF);      /* (its own kind, and no water: these armies do not swim) */
    if (!bigo_city_apply(0.0f, 0.0f, 0)) { SDL_Log("APOC: city build failed"); return 0; }
    g_bigo_city.pinned = 1;               /* both cores and the avenue between them always stand: 7 x 7 blocks around the middle */
    g_level_no_auto_traffic = 1;
    scene_load(SCENE_CUSTOM_LEVEL);
    for (int i = 0; i < MAX_BUGGIES; i++) local_state.buggies[i].active = 0;
    local_state.story_phase = STORY_PHASE_PLAYING;
    apoc_start(&g_apoc, &g_bigo_city, seed, SDL_GetTicks(), apoc_hurt, apoc_clear);
    for (int i = 0; i < 2; i++) {
        PlayerState *p = &local_state.players[i];
        p->active = 1; p->id = i; p->is_bot = i; p->team_id = i;
        p->scene_id = SCENE_CUSTOM_LEVEL; p->carried_flag_team_id = -1;
        p->in_vehicle = 0; p->vehicle_type = VEH_NONE; p->kills = 0;
        phys_respawn(p, SDL_GetTicks());
        apoc_base(&g_apoc, i, &p->x, &p->y, &p->z, &p->yaw);
    }
    cam_yaw = norm_yaw_deg(local_state.players[0].yaw); cam_pitch = 0.0f;
    apoc_add_hero(&g_apoc, 0, 0, -1, getenv("SHANKPIT_APOC_AUTO") != NULL);   /* SHANKPIT_APOC_AUTO=1 (a debug view): the bot plays you too */
    apoc_add_hero(&g_apoc, APOC_RIVAL_SLOT, 1, (int)(seed >> 7) % APOC_HEROES < 0 ? 0 : (int)((seed >> 7) % APOC_HEROES), 1);
    {   const char *hp = getenv("SHANKPIT_APOC_CORE"); g_apoc_debug_core = hp ? atoi(hp) : 0; }   /* a debug view: cores this strong; -1: eight seconds left */
    g_snap_zombies = 0;
    g_apoc_active = 1;
    SDL_Log("APOC: match, seed %08x, against %s", seed, APOC_NAMES[g_apoc.heroes[1].hero].name);
    return 1;
}

/* before the engine's tick: the rival's inputs */
static int apoc_pre(unsigned now_ms) {      /* 1: and yours (debug) */
    if (!apoc_on() || apoc_paused()) return 0;
    apoc_think(&g_apoc, &local_state, now_ms);
    if (!g_apoc.heroes[APOC_ME].bot) return 0;
    const PlayerState *p = &local_state.players[0];       /* the debug view: the bot's hands on your keys */
    cam_yaw = norm_yaw_deg(p->yaw); cam_pitch = p->pitch; wpn_req = WPN_AR;
    return 1;
}
/* after it: the match, then the detail follows you */
static void apoc_frame(unsigned now_ms) {
    if (!apoc_on()) return;
    PlayerState *me = &local_state.players[0];
    int was_alive = g_apoc.heroes[APOC_ME].was_alive, was_over = g_apoc.war.over;
    if (g_apoc.started && !g_apoc.war.over) { apoc_projectiles(now_ms); apoc_swings(); }
    apoc_tick(&g_apoc, &local_state, now_ms);
    if (g_apoc_debug_core < 0 && g_apoc.started) { g_apoc.war.start_ms -= (unsigned)(war_max_ms() - 8000); g_apoc_debug_core = 0; }
    if (g_apoc_debug_core && g_apoc.started) { g_apoc.war.side[0].core_hp = g_apoc.war.side[1].core_hp = g_apoc_debug_core; g_apoc_debug_core = 0; }
    if (!was_alive && g_apoc.heroes[APOC_ME].was_alive) { cam_yaw = norm_yaw_deg(me->yaw); cam_pitch = 0.0f; wpn_req = WPN_AR; }
    {   /* a debug view: where you stand once it starts */
        static unsigned placed = 0; const char *sp = getenv("SHANKPIT_START_POS"); float x, y, z, yaw;
        if (sp && g_apoc.started && placed != g_apoc.war.start_ms && sscanf(sp, "%f,%f,%f,%f", &x, &y, &z, &yaw) == 4) {
            placed = g_apoc.war.start_ms; me->x = x; me->z = z; me->yaw = yaw; cam_yaw = norm_yaw_deg(yaw);
            bigo_city_street_y(&g_bigo_city, x, z, &me->y); me->y += 1.0f;
        }
    }
    static unsigned next_log = 0;
    if (g_apoc.started && ((!was_over && g_apoc.war.over) || (int)(now_ms - next_log) >= 0)) {
        const PlayerState *o = &local_state.players[APOC_RIVAL_SLOT];
        next_log = now_ms + 5000u;
        SDL_Log("APOC: t=%us cores %d/%d kills %d/%d bodies %d/%d/%d; you (%.0f,%.0f,%.0f) hp %d sh %d; rival (%.0f,%.0f,%.0f) hp %d sh %d casts %d/%d/%d deaths %d%s",
                (now_ms - g_apoc.war.start_ms) / 1000u, g_apoc.war.side[0].core_hp, g_apoc.war.side[1].core_hp, g_apoc.war.side[0].kills, g_apoc.war.side[1].kills,
                bigo_war_count(&g_apoc.war, 0), bigo_war_count(&g_apoc.war, 1), bigo_war_count(&g_apoc.war, WAR_NEUTRAL), me->x, me->y, me->z, me->health, me->shield,
                o->x, o->y, o->z, o->health, o->shield, g_apoc.heroes[1].casts[0], g_apoc.heroes[1].casts[1], g_apoc.heroes[1].casts[2], g_apoc.heroes[1].deaths,
                g_apoc.war.over ? " OVER" : "");
    }
    if (g_apoc.started && !g_apoc.war.over && bigo_city_needs_refresh(&g_bigo_city, me->x, me->z)) bigo_city_apply(me->x, me->z, 1);
}

static int apoc_key(SDL_Keycode k) {
    if (!apoc_on()) return 0;
    unsigned now = SDL_GetTicks();
    if (g_apoc.war.over) {
        if (k == SDLK_r) { lobby_start_apoc_mode(0); return 1; }
        if (k == SDLK_ESCAPE) { g_apoc_active = 0; app_state = STATE_LOBBY; SDL_SetRelativeMouseMode(SDL_FALSE); setup_lobby_2d(); }
        return 1;
    }
    if (!g_apoc.started) {
        if (k >= SDLK_1 && k <= SDLK_8) apoc_choose(&g_apoc, APOC_ME, (int)(k - SDLK_1));
        else if (k >= SDLK_KP_1 && k <= SDLK_KP_8) apoc_choose(&g_apoc, APOC_ME, (int)(k - SDLK_KP_1));
        return k != SDLK_ESCAPE;
    }
    int slot = k == SDLK_q ? 0 : k == SDLK_e ? 1 : k == SDLK_f ? 2 : -1;
    if (slot < 0) return 0;
    local_state.players[0].yaw = lobby_hero_yaw();
    apoc_cast(&g_apoc, &local_state, APOC_ME, slot, now);
    return 1;
}

/* the horde's bodies: a skinned one near you, a plain figure farther off */
#define APOC_SKINNED_R 130.0f
#define MANNEQUIN_DRAW_SCALE HU(4.0f)   /* main.c defines it again, below: the compiler complains if they ever differ */
static void apoc_draw_bodies(const PlayerState *v, unsigned now_ms) {
    if (!apoc_on()) return;
    float r = -cam_yaw * 0.0174533f, fx = sinf(r), fz = -cosf(r);
    for (int i = 0; i < WAR_UNITS_MAX; i++) {
        const WarUnit *u = &g_apoc.war.units[i];
        if (!u->alive) continue;
        float dx = u->x - v->x, dz = u->z - v->z, d2 = dx * dx + dz * dz;
        if (dx * fx + dz * fz < -12.0f) continue;      /* behind you */
        if (d2 > APOC_SKINNED_R * APOC_SKINNED_R || g_skel_npc_kit_zombie < 0) { glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT); glDisable(GL_TEXTURE_2D); glDisable(GL_CULL_FACE); apoc_client_far_body(u, g_apoc.war.heroes[APOC_ME].side); glPopAttrib(); continue; }
        if (u->strain) bigo_client_strain_rgb(u->strain, &g_skel_npc_tint_rgb[0], &g_skel_npc_tint_rgb[1], &g_skel_npc_tint_rgb[2]);
        else g_skel_npc_tint_rgb[0] = g_skel_npc_tint_rgb[1] = g_skel_npc_tint_rgb[2] = 0.42f;
        g_skel_npc_tint_rgb[3] = 1.0f; g_skel_npc_tint_use = 1; g_skel_npc_evil_tint = 2;
        gband_skel_npc_set_scale(MANNEQUIN_DRAW_SCALE * (u->strain == 4 ? 1.8f : u->strain == 3 ? 0.85f : 1.0f));
        gband_skel_npc_draw(g_skel_npc_kit_zombie, MAX_CLIENTS + i, u->x, u->y, u->z, u->yaw * 0.0174533f, g_gband_frame_dt_ms,
                            (int)(u->bite_ms - now_ms) > 0 ? 1 : 0, &g_gband_frame_vp, skel_npc_draw_skinned);
    }
    gband_skel_npc_set_scale(1.0f); g_skel_npc_tint_use = 0; g_skel_npc_evil_tint = 0;
}
#endif

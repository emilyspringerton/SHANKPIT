/* traffic_test.c -- `make test-traffic`: city traffic (traffic.h) on the real nextown, with the real buggy physics.
 *
 *   the road graph: nextown's streets are found (the main north-south thoroughfare at x ~ -250 and the cross
 *     streets off it), they join into one network, and a level that paints boxes "road" gets exactly those;
 *   the drive: the host loop (buggy_tick_all -> traffic_host_tick) spawns cars around a player out of reach,
 *     they drive the streets for two simulated minutes on the ordinary buggy physics -- staying on the street,
 *     on the right-hand side, turning at junctions, never piling into one another -- and they are gone once the
 *     player is far away.
 * Usage: traffic_test [level.json]   (default var/zombie/nextown_zombies.json; pass a live export to check it) */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <stdlib.h>
#include "physics.h"
#include "net_sim.h"
#include "kit.h"
#include "local_game.h"
#include "rocket_car_rules_host.h"
#include "level_traffic.h"

int g_story_cutscene_done = 0;
int g_story_outro_requested = 0;
int g_shankpit_is_server = 0;

static int checks = 0, fails = 0;
#define CHECK(c, ...) do { checks++; if (!(c)) { printf("FAIL: "); printf(__VA_ARGS__); printf("\n"); fails++; } \
                           else { printf("PASS: "); printf(__VA_ARGS__); printf("\n"); } } while (0)

static int on_street(float x, float z, float margin) {
    for (int i = 0; i < traffic_road_count(); i++) {
        const TrafficRoad *r = traffic_road(i);
        float along = r->axis_z ? z : x, across = r->axis_z ? x : z;
        if (along >= r->lo - margin && along <= r->hi + margin && fabsf(across - r->c) <= r->width * 0.5f + margin)
            return 1;
    }
    return 0;
}

static int g_component_seen[TRAFFIC_MAX_NODES];
static int component_size(int start) {
    int *seen = g_component_seen;
    static int stack[TRAFFIC_MAX_NODES];
    memset(g_component_seen, 0, sizeof g_component_seen);
    int sp = 0, n = 0;
    stack[sp++] = start; seen[start] = 1;
    while (sp) {
        int a = stack[--sp]; n++;
        const TrafficNode *na = traffic_node(a);
        for (int i = 0; i < na->adj_n; i++)
            if (!seen[na->adj[i]]) { seen[na->adj[i]] = 1; stack[sp++] = na->adj[i]; }
    }
    return n;
}

static void load_physics(const CustomLevelData *lvl) {
    static float x[LEVEL_BOXES_MAX], y[LEVEL_BOXES_MAX], z[LEVEL_BOXES_MAX], w[LEVEL_BOXES_MAX], h[LEVEL_BOXES_MAX],
        d[LEVEL_BOXES_MAX], r[LEVEL_BOXES_MAX], g[LEVEL_BOXES_MAX], b[LEVEL_BOXES_MAX];
    static int mi[LEVEL_BOXES_MAX];
    for (int i = 0; i < lvl->count; i++) {
        x[i] = lvl->boxes[i].x; y[i] = lvl->boxes[i].y; z[i] = lvl->boxes[i].z;
        w[i] = lvl->boxes[i].w; h[i] = lvl->boxes[i].h; d[i] = lvl->boxes[i].d;
        r[i] = lvl->boxes[i].r; g[i] = lvl->boxes[i].g; b[i] = lvl->boxes[i].b;
        mi[i] = lvl->boxes[i].material_idx;
    }
    phys_set_custom_level(x, y, z, w, h, d, r, g, b, mi, lvl->count, lvl->ground_plane_enabled, lvl->ground_plane_squares);
    phys_set_scene(SCENE_CUSTOM_LEVEL);
}

int main(int argc, char **argv) {
    rocket_car_rules_install();
    const char *path = argc > 1 ? argv[1] : "var/zombie/nextown_zombies.json";
    static CustomLevelData lvl;
    if (!level_boxes_load_from_file(path, &lvl)) { printf("FAIL: cannot load %s\n", path); return 1; }

    /* ---- the road graph ---- */
    int roads = level_traffic_build(&lvl);
    printf("  %s: %d streets (%s), %d road nodes\n", path, roads, traffic_authored() ? "painted" : "detected",
           traffic_node_count());
    int main_road = -1;
    for (int i = 0; i < roads; i++) {
        const TrafficRoad *r = traffic_road(i);
        printf("    street %2d: along %s at %7.0f, %7.0f..%7.0f, %4.0f wide, surface at y %.1f\n", i, r->axis_z ? "z" : "x",
               r->c, r->lo, r->hi, r->width, r->top);
        if (r->axis_z && fabsf(r->c + 250.0f) < 30.0f && r->hi - r->lo > 30000.0f) main_road = i;
    }
    CHECK(main_road >= 0, "the main thoroughfare is a street (north-south at x ~ -250, over 30000 long)");
    int junctions = 0, biggest = 0;
    for (int i = 0; i < traffic_node_count(); i++) {
        if (traffic_node(i)->adj_n > 2) junctions++;
    }
    (void)biggest;
    CHECK(roads >= 12 && junctions >= 8, "the cross streets meet it: %d streets, %d junctions", roads, junctions);
    {   /* which streets the main road reaches: the rest are there but nothing drives onto them yet */
        int start = -1;
        const TrafficRoad *m = traffic_road(main_road);
        for (int i = 0; i < traffic_node_count() && start < 0; i++)
            if (fabsf(traffic_node(i)->x - m->c) < 1.0f) start = i;
        int reach = start >= 0 ? component_size(start) : 0;
        static int seen[TRAFFIC_MAX_NODES];
        memcpy(seen, g_component_seen, sizeof seen);
        int joined = 0;
        for (int r = 0; r < roads; r++) {
            const TrafficRoad *rr = traffic_road(r);
            int on = 0;
            for (int i = 0; i < traffic_node_count(); i++) {
                const TrafficNode *n = traffic_node(i);
                if (seen[i] && fabsf((rr->axis_z ? n->x : n->z) - rr->c) < 1.0f) on = 1;
            }
            joined += on;
            if (!on) printf("  not joined to the main road yet: street %d (along %s at %.0f, %.0f..%.0f)\n", r,
                            rr->axis_z ? "z" : "x", rr->c, rr->lo, rr->hi);
        }
        CHECK(joined >= 8, "the main road reaches %d of the %d streets (%d road nodes)", joined, roads, reach);
    }

    {   /* painting: two "road" boxes are the only streets, even next to a slab detection would take */
        TrafficBox tb[3] = {
            { 0, 0, 0, 60, 2, 2000, 0, 1 },        /* painted, north-south */
            { 0, 0, 500, 1500, 2, 60, 0, 1 },      /* painted, east-west, crossing it */
            { 4000, 0, 0, 451, 2, 3394, 0, 0 },    /* a slab detection alone would call a street */
        };
        int n = traffic_build(tb, 3);
        int j = 0;
        for (int i = 0; i < traffic_node_count(); i++) j += traffic_node(i)->adj_n > 2;
        CHECK(n == 2 && traffic_authored() && j == 1, "painted \"road\" boxes are the streets, and only they (%d streets, %d junction)", n, j);
        tb[0].road_material = tb[1].road_material = 0;
        CHECK(traffic_build(tb, 3) == 3, "with nothing painted, streets are detected from their shape");
    }

    {   /* stop signs: a big street crossing a small one, then two equal streets */
        TrafficBox tb[2] = {
            { 0, 0, 0, 120, 2, 6000, 0, 1 },       /* the major road, north-south */
            { 0, 0, 0, 2000, 2, 60, 0, 1 },        /* a side street, east-west, crossing it */
        };
        traffic_build(tb, 2);
        int jn = -1, major_stops = 0, minor_stops = 0;
        for (int i = 0; i < traffic_node_count(); i++) if (traffic_node(i)->adj_n > 2) jn = i;
        if (jn >= 0) {
            const TrafficNode *n = traffic_node(jn);
            for (int k = 0; k < n->adj_n; k++) {
                const TrafficNode *f = traffic_node(n->adj[k]);
                int along_major = fabsf(f->x - n->x) < 1.0f;
                if (n->adj_stop[k]) { if (along_major) major_stops++; else minor_stops++; }
            }
        }
        int signs = traffic_stop_sign_count();
        int faces_ok = 1;
        for (int i = 0; i < signs; i++) {
            const TrafficStopSign *sg = traffic_stop_sign(i);
            const TrafficNode *f = traffic_node(sg->from), *n = traffic_node(sg->node);
            /* the sign stands before the junction on the way in, on the right of the cars coming, facing them */
            float fx = n->x - f->x, fz = n->z - f->z, fl = sqrtf(fx * fx + fz * fz);
            fx /= fl; fz /= fl;
            float along = (sg->x - n->x) * fx + (sg->z - n->z) * fz, right = (sg->x - n->x) * -fz + (sg->z - n->z) * fx;
            float yaw_face = traffic_yaw_for(-fx, -fz), d = fabsf(sg->yaw - yaw_face);
            if (along > -traffic_node(sg->node)->radius || right <= 0.0f || (d > 1.0f && d < 359.0f)) faces_ok = 0;
        }
        CHECK(jn >= 0 && minor_stops == 2 && major_stops == 0 && signs == 2 && !traffic_node(jn)->all_way && faces_ok,
              "a side street stops for the main road (%d side approaches stop, %d main, %d signs, facing the cars: %d)",
              minor_stops, major_stops, signs, faces_ok);
        tb[1].w = 6000; tb[1].d = 120;             /* now the same size */
        traffic_build(tb, 2);
        jn = -1;
        for (int i = 0; i < traffic_node_count(); i++) if (traffic_node(i)->adj_n > 2) jn = i;
        CHECK(jn >= 0 && traffic_node(jn)->all_way && traffic_stop_sign_count() == 4,
              "two equal streets make an all-way stop (%d signs)", traffic_stop_sign_count());
    }

    /* ---- the drive ---- */
    level_traffic_build(&lvl);
    printf("  %d stop signs on this level\n", traffic_stop_sign_count());
    load_physics(&lvl);
    memset(&local_state, 0, sizeof local_state);
    PlayerState *p = &local_state.players[0];
    p->active = 1; p->id = 0; p->scene_id = SCENE_CUSTOM_LEVEL; p->state = STATE_ALIVE;
    /* two minutes in each of two places: downtown by the junction at z 580, and down the main road where
       short cross streets meet it every ~3000 (each with a stop sign where it joins the main road) */
    static const float spots[2][2] = { { 200.0f, 1200.0f }, { 200.0f, -9400.0f } };
    traffic_seed(12345u);

    int ticks = 60 * 120, gt = 0, ran_stop = 0, car_ticks = 0, off_street = 0, wrong_side = 0, fell = 0, close = 0, spawned_near = 0;
    int max_cars = 0, prev_owned[MAX_BUGGIES] = {0}, still[MAX_BUGGIES] = {0}, longest_still = 0;
    float min_gap = 1e9f, travelled = 0.0f;
    float last_x[MAX_BUGGIES], last_z[MAX_BUGGIES];
    for (int spot = 0; spot < 2; spot++) {
    p->x = 20000.0f; p->z = 20000.0f;                   /* clear the last place's traffic away */
    for (int t = 0; t < 120; t++, gt++) buggy_tick_all((unsigned int)(gt * 16));
    for (int i = 0; i < MAX_BUGGIES; i++) prev_owned[i] = 0;
    p->x = spots[spot][0]; p->z = spots[spot][1]; p->y = 2.0f;
    for (int t = 0; t < ticks; t++, gt++) {
        buggy_tick_all((unsigned int)(gt * 16));
        int cars = 0;
        for (int i = 0; i < MAX_BUGGIES; i++) {
            BuggyState *b = &local_state.buggies[i];
            int owned = b->active && traffic_owns(i);
            if (owned && !prev_owned[i]) {
                still[i] = 0;
                float dx = b->x - p->x, dz = b->z - p->z;
                if (sqrtf(dx * dx + dz * dz) < TRAFFIC_SPAWN_MIN - 1.0f) spawned_near++;
                last_x[i] = b->x; last_z[i] = b->z;
            }
            prev_owned[i] = owned;
            if (!owned) continue;
            cars++; car_ticks++;
            if (sqrtf(b->vx * b->vx + b->vz * b->vz) < 0.05f) {
                if (++still[i] > longest_still) longest_still = still[i];
                if (still[i] == (getenv("TRAFFIC_STILL") ? atoi(getenv("TRAFFIC_STILL")) : 900) && getenv("TRAFFIC_TRACE")) {
                    const TrafficCar *sc = traffic_car_for_slot(i);
                    printf("STILL t=%d slot %d (%.1f,%.1f) yaw %.0f edge %d->%d next %d lane %d wait %d node_d %.0f\n", t, i, b->x, b->z,
                           b->yaw, sc->from, sc->to, sc->next, sc->lane, sc->waiting, sc->node_d);
                    for (int q = 0; q < TRAFFIC_MAX_CARS; q++) if (g_traffic_cars[q].active)
                        printf("   car slot %d edge %d->%d next %d lane %d wait %d node_d %.0f at (%.0f,%.0f)\n", g_traffic_cars[q].slot,
                               g_traffic_cars[q].from, g_traffic_cars[q].to, g_traffic_cars[q].next, g_traffic_cars[q].lane,
                               g_traffic_cars[q].waiting, g_traffic_cars[q].node_d, g_traffic_cars[q].x, g_traffic_cars[q].z);
                }
            }
            else still[i] = 0;
            float sx = b->x - last_x[i], sz = b->z - last_z[i];
            travelled += sqrtf(sx * sx + sz * sz);
            last_x[i] = b->x; last_z[i] = b->z;
            if (!on_street(b->x, b->z, 4.0f)) off_street++;
            {   /* past a stop line at speed without having stopped there */
                const TrafficCar *sc = traffic_car_for_slot(i);
                const TrafficNode *sn = sc ? traffic_node(sc->to) : NULL;
                if (sn && sn->adj_n > 2 && sc->next != sc->from && traffic_approach_stops(sc->from, sc->to) && !sc->released &&
                    sc->node_d < traffic_hold_dist(sn) - 6.0f && sqrtf(b->vx * b->vx + b->vz * b->vz) > 0.3f) {
                    if (getenv("TRAFFIC_TRACE") && ran_stop < 5)
                        printf("RAN t=%d slot %d edge %d->%d node_d %.0f\n", t, i, sc->from, sc->to, sc->node_d);
                    ran_stop++;
                }
            }
            if (b->y < -5.0f) fell++;
            /* right-hand side: the car is right of the centreline of the street it is on, for its heading */
            const TrafficCar *c = traffic_car_for_slot(i);
            const TrafficNode *a = traffic_node(c->from), *n = traffic_node(c->to);
            float fx = n->x - a->x, fz = n->z - a->z, fl = sqrtf(fx * fx + fz * fz);
            float along = ((b->x - a->x) * fx + (b->z - a->z) * fz) / fl;
            if (along > a->radius && along < fl - n->radius) {   /* between junctions, where lanes are lanes */
                float right = (-(b->x - a->x) * fz + (b->z - a->z) * fx) / fl;   /* physics right = (-f.z, f.x) */
                if (right < 0.5f) wrong_side++;
            }
            for (int j = i + 1; j < MAX_BUGGIES; j++) {
                BuggyState *o = &local_state.buggies[j];
                if (!o->active || !traffic_owns(j)) continue;
                float dx = o->x - b->x, dz = o->z - b->z, dd = sqrtf(dx * dx + dz * dz);
                if (dd < min_gap) min_gap = dd;
                if (dd < 2.0f * BUGGY_COLLIDE_R) {
                    if (close < 3 && getenv("TRAFFIC_TRACE")) {
                        const TrafficCar *ca = traffic_car_for_slot(i), *cb = traffic_car_for_slot(j);
                        printf("CLOSE t=%d: slot %d (%.1f,%.1f) yaw %.0f v %.2f edge %d->%d next %d wait %d | slot %d (%.1f,%.1f) yaw %.0f v %.2f edge %d->%d next %d wait %d\n",
                               t, i, b->x, b->z, b->yaw, sqrtf(b->vx*b->vx+b->vz*b->vz), ca->from, ca->to, ca->next, ca->waiting,
                               j, o->x, o->z, o->yaw, sqrtf(o->vx*o->vx+o->vz*o->vz), cb->from, cb->to, cb->next, cb->waiting);
                    }
                    close++;
                }
            }
        }
        if (cars > max_cars) max_cars = cars;
        if (getenv("TRAFFIC_TRACE") && (t % 120 == 0 || (getenv("TRAFFIC_FROM") && t >= atoi(getenv("TRAFFIC_FROM")) && t < atoi(getenv("TRAFFIC_FROM")) + 60 && t % 6 == 0)))
            for (int i = 0; i < MAX_BUGGIES; i++) {
                BuggyState *b = &local_state.buggies[i];
                if (!b->active) continue;
                const TrafficCar *c = traffic_car_for_slot(i);
                printf("t=%4d slot %2d own=%d pos %8.1f %6.1f %8.1f yaw %5.0f v %.2f  edge %d->%d next %d wait %d stuck %d\n", t, i,
                       c != NULL, b->x, b->y, b->z, b->yaw, sqrtf(b->vx*b->vx+b->vz*b->vz), c?c->from:-1, c?c->to:-1, c?c->next:-1, c?c->waiting:0, c?c->stuck:0);
            }
    }
    }
    int edges = (int)g_traffic_junctions_passed, turned = (int)g_traffic_turns_taken;
    printf("  2 x 2 minutes: up to %d cars, %.0f units driven, %d junctions passed, %d stop signs obeyed, closest two cars %.1f apart\n",
           max_cars, (double)travelled, edges, (int)g_traffic_stops_made, (double)min_gap);
    CHECK(max_cars >= 6, "traffic spawns around the player (%d cars at once)", max_cars);
    CHECK(spawned_near == 0, "no car appears within %.0f of the player", (double)TRAFFIC_SPAWN_MIN);
    CHECK(travelled > 0.8f * (float)car_ticks, "the cars drive (%.0f units in %d car-ticks, %.2f a tick on average)",
          (double)travelled, car_ticks, (double)(travelled / (float)(car_ticks ? car_ticks : 1)));
    CHECK(longest_still < 60 * 20, "no gridlock: the longest any car stood still was %.1f s", (double)longest_still / 60.0);
    CHECK(edges >= 10 && turned >= 3, "they pass junctions and pick their next street (%d passed, %d turns)", edges, turned);
    CHECK(off_street * 100 <= car_ticks, "they stay on the streets (%d of %d car-ticks off)", off_street, car_ticks);
    CHECK(wrong_side * 50 <= car_ticks, "they keep right (%d of %d car-ticks left of the centreline)", wrong_side, car_ticks);
    CHECK(fell == 0, "none falls through the street");
    CHECK(close == 0, "they never drive into each other (closest %.1f, collision radius %.1f)", (double)min_gap,
          (double)(2.0f * BUGGY_COLLIDE_R));
    CHECK(g_traffic_stops_made >= 3, "they stop at stop signs (%d stops made)", (int)g_traffic_stops_made);
    CHECK(ran_stop == 0, "nobody runs a stop sign (%d car-ticks past the line at speed without stopping)", ran_stop);

    /* the player leaves: everything around the old spot is removed */
    p->x = 20000.0f; p->z = 20000.0f;
    for (int t = 0; t < 120; t++) buggy_tick_all((unsigned int)((gt + t) * 16));
    int left = 0;
    for (int i = 0; i < MAX_BUGGIES; i++) left += local_state.buggies[i].active && traffic_owns(i);
    CHECK(left == 0, "once the player is far away the traffic is gone (%d left)", left);

    printf("%d checks, %d failures\n", checks, fails);
    return fails ? 1 : 0;
}

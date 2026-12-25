/* bigo_offices.c -- see bigo_offices.h. */
#include "bigo_offices.h"
#include "bigo_ground.h"
#include "bigo_city_emit.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

int bigo_plinth(void); int bigo_office_storeys(int); int bigo_office_names(void); int bigo_office_min_u(void);

/* ---- the plan ------------------------------------------------------------------------------------------------------------------
 *
 *   y 60 +-----------------------+---------------+------------------+
 *        |  desk 4     desk 5    |  copier  ass. |    THE CHIEF     |
 *        |                       |               |                  |
 *        |  desk 2     desk 3    |   middle      +------------------+
 *        |                       | kitchen       |   hall         side door -> the car park
 *        |  desk 0     desk 1    +----------+ .. +------------------+
 *        |                       |reception |    |   the meeting    |
 *   y 0  +-------- glass --------+-- lobby -+----+----- glass ------+
 *      x -50                   -16    door 0    16                 50
 */
const float OFFICE_NODE[OFFICE_NODES][2] = {
    [ON_STREET_L] = { -64, -33.5f }, [ON_STREET] = { 0, -33.5f }, [ON_STREET_R] = { 72, -33.5f }, [ON_PATH] = { 0, -8 }, [ON_DOOR] = { 0, 1 }, [ON_LOBBY] = { 0, 5.5f },
    [ON_LEFT] = { -16, 4.5f }, [ON_AISLE0] = { -33.5f, 4.5f }, [ON_AISLE1] = { -33.5f, 15.4f }, [ON_AISLE2] = { -33.5f, 30.4f }, [ON_LANE] = { -33.5f, 36 }, [ON_AISLE3] = { -33.5f, 45.4f }, [ON_AISLE4] = { -33.5f, 55 },
    [ON_MID_L] = { -13, 36 }, [ON_MID] = { 1, 36 }, [ON_KITCHEN] = { -1.2f, 29.6f }, [ON_PASS] = { 12, 8 }, [ON_PASS2] = { 12, 24 }, [ON_HALL] = { 12, 29.5f }, [ON_HALL2] = { 34, 29.5f }, [ON_SIDE] = { 49, 29.5f }, [ON_YARD] = { 55, 29.5f }, [ON_YARD2] = { 55, -10 },
    [ON_CHIEF0] = { 15.5f, 43 }, [ON_CHIEF1] = { 24, 43 }, [ON_CHIEF2] = { 45, 52.4f }, [ON_CHIEF_R] = { 45, 40 }, [ON_FRONT] = { 6.4f, 18.2f }, [ON_PATH2] = { 0, -17.2f }, [ON_BENCH] = { -13, -17.2f }, [ON_MEET0] = { 21, 4.5f }, [ON_MEET_F] = { 34, 3.6f }, [ON_MEET_F2] = { 41, 3.6f }, [ON_MEET_M] = { 21, 20.8f }, [ON_MEET_B] = { 34, 20.8f }, [ON_MEET_B2] = { 41, 20.8f },
    [ON_BACK] = { -8, 45 }, [ON_ASSIST] = { 0.5f, 53.4f },
};
const unsigned char OFFICE_EDGE[][2] = {
    { ON_STREET_L, ON_STREET }, { ON_STREET, ON_STREET_R }, { ON_STREET, ON_PATH2 }, { ON_PATH2, ON_PATH }, { ON_PATH2, ON_BENCH }, { ON_PATH, ON_DOOR }, { ON_DOOR, ON_LOBBY }, { ON_LOBBY, ON_LEFT }, { ON_LEFT, ON_AISLE0 }, { ON_AISLE0, ON_AISLE1 },
    { ON_AISLE1, ON_AISLE2 }, { ON_AISLE2, ON_LANE }, { ON_LANE, ON_AISLE3 }, { ON_AISLE3, ON_AISLE4 }, { ON_LANE, ON_MID_L }, { ON_MID_L, ON_MID }, { ON_MID, ON_KITCHEN },
    { ON_LOBBY, ON_PASS }, { ON_PASS, ON_PASS2 }, { ON_PASS2, ON_HALL }, { ON_HALL, ON_MID }, { ON_HALL, ON_HALL2 }, { ON_HALL2, ON_SIDE }, { ON_SIDE, ON_YARD }, { ON_YARD, ON_YARD2 }, { ON_YARD2, ON_STREET_R },
    { ON_HALL, ON_CHIEF0 }, { ON_MID, ON_CHIEF0 }, { ON_CHIEF0, ON_CHIEF1 }, { ON_CHIEF1, ON_CHIEF_R }, { ON_CHIEF_R, ON_CHIEF2 }, { ON_PASS, ON_FRONT }, { ON_PASS, ON_MEET0 }, { ON_MEET0, ON_MEET_F }, { ON_MEET_F, ON_MEET_F2 }, { ON_MEET0, ON_MEET_M }, { ON_MEET_M, ON_MEET_B },
    { ON_MEET_B, ON_MEET_B2 }, { ON_MID_L, ON_BACK }, { ON_BACK, ON_ASSIST }, { ON_MID, ON_ASSIST },
};
const int OFFICE_EDGES = (int)(sizeof OFFICE_EDGE / sizeof OFFICE_EDGE[0]);

static const float DESK[OFFICE_DESKS][2] = { { -41.5f, 11.6f }, { -25.5f, 11.6f }, { -41.5f, 26.6f }, { -25.5f, 26.6f }, { -41.5f, 41.6f }, { -25.5f, 41.6f } };      /* the desks; whoever sits there looks at the street */
#define SEAT 3.8f                       /* from a desk's middle to the chair behind it */
#define P_(K, N, S, ND, X, Y, DX, DY) { K, N, S, ND, X, Y, DX, DY }
#define DESKS(N, X, Y, ND) P_(AT_DESK, N, 1, ND, X, (Y) + SEAT, 0, -1), P_(AT_DESK_SIDE, N, 0, ND, (X) + ((X) < -33 ? 5.0f : -5.0f), (Y) + 2.4f, (X) < -33 ? -1 : 1, 0.25f)
const OfficePlace OFFICE_PLACE[] = {
    DESKS(0, -41.5f, 11.6f, ON_AISLE1), DESKS(1, -25.5f, 11.6f, ON_AISLE1), DESKS(2, -41.5f, 26.6f, ON_AISLE2), DESKS(3, -25.5f, 26.6f, ON_AISLE2), DESKS(4, -41.5f, 41.6f, ON_AISLE3), DESKS(5, -25.5f, 41.6f, ON_AISLE3),
    P_(AT_RECEPTION, 0, 1, ON_FRONT, -3, 17.8f, 0, -1), P_(AT_ASK, 0, 0, ON_LOBBY, -3, 9.4f, 0, 1), P_(AT_ASK, 1, 0, ON_LOBBY, 1.5f, 9.6f, -0.3f, 1),
    P_(AT_ASSISTANT, 0, 1, ON_ASSIST, 7.5f, 53.4f, 0, -1), P_(AT_CHIEF, 0, 1, ON_CHIEF2, 36, 52.4f, 0, -1), P_(AT_CHIEF_VISIT, 0, 0, ON_CHIEF1, 33, 43.2f, 0.2f, 1), P_(AT_CHIEF_VISIT, 1, 0, ON_CHIEF1, 39.5f, 43.2f, -0.2f, 1),
    P_(AT_GUARD, 0, 0, ON_LOBBY, 7.6f, 3.4f, -1, 0.3f), P_(AT_GUARD_SIDE, 0, 0, ON_HALL2, 43.5f, 31.8f, 0.4f, -1),
    P_(AT_COFFEE, 0, 0, ON_KITCHEN, -11.2f, 27.6f, 0, -1), P_(AT_COFFEE, 1, 0, ON_KITCHEN, -5.2f, 27.6f, 0, -1), P_(AT_TABLE, 0, 0, ON_KITCHEN, -4.6f, 33.0f, -1, 0), P_(AT_TABLE, 1, 0, ON_KITCHEN, -8.6f, 30.0f, 0, 1),
    P_(AT_COPIER, 0, 0, ON_BACK, -9.5f, 52.4f, 0, 1), P_(AT_COOLER, 0, 0, ON_BACK, -12.6f, 44.4f, -1, 0), P_(AT_COOLER, 1, 0, ON_BACK, -11, 47.4f, -0.8f, -0.5f),
    P_(AT_MEETING, 0, 1, ON_MEET_F, 28, 6.9f, 0, 1), P_(AT_MEETING, 1, 1, ON_MEET_F, 34, 6.9f, 0, 1), P_(AT_MEETING, 2, 1, ON_MEET_F2, 40, 6.9f, 0, 1),
    P_(AT_MEETING, 3, 1, ON_MEET_B, 28, 17.3f, 0, -1), P_(AT_MEETING, 4, 1, ON_MEET_B, 34, 17.3f, 0, -1), P_(AT_MEETING, 5, 1, ON_MEET_B2, 40, 17.3f, 0, -1),
    P_(AT_SOFA, 0, 1, ON_LOBBY, -13.1f, 9.6f, 1, 0), P_(AT_SOFA, 1, 1, ON_LOBBY, -13.1f, 13.0f, 1, 0), P_(AT_BENCH, 0, 1, ON_BENCH, -11, -13.4f, 0, -1), P_(AT_BENCH, 1, 1, ON_BENCH, -15, -13.4f, 0, -1),
};
const int OFFICE_PLACES = (int)(sizeof OFFICE_PLACE / sizeof OFFICE_PLACE[0]);
int bigo_office_place(int kind, int n) { for (int k = 0; k < OFFICE_PLACES; k++) if (OFFICE_PLACE[k].kind == kind && OFFICE_PLACE[k].n == n) return k; return -1; }

int bigo_office_way(int from, int to, int *way, int max) {
    float d[OFFICE_NODES]; int by[OFFICE_NODES], done[OFFICE_NODES], n = 0;
    if (from < 0 || to < 0 || from >= OFFICE_NODES || to >= OFFICE_NODES || max < 1) return 0;
    for (int k = 0; k < OFFICE_NODES; k++) { d[k] = 1e9f; by[k] = -1; done[k] = 0; }
    d[to] = 0;                                  /* from the end back to the beginning, so that it reads the right way round */
    for (int round = 0; round < OFFICE_NODES; round++) {
        int at = -1; for (int k = 0; k < OFFICE_NODES; k++) if (!done[k] && d[k] < 1e8f && (at < 0 || d[k] < d[at])) at = k;
        if (at < 0) break;
        done[at] = 1;
        for (int e = 0; e < OFFICE_EDGES; e++) {
            int o = OFFICE_EDGE[e][0] == at ? OFFICE_EDGE[e][1] : OFFICE_EDGE[e][1] == at ? OFFICE_EDGE[e][0] : -1; if (o < 0) continue;
            float l = d[at] + hypotf(OFFICE_NODE[o][0] - OFFICE_NODE[at][0], OFFICE_NODE[o][1] - OFFICE_NODE[at][1]); if (l < d[o]) { d[o] = l; by[o] = at; }
        }
    }
    if (d[from] > 1e8f) return 0;
    for (int k = from; k >= 0 && n < max; k = by[k]) way[n++] = k;
    return n;
}

/* ---- where it is ------------------------------------------------------------------------------------------------------------------------- */
int bigo_block_office(const BigoCity *c, int bx, int bz, BigoOffice *o) {
    if (bigo_block_plan_of(c, bx, bz) != BIGO_PLAN_OFFICE) return 0;
    memset(o, 0, sizeof *o);
    o->h = city_hash(c->seed, bx, bz, 0x0FF1CEu);
    o->at = bigo_block_front(c, bx, bz, c->kind == BIGO_KIND_CLASSIC ? 2 : bigo_block_face(c, bx, bz, o->h), &o->su, &o->sv);
    o->cu = -o->su * 0.5f + OFFICE_W * 0.5f + 3.0f; o->v0 = 30.0f;               /* to the left of its block; the cars are on the right */
    o->storeys = bigo_office_storeys((int)((o->h >> 5) % 100u)); o->name = (int)((o->h >> 11) % (unsigned)bigo_office_names());
    o->at.oy = lots_lie(c, &o->at, o->cu, o->v0 - 4.0f);
    return 1;
}
void bigo_office_at(const BigoOffice *o, float x, float y, float *wx, float *wz) { bigo_frame_at(&o->at, o->cu + x, o->v0 + y, wx, wz); }
void bigo_office_in(const BigoOffice *o, float wx, float wz, float *x, float *y) {
    float ox, oz, ux, uz, vx, vz; bigo_office_at(o, 0, 0, &ox, &oz); bigo_office_at(o, 1, 0, &ux, &uz); bigo_office_at(o, 0, 1, &vx, &vz);
    *x = (wx - ox) * (ux - ox) + (wz - oz) * (uz - oz); *y = (wx - ox) * (vx - ox) + (wz - oz) * (vz - oz);
}
int bigo_office_inside(const BigoOffice *o, float x, float y) { (void)o; return x > -OFFICE_W * 0.5f && x < OFFICE_W * 0.5f && y > 0.0f && y < OFFICE_D; }
float bigo_office_yaw(const BigoOffice *o, float dx, float dy) { float ax, az, bx, bz; bigo_office_at(o, 0, 0, &ax, &az); bigo_office_at(o, dx, dy, &bx, &bz); return atan2f(bx - ax, bz - az) * 57.29578f; }

/* one column of them along the right-hand edge of the block, behind a lane by the side door */
int bigo_office_bays(const BigoOffice *o) { int n = (int)((o->sv - 26.0f) / 9.0f); return o->su * 0.5f - (o->cu + OFFICE_W * 0.5f) < 30.0f ? 0 : n > 14 ? 14 : n; }
void bigo_office_bay(const BigoOffice *o, int k, float *u, float *v) { *u = o->su * 0.5f - 10.0f; *v = 18.0f + 9.0f * (float)k; }

/* ---- the boxes ----------------------------------------------------------------------------------------------------------------------------------- */
#define WALL 1.2f
void bigo_emit_office(Emit *e, int bx, int bz, int near_) {
    static const float STONE[3] = { 0.80f, 0.77f, 0.70f }, FRAME[3] = { 0.20f, 0.23f, 0.27f }, PANE[3] = { 0.55f, 0.72f, 0.80f }, CARPET[3] = { 0.36f, 0.42f, 0.48f }, TILE[3] = { 0.72f, 0.70f, 0.64f }, WHITE[3] = { 0.92f, 0.92f, 0.90f },
                       DARK[3] = { 0.13f, 0.14f, 0.16f }, OAK[3] = { 0.62f, 0.48f, 0.30f }, MAHOGANY[3] = { 0.44f, 0.25f, 0.17f }, CHAIR[3] = { 0.20f, 0.22f, 0.26f }, SOFA[3] = { 0.20f, 0.42f, 0.46f }, LEAF[3] = { 0.24f, 0.46f, 0.22f }, POT[3] = { 0.62f, 0.36f, 0.24f },
                       SCREEN[3] = { 0.36f, 0.62f, 0.78f }, SECOND[3] = { 0.56f, 0.72f, 0.80f }, STEEL[3] = { 0.66f, 0.68f, 0.70f };
    BigoOffice o; if (!bigo_block_office(e->c, bx, bz, &o)) return;
    const float under = (float)bigo_plinth(), hw = OFFICE_W * 0.5f, S = OFFICE_STOREY, H = S + 11.0f * (float)(o.storeys - 1); const BigoFrame *f = &o.at;
    #define PUT(X, Y, UP, W, H_, D, C, K, M) lots_put(e, 0, f, o.cu + (X), o.v0 + (Y), UP, W, H_, D, C, K, M)
    #define THING(X, Y, UP, W, H_, D, C, K, M) lots_put(e, 170, f, o.cu + (X), o.v0 + (Y), UP, W, H_, D, C, K, M)      /* furniture: there while you are near */
    {   /* the other one, behind it: taller, nobody has moved in */
        BigoFrame g = lots_down(e->c, f, 0, o.v0 + OFFICE_D + 42.0f); float d = o.sv - (o.v0 + OFFICE_D + 24.0f) - 4.0f, h = 12.0f * (float)(o.storeys + 2); g.oy = lots_lie(e->c, f, 0, o.v0 + OFFICE_D + 42.0f);
        if (d > 18.0f) { lots_put(e, 0, &g, -o.su * 0.10f, o.v0 + OFFICE_D + 24.0f + d * 0.5f, -under, o.su * 0.62f, h + under, d, SECOND, 1, e->mat_tower); float x, z; bigo_frame_at(f, -o.su * 0.10f, o.v0 + OFFICE_D + 24.0f + d * 0.5f, &x, &z); city_roof(e->c, x, g.oy + h, z, o.su * 0.62f, d, BIGO_ROOF_GLASS, o.h); }
    }
    {   /* upstairs: glass, and shut */
        float x, z; if (o.storeys > 1) lots_put(e, 0, f, o.cu, o.v0 + OFFICE_D * 0.5f, S, OFFICE_W, H - S, OFFICE_D, SECOND, 0.94f, e->mat_tower);
        bigo_office_at(&o, 0, OFFICE_D * 0.5f, &x, &z); city_roof(e->c, x, f->oy + H, z, OFFICE_W, OFFICE_D, BIGO_ROOF_GLASS, o.h >> 3);
    }
    if (!near_) { PUT(0, OFFICE_D * 0.5f, -under, OFFICE_W, S + under, OFFICE_D, STONE, 0.9f, e->mat_tower); return; }

    PUT(0, OFFICE_D * 0.5f, -under, OFFICE_W, under + OFFICE_FLOOR, OFFICE_D, CARPET, 1, e->mat_pump);                                  /* the floor, and what it stands on */
    PUT(0, OFFICE_D * 0.5f, S - 1.0f, OFFICE_W - 2 * WALL, 1.0f, OFFICE_D - 2 * WALL, WHITE, 1.45f, e->mat_pump);                             /* the ceiling */
    /* the front: glass from the ground up, a post every ten, and the way in, which stands open */
    for (int s = -1; s <= 1; s += 2) {
        PUT((float)s * 27.5f, 0.6f, 0.9f, 45.0f, S - 1.9f, 0.35f, PANE, 1, e->mat_pane); PUT((float)s * 27.5f, 0.6f, 0, 45.0f, 0.9f, WALL, FRAME, 1, e->mat_metal);
        for (int k = 0; k < 5; k++) THING((float)s * (5.4f + 11.1f * (float)k), 0.6f, 0, 0.8f, S - 1.0f, 1.3f, FRAME, 1, e->mat_metal);
    }
    PUT(0, 0.6f, S - 1.0f, OFFICE_W, 1.0f, WALL, FRAME, 1, e->mat_metal);
    PUT(0, -4.0f, 9.9f, 18.0f, 0.8f, 9.0f, FRAME, 1.2f, e->mat_metal); for (int s = -1; s <= 1; s += 2) THING((float)s * 8.0f, -7.6f, -2.0f, 0.8f, 11.9f, 0.8f, FRAME, 1.2f, e->mat_metal);      /* a roof over the door */
    /* the other three: stone, with the side door in the right-hand one. Nobody shoots his way out of them: they carry the upstairs */
    PUT(0, OFFICE_D - WALL * 0.5f, 0, OFFICE_W, S, WALL, STONE, 1, e->mat_pump); PUT(-hw + WALL * 0.5f, OFFICE_D * 0.5f, 0, WALL, S, OFFICE_D - 2 * WALL, STONE, 1, e->mat_pump);
    PUT(hw - WALL * 0.5f, 13.6f, 0, WALL, S, 24.8f, STONE, 1, e->mat_pump); PUT(hw - WALL * 0.5f, 45.9f, 0, WALL, S, 25.8f, STONE, 1, e->mat_pump); PUT(hw - WALL * 0.5f, 29.5f, 9.2f, WALL, S - 9.2f, 7.0f, STONE, 1, e->mat_pump);
    /* what holds the upstairs up: four steel posts. Without them the walls bear it, and the brick world works out that they cannot */
    for (int k = 0; k < 4; k++) PUT(k & 1 ? 47.4f : -47.4f, k & 2 ? 58.1f : 1.9f, 0, 1.6f, S, 1.6f, FRAME, 1.1f, e->mat_metal);
    /* within: the lobby's walls */
    PUT(-16, 15.5f, 0, 0.8f, S - 1.0f, 14.0f, WHITE, 0.60f, e->mat_stucco); PUT(-4.5f, 22.1f, 0, 23.8f, S - 1.0f, 0.8f, SOFA, 0.9f, e->mat_stucco);
    /* the meeting room: glass to the lobby and the hall */
    PUT(16.2f, 15.4f, 0, 0.35f, S - 1.0f, 14.0f, PANE, 1, e->mat_pane); PUT(32.6f, 23.6f, 0, 32.8f, S - 1.0f, 0.35f, PANE, 1, e->mat_pane); PUT(16.2f, 4.5f, 9.2f, 0.35f, S - 10.2f, 7.8f, PANE, 1, e->mat_pane);
    /* the chief's: glass to the hall, wood to the middle */
    PUT(34.4f, 35.0f, 0, 29.0f, S - 1.0f, 0.35f, PANE, 1, e->mat_pane); PUT(19.8f, 37.2f, 0, 0.8f, S - 1.0f, 4.8f, MAHOGANY, 1, e->mat_wood); PUT(19.8f, 52.7f, 0, 0.8f, S - 1.0f, 12.6f, MAHOGANY, 1, e->mat_wood); PUT(19.8f, 43.0f, 9.2f, 0.8f, S - 10.2f, 6.8f, MAHOGANY, 1, e->mat_wood);
    THING(0, 11.0f, OFFICE_FLOOR, 31.0f, 0.03f, 21.0f, TILE, 0.52f, e->mat_pump);
    /* the front desk, the sofa and the plants */
    THING(-3, 14.0f, 0, 13.0f, 3.1f, 2.6f, OAK, 1, e->mat_wood); THING(-3, 14.0f, 3.1f, 13.8f, 0.3f, 3.2f, WHITE, 0.72f, e->mat_pump); THING(-7.4f, 14.7f, 3.4f, 2.2f, 1.5f, 0.3f, DARK, 1, e->mat_pump);
    THING(-14.7f, 11.4f, 0, 1.6f, 3.3f, 8.6f, SOFA, 1, e->mat_pump); THING(-13.1f, 11.4f, 0, 3.0f, 1.6f, 8.6f, SOFA, 1.15f, e->mat_pump); THING(-13.8f, 18.5f, 0, 1.8f, 1.7f, 1.8f, OAK, 1, e->mat_wood);
    static const float plant[8][2] = { { -14.2f, 7.0f + 14.0f }, { 14.9f, 20.6f }, { -44.0f, 3.2f }, { -19.0f, 57.0f }, { 47.0f, 21.6f }, { 23.0f, 57.0f }, { -44.0f, 57.0f }, { 17.6f, 31.6f + 1.4f } };
    for (int k = 0; k < 8; k++) {        /* a pot, a stem, and leaves at five heights */
        static const float leaf[5][5] = { { -0.55f, 0.30f, 2.5f, 1.5f, 0.55f }, { 0.60f, -0.35f, 3.1f, 1.6f, 0.60f }, { 0.10f, 0.65f, 3.8f, 1.4f, 0.55f }, { -0.45f, -0.55f, 4.4f, 1.3f, 0.50f }, { 0.15f, 0.05f, 5.1f, 1.1f, 0.75f } };
        THING(plant[k][0], plant[k][1], 0, 1.5f, 1.7f, 1.5f, POT, 1, e->mat_pump); THING(plant[k][0], plant[k][1], 1.7f, 0.28f, 3.6f, 0.28f, MAHOGANY, 1, e->mat_wood);
        for (int q = 0; q < 5; q++) THING(plant[k][0] + leaf[q][(k + q) & 1], plant[k][1] + leaf[q][(k + q + 1) & 1], leaf[q][2], leaf[q][3], leaf[q][4], leaf[q][3] * 0.8f, LEAF, 0.85f + 0.12f * (float)((k + q) % 4), e->mat_pump);
    }
    THING(14.9f, 12.0f, 0, 1.5f, 4.2f, 3.2f, DARK, 1.6f, e->mat_pump);                                                                                        /* the guard's screens */
    /* desks: a top, a side, a screen, a chair */
    for (int k = 0; k < OFFICE_DESKS; k++) {
        float x = DESK[k][0], y = DESK[k][1];
        THING(x, y, 2.75f, 8.0f, 0.25f, 4.0f, OAK, 1.1f, e->mat_wood); THING(x, y - 1.8f, 0, 8.0f, 3.9f, 0.3f, STEEL, 0.9f, e->mat_pump); THING(x + (x < -33 ? -3.6f : 3.6f), y, 0, 0.6f, 2.75f, 3.6f, WHITE, 0.9f, e->mat_pump);
        THING(x, y - 0.9f, 3.35f, 2.7f, 1.6f, 0.22f, DARK, 1, e->mat_pump); THING(x, y - 0.76f, 3.5f, 2.4f, 1.3f, 0.08f, SCREEN, 1.25f, e->mat_pump); THING(x, y + 0.5f, 3.0f, 2.0f, 0.12f, 0.7f, DARK, 1.6f, e->mat_pump);
        THING(x, y + SEAT, 1.30f, 1.9f, 0.32f, 1.9f, CHAIR, 1, e->mat_pump); THING(x, y + SEAT + 1.05f, 1.6f, 1.8f, 2.2f, 0.25f, CHAIR, 1.1f, e->mat_pump); THING(x, y + SEAT, 0, 0.35f, 1.3f, 0.35f, STEEL, 1, e->mat_metal);
        THING(x + (x < -33 ? 2.8f : -2.8f), y - 0.3f, 3.0f, 1.0f, 0.35f + 0.25f * (float)((o.h >> k) & 3u), 1.4f, WHITE, 1, e->mat_pump);                                                                  /* paper */
    }
    /* the kitchen: a counter, the machine, a table to stand at; the cooler; the copier */
    THING(-8.0f, 23.8f, 0, 13.0f, 3.5f, 2.6f, WHITE, 0.95f, e->mat_pump); THING(-11.2f, 24.0f, 3.5f, 2.0f, 2.2f, 1.7f, DARK, 1.4f, e->mat_pump); THING(-11.2f, 24.9f, 4.6f, 1.0f, 0.3f, 0.2f, POT, 1.4f, e->mat_pump); THING(-5.2f, 24.0f, 3.5f, 2.6f, 1.6f, 1.8f, STEEL, 1, e->mat_metal);
    THING(-8.6f, 33.0f, 3.6f, 3.6f, 0.25f, 3.0f, OAK, 1.1f, e->mat_wood); THING(-8.6f, 33.0f, 0, 0.6f, 3.6f, 0.6f, STEEL, 1, e->mat_metal);
    THING(-15.0f, 45.0f, 0, 1.5f, 3.4f, 1.5f, WHITE, 1, e->mat_pump); THING(-15.0f, 45.0f, 3.4f, 1.2f, 1.7f, 1.2f, SCREEN, 1.3f, e->mat_glass);
    THING(-9.5f, 56.0f, 0, 5.0f, 3.6f, 3.4f, WHITE, 0.9f, e->mat_pump); THING(-9.5f, 56.2f, 3.6f, 4.2f, 0.7f, 2.6f, STEEL, 0.8f, e->mat_pump);
    /* the assistant's desk, before the chief's door */
    THING(7.5f, 49.6f, 2.75f, 8.4f, 0.25f, 4.0f, OAK, 1.1f, e->mat_wood); THING(7.5f, 47.8f, 0, 8.4f, 3.4f, 0.3f, OAK, 0.9f, e->mat_wood); THING(7.0f, 48.7f, 3.35f, 2.7f, 1.6f, 0.22f, DARK, 1, e->mat_pump); THING(7.0f, 48.84f, 3.5f, 2.4f, 1.3f, 0.08f, SCREEN, 1.25f, e->mat_pump);
    THING(7.5f, 53.4f, 1.30f, 1.9f, 0.32f, 1.9f, CHAIR, 1, e->mat_pump); THING(7.5f, 54.45f, 1.6f, 1.8f, 2.2f, 0.25f, CHAIR, 1.1f, e->mat_pump); THING(12.0f, 57.2f, 0, 6.0f, 6.4f, 2.4f, STEEL, 0.9f, e->mat_metal);
    /* the chief's: a desk to be impressed by, a chair with a high back, books, two seats for whoever is called in */
    THING(36, 48.6f, 2.8f, 12.0f, 0.4f, 4.8f, MAHOGANY, 1, e->mat_wood); THING(36, 46.6f, 0, 11.4f, 2.8f, 0.5f, MAHOGANY, 0.85f, e->mat_wood); for (int s = -1; s <= 1; s += 2) THING(36 + (float)s * 5.2f, 48.8f, 0, 1.0f, 2.8f, 4.0f, MAHOGANY, 0.9f, e->mat_wood);
    THING(36, 52.4f, 1.30f, 2.2f, 0.36f, 2.1f, MAHOGANY, 0.8f, e->mat_pump); THING(36, 53.65f, 1.6f, 2.2f, 3.6f, 0.4f, MAHOGANY, 0.8f, e->mat_pump); THING(32.6f, 48.0f, 3.2f, 2.6f, 1.6f, 0.22f, DARK, 1, e->mat_pump); THING(40.2f, 48.4f, 3.2f, 0.7f, 1.4f, 0.7f, POT, 1.5f, e->mat_pump);
    THING(35, 57.6f, 0, 18.0f, 8.0f, 1.8f, MAHOGANY, 0.95f, e->mat_wood); for (int k = 0; k < 3; k++) THING(35, 56.65f, 1.2f + 2.3f * (float)k, 16.6f, 1.5f, 0.2f, k == 1 ? POT : k ? SOFA : OAK, 0.9f, e->mat_pump);
    /* the meeting: a long table, six chairs, something on the wall that nobody looks at */
    THING(34, 12.1f, 2.75f, 17.0f, 0.3f, 5.6f, OAK, 1, e->mat_wood); for (int s = -1; s <= 1; s += 2) THING(34 + (float)s * 6.0f, 12.1f, 0, 0.8f, 2.75f, 3.0f, STEEL, 0.8f, e->mat_metal);
    for (int k = 0; k < 6; k++) { float x = 28.0f + 6.0f * (float)(k % 3), y = k < 3 ? 6.9f : 17.3f, b = k < 3 ? -1.05f : 1.05f; THING(x, y, 1.30f, 1.9f, 0.32f, 1.9f, CHAIR, 1, e->mat_pump); THING(x, y + b, 1.6f, 1.8f, 2.2f, 0.25f, CHAIR, 1.1f, e->mat_pump); }
    THING(48.4f, 12.0f, 3.4f, 0.3f, 4.6f, 9.0f, DARK, 1, e->mat_pump); THING(48.2f, 12.0f, 3.7f, 0.1f, 4.0f, 8.4f, SCREEN, 1.2f, e->mat_pump);
    /* lights in the ceiling */
    for (int k = 0; k < 7; k++) { static const float at[7][2] = { { -41.5f, 15 }, { -25.5f, 15 }, { -33.5f, 40 }, { 0, 9 }, { -2, 38 }, { 34, 12 }, { 35, 47 } }; THING(at[k][0], at[k][1], S - 1.12f, 7.0f, 0.12f, 1.6f, WHITE, 2.4f, k == 3 || k == 6 ? e->mat_light : e->mat_pump); }
    /* outside: a bench by the path, a bin, two beds with a tree in each */
    for (int s = -1; s <= 1; s += 2) {
        BigoFrame g = lots_down(e->c, f, o.cu + (float)s * 27.0f, o.v0 - 15.0f); lots_put(e, 260, &g, o.cu + (float)s * 27.0f, o.v0 - 15.0f, -2.0f, 17.0f, 3.2f, 6.0f, STONE, 0.9f, e->mat_concrete);
        lots_put(e, 0, &g, o.cu + (float)s * 27.0f, o.v0 - 15.0f, 0, 1.5f, 10.0f, 1.5f, POT, 0.7f, e->mat_bark);
    }
    { BigoFrame g = lots_down(e->c, f, o.cu - 13.0f, o.v0 - 13.0f); lots_put(e, 170, &g, o.cu - 13.0f, o.v0 - 13.4f, 1.3f, 8.0f, 0.35f, 1.9f, OAK, 1, e->mat_wood); for (int s = -1; s <= 1; s += 2) lots_put(e, 170, &g, o.cu - 13.0f + (float)s * 3.2f, o.v0 - 13.4f, -1.0f, 0.5f, 2.3f, 1.6f, FRAME, 1, e->mat_metal); }
    #undef PUT
    #undef THING
}

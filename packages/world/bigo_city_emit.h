/* bigo_city_emit.h -- between bigo_city.c and bigo_lots.c only: writing boxes into the level being built. */
#ifndef BIGO_CITY_EMIT_H
#define BIGO_CITY_EMIT_H
#include "bigo_city.h"

typedef struct {   /* one of the founder's buildings, waiting for its detail */
    unsigned id;
    int p, q, district, open;
    float cx, cz, base, dist;
} Founder;
#define FOUNDERS_MAX 256
/* A small thing that is only there while you are near: `reach` units. It waits with the founder's details for what is left of the level's
 * 2048 boxes, and goes in in order of how much it matters from here, which is reach over distance. Nothing under 85 units: nothing may
 * come or go within 60 of you (bigo_city_test). */
typedef struct { LevelBox b; float reach; } CityDetail;
#define CITY_DETAILS_MAX 9000

typedef struct {
    BigoCity *c;
    CustomLevelData *lvl;
    int mat_concrete, mat_brick, mat_glass, mat_metal, mat_wood, mat_plaster, mat_light, mat_bark, mat_boards, mat_shingle, mat_pump, mat_stucco, mat_rowbrick, mat_rowplain, mat_tower, mat_deck, mat_pane, mat_stained, mat_planks, mat_campus;
    Founder *founders;
    int founder_count;
    CityDetail *details;
    int detail_count;
} Emit;

int  city_box(Emit *e, float cx, float cy, float cz, float w, float h, float d, float r, float g, float b, int mat, int ramp, float rot_y);
void city_detail(Emit *e, float reach, float cx, float cy, float cz, float w, float h, float d, float r, float g, float b, int mat, int ramp, float rot_y);
void city_pickup(BigoCity *c, int bx, int bz, int k, float x, float y, float z, int kind);
unsigned city_hash(unsigned seed, int bx, int bz, unsigned k);
float city_noise(unsigned seed, int i, int j, int period, float lo, float hi);      /* smooth, over crossings */
int  bigo_city_radius(void);
int  bigo_block_lots(const BigoCity *c, int bx, int bz, float out[4][5]);           /* x0, z0, x1, z1, the height it is levelled to */
void city_roof(BigoCity *c, float x, float y, float z, float w, float d, int kind, unsigned h);
void bigo_emit_lots(Emit *e, int bx, int bz);      /* bigo_lots.c: a block with a plan */
void bigo_emit_hood(Emit *e, int bx, int bz, int near_);      /* bigo_hoods.c: one of its */
void bigo_emit_office(Emit *e, int bx, int bz, int near_);    /* bigo_offices.c */
void bigo_emit_shore(Emit *e, int bx, int bz);                /* bigo_water.c */
void bigo_emit_canal(Emit *e, int i, int j);
void bigo_emit_campus(Emit *e, int bx, int bz);               /* bigo_campus.c: what of the university has its middle in that block */
void bigo_emit_isles(Emit *e, int bx, int bz);                /* bigo_isles.c: the island whose middle is in that block */
#include "bigo_lots.h"
/* bigo_lots.c's own tools. A box in a frame: its middle at (u, v), its foot y over the ground; reach > 0: a detail, that far */
void  lots_put(Emit *e, float reach, const BigoFrame *f, float u, float v, float y, float wu, float h, float wv, const float rgb[3], float k, int mat);
/* a slope over u0..u1, v0..v1 that rises to the back (0), the front (1), the right (2) or the left (3) */
void  lots_slope(Emit *e, float reach, const BigoFrame *f, float u0, float u1, float v0, float v1, float y, float rise, int to, const float rgb[3], int mat);
float lots_lie(const BigoCity *c, const BigoFrame *f, float u, float v);              /* the land at (u, v) with nothing built */
BigoFrame lots_down(const BigoCity *c, const BigoFrame *f, float u, float v);         /* the frame, on the ground as it is at (u, v) */
#endif

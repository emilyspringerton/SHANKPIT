/* campus_build.h -- between campus_mesh.c and campus_front.c only: laying triangles. */
#ifndef CAMPUS_BUILD_H
#define CAMPUS_BUILD_H
#include "campus_mesh.h"
#include "../../../packages/world/bigo_campus.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define CB_V 65000
#define CB_I 120000
extern CampusVert cb_v[CB_V]; extern CampusMore cb_m[CB_V]; extern unsigned short *cb_i[CAMPUS_PARTS][CTEX_KINDS]; extern int cb_n, cb_ni[CAMPUS_PARTS][CTEX_KINDS];
/* where you are building: its middle, which way it looks (sin, cos), the light there, which part, and what kind of light */
extern struct Cb { float x, y, z, s, c, lamp[3], day; int part, kind; float alpha, bright; } cb;

void cb_begin(void);
int  cb_end(CampusMesh *t);
static inline void cb_at(float x, float y, float z, float deg) { cb.x = x; cb.y = y; cb.z = z; cb.s = sinf(deg * 0.0174533f); cb.c = cosf(deg * 0.0174533f); }
unsigned cb_hash(int a, int b, int c, int d);
float cb_deal(unsigned h, int k);

/* corners in your own directions: a to the right (+u when it looks +v), y up, b ahead */
int  cb_vert(float a, float y, float b, float u, float v, const float rgb[3], float na, float ny, float nb);
void cb_tri(int tex, int p, int q, int r);
void cb_quad(int tex, const float p[4][3], const float uv[4][2], const float rgb[3], float k);      /* anticlockwise from where it is seen; k: its own shade */
void cb_box(int tex, float a0, float y0, float b0, float a1, float y1, float b1, const float rgb[3], float per);      /* per: texture a unit; 0: once over each face */
void cb_box_uv(int tex, float a0, float y0, float b0, float a1, float y1, float b1, const float rgb[3], float per);     /* the same, its texture by where it is on the campus */
void cb_cyl(int tex, float a, float b, float y0, float y1, float r0, float r1, int n, const float rgb[3], int caps);
void cb_ball(float a, float y, float b, float r, float squash, int n, const float rgb[3]);
void cb_tube(const float *p, int n, int closed, float r, int sides, const float rgb[3], const float *rgb2);      /* round along points (a, y, b); rgb2: fades to it */
void cb_rod(float a0, float y0, float b0, float a1, float y1, float b1, float r, int sides, const float rgb[3]);
void cb_leaf(float a, float y, float b, float len, float up, float wide, float deg, const float rgb[3]);
void cb_sculpture(int which, float size, unsigned h);      /* on the spot, its foot at y 0 */
enum { CB_SCULPTURES = 14 };
/* letters, laid flat on a wall you look at along -b: their middle at a, their foot at y, `size` high; lie: on the ground instead, their foot toward +b. A small letter is a small capital */
void cb_text(const char *what, float a, float y, float b, float size, const float rgb[3], int lie);
float cb_text_wide(const char *what, float size);
#define CB_GLOW(...) do { int k_ = cb.kind; cb.kind = 2; __VA_ARGS__; cb.kind = k_; } while (0)
#define CB_GLASS(ALPHA, ...) do { int k_ = cb.kind; float a_ = cb.alpha; cb.kind = 3; cb.alpha = (ALPHA); __VA_ARGS__; cb.kind = k_; cb.alpha = a_; } while (0)
#define RGB(R, G, B) ((const float[3]){ (R), (G), (B) })

static const float C_BRASS[3] = { 0.76f, 0.62f, 0.36f }, C_GOLD[3] = { 1.0f, 0.78f, 0.30f }, C_STEEL[3] = { 0.66f, 0.68f, 0.70f }, C_DARK[3] = { 0.12f, 0.12f, 0.13f }, C_WOOD[3] = { 0.44f, 0.28f, 0.17f }, C_WHITE[3] = { 0.92f, 0.91f, 0.88f }, C_STONE[3] = { 0.80f, 0.78f, 0.72f }, C_LEAF[3] = { 0.24f, 0.44f, 0.18f };
#endif

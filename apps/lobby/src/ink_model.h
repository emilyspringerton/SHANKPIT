/* ink_model.h -- the drawn look the enemies (bigo_bodies.c) and the guns (ink_guns.c) share: facets, ink on every edge, and
 * the wear painted in between.
 *
 * Founder 2026-12-23, about a painted-over screenshot: "can we make it look somewhere in between that zombie and our zombie?
 * also the gun models". So the shapes stay boxes at heart -- tapered, with their corners cut -- and what a sculptor would
 * model (a rib, a fold, a scratch, the hole in a knee) is a stroke in one of two sheets painted here at start-up. No files,
 * nothing to download. Fixed-function GL, so gl4es draws the same thing.
 *
 * A sheet's cells are multipliers: 0.8 is the colour you ask for, 1.0 a quarter brighter, ink nearly black. Cloth cells have
 * holes and ragged hems in their alpha (alpha test, no sorting). */
#ifndef SHANKPIT_INK_MODEL_H
#define SHANKPIT_INK_MODEL_H

enum { INK_SHEET_BODY = 0, INK_SHEET_GUN, INK_SHEET_CITY, INK_SHEET_RIG, INK_SHEET_SEA, INK_SHEETS };

/* the body sheet, 8 x 4 */
enum { INK_FLAT = 0, INK_PLAIN, INK_SKIN, INK_CHEST, INK_ABS, INK_BACK, INK_FACE, INK_HEAD,
       INK_ARM, INK_FINGERS, INK_CLOTH, INK_CLOTH_BACK, INK_SHIRT_DIAG, INK_SHIRT_RAG, INK_SLEEVE_RAG, INK_SIDE_RAG,
       INK_PANTS, INK_PANTS_HOLE, INK_CUFF_RAG, INK_SHOE, INK_TEETH, INK_BONE, INK_HAIR, INK_BELT, INK_APRON, INK_BODY_CELLS };
/* the gun sheet, 4 x 2 */
enum { INK_STEEL = 0, INK_PANEL, INK_VENT, INK_FLUTE, INK_WOOD, INK_CHECKER, INK_BRASS, INK_SMOOTH, INK_GUN_CELLS };

/* the city sheet, 4 x 4: things on walls and streets (city_look.h), in their own colours, clear round them */
enum { INK_WINDOW = 0, INK_BOARDED, INK_ROLLER, INK_DOOR, INK_POSTER_O, INK_POSTER_MEN, INK_TAG_BIGO, INK_TAG_SKULL,
       INK_GRILLE, INK_MANHOLE, INK_PATCH, INK_CRACK, INK_STAIN, INK_DRAIN, INK_NUMBER, INK_LITTER, INK_CITY_CELLS };

/* the truck sheet, 4 x 4 (bigo_rig_draw.c): paint that has been out in the weather for years, and what is under it */
enum { INK_PAINT = 0, INK_DOOR_PANEL, INK_RADIATOR, INK_TREAD, INK_HUB, INK_FRAME, INK_HAZARD, INK_SCREEN, INK_RAM, INK_CHROME, INK_LOUVRE, INK_GREASE,
       INK_BODYWORK, INK_GLASS, INK_ALLOY, INK_LAMP, INK_RIG_CELLS };   /* the last four: the cars in the streets (street_car_draw.c), looked after better than he is */

/* the ships' sheet, 4 x 4 (fleet_mesh.c): what they are plated, planked, painted and loaded with */
enum { SEA_PLATE = 0, SEA_RED, SEA_DECK, SEA_PLANK, SEA_STRAKE, SEA_BOX, SEA_BOXEND, SEA_SAIL, SEA_GLASS, SEA_WALL, SEA_PORTS, SEA_GEL, SEA_VENT, SEA_NET, SEA_HAZARD, SEA_PLAIN, INK_SEA_CELLS };

typedef struct { unsigned char side, front, back, cap; } InkCells;

void ink_init(void);                         /* paint both sheets; needs a GL context */
void ink_begin(int sheet, float light);      /* texture, alpha test, no lighting; saves what it changes */
void ink_end(void);
unsigned ink_sheet(int sheet);               /* its texture; 0 = not ready */
void ink_cell_uv(int sheet, int cell, float u, float v);   /* glTexCoord for a place in a cell */
void ink_square(int on);                     /* leave the corners uncut: under half the work, for things far away */
void ink_hull(int on, float width);          /* on: the same shapes, fatter, no texture, in the colour already set (an outline) */
int  ink_in_hull(void);
void ink_light(float light);                 /* 0..1; < 0 = gives its own light: no shading by face */
void ink_mirror(int on);                     /* front and back cells left for right: the other shoulder is torn */
float ink_distance(void);                    /* how far the origin of the current matrix is from the eye */

/* A tapered bar with its corners cut. axis 1: it stands on y, front = +z; axis 2: it lies along z, front = +y (the top).
 * (cx, cc) = its middle across (x, and z or y), from t0 to t1 along the axis; w x d at t0 and at t1; (ox, oc) = how far its t1
 * end is moved over; cut = 0..1 of the smaller half-side taken off each corner (1 = an octagon, near enough) */
void ink_bar(int axis, float cx, float cc, float t0, float t1, float w0, float d0, float w1, float d1, float ox, float oc, float cut, InkCells cells, const float rgb[3]);
void ink_box(float cx, float cy, float cz, float w, float h, float d, int cell, float r, float g, float b);

/* THE SAME BARS, KEPT: for something with a hundred of them that never change shape. Between ink_bake_begin and ink_bake_end an ink_bar goes into `out` as
 * triangles and not on the screen, placed by `m` (columns, turned but not scaled; ink_bake_at) and lit as it then stands. With ink_hull on it is the outline:
 * places only. Draw them with ink_begin's state, glVertexPointer and so on. */
typedef struct { float at[3], uv[2]; unsigned char rgb[4]; } InkVert;
void ink_bake_begin(int sheet, InkVert *out, int most);
void ink_bake_at(const float m[16]);
int  ink_bake_count(void);                   /* corners so far; most + 1: there was no room */
void ink_bake_end(void);

#endif

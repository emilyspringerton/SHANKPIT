/* campus_art.h -- what NEWELL UNIVERSITY is papered with: floors, panels, books, and the paintings on its walls. Pixels only, no GL.
 *
 * Founder 2026-12-26: "make it even better more art". Every picture is worked out here, none is a picture of anybody else's: twenty-five of them,
 * each its own few lines, in one sheet of five by five. What they are called: PARENA bigo_campus_rules.prn, campus-picture-name. */
#ifndef CAMPUS_ART_H
#define CAMPUS_ART_H

enum { CTEX_PLAIN = 0, CTEX_MARBLE, CTEX_STONE, CTEX_CARPET, CTEX_BOARDS, CTEX_DANCE, CTEX_TILES, CTEX_PANEL, CTEX_PLASTER, CTEX_LIME, CTEX_BRICK, CTEX_BOOKS, CTEX_SLATE, CTEX_ART, CTEX_GLASS /* seen through */, CTEX_KINDS };
#define CAMPUS_TEX 256                    /* a side, all but the pictures' sheet */
#define CAMPUS_PICTURES 25
#define CAMPUS_PICTURE_PX 200
#define CAMPUS_SHEET 1024                 /* five by five of them, from the corner */

/* kind's own texture, CAMPUS_TEX square, rgba; it goes on over its edges */
void campus_art_texture(int kind, unsigned char *rgba);
/* picture n, CAMPUS_PICTURE_PX square, rgba */
void campus_art_picture(int n, unsigned char *rgba);
/* where it is on the sheet, 0..1 */
void campus_art_place(int n, float *u0, float *v0, float *u1, float *v1);
#endif

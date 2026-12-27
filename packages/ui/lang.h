/* packages/ui/lang.h -- the game in the player's language (founder 2026-12-23: "Add buttons to the main menu for the translations
 * start with a few"). The languages and their letters are PARENA's ui/lang.prn, the phrases its shankpit/words.prn.
 *
 * The game goes on writing English everywhere. What puts words on the screen passes them through tr(), which knows the finished
 * line, numbers and names in it included: "FROST DNA 2 OF 3: YOUR PACK FREEZES THEM" is a line of the list with its gaps filled.
 * So the simulation, the recorded runs and the tests never hear of a language. Not for text a person typed. The main thread only. */
#ifndef SHANKPIT_LANG_H
#define SHANKPIT_LANG_H

int         lang_count(void);           /* PARENA: 0 is English, the text as it was written */
char       *lang_name(int l);
char       *lang_code(int l);

void        lang_set(int l);            /* one it does not have: English */
int         lang_get(void);
int         lang_from_code(const char *code);   /* "es" -> 1; -1: none of ours */

/* s in the language now set, or s itself if the list has no such line. What comes back lives until that line has not been asked for
 * in a while: draw it, do not keep it. Pass tr() what the game wrote, not what tr() gave */
const char *tr(const char *s);

int         glyph_base(int cp);         /* PARENA: how the 5x7 font writes a letter it does not have */
int         glyph_mark(int cp);
int         glyph_mark_row(int mark, int row);
int         glyph_own_row(int cp, int row);
unsigned    lang_next(const char **s);  /* one letter off a UTF-8 string, 0 at its end */

/* ---- letters the 5x7 font cannot be given: Chinese, Japanese, Korean, Thai, Vietnamese, Hindi. A language that needs them has a
 * sheet (PARENA ui/glyphs.prn, baked from a font). Everything below is about the sheet in use: the language's, until a language's
 * name is written in its own letters. Digits and Latin letters stay the 5x7 font's, 6 cells of `size` each. */
#define LANG_SHEETS 7
#define LANG_ATLAS_W 1024
#define LANG_ATLAS_H 1024      /* (the Chinese sheets filled 512 on 2026-12-26) */
typedef struct {
    const char *text, *rows;            /* one letter with its marks, in UTF-8; its pixels, in hex */
    short text_n, adv, left, top, w, h; /* in the sheet's pixels, from the pen and the baseline, up */
    short ax, ay;                       /* where it is on the atlas, in texels, from the top left */
} LangGlyph;
void             lang_letters(int l);           /* use language l's; -1: the language now set, as it always is but for a moment */
int              lang_letters_sheet(void);      /* which that is; -1: none */
const LangGlyph *lang_glyph(const char **s);    /* the letter at *s, and past it; NULL and no move: not one of the sheet's */
float            lang_pixel(float size);        /* how big a pixel of the sheet is beside 5x7 cells of this size */
void             lang_atlas(int sheet, unsigned char *alpha);   /* LANG_ATLAS_W x LANG_ATLAS_H bytes: every letter of it, 0 or 255 */

/* how wide s is as draw_string() draws it: s is in the player's language already */
float       lang_width(const char *s, float size);
float       lang_fit(const char *s, float size, float w);   /* size, or as much of it as goes into w */
/* the end of the first line of s, no wider than w, and in *next where the one after it starts (its end: there is none) */
const char *lang_line(const char *s, float size, float w, const char **next);
/* w, or in a language with a sheet the narrowest that takes no more lines than w does: Chinese and Japanese break anywhere, and
 * would leave one letter alone on the last */
float       lang_even(const char *s, float size, float w);

/* PARENA ui/lang.prn */
int lang_sheet(int l); int sheet_pixel(int s); int sheet_least(int s); int sheet_middle(int s); int sheet_texels(int s);
int sheet_marks(int s);
int lang_pitch(int l); int break_between(int a, int b); int lang_cols(void); int lang_nav(int sel, int tiles, int dx, int dy);
#endif

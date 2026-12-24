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
int         lang_len(const char *s);    /* in letters: 6 cells each in the 5x7 font */
#endif

/* apps/lobby/src/game_hud.h -- the match HUD's parts, laid out like WoW's: a portrait with its bars beside the
 * crosshair (yours left, your rival's right: health is where you are looking), a round
 * minimap (top right) with a tracker list under it, icon buttons with a cooldown sweep over the action bar.
 * Founder 2026-12-22: "can you make the hud nicer? like less overlapping text more like wow?"
 * PLAY (bigo_client.c) and APOCALYPSE_CITY (apoc_client.c) are built from these; main.c leaves its own bars and prompts out
 * while one of them is on (hud_own). 1280x720, y up, inside gh_begin/gh_end. Text sits ON its y (draw_string hangs from it).
 *
 *   who owns what:  250..476 x 280..350 you, 804..1030 them     400..880 x 560..720 the match     1030..1280 the map, the tracker
 *                   0..310 x 74..200 chat          340..940 x 0..130 the bars        940..1080 x 0..70 ammunition */
#ifndef SHANKPIT_GAME_HUD_H
#define SHANKPIT_GAME_HUD_H
#include "../../../packages/world/bigo_city.h"

void gh_begin(void);
void gh_end(void);
float gh_text_w(const char *s, float size);                  /* in the player's language, as all of these are drawn */
float gh_fit(const char *s, float size, float w);
float gh_tall(float up);                                        /* up, in a language whose letters are taller than a capital; or 0 */
void gh_text(const char *s, float x, float y, float size, float r, float g, float b);
void gh_text_c(const char *s, float cx, float y, float size, float r, float g, float b);
void gh_text_r(const char *s, float right, float y, float size, float r, float g, float b);
void gh_rect(float x, float y, float w, float h, float r, float g, float b, float a);
void gh_panel(float x, float y, float w, float h);                 /* dark glass, a bronze edge */
void gh_bar(float x, float y, float w, float h, float frac, float r, float g, float b, const char *label);
/* a portrait and its bars; (x, y) is the frame's top left. face 0..7 a hero (apoc_names.h), 8 the BIG_O. `third` < 0: two bars */
typedef struct { const char *name; int face, level, hp, hp_max, shield, shield_max; const char *shield_note; float third; const char *third_note; float ring[3]; float scale; } GhUnit;
void gh_unit(const GhUnit *u, float x, float y);
#define GH_YOU_X 250.0f
#define GH_THEM_X 804.0f
#define GH_UNIT_Y 350.0f
#define GH_UNIT_SCALE 0.8f
/* the map: north up, you in the middle. Dots go on between gh_map_begin and gh_map_end */
#define GH_MAP_X 1180.0f
#define GH_MAP_Y 624.0f
#define GH_MAP_R 78.0f
void gh_map_begin(const BigoCity *c, float x, float z, float yaw_deg, float reach);
void gh_map_cabinet(float x, float z, int clamp);      /* an arcade: the machine itself, small; clamp as a dot's */
void gh_map_x(float x, float z, float size, float r, float g, float b);      /* a cross; at the rim when it is further off */
void gh_map_dot(float x, float z, float size, float r, float g, float b, int clamp);   /* clamp: keep it on the rim when it is farther */
void gh_map_way(const float *x, const float *z, int n, float wide, float r, float g, float b);   /* a line from you through these */
void gh_map_look(float x, float z, float yaw, float half_deg, float reach, float r, float g, float b, float a);   /* what somebody there sees, facing yaw: 180 = all round */
void gh_map_end(const char *under);
/* the tracker: returns the y for the next line */
#define GH_TRACK_X 1040.0f
#define GH_TRACK_W 232.0f
#define GH_TRACK_Y 500.0f
float gh_track_head(const char *s, const char *right, float y);
float gh_track_line(const char *s, const char *right, float y, float r, float g, float b);
float gh_track_dna(const char *name, int have, int need, int marks, float y, float r, float g, float b);
/* an icon button; left < 0: not to be had now. cooldown: 1 just used .. 0 ready */
enum { GH_ICON_BOLT = 1, GH_ICON_DASH, GH_ICON_PULL, GH_ICON_ZONE, GH_ICON_BURST, GH_ICON_HEAL, GH_ICON_SHIELD, GH_ICON_BLINK, GH_ICON_VEIL, GH_ICON_FUSE,
       GH_ICON_ULT, GH_ICON_SCENT, GH_ICON_HAND, GH_ICON_CASE, GH_ICON_PHONE, GH_ICON_BOARD };
#define GH_SLOT 46.0f
#define GH_SLOT_Y 80.0f
void gh_slot(float x, float y, const char *key, int icon, float cooldown, float secs, int usable, float r, float g, float b);
float gh_slots_x(int n);                                           /* left edge of a centred row of n */
void gh_xp(float frac);                                            /* the thin bar over the action bar */
void gh_ammo(const char *weapon, int rounds, int full, int reloading);
int  gh_weapon_icon(int weapon, float x, float y, float size, float r, float g, float b);   /* 0: no picture of it */
#endif

/* apps/lobby/src/bigo_story_draw.h -- STORY on screen (packages/simulation/bigo_story.h): the clock, the money, the heat, what E is for
 * here, the shop's counter, the morning after. bigo_client.c calls these inside its own 2D (1280x720, y up). */
#ifndef SHANKPIT_BIGO_STORY_DRAW_H
#define SHANKPIT_BIGO_STORY_DRAW_H
#include "../../../packages/simulation/bigo_run.h"

void bigo_story_draw_top(const BigoRun *r, const ServerState *s, unsigned now_ms);        /* the hour, and the wrenches under it */
float bigo_story_draw_track(const BigoRun *r, unsigned now_ms, float y);                  /* money, the day, what to do; the y under them */
int  bigo_story_prompt_at(float x, float y, unsigned now_ms);      /* that prompt is under this point */
void bigo_story_prompt(const char *what, unsigned now_ms);           /* E, and what it does here: a finger on it is an E too */
extern int bigo_story_at_machine;                                     /* 1: E plays the machine you stand at (city_arcade.h), and the shop it is in says nothing */
void bigo_story_draw_prompt(const BigoRun *r, const ServerState *s, unsigned now_ms);
void bigo_story_draw_map(const BigoRun *r, const ServerState *s, const BigoCity *c, unsigned now_ms);           /* between gh_map_begin and gh_map_end */
void bigo_story_draw_shop(const BigoRun *r, const ServerState *s, unsigned now_ms);
void bigo_story_wrench(float x, float y, float s, float r, float g, float b, float a);      /* what The Men carry; s: half its length */
const char *bigo_story_good_name(int good);                                              /* BIGO_GOOD_* */
void bigo_story_draw_dead(const BigoRun *r, unsigned now_ms);
int  bigo_story_choices(const BigoRun *r, int *keys, int most);      /* the shelf, and the door last */
int  bigo_story_choice_at(const BigoRun *r, float x, float y);                            /* the counter's: '1'..'3', 27 the way out, 0 none */
#endif

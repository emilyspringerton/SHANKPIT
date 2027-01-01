/* bigo_campus_draw.h -- NEWELL UNIVERSITY's panels (bigo_campus_draw.c): in a lift, and at a counter. Its people: bigo_office_draw.h. */
#ifndef SHANKPIT_BIGO_CAMPUS_DRAW_H
#define SHANKPIT_BIGO_CAMPUS_DRAW_H
#include "../../../packages/simulation/bigo_run.h"
void bigo_campus_draw_map(const BigoRun *r, const BigoCity *c);                                /* where it is */
int  bigo_campus_panel_key(const BigoRun *r, float x, float y);                    /* the storey under that point: '1' .. '9', 0 none */
int  bigo_campus_draw_student(const BigoRun *r, const ServerState *s, const BigoCity *c, float y, unsigned now_ms);      /* whoever of the students you look at; 0 nobody */
void bigo_campus_draw_plate(const BigoRun *r, const ServerState *s, const BigoCity *c, float y, unsigned now_ms);      /* what a picture is called */
const char *bigo_campus_room(const BigoRun *r, const ServerState *s, const BigoCity *c);
void bigo_campus_draw_panel(const BigoRun *r, unsigned now_ms);
void bigo_lab_draw_hud(const BigoRun *r, const PlayerState *h, unsigned now_ms);      /* the lab under it: who sees you, what a door wants, your passes */
const char *bigo_campus_prompt(const BigoRun *r, const ServerState *s, unsigned now_ms);
void bigo_barista_draw_line(const BigoRun *r, float y);
void bigo_campus_draw_counter(const BigoRun *r, float y, unsigned now_ms);
#endif

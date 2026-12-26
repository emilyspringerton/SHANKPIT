/* bigo_campus_draw.h -- NEWELL UNIVERSITY's panels (bigo_campus_draw.c): in a lift, and at a counter. Its people: bigo_office_draw.h. */
#ifndef SHANKPIT_BIGO_CAMPUS_DRAW_H
#define SHANKPIT_BIGO_CAMPUS_DRAW_H
#include "../../../packages/simulation/bigo_run.h"
void bigo_campus_draw_map(const BigoRun *r, const BigoCity *c);                                /* where it is */
int  bigo_campus_panel_key(const BigoRun *r, float x, float y);                    /* the storey under that point: '1' .. '9', 0 none */
void bigo_campus_draw_panel(const BigoRun *r, unsigned now_ms);
const char *bigo_campus_prompt(const BigoRun *r, const ServerState *s, unsigned now_ms);
void bigo_campus_draw_counter(const BigoRun *r, float y, unsigned now_ms);
#endif

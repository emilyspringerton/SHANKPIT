/* bigo_office_draw.h -- draws the people of the office you are near (bigo_office.h). (ex, ey, ez): the eye */
#ifndef SHANKPIT_BIGO_OFFICE_DRAW_H
#define SHANKPIT_BIGO_OFFICE_DRAW_H
#include "../../../packages/simulation/bigo_run.h"
void bigo_office_bubble(float x, float y, float z, float ex, float ez, unsigned now_ms, float a);      /* three dots: they talk */
void bigo_campus_folk_draw(const BigoRun *r, float ex, float ey, float ez, unsigned now_ms);            /* bigo_campus_draw.c: the university's */
void bigo_office_draw(const BigoRun *r, float ex, float ey, float ez, unsigned now_ms);
#endif

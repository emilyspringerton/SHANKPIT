/* bigo_cozy_host.h -- what bigo_cozy.c and bigo_cozy_folk.c have of each other. Nobody else needs it. */
#ifndef SHANKPIT_BIGO_COZY_HOST_H
#define SHANKPIT_BIGO_COZY_HOST_H
#include "bigo_run.h"
/* bigo_cozy.c */
void  bigo_cozy_says(BigoCozy *c, int who, const char *t, unsigned now);
void  bigo_cozy_come_by(BigoCozy *c, int g, int n, int fine, unsigned now);
void  bigo_cozy_take(BigoCozy *c, int g, int n);
void  bigo_cozy_spend(BigoCozy *c, unsigned id);                                    /* what has that number has given what it had for today */
float bigo_cozy_floor(const BigoCity *city, const BigoIsle *q, float x, float z);
/* bigo_town_run.c */
void  bigo_town_run_start(BigoRun *r, const BigoCity *city, unsigned fresh);          /* after the save is read: a new town if there is none */
void  bigo_town_run_tick(BigoRun *r, ServerState *s, BigoCity *city, unsigned now, float dt);
void  bigo_town_run_talk(BigoRun *r, int i, unsigned now);
void  bigo_town_run_give(BigoRun *r, int i, unsigned now);
int   bigo_town_run_wants(const BigoCozy *c, int i);                                  /* the good they would like, if you have it; -1 */
int   bigo_town_of_good(int good);                                                    /* which of the town's goods that is, -1 none */
float bigo_town_run_floor(const BigoCity *city, const BigoIsle *q, float x, float z);
/* bigo_cozy_folk.c */
void  bigo_cozy_minds_fresh(BigoRun *r);
void  bigo_cozy_minds_tick(BigoRun *r, const BigoCity *city, const PlayerState *you, int minute, float dt, unsigned now);
void  bigo_cozy_minds_dawn(BigoRun *r, unsigned now);
void  bigo_cozy_minds_met(BigoRun *r, int i, unsigned now);
int   bigo_cozy_minds_talk(BigoRun *r, int i, unsigned now);
void  bigo_cozy_minds_gave(BigoRun *r, int i, int g, int n, unsigned now);
void  bigo_cozy_you_did(BigoRun *r, const PlayerState *you, int verb, int what, int n, unsigned now);
int   bigo_cozy_minds_save(const BigoCozy *c, char *out, int size);
int   bigo_cozy_minds_load(BigoCozy *c, const char *line);
#endif

/* cozy_music.h -- COZYTOWN's soundtrack, played. The seven pieces, who plays them and how every instrument sounds are PARENA's (stdlib/shankpit/cozy_music.prn,
 * media/acoustic.prn, media/synth.prn; scripts/gen_cozy_music.sh makes cozy_music_rules.c). This reads the scores, keeps the voices' state and adds them up.
 * There are no recordings. One piece at a time; no SDL, no clock and no memory of its own asked for, so that a test, the game and the renderer play the same. */
#ifndef SHANKPIT_COZY_MUSIC_H
#define SHANKPIT_COZY_MUSIC_H
enum { COZY_PIECES = 7 };
const char *cozy_music_title(int piece);              /* 1..7 */
int  cozy_music_start(int piece, int rate);           /* from its first bar; 1: it plays. 22050 in the game, 48000 on a record */
int  cozy_music_render(float *lr, int frames);        /* stereo, added up and limited; how many there were: fewer when it is over, 0 after that */
void cozy_music_fade(float seconds);                  /* out, and then it is over */
int  cozy_music_piece(void);                          /* what plays, 0 nothing */
float cozy_music_seconds(void);                       /* how long it is, with its last ring */
float cozy_music_at(void);                            /* and how far in */
/* what stands in the score: the test and the renderer want to know. chair 0 the tune, 1 the second voice, 2 and 3 accompany, 4 holds, 5 the bass, 6-8 the drums */
typedef struct { float t, dur, hit; unsigned char chair, who, key, drum; } CozyNote;
int  cozy_music_notes(const CozyNote **out);
int  cozy_music_wrong(int piece, char *say, int n);   /* bars that do not add up, sections of two lengths: how many, and the first in words */
/* which to play. hour 0..23; near: COZY_NEAR_*; first: your first day. after: what was played last (0 nothing): never the same one twice running */
enum { COZY_NEAR_NOTHING = 0, COZY_NEAR_GARDEN, COZY_NEAR_HOME, COZY_NEAR_WORK, COZY_NEAR_FRIENDS, COZY_NEAR_SEA, COZY_NEAR_TOWN };
int  cozy_music_wants(int hour, int near_, int first, int after);
/* the one who decides, once a frame: t_ms any clock. What to do: 0 as you were; -1 fade out what plays; 1..7 start that one */
typedef struct { int want, last; unsigned want_ms, start_ms, over_ms; int fading, begun; } CozyDj;
int  cozy_music_dj(CozyDj *d, int hour, int near_, int first, unsigned t_ms);
int  cozy_music_volume(void);                         /* 0..100, when nobody has said */
#endif

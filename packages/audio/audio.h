#ifndef AUDIO_H
#define AUDIO_H
#include <stdint.h>

/* Spatial audio engine for SHANKPIT.
 *
 * All sounds are synthesized at init time as PCM wavetables — no external
 * files needed.  Weapon sounds use MIDI drum & bass archetypes:
 *   knife/katana  = metallic hi-hat
 *   magnum        = 808 kick (low sweep)
 *   AR            = tight hi-hat burst
 *   shotgun       = layered kick + noise
 *   sniper        = sub-bass boom
 *
 * Footsteps cycle through a C-major pentatonic scale (C4 D4 E4 G4 A4).
 *
 * Spatial panning: listener position + yaw → left/right gain via sin(rel_angle).
 * Distance attenuation: soft rolloff, ~full volume inside 80 units.
 */

void audio_init(void);
void audio_shutdown(void);
/* Watching a recorded run. hold: everything stops where it is, music and all, and goes on from there. mute: it runs, unheard.
 * hush: what is started now makes no sound (a jump puts the holes back in the walls) */
void audio_hold(int on);
void audio_mute(int on);
void audio_hush(int on);

/* Play a weapon fire sound at world position (sx,sy,sz).
 * lx,ly,lz = listener world position; lyaw = listener yaw in radians. */
void audio_play_weapon(int weapon_idx,
                       float sx, float sy, float sz,
                       float lx, float ly, float lz,
                       float lyaw);

void audio_play_arrow(float sx, float sy, float sz, float lx, float ly, float lz, float lyaw);   /* an arrow ends in a wall */
/* the sword (sword_client.h): 0 a swing, 1 a cut, 2 guarded, 3 parried, 4 a wall, 5 on the beat, 6 a guard breaks */
void audio_play_sword(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw);
/* A car blowing up (BIG_O), same listener conventions as audio_play_weapon. */
void audio_play_explosion(float sx, float sy, float sz,
                          float lx, float ly, float lz, float lyaw);

/* BIG RIG (BIG_O's boss): kind 0 a step, 1 a stomp, 2 his horn. Carries a long way */
/* THE DUCK (BIG_O's raid boss): 0 the quack, 1 drawing breath for it, 2 an egg cracks, 3 something hatches, 4 the yank, 5 the smoke, 6 a legendary katana is yours, 7 a baby dragon spits */
void audio_play_duck(int kind, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw);
/* a robot dog: 0 a bark, 1 a deeper one, 2 a yelp, 3 a forefoot, 4 it leaps, 5 its jaws, 6 a hind foot, 7 it goes to pieces */
/* behind cover, and over it (cover.h): 0 your back hits it, 1 off it, 2 over it, 3 a hand on a ledge and up */
/* The Men's radio: somebody says something in it. what: which of his words, for the voice */
void audio_play_radio(int what, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw);
/* 0 a grenade on the street, 1 its pin, 2 a round on their shield, 3 the shield in pieces */
void audio_play_squad(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw);
/* The Men's helicopter: 0 a blade going round, 1 a missile is meant for you, 2 the alarm in it as it falls */
void audio_play_heli(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw);
/* a raptor: 0 the call, 1 an answer, 2 a snarl, 3 hurt, 4 the leap, 5 the teeth, 6 a foot, 7 the end of it */
void audio_play_shark(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw);      /* a tigershark: 0 its voice, 1 hurt, 2 its jaws, 3 claws, 4 a foot, 5 the kick comes down, 6 the end of it, 7 it goes under */
void audio_play_raptor(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw);
void audio_play_skate(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw);      /* a skateboard: 0 wheels on stone, 1 on earth, 2 trucks along an edge (these three over and over, each half over the last), 3 a foot, 4 the tail, 5 down again, 6 it goes round, 7 steel on an edge */
void audio_play_cover(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw);
void audio_play_barista(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw);      /* 0 grinder 1 pump 2 steam 3 china 4 the filter 5 a chirp 6 servos 7 a blow 8 milk */
void audio_play_hound(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw);
void audio_play_taxi(int kind, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw);
void audio_play_water(int kind, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw);      /* 0 a big splash, 1 a small one, 2 a stroke, 3 a wave on the beach, 4 a stroke under water */
void audio_play_ship(int kind, float gain, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw);      /* 0 a big ship's horn, 1 a small one's, 2 a bell, 3 a hull that groans */
void audio_play_rig(int kind, float sx, float sy, float sz, float lx, float ly, float lz, float lyaw);

/* Play a melodic footstep note at the given world position.
 * step_index cycles through the pentatonic scale. */
void audio_play_footstep(float sx, float sy, float sz,
                         float lx, float ly, float lz,
                         float lyaw, int step_index);

/* Shield sounds, synthesized in the same bank (cards #539-541): kind 0 = shield hit zap, 1 = shield break
 * (snare + crash cymbal), 2 = shield pack pickup chime. Same listener conventions as
 * audio_play_weapon. */
void audio_play_shield(int kind, float sx, float sy, float sz,
                       float lx, float ly, float lz, float lyaw);

/* A shield regen tick, pitched by its ramp step: 0 is the first tick (worth 1 point), 9 the tenth and
 * every later one (10 apiece). One short, quiet blip per second while a broken shield comes back; the
 * pitch climbs with the ramp so recovery is heard as getting stronger, and the amplitude does not, so
 * nineteen seconds of ticks never get louder than the fight. */
void audio_play_shield_regen(int step, float sx, float sy, float sz,
                             float lx, float ly, float lz, float lyaw);

/* The frequency of ramp step `step` (0..9, clamped): 1320 Hz rising 60 Hz per tick to 1860 Hz. The
 * bank is synthesized from this one function, so a preview rendered offline is the same tone the
 * engine plays. */
int audio_shield_regen_step_hz(int step);

/* The civic boss's verdict (SHANKPIT's AI_ROLE_MAGISTRATE), synthesized into the same bank as every
 * other cue: kind 0 = the sentence being READ (a short wooden gavel rap, the telegraph's own sound),
 * kind 1 = the sentence SERVED (a heavy stamp plus a sub drop). Positioned exactly like a gunshot --
 * source at the bench, listener position + yaw -> the same sin(rel_angle) pan and 1/(1+dist^2/1e4)
 * attenuation every other sound in this engine uses, so walking down the gallery really does move the
 * verdict to one side of your head and fade it. */
void audio_play_magistrate(int kind, float sx, float sy, float sz,
                           float lx, float ly, float lz, float lyaw);

/* The wind bed (founder: "add basic wind sound effects for storms"). A looping, filtered noise buffer
 * mixed under every effect. gain/bright/pan are already-resolved 0..1 (pan -1..1) values from
 * PARENA's weather rules -- audio.c does the DSP, not the weather, so the storm that sounds like a gale
 * is the same storm that thins the ground fog. gain 0 fades it out; audio_init starts it still and
 * silent until a host calls this. Called every frame; targets are smoothed, so a jump in the sim cannot
 * click in the mix. */
void audio_set_wind(float gain, float bright, float pan);

/* Thunder. A strike is SEEN first and HEARD later: delay_ms is the travel time PARENA's weather rules
 * resolved from the strike's real distance, so the host needs no clock arithmetic of its own. The rumble
 * is held in a fixed four-deep queue that the AUDIO CALLBACK counts down in frames, so it starts on the
 * exact buffer its travel time expires in rather than on the next render frame. */
void audio_play_thunder(int delay_ms, float gain, float pan);

/* The one siren voice. kind is a SIREN_KIND_* from PARENA's siren rules (0 = silent), hz_milli the
 * frequency in millihertz those rules resolved for this frame, gain 0..1 and pan -1..1. A host with no
 * sirens never calls it and hears exactly what it heard before. */
void audio_set_siren(int kind, int hz_milli, float gain, float pan);
/* The vendor's jingle: playing = PARENA icecream-trigger, gain/pan resolved at the listener, and jingle
 * the truck's OWN melody (icecream-jingle-for-id) so two trucks on one street are two tunes to the ear
 * rather than one tune in two keys. Jingle 0 is the authored song. */
void audio_set_icecream(int playing, float gain, float pan, int jingle);
/* the chime a STOPPED vendor rings instead (the same rule inverted; never both at once) */
void audio_set_icecream_chime(int playing, float gain, float pan);

/* BEDROCK RACERS (packages/audio/engine_dsp.h): engine voices 0..3 (the client voices its own car and the nearest
 * rivals). hz_milli is the firing frequency, gain/bright/skid 0..1, pan -1..1, skid_hz the tyre band, limiter 1 =
 * the ignition cut. All resolved by PARENA rally_audio_rules.prn; this only renders them. gain 0 fades a voice out. */
void audio_set_engine(int voice, int hz_milli, float gain, float bright, float pan, float skid, int skid_hz, int limiter);
/* an exhaust pop / anti-lag crack on that voice (an upshift under load) */
void audio_engine_pop(int voice, float gain);
/* a queued tone (the start lights' pips, the finish chime): plays after the ones already queued */
void audio_play_tone(int hz, int ms, float gain);

/* NOCK master chain (2026-09-27): run a filter chain authored in IDUNA's NOCK "Sounds" tab over
 * the whole engine mix. audio_init() loads SHANKPIT_SOUND_CHAIN=<name> automatically from
 * SHANKPIT_SOUND_CHAIN_URL (default https://okemily.com/api/v1/nock-sound-filters). Returns 1
 * if the chain was fetched and is now live; passing NULL removes the chain. See audio_chain.h. */
int audio_set_master_chain(const char *name);

/* Spoken clips (MODE_TYLER VO, generated at build time -- see audio_wav.h). audio_clip_load decodes a
 * WAV once and caches it by path (returns a clip id, or -1). audio_clip_play starts it `seek_ms` in,
 * positioned like any other sound; clips use their own small voice pool so a footstep or gunshot can
 * never cut a line. audio_clip_stop_all cuts every playing clip (scene change / lost sync). */
int  audio_clip_load(const char *wav_path);
void audio_clip_play(int clip_id, unsigned int seek_ms,
                     float sx, float sy, float sz,
                     float lx, float ly, float lz, float lyaw);
/* The same, at another speed (MODE_TYLER's speed slider): mode 0 as recorded, 1 time-stretched (keep pitch), 2 resampled
 * (deeper when slower). speed in permille; seek_ms in the clip's own time. See clip_stretch.h. */
void audio_clip_play_ex(int clip_id, unsigned int seek_ms, int speed_permille, int mode,
                        float sx, float sy, float sz,
                        float lx, float ly, float lz, float lyaw);
void audio_clip_stop_all(void);

/* Music: one stereo stream (interleaved L R floats at `rate` Hz), mixed in with everything else; a new one replaces the one
 * playing. Copied, so the caller's buffer is free at once. Returns 0 if there is no audio device. Hamr World's bard songs
 * come through here: Android allows one audio device per app, and this mixer already holds it. */
int  audio_play_music_f32(const float *lr, int frames, int rate);
void audio_stop_music(void);
int  audio_music_playing(void);

/* The stream: stereo F32 blocks the caller keeps feeding while it plays (Hamr World's zone music), mixed with everything else.
 * push copies up to `frames` (returns how many fit, 0 = no device; 1.5 s fit); queued = frames not yet played (-1 = no device);
 * stop drops what is queued. */
int  audio_stream_push_f32(const float *lr, int frames, int rate);
int  audio_stream_queued(void);
void audio_stream_stop(void);

/* What a game at an arcade cabinet plays: stereo S16 at the mixer's own 22050 Hz, kept topped up by whoever runs the game. It is heard while
 * the world is held (audio_hold: the city stands still behind the machine) and then alone. open 1 before the first push, 0 when it is stepped
 * back from (what is queued is dropped); queued: frames not played yet, -1 without a device; push returns how many fitted. */
#define AUDIO_CABINET_RATE 22050
void audio_cabinet_open(int on);
int  audio_cabinet_queued(void);
int  audio_cabinet_push(const int16_t *lr, int frames);

#endif /* AUDIO_H */

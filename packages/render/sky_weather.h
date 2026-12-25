#ifndef SKY_WEATHER_H
#define SKY_WEATHER_H

/* sky_weather.h -- procedural sky + weather rendering. Ported in from BIG_O
 * (day/packages/common/bigo_sky.h) as part of the real engine merge: BIG_O's tech becomes
 * first-class SHANKPIT tech, not a separate app. Upgrades the old retro_sky.c (fixed fast orbit,
 * no weather, no config) with a real day/night clock + 4-state weather system (clear/overcast/
 * rain/storm), driving both the dome/cloud/precip visuals here and (via sky_weather_light_state
 * below, called from the real site that already runs retro_lighting_eval) the scene's own
 * ambient/sun/moon/fog lighting.
 *
 * GL 1.x immediate mode, no extra assets beyond a config file (assets/skybox/default.cfg) --
 * matches this repo's own "no shader/VBO pipeline pulled in" convention for apps/lobby's client.
 * Split into a real .c/.h pair (retro_sky.c's own convention) rather than kept header-only-inline
 * the way BIG_O had it, so it compiles as one real translation unit like every other file in this package.
 *
 * Driven by two numbers from the day/night clock: minute-of-day (0..1440, fractional ok) and
 * weather (0 CLEAR 1 OVERCAST 2 RAIN 3 STORM). Typical frame:
 *   sky_weather_update(&sky, minute, weather, now_ms);
 *   glClearColor(sky.clear[0], sky.clear[1], sky.clear[2], 1); glClear(...);
 *   ... set projection + camera view (gluLookAt) ...
 *   sky_weather_draw(&sky);                          // dome, sun/moon, stars, clouds
 *   sky_weather_fog_on(&sky);  ...draw the world...  sky_weather_fog_off();
 *   sky_weather_draw_precip(&sky, cam_x, cam_y, cam_z, now_ms);  // rain streaks + lightning bolt
 *   sky_weather_draw_grade(&sky, win_w, win_h);       // screen-space night tint + lightning flash
 * Sun path: rises east 06:00, zenith 12:00, sets west 18:00 (slightly tilted south); moon opposite. */

#include <SDL2/SDL_opengl.h>

#include "retro_lighting.h"
#include "sky_weather_cfg.h"

#define SKYW_STARS 320
#define SKYW_CLOUDS 44
#define SKYW_RAIN 700

typedef struct {
    int ready;
    SkyWeatherConfig cfg;
    float dark, grey, fogadd, tint[3], grey_tone[3];   /* smoothed profile values (eased toward cfg.weather[w]) */
    GLuint glow_tex, cloud_tex;
    float star[SKYW_STARS][4];     /* x y z dir, brightness */
    float cloud[SKYW_CLOUDS][4];   /* azimuth, elevation, size, appear-threshold */
    float cover, rain, storm;      /* smoothed 0..1 weather intensities */
    float minute;                  /* current minute-of-day */
    int weather;
    unsigned int last_ms;
    float flash, flash_dx, flash_dz;
    unsigned int next_bolt_ms, bolt_seed;
    float bolt_age;
    /* Thunder (2026-11-05): bolt_count increments once per strike so a host can edge-trigger exactly one
     * rumble per flash, and bolt_dist is how far away that strike actually was, in world units, which is
     * the whole of the sound's delay. The bolt is DRAWN 55 units out in the fog (a stylised strike on the
     * horizon); the physical distance is deliberately not the drawn one -- a bolt at 900 units would be
     * outside the fog entirely, and the sound is the part that has to be true. */
    float bolt_dist;               /* 150..1300 world units */
    unsigned int bolt_count;       /* strikes seen this session, monotone */
    /* derived each update */
    float sun[3], moon[3], sun_e;  /* sun direction, moon direction, sun elevation (-1..1) */
    float zen[3], hor[3], glow[3], glow_amt, light[3], clear[3], fog[3], fog_density, night;
    float storm_real;              /* the storm there is, whatever is drawn: what flies through it feels the same either way */
    /* legacy: for a machine that cannot keep up. Always clear: a plain sky, the sun, the moon and the stars; no clouds, no weather,
     * no lightning. The dome is a few triangles, coloured again only when the light has changed. */
    int legacy;
    float haze[4];                 /* legacy: the haze low in it, r g b and how much (the host's; 0: none), so nobody has to lay it over */
    /* world fog (see sky_weather_cfg.h's fog model): fog_density above is in sky units; these are the real,
     * world-space values the scene is fogged with. */
    float visibility;              /* meteorological visibility, world units */
    float fog_world_density;       /* GL_EXP2 density per world unit */
    float fog_wash;                /* 0..1: how much the sky itself is swallowed by fog */
} SkyWeather;

void sky_weather_init(SkyWeather *s);

/* Swap in a config (already sanitized or from sky_weather_cfg_defaults). The sky eases to the new
 * look rather than popping. */
void sky_weather_set_config(SkyWeather *s, const SkyWeatherConfig *c);
/* Load a skybox file on top of the current config. Returns keys applied, or -1 with `err` (config
 * left unchanged). */
int sky_weather_load_config(SkyWeather *s, const char *path, char *err, size_t errsz);

void sky_weather_set_legacy(SkyWeather *s, int on);
void sky_weather_update(SkyWeather *s, float minute, int weather, unsigned int now_ms);
void sky_weather_draw(SkyWeather *s);

/* Weather -> scene lighting (EMILY/BACKLOG.md SECTION 536 follow-up Sec.3.1, "continue full
 * game": named since 2026-09-22, never actually wired until now -- a storm darkened the sky dome
 * but not the walls). Call AFTER retro_lighting_eval has already filled *io for the current time/
 * preset; this adjusts it in place using SkyWeather's own already-smoothed cover/rain/storm/
 * fog_wash/visibility/fog[] fields rather than re-deriving a second, parallel set of weather
 * numbers. A no-op (every field of *io left exactly as retro_lighting_eval set it) when `s` is
 * NULL/not ready or the weather is fully clear (cover=rain=storm=0, fog_wash=0). Plain continuous
 * blend math, not PARENA: matches this exact file's own retro_lighting_eval_surface_rgb (the
 * SUN_SKY_FILL/MOON_SKY_FILL fill-light term) and sky_weather.c's own update/draw -- lighting/
 * atmosphere interpolation in this subsystem has always been host C, a discrete game-balance
 * decision this is not. */
void sky_weather_light_state(const SkyWeather *s, RetroLightingState *io);

/* Real world fog: GL_EXP2 in world units, coloured to match the sky, so everything drawn between
 * these two calls fades out by `visibility`. Also sets the gl_Fog state that GLSL shaders read
 * (SKYW_GLSL_FOG below); fog_off zeroes the density so those shaders stop fogging too. */
void sky_weather_fog_on(const SkyWeather *s);
void sky_weather_fog_off(void);

/* GLSL 1.20 fragment-shader helper: fraction of colour surviving the current gl_Fog (1 = unfogged).
 * Uses 1/gl_FragCoord.w (= eye depth under a perspective projection), the same distance GL's own
 * fixed-function fog uses, so shader-drawn meshes fade identically to the rest of the world. */
#define SKYW_GLSL_FOG \
    "float skyw_fog() { float d = gl_Fog.density / gl_FragCoord.w; return clamp(exp(-d * d), 0.0, 1.0); }\n"


/* Rain streaks around the camera (world space) and the storm's lightning bolt. Call after the
 * world, before the HUD. */
void sky_weather_draw_precip(SkyWeather *s, float cx, float cy, float cz, unsigned int now_ms);

/* Screen-space grading: blue night tint, storm gloom, lightning flash. Draws in ortho over the
 * scene; HUD comes after. */
void sky_weather_draw_grade(const SkyWeather *s, int win_w, int win_h);

#endif

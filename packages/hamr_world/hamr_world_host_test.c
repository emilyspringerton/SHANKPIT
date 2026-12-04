/* hamr_world_host_test.c -- the OG lobby's Hamr World host (apps/lobby/src/hamr_world_host.c), end to end, with no display:
 * SDL's offscreen video driver + GL (EGL), real SDL events in, glReadPixels out.
 *
 *   make test-hamr-world        (SDL_VIDEODRIVER=offscreen; needs SDL2 + a GL/EGL driver, e.g. Mesa's software one)
 *
 * Checks: the picture on the window is the game's framebuffer, pixel for pixel (1280x720 = 2x the 640x360 picture); a click on
 * PLAY starts the run; holding W walks; a bard song reaches the audio device; the zone music streams (own device or the lobby mixer's stream); Esc in a run stays in the game; F10 leaves; the key map and the Meadow seed match the
 * page's. With an argument, writes the last window picture there as a PPM. */
#include "../../apps/lobby/src/hamr_world_host.h"

#include <SDL2/SDL_opengl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern uint8_t parena_mem[];
int sp_fb_addr(void);
int sp_phase(void);
int sp_menu_open(void);
float sp_hero_x(void);
float sp_hero_z(void);
void sp_song_render(int s);
int  sp_song_frames(void);

static int pass, fail;
static int sink_frames, sink_rate, stopped; static float sink_first;
static int fake_sink(const float *lr, int frames, int rate) { sink_frames = frames; sink_rate = rate; sink_first = lr[0]; return 1; }
static void fake_stop(void) { stopped++; }
/* the lobby mixer's stream, faked: it takes everything and plays nothing until the test says */
static long mus_pushed; static int mus_rate, mus_stops, mus_queued; static double mus_energy;
static int fake_push(const float *lr, int frames, int rate) {
    mus_pushed += frames; mus_rate = rate; mus_queued += frames;
    for (int i = 0; i < frames * 2; i++) mus_energy += (double)lr[i] * lr[i];
    return frames;
}
static int fake_queued(void) { return mus_queued; }
static void fake_mus_stop(void) { mus_stops++; }
int sp_song_addr(void);
#define CHECK(c, ...) do { if (c) { pass++; printf("PASS: "); } else { fail++; printf("FAIL: "); } printf(__VA_ARGS__); printf("\n"); } while (0)

static SDL_Window *win;
static int W = 1280, H = 720, running = 1;

static int frames(int n) {
    int stay = 1;
    for (int i = 0; i < n && stay; i++) { stay = hamr_world_frame(win, &W, &H, &running); SDL_Delay(16); }
    return stay;
}
static void push_key(SDL_Keycode k, int down) {
    SDL_Event e; memset(&e, 0, sizeof e);
    e.type = down ? SDL_KEYDOWN : SDL_KEYUP; e.key.state = down ? SDL_PRESSED : SDL_RELEASED; e.key.keysym.sym = k;
    SDL_PushEvent(&e);
}
static void push_click(int x, int y, int down) {
    SDL_Event e; memset(&e, 0, sizeof e);
    e.type = down ? SDL_MOUSEBUTTONDOWN : SDL_MOUSEBUTTONUP; e.button.button = SDL_BUTTON_LEFT; e.button.x = x; e.button.y = y;
    e.button.state = down ? SDL_PRESSED : SDL_RELEASED;
    SDL_PushEvent(&e);
}
/* the window (bottom-up GL rows) against the game's framebuffer, each game pixel 2x2 on the window */
static int picture_matches(uint8_t *px) {
    glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px);
    const uint8_t *fb = parena_mem + sp_fb_addr();
    int bad = 0;
    for (int y = 0; y < H && bad < 10; y++)
        for (int x = 0; x < W; x++) {
            const uint8_t *g = px + ((size_t)(H - 1 - y) * W + x) * 4, *f = fb + ((size_t)(y / 2) * 640 + x / 2) * 4;
            if (g[0] != f[0] || g[1] != f[1] || g[2] != f[2]) { if (++bad <= 3) printf("  (%d,%d) window %02x%02x%02x game %02x%02x%02x\n", x, y, g[0], g[1], g[2], f[0], f[1], f[2]); }
        }
    return bad == 0;
}



int main(int argc, char **argv) {
    CHECK(hamr_world_keycode(SDLK_w) == 87 && hamr_world_keycode(SDLK_RETURN) == 13 && hamr_world_keycode(SDLK_UP) == 38 &&
          hamr_world_keycode(SDLK_SLASH) == 191 && hamr_world_keycode(SDLK_5) == 53, "SDL keys map to the page's keyCodes");
    CHECK(hamr_world_seed("meadow") == 226223394, "the offline Meadow seed is the page's (surv-hash \"meadow\" = %d)", hamr_world_seed("meadow"));
    CHECK(hamr_world_available(), "Hamr World is linked in (HAMR_WORLD_NATIVE)");

    SDL_SetHint(SDL_HINT_VIDEODRIVER, "offscreen");
    SDL_SetHint(SDL_HINT_AUDIODRIVER, "dummy");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) { printf("FAIL: SDL_Init: %s\n", SDL_GetError()); return 1; }
    win = SDL_CreateWindow("hamr world test", 0, 0, W, H, SDL_WINDOW_OPENGL);
    SDL_GLContext ctx = win ? SDL_GL_CreateContext(win) : NULL;
    if (!ctx) { printf("FAIL: no GL window: %s\n", SDL_GetError()); return 1; }
    printf("GL: %s\n", (const char *)glGetString(GL_RENDERER));
    uint8_t *px = malloc((size_t)W * H * 4);

    CHECK(hamr_world_start(), "starts");
    CHECK(frames(5) && sp_phase() == 0, "the title screen is up (phase %d)", sp_phase());
    CHECK(picture_matches(px), "the window shows the game's picture, pixel for pixel (title)");

    push_key(SDLK_m, 1); frames(1); push_key(SDLK_m, 0); frames(1);
    CHECK(sp_menu_open() == 1, "M opens the survival menu");
    push_key(SDLK_ESCAPE, 1); int menu_stay = frames(2); push_key(SDLK_ESCAPE, 0); frames(1);
    CHECK(menu_stay && sp_menu_open() == 0, "Esc closes the menu and keeps Hamr World running");

    push_click(640, 408, 1); frames(1); push_click(640, 408, 0);   /* PLAY: the picture's (320, 204) */
    frames(60);
    CHECK(sp_phase() == 1, "a click on PLAY starts the run (phase %d)", sp_phase());
    float x0 = sp_hero_x(), z0 = sp_hero_z();
    push_key(SDLK_w, 1); frames(60); push_key(SDLK_w, 0); frames(2);
    float moved = (sp_hero_x() - x0) * (sp_hero_x() - x0) + (sp_hero_z() - z0) * (sp_hero_z() - z0);
    CHECK(moved > 25.0f, "holding W walks (%.1f -> %.1f, %.1f -> %.1f)", x0, sp_hero_x(), z0, sp_hero_z());
    CHECK(picture_matches(px), "the window shows the game's picture, pixel for pixel (in the Meadow)");

    /* the bard's songs: one rendered by the game reaches an audio device (SDL's dummy driver here) on the next frame */
    sp_song_render(1);
    frames(1);
    int q = hamr_world_song_queued();
    long mf = hamr_world_music_frames();
    CHECK(q > 0 && mf > 0, "standalone: the zone music streams to the host's own audio device (%ld frames so far, %d bytes queued)", mf, q);
    frames(10);
    CHECK(hamr_world_music_frames() > mf, "...and keeps streaming, with the bard song (March, %d frames) mixed into it", sp_song_frames());
    /* in the lobby: the music goes to the lobby mixer's stream (Android has one audio device, and the lobby holds it) */
    hamr_world_set_music_sink(fake_push, fake_queued, fake_mus_stop);
    frames(1);
    CHECK(mus_pushed > 0 && mus_pushed <= 4096 && mus_rate == 22050 && mus_energy > 0.0,
          "with the lobby mixer as the sink, the music goes to its stream (%ld frames at %d Hz, not silent)", mus_pushed, mus_rate);
    long before = mus_pushed;
    frames(5);
    CHECK(mus_pushed == before, "it stops feeding once ~0.12 s is queued (%ld frames, the fake plays nothing)", mus_pushed);
    mus_queued = 0; frames(1);
    CHECK(mus_pushed > before, "and tops it up as it plays (%ld frames)", mus_pushed);
    /* in the lobby: the song goes to the lobby's mixer instead (Android has one audio device, and the lobby holds it) */
    hamr_world_set_song_sink(fake_sink, fake_stop);
    sp_song_render(5);
    frames(1);
    CHECK(hamr_world_songs_sunk() == 1 && sink_frames == sp_song_frames() && sink_rate == 22050 && sink_first == ((const float *)(parena_mem + sp_song_addr()))[0],
          "with the lobby's mixer as the sink, the next song (Lullaby, %d frames at %d Hz) goes there", sink_frames, sink_rate);

    push_key(SDLK_ESCAPE, 1); int stay = frames(3); push_key(SDLK_ESCAPE, 0); frames(2);
    CHECK(stay, "Esc in a run is the game's, not a way out");
    push_key(SDLK_F10, 1);
    CHECK(!frames(3) && running, "F10 leaves Hamr World (back to the lobby), without quitting");
    CHECK(stopped >= 1, "and leaving stops the song in the lobby's mixer");
    CHECK(mus_stops >= 1, "and the zone music");

    if (argc > 1) {
        FILE *f = fopen(argv[1], "wb");
        if (f) {
            fprintf(f, "P6\n%d %d\n255\n", W, H);
            for (int y = H - 1; y >= 0; y--) for (int x = 0; x < W; x++) fwrite(px + ((size_t)y * W + x) * 4, 1, 3, f);
            fclose(f);
        }
    }
    printf("\n%d passed, %d failed\n", pass, fail);
    return fail != 0;
}

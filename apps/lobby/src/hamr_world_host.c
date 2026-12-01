/* hamr_world_host.c -- see hamr_world_host.h. */
#include "hamr_world_host.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

int hamr_world_keycode(SDL_Keycode k) {
    if (k >= SDLK_a && k <= SDLK_z) return 'A' + (int)(k - SDLK_a);
    if (k >= SDLK_0 && k <= SDLK_9) return '0' + (int)(k - SDLK_0);
    if (k >= SDLK_F1 && k <= SDLK_F12) return 112 + (int)(k - SDLK_F1);
    switch (k) {
        case SDLK_RETURN: case SDLK_KP_ENTER: return 13;
        case SDLK_ESCAPE: return 27;
        case SDLK_SPACE: return 32;
        case SDLK_TAB: return 9;
        case SDLK_BACKSPACE: return 8;
        case SDLK_LEFT: return 37;
        case SDLK_UP: return 38;
        case SDLK_RIGHT: return 39;
        case SDLK_DOWN: return 40;
        case SDLK_LSHIFT: case SDLK_RSHIFT: return 16;
        case SDLK_LCTRL: case SDLK_RCTRL: return 17;
        case SDLK_LALT: case SDLK_RALT: return 18;
        case SDLK_SLASH: return 191;
        case SDLK_MINUS: return 189;
        case SDLK_EQUALS: return 187;
        case SDLK_COMMA: return 188;
        case SDLK_PERIOD: return 190;
        default: return 0;
    }
}

/* nk_host_survival.prn surv-hash: h = |imul(imul(h, 33) + c, 1)|, from 5381 */
int hamr_world_seed(const char *s) {
    int64_t h = 5381;
    for (; *s; s++) {
        int32_t m = (int32_t)((uint32_t)(int32_t)h * 33u);
        int32_t t = (int32_t)(uint32_t)((int64_t)m + (unsigned char)*s);
        h = t < 0 ? -(int64_t)t : t;
    }
    return h < 1 ? 1 : (int)h;
}

#ifndef HAMR_WORLD_NATIVE

int hamr_world_available(void) { return 0; }
int hamr_world_start(void) { return 0; }
int hamr_world_song_queued(void) { return -1; }
int hamr_world_songs_sunk(void) { return 0; }
void hamr_world_set_song_sink(int (*play)(const float *, int, int), void (*stop)(void)) { (void)play; (void)stop; }
void hamr_world_set_music_sink(int (*push)(const float *, int, int), int (*queued)(void), void (*stop)(void)) { (void)push; (void)queued; (void)stop; }
long hamr_world_music_frames(void) { return 0; }
int hamr_world_frame(SDL_Window *win, int *win_w, int *win_h, int *running) {
    (void)win; (void)win_w; (void)win_h; (void)running;
    return 0;
}

#else

#include <SDL2/SDL_opengl.h>

/* the game: PARENA stdlib/shankpit460 + stdlib/shankpit_survival, native (packages/hamr_world/) */
extern uint8_t parena_mem[];
void sp_init(void);
void sp_frame(double now);
void sp_key(int id, int down);
void sp_blur(void);
void sp_mouse(float dx, float dy);
void sp_pointer(int x, int y);
void sp_button(int b, int down);
void sp_wheel(int dir);
void sp_zoom(int dir);
void sp_click(int x, int y);
void sp_rclick(int x, int y);
void sp_pad(int slot, float lx, float ly, float rx, float ry, float lt, float rt, int buttons);
void sp_lock(int on);
int  sp_phase(void);
int  sp_third_person(void);
int  sp_menu_open(void);
int  sp_fb_addr(void);
int  sp_fb_w(void);
int  sp_fb_h(void);
void sp_zone(int seed, int side, int biome);
int  sp_song_seq(void);
int  sp_song_addr(void);
int  sp_song_frames(void);
int  sp_song_rate(void);
int  sp_music_render(int frames);
int  sp_music_addr(void);
int  sp_music_rate(void);

static int hw_inited, hw_tex_ok;
static GLuint hw_tex;
static int hw_rx, hw_ry, hw_rw = 1, hw_rh = 1;          /* where the picture sits in the window (letterboxed) */
static int hw_btn_down[3];
static int hw_drag_x, hw_drag_y, hw_drag_moved;          /* a press in third person or a menu: a click unless it moved */
/* touch: the left 40% is the move stick, the right is look; a short tap is a click on the picture */
static SDL_FingerID hw_stick_id = -1, hw_look_id = -1;
static float hw_stick_x, hw_stick_y, hw_lx, hw_ly, hw_look_x, hw_look_y, hw_tap_x, hw_tap_y;
static Uint32 hw_tap_t;

int hamr_world_available(void) { return 1; }

/* the bard's songs: the game renders each one into its own memory (PARENA stdlib/shankpit_survival/sv_song.prn, stereo F32) and bumps
 * sp_song_seq(); this hands the new one on, cutting off the one before (the page does the same with WebAudio, nk_host_survival.prn
 * surv-song-sync!). In the lobby it goes to the lobby's mixer (the sink; Android has one audio device and the lobby holds it), else
 * to an SDL device of its own (mixed into the zone music there, hw_music_sync). No audio at all: no sound, nothing else changes. */
static SDL_AudioDeviceID hw_audio;
static int hw_song_seen, hw_audio_tried, hw_sunk;
static int (*hw_sink_play)(const float *, int, int);
static void (*hw_sink_stop)(void);
void hamr_world_set_song_sink(int (*play)(const float *, int, int), void (*stop)(void)) { hw_sink_play = play; hw_sink_stop = stop; }
int hamr_world_songs_sunk(void) { return hw_sunk; }
static int hw_song_off, hw_song_left;       /* standalone: the song still to mix into the music, from frame hw_song_off */
static void hw_open_audio(void) {
    if (hw_audio || hw_audio_tried) return;
    hw_audio_tried = 1;
    if (SDL_WasInit(SDL_INIT_AUDIO) || SDL_InitSubSystem(SDL_INIT_AUDIO) == 0) {
        SDL_AudioSpec want, got;
        memset(&want, 0, sizeof want);
        want.freq = sp_song_rate(); want.format = AUDIO_F32SYS; want.channels = 2; want.samples = 1024;
        hw_audio = SDL_OpenAudioDevice(NULL, 0, &want, &got, 0);
    }
    if (!hw_audio) SDL_Log("SURVIVAL: no audio device (%s); no music, no bard songs", SDL_GetError());
}
static void hw_song_sync(void) {
    int seq = sp_song_seq();
    if (seq == hw_song_seen) return;
    hw_song_seen = seq;
    if (hw_sink_play) {
        if (hw_sink_play((const float *)(parena_mem + sp_song_addr()), sp_song_frames(), sp_song_rate())) { hw_sunk++; return; }
        SDL_Log("SURVIVAL: the lobby's mixer has no audio device; the bard's song is silent");
        return;
    }
    hw_open_audio();
    if (!hw_audio) return;
    /* the host's own device carries the music too: the song is mixed into the music's next blocks (hw_music_sync) */
    hw_song_off = 0;
    hw_song_left = sp_song_frames();
}
/* the zone music: kept ~0.12 s ahead (blocks of 1024 frames), to the lobby mixer's stream or the host's own device */
#define HW_MUS_BLOCK 1024
#define HW_MUS_AHEAD 2700
static int (*hw_mus_push)(const float *, int, int);
static int (*hw_mus_queued)(void);
static void (*hw_mus_stop)(void);
static long hw_mus_frames;
static float hw_mus_buf[HW_MUS_BLOCK * 2];
void hamr_world_set_music_sink(int (*push)(const float *, int, int), int (*queued)(void), void (*stop)(void)) {
    hw_mus_push = push; hw_mus_queued = queued; hw_mus_stop = stop;
}
long hamr_world_music_frames(void) { return hw_mus_frames; }
static int hw_music_queued(void) {
    if (hw_mus_push) return hw_mus_queued ? hw_mus_queued() : -1;
    return hw_audio ? (int)(SDL_GetQueuedAudioSize(hw_audio) / 8u) : -1;
}
static void hw_music_sync(void) {
    if (!hw_mus_push) hw_open_audio();
    for (int k = 0; k < 4; k++) {
        int q = hw_music_queued();
        if (q < 0 || q >= HW_MUS_AHEAD) return;
        int n = sp_music_render(HW_MUS_BLOCK);
        memcpy(hw_mus_buf, parena_mem + sp_music_addr(), (size_t)n * 8u);
        if (hw_mus_push) {
            if (hw_mus_push(hw_mus_buf, n, sp_music_rate()) <= 0) return;
        } else {
            const float *song = (const float *)(parena_mem + sp_song_addr());
            int m = hw_song_left < n ? hw_song_left : n;
            for (int i = 0; i < m * 2; i++) hw_mus_buf[i] += song[hw_song_off * 2 + i] * 0.8f;
            hw_song_off += m; hw_song_left -= m;
            SDL_QueueAudio(hw_audio, hw_mus_buf, (Uint32)n * 8u);
            SDL_PauseAudioDevice(hw_audio, 0);
        }
        hw_mus_frames += n;
    }
}
/* for the test: the bytes queued and whether a device opened */
int hamr_world_song_queued(void) { return hw_audio ? (int)SDL_GetQueuedAudioSize(hw_audio) : -1; }

int hamr_world_start(void) {
    if (!hw_inited) {
        sp_init();
        sp_zone(hamr_world_seed("meadow"), 0, 1);   /* offline: the page's Meadow (nk_host_survival.prn surv-on-instance) */
        hw_inited = 1;
        SDL_Log("SURVIVAL: Hamr World (PARENA, native), offline Meadow");
    }
    hw_stick_id = hw_look_id = -1;
    hw_lx = hw_ly = 0.0f;
    memset(hw_btn_down, 0, sizeof hw_btn_down);
    sp_lock(1);
    return 1;
}

static int hw_fb_x(int wx) { return (wx - hw_rx) * sp_fb_w() / hw_rw; }
static int hw_fb_y(int wy) { return (wy - hw_ry) * sp_fb_h() / hw_rh; }
static int hw_playing(void) { return sp_phase() == 1 && !sp_menu_open(); }
/* first person, playing: the mouse is grabbed and turns the view like the rest of SHANKPIT */
static int hw_wants_grab(void) { return hw_playing() && !sp_third_person(); }

static void hw_leave(void) {
    sp_blur();
    sp_pad(0, 0, 0, 0, 0, 0, 0, 0);
    for (int b = 0; b < 3; b++) if (hw_btn_down[b]) { sp_button(b, 0); hw_btn_down[b] = 0; }
    sp_lock(0);
    SDL_SetRelativeMouseMode(SDL_FALSE);
    if (hw_audio) SDL_ClearQueuedAudio(hw_audio);
    hw_song_left = 0;
    if (hw_sink_stop) hw_sink_stop();
    if (hw_mus_stop) hw_mus_stop();
}

static void hw_mouse_button(const SDL_MouseButtonEvent *b, int down) {
    int sb = b->button == SDL_BUTTON_RIGHT ? 2 : (b->button == SDL_BUTTON_LEFT ? 0 : -1);
    if (sb < 0) return;
    int fx = hw_fb_x(b->x), fy = hw_fb_y(b->y);
    if (hw_wants_grab()) {                               /* first person: fire / aim */
        sp_button(sb, down);
        hw_btn_down[sb] = down;
        return;
    }
    if (hw_playing()) {                                  /* third person: a drag orbits, a still press is a click (move / attack / order) */
        if (down) { hw_drag_x = b->x; hw_drag_y = b->y; hw_drag_moved = 0; hw_btn_down[sb] = 1; }
        else if (hw_btn_down[sb]) {
            hw_btn_down[sb] = 0;
            if (!hw_drag_moved) { if (sb == 2) sp_rclick(fx, fy); else sp_click(fx, fy); }
        }
        return;
    }
    /* the title, the end screen, the game's menu: the picture is a set of buttons */
    sp_pointer(fx, fy);
    if (sp_menu_open() && !down) sp_click(fx, fy);
    sp_button(sb, down);
    if (!down) sp_lock(1);
}

static void hw_finger(const SDL_TouchFingerEvent *f, int w, int h) {
    float x = f->x * (float)w, y = f->y * (float)h;
    float r = (float)(w < h ? w : h) * 0.12f;            /* stick radius */
    if (f->type == SDL_FINGERDOWN) {
        if (f->x < 0.4f && hw_stick_id < 0) { hw_stick_id = f->fingerId; hw_stick_x = x; hw_stick_y = y; }
        else if (hw_look_id < 0) { hw_look_id = f->fingerId; hw_look_x = hw_tap_x = x; hw_look_y = hw_tap_y = y; hw_tap_t = SDL_GetTicks(); }
    } else if (f->type == SDL_FINGERMOTION) {
        if (f->fingerId == hw_stick_id) {
            float dx = (x - hw_stick_x) / r, dy = (y - hw_stick_y) / r;
            hw_lx = dx < -1 ? -1 : dx > 1 ? 1 : dx;
            hw_ly = dy < -1 ? -1 : dy > 1 ? 1 : dy;
        } else if (f->fingerId == hw_look_id && hw_playing()) {
            float k = 1280.0f / (float)w * 2.5f;           /* screen px -> the game's mouse units (0.15 degrees each) */
            sp_mouse((x - hw_look_x) * k, (y - hw_look_y) * k);
            hw_look_x = x; hw_look_y = y;
        }
    } else {                                              /* SDL_FINGERUP */
        if (f->fingerId == hw_stick_id) { hw_stick_id = -1; hw_lx = hw_ly = 0.0f; }
        else if (f->fingerId == hw_look_id) {
            hw_look_id = -1;
            float moved = SDL_fabsf(x - hw_tap_x) + SDL_fabsf(y - hw_tap_y);
            if (moved < 12.0f && SDL_GetTicks() - hw_tap_t < 400) {
                int fx = hw_fb_x((int)x), fy = hw_fb_y((int)y);
                if (hw_playing()) sp_click(fx, fy);
                else { sp_pointer(fx, fy); sp_button(0, 1); sp_button(0, 0); if (sp_menu_open()) sp_click(fx, fy); sp_lock(1); }
            }
        }
    }
}

static void hw_draw(int w, int h) {
    int fw = sp_fb_w(), fh = sp_fb_h();
    /* letterbox: the 16:9 picture as large as the window allows */
    if (w * fh > h * fw) { hw_rh = h; hw_rw = h * fw / fh; } else { hw_rw = w; hw_rh = w * fh / fw; }
    if (hw_rw < 1) hw_rw = 1;
    if (hw_rh < 1) hw_rh = 1;
    hw_rx = (w - hw_rw) / 2; hw_ry = (h - hw_rh) / 2;

    glPushAttrib(GL_ALL_ATTRIB_BITS);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, w, h, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glViewport(0, 0, w, h);
    glClearColor(0, 0, 0, 1);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_DEPTH_TEST); glDisable(GL_LIGHTING); glDisable(GL_FOG); glDisable(GL_BLEND); glDisable(GL_CULL_FACE);
    glEnable(GL_TEXTURE_2D);
    if (!hw_tex_ok) {
        glGenTextures(1, &hw_tex);
        glBindTexture(GL_TEXTURE_2D, hw_tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, fw, fh, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
        hw_tex_ok = 1;
    }
    glBindTexture(GL_TEXTURE_2D, hw_tex);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, fw, fh, GL_RGBA, GL_UNSIGNED_BYTE, parena_mem + sp_fb_addr());
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_REPLACE);
    glColor4f(1, 1, 1, 1);
    glBegin(GL_QUADS);
    glTexCoord2f(0, 0); glVertex2i(hw_rx, hw_ry);
    glTexCoord2f(1, 0); glVertex2i(hw_rx + hw_rw, hw_ry);
    glTexCoord2f(1, 1); glVertex2i(hw_rx + hw_rw, hw_ry + hw_rh);
    glTexCoord2f(0, 1); glVertex2i(hw_rx, hw_ry + hw_rh);
    glEnd();
    glBindTexture(GL_TEXTURE_2D, 0);
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glPopAttrib();
}

int hamr_world_frame(SDL_Window *win, int *win_w, int *win_h, int *running) {
    SDL_Event e;
    int stay = 1;
    while (SDL_PollEvent(&e)) {
        switch (e.type) {
        case SDL_QUIT: *running = 0; stay = 0; break;
        case SDL_WINDOWEVENT:
            if (e.window.event == SDL_WINDOWEVENT_RESIZED || e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                *win_w = e.window.data1; *win_h = e.window.data2;
            } else if (e.window.event == SDL_WINDOWEVENT_FOCUS_LOST) {
                sp_blur();
            }
            break;
        case SDL_KEYDOWN: case SDL_KEYUP: {
            SDL_Keycode k = e.key.keysym.sym;
            int down = e.type == SDL_KEYDOWN;
            if (down && (k == SDLK_AC_BACK || k == SDLK_F10 || (k == SDLK_ESCAPE && sp_phase() == 0))) { stay = 0; break; }
            if (e.key.repeat) break;
            int code = hamr_world_keycode(k);
            if (code) sp_key(code, down);
            break;
        }
        case SDL_MOUSEMOTION:
            if (e.motion.which == SDL_TOUCH_MOUSEID) break;    /* touch is handled as fingers */
            if (hw_wants_grab()) sp_mouse((float)e.motion.xrel, (float)e.motion.yrel);
            else if (hw_playing() && (hw_btn_down[0] || hw_btn_down[2])) {
                if (abs(e.motion.x - hw_drag_x) + abs(e.motion.y - hw_drag_y) > 6) hw_drag_moved = 1;
                sp_mouse((float)e.motion.xrel, (float)e.motion.yrel);   /* third person: drag to orbit */
            } else sp_pointer(hw_fb_x(e.motion.x), hw_fb_y(e.motion.y));
            break;
        case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP:
            if (e.button.which == SDL_TOUCH_MOUSEID) break;
            hw_mouse_button(&e.button, e.type == SDL_MOUSEBUTTONDOWN);
            break;
        case SDL_MOUSEWHEEL:
            if (e.wheel.which == SDL_TOUCH_MOUSEID) break;
            if (e.wheel.y) sp_zoom(e.wheel.y > 0 ? 1 : -1);
            break;
        case SDL_FINGERDOWN: case SDL_FINGERMOTION: case SDL_FINGERUP:
            hw_finger(&e.tfinger, *win_w, *win_h);
            break;
        default: break;
        }
        if (!stay) break;
    }
    if (!stay) { hw_leave(); return 0; }
    SDL_bool grab = hw_wants_grab() ? SDL_TRUE : SDL_FALSE;
    if (SDL_GetRelativeMouseMode() != grab) SDL_SetRelativeMouseMode(grab);
    sp_pad(0, hw_lx, hw_ly, 0, 0, 0, 0, 0);
    sp_frame((double)SDL_GetPerformanceCounter() * 1000.0 / (double)SDL_GetPerformanceFrequency());
    hw_song_sync();
    hw_music_sync();
    hw_draw(*win_w, *win_h);
    SDL_GL_SwapWindow(win);
    return 1;
}

#endif /* HAMR_WORLD_NATIVE */

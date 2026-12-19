/* tyler_deck.c -- see tyler_deck.h. */
#include "tyler_deck.h"
#include "../../../packages/simulation/tyler_clock_mod.h"

#include <SDL2/SDL.h>
#include <SDL2/SDL_opengl.h>
#include <stdio.h>
#include <string.h>

void draw_string(const char *str, float x, float y, float size); /* main.c: the 5x7 turtle font */

static int g_speed = 1000;
static int g_keep_pitch = 1;
static int g_paused = 0;
static int g_active = 0;
static int g_action = 0;
static int g_started = 0;
static unsigned int g_last_real = 0;
static unsigned long long g_scene_micro = 0;   /* scene clock in micro-ms (ms * 1000) */
static int g_flash_btn = 0;
static unsigned int g_flash_ms = 0;

void tyler_deck_tick(unsigned int real_ms) {
    if (!g_started) { g_started = 1; g_last_real = real_ms; g_scene_micro = (unsigned long long)real_ms * 1000ull; g_speed = on_tyler_speed_default(); return; }
    int dt = (int)(real_ms - g_last_real);
    g_last_real = real_ms;
    g_scene_micro += (unsigned long long)on_tyler_clock_advance_micro(dt, g_speed, g_paused);
}

unsigned int tyler_deck_now(void) { return (unsigned int)(g_scene_micro / 1000ull); }
int tyler_deck_speed(void) { return g_speed; }
int tyler_deck_keep_pitch(void) { return g_keep_pitch; }
int tyler_deck_paused(void) { return g_paused; }
int tyler_deck_play_mode(void) { return on_tyler_play_rate(g_speed, g_keep_pitch); }
void tyler_deck_set_active(int active) { g_active = active != 0; }
int tyler_deck_active(void) { return g_active; }

static int press(int b) {
    if (b <= 0) return 0;
    g_flash_btn = b; g_flash_ms = SDL_GetTicks();
    switch (b) {
        case TYLER_DECK_PAUSE:  g_paused = !g_paused; break;
        case TYLER_DECK_SLOWER: g_speed = on_tyler_speed_nudge(g_speed, -1); break;
        case TYLER_DECK_FASTER: g_speed = on_tyler_speed_nudge(g_speed, 1); break;
        case TYLER_DECK_PITCH:  g_keep_pitch = !g_keep_pitch; break;
        default:                g_action = b; break;      /* restart / back / forward: the host's */
    }
    return b;
}

int tyler_deck_key(int k) {
    if (!g_active) return 0;
    switch (k) {
        case SDLK_LEFTBRACKET:  return press(TYLER_DECK_SLOWER);
        case SDLK_RIGHTBRACKET: return press(TYLER_DECK_FASTER);
        case SDLK_COMMA:        return press(TYLER_DECK_BACK);
        case SDLK_PERIOD:       return press(TYLER_DECK_FORWARD);
        case SDLK_SLASH:        return press(TYLER_DECK_PAUSE);
        case SDLK_QUOTE:        return press(TYLER_DECK_PITCH);
        case SDLK_HOME:         return press(TYLER_DECK_RESTART);
        default:                return 0;
    }
}

int tyler_deck_touch(int x, int y) {
    if (!g_active) return 0;
    return press(on_tyler_deck_button_at(x, y));
}

int tyler_deck_take_action(void) { int a = g_action; g_action = 0; return a; }

static void quad(float x0, float y0, float x1, float y1) {
    glBegin(GL_QUADS); glVertex2f(x0, y0); glVertex2f(x1, y0); glVertex2f(x1, y1); glVertex2f(x0, y1); glEnd();
}

void tyler_deck_draw(int beat, int beat_count) {
    if (!g_active) return;
    static const char *const label[8] = { "", "|<<", "<<", "||", ">>", "-", "+", "PITCH" };
    const float W = 1280.0f, H = 720.0f;
    int n = on_tyler_deck_button_count();
    float bw = on_tyler_deck_button_width() * W / 1000.0f, left = on_tyler_deck_left() * W / 1000.0f;
    float top = H - on_tyler_deck_row_top() * H / 1000.0f, bot = H - on_tyler_deck_row_bottom() * H / 1000.0f;
    unsigned int now = SDL_GetTicks();
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    for (int i = 0; i < n; i++) {
        int b = i + 1;
        float x0 = left + i * bw + 4.0f, x1 = left + (i + 1) * bw - 4.0f;
        int lit = (b == g_flash_btn && now - g_flash_ms < 180u) || (b == TYLER_DECK_PAUSE && g_paused) ||
                  (b == TYLER_DECK_PITCH && g_keep_pitch);
        if (lit) glColor4f(0.95f, 0.75f, 0.2f, 0.85f); else glColor4f(0.05f, 0.06f, 0.1f, 0.72f);
        quad(x0, bot, x1, top);
        glColor4f(0.95f, 0.75f, 0.2f, 0.9f);          /* thin rim, the deck's colour */
        quad(x0, bot, x1, bot + 2.0f); quad(x0, top - 2.0f, x1, top);
        const char *s = (b == TYLER_DECK_PAUSE && g_paused) ? ">" : label[b];
        float size = (b == TYLER_DECK_PITCH) ? 2.4f : 3.6f;
        float tw = (float)strlen(s) * size * 6.0f;
        if (lit) glColor3f(0.08f, 0.06f, 0.02f); else glColor3f(1.0f, 0.95f, 0.85f);
        draw_string(s, (x0 + x1) * 0.5f - tw * 0.5f, (top + bot) * 0.5f - size * 3.5f, size);
    }
    glDisable(GL_BLEND);
    char info[96];
    snprintf(info, sizeof info, "%d.%02dx   PITCH %s   BEAT %d/%d%s", g_speed / 1000, (g_speed % 1000) / 10,
             g_keep_pitch ? "KEPT" : "FREE", beat < 0 ? 0 : beat + 1, beat_count, g_paused ? "   PAUSED" : "");
    float size = 2.2f, tw = (float)strlen(info) * size * 6.0f;
    glColor3f(0.0f, 0.0f, 0.0f);
    draw_string(info, (W - tw) * 0.5f + 1.5f, bot - 22.0f - 1.5f, size);
    glColor3f(1.0f, 0.9f, 0.6f);
    draw_string(info, (W - tw) * 0.5f, bot - 22.0f, size);
}

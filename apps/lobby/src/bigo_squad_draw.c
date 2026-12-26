/* bigo_squad_draw.c -- see bigo_squad_draw.h. */
#include "bigo_squad_draw.h"
#include "ink_model.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>

int squad_nade_u(void); int squad_nade_fuse_ms(void); int squad_aim_ms(void); int squad_aim_lock_ms(void);   /* PARENA */

/* a ring closing on the place, and filling up as the fuse runs out */
static void mark(const BigoCity *c, const SquadNade *g, unsigned now_ms) {
    float x = g->on == 2 ? g->x : g->to_x, z = g->on == 2 ? g->z : g->to_z, y = g->on == 2 ? g->y : g->to_y, rad = (float)squad_nade_u(), left = (float)(int)(g->blow_ms - now_ms) / (float)squad_nade_fuse_ms();
    left = left < 0 ? 0 : left > 1 ? 1 : left; float u = 1.0f - left, blink = 0.7f + 0.3f * sinf((float)now_ms * (0.012f + 0.03f * u));
    const BigoCity *lie = c && c->built && fabsf(bigo_city_ground_y(c, x, z) - y) < 4.0f ? c : NULL;      /* on a roof or a car it lies flat */
    bigo_ground_band(lie, x, z, y, 0.0f, rad, 0.30f, 0.30f, 1.0f, 0.12f, 0.05f, (0.06f + 0.34f * u) * blink, (0.12f + 0.34f * u) * blink);
    bigo_ground_band(lie, x, z, y, rad - 0.35f, rad + 0.35f, 0.36f, 0.36f, 1.0f, 0.62f, 0.15f, 0.95f, 0.95f);
    bigo_ground_band(lie, x, z, y, rad * left, rad * left + 0.5f, 0.40f, 0.40f, 1.0f, 0.25f, 0.08f, 0.9f, 0.9f);
}
void bigo_squad_draw(const BigoRun *r, const ServerState *s, const BigoCity *c, unsigned now_ms) {
    const BigoSquad *q = &r->squad;
    for (int k = 0; k < SQUAD_NADES; k++) {
        const SquadNade *g = &q->nade[k]; if (!g->on) continue;
        float spin = g->on == 1 ? (float)(now_ms - g->thrown_ms) * 0.9f : (float)(g->bounces * 77), blink = ((now_ms / (g->blow_ms - now_ms < 700u ? 60u : 140u)) & 1u) ? 1.0f : 0.25f;
        ink_begin(INK_SHEET_GUN, 1.0f); glPushMatrix(); glTranslatef(g->x, g->y + 0.35f, g->z); glRotatef(spin, 0.6f, 0.2f, 0.7f);
        ink_light(1.0f); { const float body[3] = { 0.26f, 0.34f, 0.20f }, top[3] = { 0.55f, 0.56f, 0.58f }; const InkCells cc = { INK_CHECKER, INK_CHECKER, INK_CHECKER, INK_SMOOTH };
            glDepthMask(GL_FALSE); glColor3f(1.0f, 0.45f, 0.1f); ink_hull(1, 0.12f); ink_bar(1, 0, 0, -0.42f, 0.42f, 0.62f, 0.62f, 0.52f, 0.52f, 0, 0, 0.9f, cc, body); ink_hull(0, 0); glDepthMask(GL_TRUE);
            ink_bar(1, 0, 0, -0.42f, 0.42f, 0.62f, 0.62f, 0.52f, 0.52f, 0, 0, 0.9f, cc, body); ink_bar(1, 0, 0, 0.42f, 0.66f, 0.26f, 0.26f, 0.22f, 0.22f, 0, 0, 0.5f, cc, top); }
        ink_light(-1.0f); ink_box(0, 0.02f, 0.30f, 0.16f, 0.16f, 0.10f, INK_SMOOTH, blink, 0.10f * blink, 0.05f);
        glPopMatrix(); ink_end();
    }
    glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT | GL_LINE_BIT | GL_DEPTH_BUFFER_BIT | GL_COLOR_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); glDisable(GL_CULL_FACE);
    for (int k = 0; k < SQUAD_NADES; k++) if (q->nade[k].on) mark(c, &q->nade[k], now_ms);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    for (int k = 0; k < SQUAD_MAX; k++) {      /* the red light: thin while it looks for you, bright and still just before he fires along it */
        const SquadMan *m = &q->man[k]; if (!m->slot || !m->aim_ms) continue;
        const PlayerState *p = &s->players[m->slot]; int t = (int)(now_ms - m->aim_ms), lock = t > squad_aim_ms() - squad_aim_lock_ms();
        float ox = p->x, oy = p->y + (p->crouching ? 3.0f : 4.6f), oz = p->z, dx = m->aim_x - ox, dy = m->aim_y - oy, dz = m->aim_z - oz, l = sqrtf(dx * dx + dy * dy + dz * dz) + 0.001f, on = l + 6.0f, a = lock ? 0.95f : 0.30f + 0.35f * (float)t / (float)squad_aim_ms();
        glLineWidth(lock ? 4.0f : 2.0f); glBegin(GL_LINES); glColor4f(1.0f, 0.08f, 0.05f, a); glVertex3f(ox + dx / l * 2.0f, oy, oz + dz / l * 2.0f); glColor4f(1.0f, 0.10f, 0.05f, a * 0.8f); glVertex3f(ox + dx / l * on, oy + dy / l * on, oz + dz / l * on); glEnd();
        glPointSize(lock ? 9.0f : 6.0f); glBegin(GL_POINTS); glColor4f(1.0f, 0.2f, 0.1f, 1.0f); glVertex3f(m->aim_x, m->aim_y, m->aim_z); glEnd();
    }
    glPointSize(1.0f); glPopAttrib();
}

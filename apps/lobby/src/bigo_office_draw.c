/* bigo_office_draw.c -- the people of an office (bigo_office.h), and what hangs over whoever has the word. */
#include "bigo_office_draw.h"
#include "bigo_bodies.h"
#include "bigo_client.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>
#include <string.h>

/* three dots in a bubble: they talk. What about is between them. It looks at (ex, ez) */
void bigo_office_bubble(float x, float y, float z, float ex, float ez, unsigned now_ms, float a) {
    float yaw = atan2f(ex - x, ez - z) * 57.29578f, up = 0.12f * sinf((float)now_ms * 0.004f);
    glPushMatrix(); glTranslatef(x, y + up, z); glRotatef(yaw, 0, 1, 0); glScalef(0.6f, 0.6f, 0.6f);
    glColor4f(0.08f, 0.09f, 0.11f, 0.85f * a);
    glBegin(GL_TRIANGLE_FAN); glVertex3f(0, 0, 0); for (int k = 0; k <= 16; k++) { float t = (float)k * 0.3926991f; glVertex3f(cosf(t) * 1.22f, sinf(t) * 0.70f, 0); } glEnd();
    glBegin(GL_TRIANGLES); glVertex3f(-0.55f, -0.50f, 0); glVertex3f(-0.05f, -0.60f, 0); glVertex3f(-0.62f, -1.12f, 0); glEnd();
    for (int k = 0; k < 3; k++) {
        float hop = sinf((float)now_ms * 0.009f - (float)k * 0.9f); hop = hop > 0 ? hop * 0.16f : 0;
        glColor4f(1, 1, 1, a); glBegin(GL_TRIANGLE_FAN); glVertex3f(((float)k - 1.0f) * 0.58f, hop, 0.03f); for (int i = 0; i <= 8; i++) { float t = (float)i * 0.7853982f; glVertex3f(((float)k - 1.0f) * 0.58f + cosf(t) * 0.17f, hop + sinf(t) * 0.17f, 0.03f); } glEnd();
    }
    glPopMatrix();
}

void bigo_office_draw(const BigoRun *r, float ex, float ey, float ez, unsigned now_ms) {
    const BigoOfficeLife *o = &r->office; (void)ey;
    if (!o->on) return;
    for (int k = 0; k < o->n && k < BIGO_BODY_IDS - BIGO_BODY_FOLK; k++) {
        const BigoFolk *f = &o->folk[k]; if (f->state == FOLK_GONE) continue;
        float d = hypotf(f->wx - ex, f->wz - ez); if (d > 260.0f) continue;
        const OfficePlace *p = f->state == FOLK_DOES && f->place >= 0 ? &OFFICE_PLACE[f->place] : NULL; int doing = f->state == FOLK_DOES;
        BigoBodyPose q; memset(&q, 0, sizeof q);
        q.id = BIGO_BODY_FOLK + k; q.x = f->wx; q.y = f->wy; q.z = f->wz; q.now_ms = now_ms; q.scale = 1.0f; q.light = 1.0f; q.who = &f->look; q.turn = f->turn;
        q.sit = p && p->sit ? 1.0f : 0.0f; q.talk = f->speaks ? 1.0f : 0.0f; q.wave = f->waves ? 1.0f : 0.0f;
        q.type = doing && !f->speaks && !f->waves && !f->with && ((f->what == DO_WORK && (f->job == CITIZEN_JOB_DESK || f->job == CITIZEN_JOB_ASSISTANT || f->job == CITIZEN_JOB_RECEPTION || f->job == CITIZEN_JOB_CHIEF)) || f->what == DO_COPY || f->what == DO_COFFEE) ? (f->what == DO_WORK ? (sinf((float)now_ms * 0.0006f + (float)k * 2.1f) > -0.6f ? 1.0f : 0.35f) : 0.8f) : 0.0f;
        q.holds = f->state == FOLK_FIGHTS || (f->state == FOLK_HIDES && f->holds == 3) ? BIGO_HOLDS_PISTOL : doing && f->what == DO_CUP ? BIGO_HOLDS_CUP : f->state == FOLK_WALKS && f->holds == 1 ? BIGO_HOLDS_CUP : (f->holds == 2 && (f->state == FOLK_WALKS || f->what == DO_CHIEF)) ? BIGO_HOLDS_PAPERS : f->state == FOLK_WALKS && f->holds == 4 ? BIGO_HOLDS_CASE : doing && f->what == DO_COOLER ? BIGO_HOLDS_CUP : 0;
        q.attack = f->state == FOLK_FIGHTS && now_ms - o->shot_ms < 120u && fabsf(o->shot_x - f->wx) < 0.1f ? 1.0f : 0.0f;
        q.cower = f->state == FOLK_HIDES && f->holds != 3 ? 1.0f : 0.0f; q.dead = f->state == FOLK_DOWN;
        if (q.dead) { float u = (float)(now_ms - f->since_ms) / 450.0f; q.tumble = -86.0f * (u > 1 ? 1 : u); }
        glPushMatrix(); glTranslatef(f->wx, f->wy, f->wz); glRotatef(f->yaw, 0, 1, 0); bigo_body_draw(BIGO_BODY_CITIZEN, &q); glPopMatrix();
    }
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT | GL_CURRENT_BIT | GL_DEPTH_BUFFER_BIT);
    glDisable(GL_TEXTURE_2D); glDisable(GL_LIGHTING); glDisable(GL_CULL_FACE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
    for (int k = 0; k < o->n; k++) {
        const BigoFolk *f = &o->folk[k]; if (!f->speaks || f->state == FOLK_GONE || f->state == FOLK_DOWN) continue;
        float d = hypotf(f->wx - ex, f->wz - ez), a = d > 95.0f ? 0.0f : d > 70.0f ? (95.0f - d) / 25.0f : 1.0f; if (a <= 0) continue;
        int low = f->state == FOLK_DOES && f->place >= 0 && OFFICE_PLACE[f->place].sit; bigo_office_bubble(f->wx, f->wy + (low ? HUMANOID_SEAT + HUMANOID_MARK(7.4f) : HUMANOID_MARK(9.0f)), f->wz, ex, ez, now_ms, a);
    }
    glPopAttrib();
}

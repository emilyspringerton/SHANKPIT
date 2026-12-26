/* bigo_raptor_draw.c -- see bigo_raptor_draw.h.
 *
 * The founder's own model (velociraptor_rigged.glb, 2026-12-25), taken in by GOLDENBAND (`gbtool import --gltf --all-clips`): 29 bones, 368 faces in six
 * plain colours, thirteen clips. The simulation says which clip and how far into it; here the clip becomes a pose, one runs into the next, the
 * head turns to you, the tail swings against the turn (rig_model.h does the rest). */
#include "bigo_raptor_draw.h"
#include "rig_model.h"

#include <SDL2/SDL_opengl.h>
#include <math.h>

static const char *const NAME[RAPTOR_CLIPS] = { "idle_stand", "walk", "run", "hop", "jump", "climb", "sneak1", "sneak2", "attack1", "attack2", "attack3", "idle_check_behind", "death" };
static RigModel M;
static struct { int eye, neck1, neck2, head, jaw, tail[3], leg[6]; } K;

int bigo_raptors_ready(void) {
    if (M.tried) return M.ready;
    if (!rig_load(&M, "assets/goldenband/raptor/raptor", NAME, RAPTOR_CLIPS)) return 0;
    static const char *const LEG[6] = { "thigh_L", "shin_L", "foot_L", "thigh_R", "shin_R", "foot_R" }; static const char *const TAIL[3] = { "tail1", "tail2", "tail3" };
    K.eye = rig_ink(&M, "eye"); K.neck1 = rig_bone(&M, "neck1"); K.neck2 = rig_bone(&M, "neck2"); K.head = rig_bone(&M, "head"); K.jaw = rig_bone(&M, "jaw");
    for (int i = 0; i < 6; i++) K.leg[i] = rig_bone(&M, LEG[i]);
    for (int i = 0; i < 3; i++) K.tail[i] = rig_bone(&M, TAIL[i]);
    return 1;
}

static void one(const BigoRaptor *d, float far_m, unsigned now) {
    static RigPose p, b; const float S = bigo_raptor_scale(); int dead = d->state == BIGO_RAPTOR_DEAD; RigInk ink; rig_ink_plain(&ink);
    rig_sample(&M, d->clip, d->phase, &p);
    if (d->clip == RAPTOR_CLIP_RUN) for (int i = 0; i < 6; i++) rig_wider(&p, K.leg[i], i % 3 == 2 ? 1.0f + (d->swing - 1.0f) * 0.4f : d->swing);
    if (d->mix < 1.0f) { rig_sample(&M, d->was_clip, d->was_phase, &b); rig_mix(&M, &b, &p, d->mix * d->mix * (3.0f - 2.0f * d->mix)); p = b; }
    if (!dead) {
        float cry = d->call_ms && now - d->call_ms < 700u ? sinf((float)(now - d->call_ms) / 700.0f * 3.14159f) : 0.0f, up = d->nod * 0.33f + (d->clip == RAPTOR_CLIP_RUN ? 4.0f : 0.0f) + 13.0f * cry, sway = sinf((float)now * 0.0042f + (float)d->slot * 1.7f) * (d->v > 8.0f ? 4.0f : 9.0f);
        rig_turn(&p, K.neck1, d->look * 0.30f, up); rig_turn(&p, K.neck2, d->look * 0.30f, up); rig_turn(&p, K.head, d->look * 0.40f, up * 0.8f);
        if (K.jaw >= 0 && (cry > 0 || d->move == RAPTOR_LEAP || d->act == RAPTOR_CHARGE)) rig_turn(&p, K.jaw, 0, -26.0f * (cry > 0.55f ? cry : d->move == RAPTOR_LEAP ? 1.0f : 0.45f));
        for (int i = 0; i < 3; i++) rig_turn(&p, K.tail[i], -d->lean * 0.42f + sway * (0.5f + 0.5f * (float)i), 0);
    }
    ink.yaw = d->yaw; ink.hurt = d->hurt_ms && now - d->hurt_ms < 90u ? 0.45f : 0.0f; ink.dim = dead ? 0.78f : 1.0f; ink.glow = dead ? -1 : K.eye;
    if (far_m < 260.0f) { ink.line_m = 0.0065f + 0.00022f * far_m; if (ink.line_m > 0.05f) ink.line_m = 0.05f; }
    float sink = dead ? (float)(int)(now - d->dead_ms) * 0.001f - 13.3f : 0.0f;
    glPushMatrix(); glTranslatef(d->x, d->y - (sink > 0 ? sink * 1.1f : 0.0f), d->z); glRotatef(d->yaw, 0, 1, 0);
    glTranslatef(0, 0.55f * S, 0); glRotatef(-d->pitch, 1, 0, 0); glRotatef(-d->lean, 0, 0, 1); glTranslatef(0, -0.55f * S, 0); glScalef(S, S, S);
    rig_draw(&M, &p, &ink);
    glPopMatrix();
}

void bigo_raptors_draw(const BigoRun *r, unsigned now_ms) {
    int any = 0; for (int k = 0; k < BIGO_RAPTORS_MAX; k++) any |= r->raptors.one[k].state;
    if (!any || !bigo_raptors_ready()) return;
    rig_begin();
    for (int k = 0; k < BIGO_RAPTORS_MAX; k++) {
        const BigoRaptor *d = &r->raptors.one[k]; if (!d->state) continue;
        float eye[16], far_m; glPushMatrix(); glTranslatef(d->x, d->y + 3.0f, d->z); glGetFloatv(GL_MODELVIEW_MATRIX, eye); glPopMatrix();
        far_m = sqrtf(eye[12] * eye[12] + eye[13] * eye[13] + eye[14] * eye[14]); if (far_m > 460.0f || eye[14] > 10.0f) continue;
        one(d, far_m, now_ms);
    }
    rig_end();
}

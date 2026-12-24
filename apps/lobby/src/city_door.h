/* city_door.h -- the back door with ARCHIVIST on it, in the yard behind a row of shops (STORY's missions: packages/simulation/bigo_job.h;
 * the founder's BIG_O/docs/OPENING_SCENE.md: "Stenciled. ARCHIVIST.", "No face. Just the hand."). Drawing only; the wall it is in is
 * bigo_lots.c's. Included by city_tall.h, which calls these between its own boxes and its own letters. */
#ifndef CITY_DOOR_H
#define CITY_DOOR_H

int job_open_ms(void);

static void door_box(const BigoFrame *f, float u, float v, float y, float w, float h, float d, float r, float g, float b, int lit) {
    float x, z; bigo_frame_at(f, u, v, &x, &z);
    prop_box(x, f->oy + y, z, f->face & 1 ? d : w, h, f->face & 1 ? w : d, 0, 1, r, g, b, lit);
}
/* 0 shut .. 1 as far as it goes */
static float door_ajar(const BigoJob *j, unsigned now_ms) {
    unsigned ms = now_ms - j->open_ms, all = (unsigned)job_open_ms();
    if (!j->open_ms || ms >= all) return 0.0f;
    float a = (float)ms / 700.0f, b = (float)(all - ms) / 900.0f; a = a < b ? a : b; if (a > 1.0f) a = 1.0f;
    return a * a * (3.0f - 2.0f * a);
}
static void city_door_boxes(float night, unsigned now_ms) {
    const BigoJob *j = &g_bigo.story.job; const BigoFrame *f = &j->door; float u = j->door_u, v = j->door_v;
    if (!g_bigo.story.on || !j->placed || lot_far(f, u, v) > 420.0f) return;
    static const float black[3] = { 0.015f, 0.015f, 0.02f };
    float open = door_ajar(j, now_ms), hum = ((now_ms / 90u) * 2654435761u >> 28) < 2u && night > 0.3f ? 0.55f : 1.0f, lamp = 0.45f + 0.55f * night;
    door_box(f, u, v + 0.35f, 10.2f, 9.8f, 1.6f, 0.9f, 0.46f, 0.45f, 0.43f, 1);                                      /* the lintel and the posts: concrete */
    for (int s = -1; s <= 1; s += 2) door_box(f, u + (float)s * 4.25f, v + 0.35f, 4.7f, 1.3f, 9.6f, 0.9f, 0.50f, 0.49f, 0.46f, 1);
    door_box(f, u, v + 1.1f, 0.12f, 9.8f, 0.5f, 2.4f, 0.40f, 0.39f, 0.37f, 1);                                       /* a step */
    lot_rect_back(f, v + 0.10f, u - 3.7f, u + 3.7f, 0.2f, 9.5f, black, 0);
    if (open > 0.0f) {      /* a corridor, and somebody has left a light on at the end of it */
        static const float far_[3] = { 0.10f, 0.075f, 0.05f }, end[3] = { 0.42f, 0.28f, 0.13f }, floor_[3] = { 0.055f, 0.045f, 0.04f };
        lot_rect_back(f, v + 0.12f, u + 0.5f, u + 3.2f, 2.0f, 7.6f, far_, 0); lot_rect_back(f, v + 0.14f, u + 1.35f, u + 2.35f, 3.1f, 6.1f, end, 0); lot_rect_back(f, v + 0.13f, u + 0.1f, u + 3.6f, 0.2f, 2.0f, floor_, 0);
    }
    /* two leaves of steel. One of them slides back into the wall */
    for (int s = 0; s < 2; s++) {
        float w = 3.6f * (s ? 1.0f - open : 1.0f), mid = s ? u + 3.65f - w * 0.5f : u - 1.82f;
        if (w < 0.12f) continue;
        door_box(f, mid, v + 0.32f, 4.85f, w, 9.2f, 0.26f, 0.22f, 0.28f, 0.29f, 1);
        if (w > 1.0f) for (int k = 0; k < 3; k++) door_box(f, mid, v + 0.48f, 1.3f + 3.4f * (float)k, w - 0.5f, 0.22f, 0.12f, 0.16f, 0.21f, 0.22f, 1);
        if (w > 1.0f) door_box(f, mid + (s ? -1.0f : 1.0f) * (w * 0.5f - 0.5f), v + 0.62f, 4.5f, 0.22f, 1.3f, 0.36f, 0.62f, 0.60f, 0.55f, 1);
    }
    /* the lamp over it: it hums, and does not always */
    door_box(f, u, v + 0.9f, 12.0f, 1.7f, 0.5f, 1.8f, 0.14f, 0.15f, 0.16f, 1);
    door_box(f, u, v + 0.95f, 11.65f, 1.2f, 0.25f, 1.2f, 1.0f * lamp * hum, 0.72f * lamp * hum, 0.34f * lamp * hum, 0);
    /* a glove, and what it came for */
    if (j->open_ms && j->end == BIGO_JOB_PAID) {
        float ms = (float)(now_ms - j->open_ms), out = ms < 700.0f ? 0.0f : ms < 1300.0f ? (ms - 700.0f) / 600.0f : ms < 2300.0f ? 1.0f : ms < 3000.0f ? (3000.0f - ms) / 700.0f : 0.0f;
        if (out > 0.0f) {
            float at = v - 2.2f + 3.4f * out;
            door_box(f, u + 1.2f, at - 1.6f, 4.6f, 0.66f, 0.66f, 3.0f, 0.34f, 0.35f, 0.40f, 1); door_box(f, u + 1.2f, at + 0.2f, 4.6f, 0.74f, 0.52f, 0.9f, 0.36f, 0.22f, 0.13f, 1);
            for (int k = 0; k < 4; k++) door_box(f, u + 0.94f + 0.18f * (float)k, at + 0.85f, 4.52f, 0.14f, 0.18f, 0.6f, 0.32f, 0.19f, 0.11f, 1);
            if (ms > 1500.0f) { door_box(f, u + 1.2f, at + 0.5f, 3.4f, 2.1f, 1.5f, 0.6f, 0.07f, 0.07f, 0.085f, 1); door_box(f, u + 1.2f, at + 0.82f, 3.45f, 2.14f, 0.08f, 0.04f, 0.42f, 0.42f, 0.45f, 1); door_box(f, u + 1.2f, at + 0.5f, 4.25f, 0.8f, 0.16f, 0.16f, 0.45f, 0.45f, 0.47f, 1); }
        }
    }
}
static void city_door_name(float night, unsigned now_ms) {
    const BigoJob *j = &g_bigo.story.job; const BigoFrame *f = &j->door; const char *s = "ARCHIVIST"; float x, z, size = 0.105f, w = 9.0f * 6.0f * size - size, dim = 1.0f - 0.45f * night;
    if (!g_bigo.story.on || !j->placed || lot_far(f, j->door_u, j->door_v) > 260.0f || door_ajar(j, now_ms) > 0.0f) return;
    bigo_frame_at(f, j->door_u, j->door_v + 0.60f, &x, &z);
    glPushMatrix(); glTranslatef(x, f->oy + 7.4f, z); glRotatef(bigo_frame_out(f) + 180.0f, 0, 1, 0);
    glLineWidth(3.0f); glColor3f(0.92f * dim, 0.90f * dim, 0.82f * dim); draw_string(s, -w * 0.5f, 0, size);
    glPopMatrix();
}
#endif

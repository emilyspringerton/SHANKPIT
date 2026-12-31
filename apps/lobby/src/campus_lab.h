/* campus_lab.h -- the lab under the university (packages/simulation/bigo_lab.h) on the screen: what its plans have not got. The doors that are shut and the plate
 * by each, the cameras and what they see, the passes, the box. By campus_draw.h; where things are is PARENA's (lab_rules.prn). */
#ifndef CAMPUS_LAB_H
#define CAMPUS_LAB_H
int lab_doors(void); int lab_door(int, int); int lab_passes(void); int lab_cameras(void); int lab_camera(int, int); int lab_camera_deg(int, int); int lab_camera_reach(void);
static const float LAB_INK[4][3] = { { 0.40f, 0.95f, 0.60f }, { 0.35f, 0.75f, 1.0f }, { 1.0f, 0.36f, 0.30f }, { 0.80f, 0.55f, 1.0f } };      /* pass 1, 2, 3, and Hana's violet for the box */
static void lab_cell(int s, int i, int j, float *u, float *v, float *y) { const CampusHouse *h = bigo_campus_house(CAMPUS_HELIX); *u = h->u0 + ((float)i + 0.5f) * CAMPUS_CELL; *v = h->v0 + ((float)j + 0.5f) * CAMPUS_CELL; *y = CAMPUS_STOREY * (float)s; }
static int lab_near(const CampusEye *e, int s) { return e->in == CAMPUS_HELIX && abs(s - e->storey) <= 1; }
/* boxes, in the city's own places */
static void lab_alive(const CampusEye *e, float s) {
    const BigoRun *r = &g_bigo; float u, v, y;
    if (e->in != CAMPUS_HELIX) return;
    for (int k = 0; k < lab_doors() && k < CAMPUS_SEALS; k++) {
        int st = lab_door(k, 0), axis = lab_door(k, 3), n = lab_door(k, 4) - 1; if (st != e->storey) continue; lab_cell(st, lab_door(k, 1), lab_door(k, 2), &u, &v, &y); if (axis) v += 2.0f; else u += 2.0f;
        float open = r->campus.seal[k], wide = 4.0f * (1.0f - open) + 0.05f; const float *ink = LAB_INK[n]; int may = (int)(r->lab.passes >> n & 1u) || open > 0.5f;
        #define PART(AL, UP, AC, L_, H_, T_, R_, G_, B_, LIT_) do { if (axis) cd_box(e, u + (AC), y + (UP), v + (AL), T_, H_, L_, R_, G_, B_, LIT_); else cd_box(e, u + (AL), y + (UP), v + (AC), L_, H_, T_, R_, G_, B_, LIT_); } while (0)
        for (int side = -1; side <= 1; side += 2) {      /* two leaves of steel, a band in the colour of its pass across them */
            float mid = (float)side * (4.0f - wide * 0.5f); if (wide > 0.1f) { PART(mid, 4.5f, 0, wide, 9.0f, 0.34f, 0.46f, 0.49f, 0.53f, 1); PART(mid, 5.4f, 0, wide, 0.7f, 0.40f, ink[0] * 0.8f, ink[1] * 0.8f, ink[2] * 0.8f, 1); PART(mid, 1.0f, 0, wide, 0.9f, 0.40f, 0.86f, 0.66f, 0.10f, 1); }
            PART((float)side * 4.55f, 5.6f, 0, 0.3f, 1.3f, 1.5f, 0.10f, 0.10f, 0.11f, 1); PART((float)side * 4.55f, 5.8f, 0, 0.34f, 0.35f, 1.6f, may ? 0.3f : 1.0f, may ? 1.0f : 0.25f, may ? 0.45f : 0.2f, 0);      /* the reader */
        }
        PART(0, 9.7f, 0, 8.0f, 0.35f, 1.5f, ink[0], ink[1], ink[2], 0);
        #undef PART
    }
    for (int k = 0; k < lab_cameras() && k < LAB_CAMERAS_MAX; k++) if (lab_camera(k, 0) == e->storey) {
        lab_cell(e->storey, lab_camera(k, 1), lab_camera(k, 2), &u, &v, &y); float a = r->lab.cam[k] * 0.0174533f, on = r->lab.cam_on[k] ? 1.0f : 0.0f; y += 10.2f; cd_box(e, u, y + 1.6f, v, 0.3f, 2.4f, 0.3f, 0.2f, 0.2f, 0.22f, 1);
        for (int b = 0; b < 4; b++) cd_box(e, u + sinf(a) * (-0.7f + 0.5f * (float)b), y - 0.08f * (float)b, v + cosf(a) * (-0.7f + 0.5f * (float)b), 0.72f, 0.62f, 0.72f, 0.86f, 0.87f, 0.88f, 1);
        cd_box(e, u + sinf(a) * 1.15f, y - 0.3f, v + cosf(a) * 1.15f, 0.42f, 0.36f, 0.42f, 1.0f, on > 0 || fmodf(s, 1.4f) < 0.7f ? 0.12f : 0.02f, 0.08f, 0);
    }
    for (int n = 1; n <= lab_passes() + 1; n++) {      /* a card on a lanyard; a small box that is not as cold as she says */
        bigo_lab_spot(n, &u, &v, &y); if (!lab_near(e, (int)floorf(y / CAMPUS_STOREY)) || fabsf(e->y - y) > 9.0f) continue; const float *ink = LAB_INK[n - 1]; float beat = 0.5f + 0.5f * sinf(s * 3.0f);
        if (n <= lab_passes()) { if (r->lab.passes >> (n - 1) & 1u) continue; cd_box(e, u, y + 0.06f, v, 0.95f, 0.07f, 0.62f, 0.95f, 0.95f, 0.93f, 1); cd_box(e, u, y + 0.11f, v - 0.18f, 0.95f, 0.05f, 0.2f, ink[0], ink[1], ink[2], 0); cd_box(e, u + 0.75f, y + 0.05f, v + 0.1f, 0.6f, 0.04f, 0.06f, ink[0] * 0.6f, ink[1] * 0.6f, ink[2] * 0.6f, 1); cd_box(e, u, y + 1.5f + 0.2f * beat, v, 0.16f, 0.5f, 0.16f, ink[0], ink[1], ink[2], 0); continue; }
        cd_box(e, u, y - 1.6f, v, 2.3f, 3.0f, 2.3f, 0.10f, 0.10f, 0.12f, 1); cd_box(e, u, y - 0.06f, v, 2.5f, 0.12f, 2.5f, 0.70f, 0.72f, 0.75f, 1);
        if (!bigo_lab_box_there(r)) continue;
        cd_box(e, u, y + 0.62f, v, 1.5f, 1.1f, 1.1f, 0.80f, 0.82f, 0.86f, 1); cd_box(e, u, y + 0.62f, v, 1.56f, 0.10f + 0.05f * beat, 1.16f, ink[0], ink[1], ink[2], 0); cd_box(e, u, y + 1.3f, v, 0.6f, 0.14f, 0.2f, 0.12f, 0.12f, 0.14f, 1);
    }
}
/* what each camera sees, as far as it does: with the things you see through */
static void lab_soft(const CampusEye *e) {
    if (e->in != CAMPUS_HELIX || e->storey > -2) return; const BigoRun *r = &g_bigo; float u, v, y; glDisable(GL_TEXTURE_2D);
    for (int k = 0; k < lab_cameras() && k < LAB_CAMERAS_MAX; k++) if (lab_camera(k, 0) == e->storey) {
        lab_cell(e->storey, lab_camera(k, 1), lab_camera(k, 2), &u, &v, &y); float on = r->lab.cam_on[k] ? 1.0f : 0.0f, top = y + 9.8f; float pu = 0, pv = 0;
        glBegin(GL_TRIANGLES);
        for (int w = 0; w <= 12; w++) {
            float a = (r->lab.cam[k] - 24.0f + 4.0f * (float)w) * 0.0174533f, far_ = 2.0f, most = (float)lab_camera_reach(); while (far_ < most && bigo_campus_looks(u, v, u + sinf(a) * (far_ + 1.5f), v + cosf(a) * (far_ + 1.5f), y) && !bigo_campus_hides(u, v, u + sinf(a) * (far_ + 1.5f), v + cosf(a) * (far_ + 1.5f), y, 0)) far_ += 1.5f;
            float qu = u + sinf(a) * far_, qv = v + cosf(a) * far_;
            if (w) { glColor4f(1.0f, on > 0 ? 0.10f : 0.42f, 0.12f, on > 0 ? 0.34f : 0.20f); glVertex3f(u, y + 0.12f, v); glColor4f(1.0f, on > 0 ? 0.10f : 0.42f, 0.12f, on > 0 ? 0.22f : 0.07f); glVertex3f(pu, y + 0.12f, pv); glVertex3f(qu, y + 0.12f, qv); }
            if (w == 1 || w == 12) { glColor4f(1.0f, 0.4f, 0.15f, 0.10f + 0.1f * on); glVertex3f(u, top, v); glColor4f(1.0f, 0.4f, 0.15f, 0.0f); glVertex3f(w == 1 ? pu : qu, y + 0.12f, w == 1 ? pv : qv); glVertex3f(u + sinf(a) * 0.4f, top, v + cosf(a) * 0.4f); }
            pu = qu; pv = qv;
        }
        glEnd();
    }
    glColor4f(1, 1, 1, 1);
}
#endif

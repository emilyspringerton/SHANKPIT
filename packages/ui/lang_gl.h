/* packages/ui/lang_gl.h -- the letters of a sheet (lang.h) as quads off one texture. For draw_string() alone (main.c). */
#ifndef SHANKPIT_LANG_GL_H
#define SHANKPIT_LANG_GL_H
#include "lang.h"
#include <SDL2/SDL_opengl.h>
#include <stdlib.h>
#ifndef GL_CLAMP_TO_EDGE
#define GL_CLAMP_TO_EDGE 0x812F
#endif

typedef struct { const LangGlyph *g; float x; } LangSpot;

static void lang_gl_texture(int sheet) {
    static GLuint tex[LANG_SHEETS];
    if (tex[sheet]) { glBindTexture(GL_TEXTURE_2D, tex[sheet]); return; }
    int w = LANG_ATLAS_W, h = LANG_ATLAS_H, fine = sheet_texels(sheet) == 1;
    unsigned char *a = malloc((size_t)(w * h));
    glGenTextures(1, &tex[sheet]);
    glBindTexture(GL_TEXTURE_2D, tex[sheet]);
    if (!a) return;
    lang_atlas(sheet, a);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, fine ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    for (int level = 0; ; level++) {
        glTexImage2D(GL_TEXTURE_2D, level, GL_ALPHA, w, h, 0, GL_ALPHA, GL_UNSIGNED_BYTE, a);
        if (!fine || (w == 1 && h == 1)) break;
        int nw = w > 1 ? w / 2 : 1, nh = h > 1 ? h / 2 : 1;     /* halved in place: what is read is never behind what is written */
        for (int y = 0; y < nh; y++)
            for (int x = 0; x < nw; x++) {
                int x0 = x * w / nw, y0 = y * h / nh, x1 = w > 1 ? x0 + 1 : x0, y1 = h > 1 ? y0 + 1 : y0;
                a[y * nw + x] = (unsigned char)((a[y0 * w + x0] + a[y0 * w + x1] + a[y1 * w + x0] + a[y1 * w + x1] + 2) / 4);
            }
        w = nw; h = nh;
    }
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    free(a);
}

/* n letters of the sheet in use, in the colour now set, on the line draw_string() hangs from y */
static void lang_gl_draw(const LangSpot *spot, int n, float y, float size) {
    int sheet = lang_letters_sheet();
    GLint was, env;
    if (sheet < 0 || n <= 0) return;
    float px = lang_pixel(size), tx = 1.0f / (float)sheet_texels(sheet);
    float base = y - 2.5f * size - (float)sheet_middle(sheet) * 0.1f * px;      /* the middles together: a capital's is 2.5 cells down */
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &was);
    glPushAttrib(GL_ENABLE_BIT | GL_COLOR_BUFFER_BIT);
    lang_gl_texture(sheet);
    glGetTexEnviv(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, &env);
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
    glEnable(GL_TEXTURE_2D); glDisable(GL_CULL_FACE); glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glBegin(GL_QUADS);
    for (int i = 0; i < n; i++) {
        const LangGlyph *g = spot[i].g;
        float e = 0.5f * tx;                                                     /* half a texel of the gap, for a soft edge */
        float x0 = spot[i].x + ((float)g->left - e) * px, x1 = x0 + ((float)g->w + 2.0f * e) * px;
        float y1 = base + ((float)g->top + e) * px, y0 = y1 - ((float)g->h + 2.0f * e) * px;
        float u0 = ((float)g->ax - 0.5f) / LANG_ATLAS_W, u1 = ((float)g->ax + (float)g->w / tx + 0.5f) / LANG_ATLAS_W;
        float v0 = ((float)g->ay - 0.5f) / LANG_ATLAS_H, v1 = ((float)g->ay + (float)g->h / tx + 0.5f) / LANG_ATLAS_H;
        glTexCoord2f(u0, v1); glVertex2f(x0, y0); glTexCoord2f(u1, v1); glVertex2f(x1, y0);
        glTexCoord2f(u1, v0); glVertex2f(x1, y1); glTexCoord2f(u0, v0); glVertex2f(x0, y1);
    }
    glEnd();
    glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, env);
    glPopAttrib();
    glBindTexture(GL_TEXTURE_2D, (GLuint)was);
}
#endif

/* gl_keep.h -- buffers on the card, for what is too much to send every frame (campus_draw.h, fleet_draw.h). SHANKPIT_CAMPUS_ARRAYS=1 does without. */
#ifndef GL_KEEP_H
#define GL_KEEP_H
/* Kept on the card where it can keep them (OpenGL 1.5, and gl4es): a quarter of a million triangles are not to be sent every frame. Without, they are plain arrays */
#ifndef APIENTRY
#define APIENTRY
#endif
typedef void (APIENTRY *CdGen)(GLsizei, GLuint *); typedef void (APIENTRY *CdBind)(GLenum, GLuint); typedef void (APIENTRY *CdData)(GLenum, ptrdiff_t, const void *, GLenum); typedef void (APIENTRY *CdDel)(GLsizei, const GLuint *);
static CdGen cd_gen; static CdBind cd_bind; static CdData cd_data; static CdDel cd_del; static int g_cd_buffers = -1;
static int cd_buffers(void) {
    if (g_cd_buffers < 0) {
        cd_gen = (CdGen)(void *)SDL_GL_GetProcAddress("glGenBuffers"); cd_bind = (CdBind)(void *)SDL_GL_GetProcAddress("glBindBuffer"); cd_data = (CdData)(void *)SDL_GL_GetProcAddress("glBufferData"); cd_del = (CdDel)(void *)SDL_GL_GetProcAddress("glDeleteBuffers");
        const char *v = (const char *)glGetString(GL_VERSION); int major = 0, minor = 0; if (v) sscanf(v, "%d.%d", &major, &minor); g_cd_buffers = cd_gen && cd_bind && cd_data && cd_del && major * 10 + minor >= 15 && !getenv("SHANKPIT_CAMPUS_ARRAYS");
    }
    return g_cd_buffers;
}
#endif

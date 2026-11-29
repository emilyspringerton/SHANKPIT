/* android_platform.c -- see android_platform.h. No Java: the APK's assets are read through SDL's RWops
 * (which is how SDL itself reads them from the AssetManager) and copied to a real directory, because the
 * lobby opens its data with plain fopen() and relative paths ("assets/...", "levels/...", "var/...").
 *
 * asset_manifest.txt (written by the Gradle build): line 1 is a build stamp, every other line a relative path.
 * The copy is skipped when the stamp already on disk matches, so a normal launch is one small file read. */
#include "android_platform.h"
#include <dlfcn.h>
#include <android/log.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/stat.h>

extern void initialize_gl4es(void);   /* gl4es: call once, after the GLES context is current */

static void mkdirs(char *path) {
    for (char *p = path + 1; *p; p++) {
        if (*p == '/') { *p = 0; mkdir(path, 0755); *p = '/'; }
    }
}

static int copy_asset(const char *rel, const char *dest_root) {
    SDL_RWops *in = SDL_RWFromFile(rel, "rb");
    if (!in) return 0;
    char dest[1024];
    snprintf(dest, sizeof dest, "%s/%s", dest_root, rel);
    mkdirs(dest);
    FILE *out = fopen(dest, "wb");
    if (!out) { SDL_RWclose(in); return 0; }
    char buf[65536]; size_t n;
    while ((n = SDL_RWread(in, buf, 1, sizeof buf)) > 0) fwrite(buf, 1, n, out);
    fclose(out); SDL_RWclose(in);
    return 1;
}

void android_platform_pre_init(void) {
    /* The internal storage path needs SDL's JNI bridge, which is up by the time SDL_main runs. */
    const char *root = SDL_AndroidGetInternalStoragePath();
    if (!root) { SDL_Log("shankpit: no internal storage path (%s)", SDL_GetError()); return; }
    char data[1024], stamp_path[1100];
    snprintf(data, sizeof data, "%s/data", root);
    snprintf(stamp_path, sizeof stamp_path, "%s/.assets_stamp", data);
    mkdir(data, 0755);

    size_t mlen = 0;
    char *manifest = (char *)SDL_LoadFile("asset_manifest.txt", &mlen);
    if (!manifest) { SDL_Log("shankpit: asset_manifest.txt missing from the APK -- running without bundled data"); }
    else {
        char stamp[256] = {0}, have[256] = {0};
        char *save = NULL, *line = strtok_r(manifest, "\n", &save);
        if (line) { snprintf(stamp, sizeof stamp, "%s", line); }
        FILE *sf = fopen(stamp_path, "rb");
        if (sf) { if (fgets(have, sizeof have, sf)) { have[strcspn(have, "\r\n")] = 0; } fclose(sf); }
        stamp[strcspn(stamp, "\r\n")] = 0;
        if (strcmp(stamp, have) != 0) {
            int ok = 0, bad = 0;
            while ((line = strtok_r(NULL, "\n", &save))) {
                line[strcspn(line, "\r")] = 0;
                if (!*line) continue;
                if (copy_asset(line, data)) ok++; else bad++;
            }
            SDL_Log("shankpit: unpacked %d data files (%d failed) into %s", ok, bad, data);
            if (bad == 0) { sf = fopen(stamp_path, "wb"); if (sf) { fputs(stamp, sf); fclose(sf); } }
        }
        SDL_free(manifest);
    }
    if (chdir(data) != 0) SDL_Log("shankpit: chdir(%s) failed: %s", data, strerror(errno));
    mkdir("var", 0755);
    mkdir("var/maps", 0755);
}

void android_platform_pre_window(void) {
    /* gl4es translates the lobby's fixed-function GL 1.x/2.x calls to GLES2, so the context SDL makes must be ES2. */
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    SDL_SetHint(SDL_HINT_ORIENTATIONS, "LandscapeLeft LandscapeRight");
    SDL_SetHint(SDL_HINT_ANDROID_TRAP_BACK_BUTTON, "1");   /* Back is the game's (touch_back_action), never "quit" */
    SDL_SetHint(SDL_HINT_TOUCH_MOUSE_EVENTS, "1");   /* taps click in menus; android_touch.c takes over in a game */
    setenv("LIBGL_ES", "2", 1);
    setenv("LIBGL_LOGSHADERERROR", "1", 1); /* a failing shader prints its source + error: reaches IDUNA via the crash report */
}

static SDL_Window *g_gl_win;
static SDL_GLContext g_gl_ctx;

/* Diagnostics straight against the real driver (dlopen, never linked: libGL here is gl4es and must keep the gl* names).
 * Why: the first device report showed gl4es failing to build even its trivial colour shaders with an EMPTY driver log,
 * which is what glCreateShader returning 0 (no current context) looks like. This logs the truth, and heals a lost context. */
void android_gl_frame(void) {
    static int n;
    static void *es, *egl;
    if (!es) { es = dlopen("libGLESv2.so", RTLD_NOW); egl = dlopen("libEGL.so", RTLD_NOW); }
    void *(*egl_cur)(void) = egl ? (void *(*)(void))dlsym(egl, "eglGetCurrentContext") : 0;
    if (egl_cur && !egl_cur() && g_gl_win && g_gl_ctx) { /* SDL still thinks it is current, so go through NULL to force a real eglMakeCurrent */
        __android_log_print(ANDROID_LOG_WARN, "SHANKPIT_OG", "[og-diag] frame %d: EGL has no current context, re-making current", n);
        SDL_GL_MakeCurrent(NULL, NULL);
        SDL_GL_MakeCurrent(g_gl_win, g_gl_ctx);
    }
    if (n < 4 || n % 900 == 0) {
        void *(*cur)(void) = egl ? (void *(*)(void))dlsym(egl, "eglGetCurrentContext") : 0;
        const unsigned char *(*gs)(unsigned) = es ? (const unsigned char *(*)(unsigned))dlsym(es, "glGetString") : 0;
        unsigned (*cs)(unsigned) = es ? (unsigned (*)(unsigned))dlsym(es, "glCreateShader") : 0;
        void (*ds)(unsigned) = es ? (void (*)(unsigned))dlsym(es, "glDeleteShader") : 0;
        unsigned (*ge)(void) = es ? (unsigned (*)(void))dlsym(es, "glGetError") : 0;
        unsigned sh = cs ? cs(0x8B31) : 0xdead; unsigned er = ge ? ge() : 0xdead;
        __android_log_print(ANDROID_LOG_INFO, "SHANKPIT_OG", "[og-diag] frame %d sdlctx=%p eglctx=%p ver=%s createShader=%u glerr=0x%x",
            n, (void *)SDL_GL_GetCurrentContext(), cur ? cur() : (void *)0, gs ? (const char *)gs(0x1F02) : "?", sh, er);
        if (sh && sh != 0xdead && ds) ds(sh);
    }
    n++;
}

void android_platform_post_context(SDL_Window *w, int *win_w, int *win_h) {
    g_gl_win = w; g_gl_ctx = SDL_GL_GetCurrentContext();
    initialize_gl4es();
    /* ROOT CAUSE of the device black screen (gl4es glx/hardext.c:538): its hardware-extension probe makes a private EGL context
     * current and then calls eglMakeCurrent(NO_CONTEXT), unbinding OURS. Every later glCreateShader returned 0, so even the flat
     * colour shaders "failed". SDL still believes its context is current, so go through NULL to force a real re-bind. */
    SDL_GL_MakeCurrent(NULL, NULL);
    SDL_GL_MakeCurrent(w, g_gl_ctx);
    int dw = 0, dh = 0;
    SDL_GL_GetDrawableSize(w, &dw, &dh);
    if (dw > 0 && dh > 0) { *win_w = dw; *win_h = dh; }
    SDL_GL_SetSwapInterval(1);
}

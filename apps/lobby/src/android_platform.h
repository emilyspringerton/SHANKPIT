#ifndef SHANKPIT_ANDROID_PLATFORM_H
#define SHANKPIT_ANDROID_PLATFORM_H
/* android_platform.h -- everything the native Android build needs that a desktop build does not:
 * game data out of the APK and into a real directory, a GLES2 context for gl4es, and gl4es itself. */
#include <SDL2/SDL.h>
void android_platform_pre_init(void);                 /* before SDL_Init: assets -> internal storage, chdir there */
void android_platform_pre_window(void);               /* after SDL_Init, before SDL_CreateWindow: GLES2 context + hints */
void android_platform_post_context(SDL_Window *w, int *win_w, int *win_h); /* after SDL_GL_CreateContext */
void android_gl_frame(void);                          /* once per SDL_GL_SwapWindow: keep the GL context current, log GL health (first frames) */
#endif

/* android_glu.c -- the four GLU calls the lobby uses (gluPerspective, gluLookAt, gluOrtho2D, gluProject).
 * gl4es ships GLU declarations but no implementation, and the NDK has no GLU at all; these are the textbook
 * definitions (same maths as Mesa's libGLU) built on plain GL 1.x calls that gl4es provides. */
#include <SDL2/SDL_opengl.h>
#include <math.h>

void gluOrtho2D(GLdouble l, GLdouble r, GLdouble b, GLdouble t) { glOrtho(l, r, b, t, -1.0, 1.0); }

void gluPerspective(GLdouble fovy, GLdouble aspect, GLdouble zn, GLdouble zf) {
    GLdouble ymax = zn * tan(fovy * 3.14159265358979323846 / 360.0), xmax = ymax * aspect;
    glFrustum(-xmax, xmax, -ymax, ymax, zn, zf);
}

void gluLookAt(GLdouble ex, GLdouble ey, GLdouble ez, GLdouble cx, GLdouble cy, GLdouble cz,
               GLdouble ux, GLdouble uy, GLdouble uz) {
    GLdouble f[3] = { cx - ex, cy - ey, cz - ez }, u[3] = { ux, uy, uz }, s[3];
    GLdouble fl = sqrt(f[0]*f[0] + f[1]*f[1] + f[2]*f[2]);
    if (fl == 0.0) return;
    for (int i = 0; i < 3; i++) f[i] /= fl;
    s[0] = f[1]*u[2] - f[2]*u[1]; s[1] = f[2]*u[0] - f[0]*u[2]; s[2] = f[0]*u[1] - f[1]*u[0];
    GLdouble sl = sqrt(s[0]*s[0] + s[1]*s[1] + s[2]*s[2]);
    if (sl == 0.0) return;
    for (int i = 0; i < 3; i++) s[i] /= sl;
    u[0] = s[1]*f[2] - s[2]*f[1]; u[1] = s[2]*f[0] - s[0]*f[2]; u[2] = s[0]*f[1] - s[1]*f[0];
    GLdouble m[16] = { s[0], u[0], -f[0], 0,  s[1], u[1], -f[1], 0,  s[2], u[2], -f[2], 0,  0, 0, 0, 1 };
    glMultMatrixd(m);
    glTranslated(-ex, -ey, -ez);
}

int gluProject(GLdouble ox, GLdouble oy, GLdouble oz, const GLdouble *model, const GLdouble *proj,
               const GLint *view, GLdouble *wx, GLdouble *wy, GLdouble *wz) {
    GLdouble in[4] = { ox, oy, oz, 1.0 }, t[4], o[4];
    for (int r = 0; r < 4; r++) t[r] = model[r]*in[0] + model[4+r]*in[1] + model[8+r]*in[2] + model[12+r]*in[3];
    for (int r = 0; r < 4; r++) o[r] = proj[r]*t[0] + proj[4+r]*t[1] + proj[8+r]*t[2] + proj[12+r]*t[3];
    if (o[3] == 0.0) return GL_FALSE;
    for (int i = 0; i < 3; i++) o[i] = o[i] / o[3] * 0.5 + 0.5;
    *wx = view[0] + o[0] * view[2]; *wy = view[1] + o[1] * view[3]; *wz = o[2];
    return GL_TRUE;
}

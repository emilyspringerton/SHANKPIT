/* race_host.c -- the BEDROCK RACERS cabinet hosts a real race: a shank_server --race on loopback and a field of
 * shank_racebot processes, all separate processes speaking UDP. The client then joins it exactly as it would join a
 * race on the internet; nothing in-process plays the race for it ("server authoritative from the beginning"). The
 * children are tracked and stopped when the player leaves the race (or the lobby exits), so a cabinet press never
 * leaves a server running. Same spawn shape as packages/simulation/coop_host.c. */
#include "race_host.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <time.h>
#endif

#define RACE_HOST_MAX_CHILDREN 16

#ifdef _WIN32
static HANDLE g_children[RACE_HOST_MAX_CHILDREN];
#else
static pid_t g_children[RACE_HOST_MAX_CHILDREN];
#endif
static int g_child_count = 0;

static const char *const k_mode_flag[4] = { "circuit", "elimination", "timetrial", "practice" };

#ifdef _WIN32
static int spawn(const char *cmdline_in, char *err, int errsz) {
    char cmdline[1600];
    snprintf(cmdline, sizeof cmdline, "%s", cmdline_in);
    STARTUPINFOA si; PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof si); si.cb = sizeof si; ZeroMemory(&pi, sizeof pi);
    if (!CreateProcessA(NULL, cmdline, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) {
        snprintf(err, (size_t)errsz, "CreateProcess failed (error %lu)", GetLastError());
        return 0;
    }
    CloseHandle(pi.hThread);
    if (g_child_count < RACE_HOST_MAX_CHILDREN) g_children[g_child_count++] = pi.hProcess;
    else CloseHandle(pi.hProcess);
    return 1;
}
#else
static int spawn(char *const argv[], char *err, int errsz) {
    if (access(argv[0], X_OK) != 0) { snprintf(err, (size_t)errsz, "not found: %s", argv[0]); return 0; }
    pid_t pid = fork();
    if (pid == 0) {
        execv(argv[0], argv);
        _exit(127);
    }
    if (pid < 0) { snprintf(err, (size_t)errsz, "fork failed (errno %d)", errno); return 0; }
    if (g_child_count < RACE_HOST_MAX_CHILDREN) g_children[g_child_count++] = pid;
    return 1;
}
#endif

int race_host_start(const char *server_bin, const char *racebot_bin, int mode, int track, int bots, int port,
                    char *err, int errsz) {
    race_host_stop();
    if (mode < 0 || mode > 3) mode = 0;
    if (bots < 0) bots = 0;
    if (bots > RACE_HOST_MAX_CHILDREN - 1) bots = RACE_HOST_MAX_CHILDREN - 1;
    char port_s[16], track_s[16];
    snprintf(port_s, sizeof port_s, "%d", port);
    snprintf(track_s, sizeof track_s, "%d", track);
#ifdef _WIN32
    char cmd[1600];
    snprintf(cmd, sizeof cmd, "\"%s\" --race --race-mode %s --race-track %d --port %d --beacon-port 0",
             server_bin, k_mode_flag[mode], track, port);
    if (!spawn(cmd, err, errsz)) return 0;
    Sleep(400);
    for (int k = 0; k < bots; k++) {
        snprintf(cmd, sizeof cmd, "\"%s\" --port %d --slot %d --quiet", racebot_bin, port, k);
        if (!spawn(cmd, err, errsz)) { race_host_stop(); return 0; }
    }
#else
    char *sargv[] = { (char *)server_bin, "--race", "--race-mode", (char *)k_mode_flag[mode], "--race-track", track_s,
                      "--port", port_s, "--beacon-port", "0", NULL };
    if (!spawn(sargv, err, errsz)) return 0;
    /* give the server a moment to bind (and to fail loudly on a busy port) before the field connects */
    struct timespec ts = { 0, 400000000L };
    nanosleep(&ts, NULL);
    int status = 0;
    if (waitpid(g_children[0], &status, WNOHANG) == g_children[0]) {
        snprintf(err, (size_t)errsz, "race server exited on startup (port %d busy?)", port);
        g_child_count = 0;
        return 0;
    }
    for (int k = 0; k < bots; k++) {
        char slot_s[16];
        snprintf(slot_s, sizeof slot_s, "%d", k);
        char *bargv[] = { (char *)racebot_bin, "--port", port_s, "--slot", slot_s, "--quiet", NULL };
        if (!spawn(bargv, err, errsz)) { race_host_stop(); return 0; }
    }
#endif
    printf("[race_host] %s on track %d, %d bots, port %d\n", k_mode_flag[mode], track, bots, port);
    return 1;
}

int race_host_running(void) { return g_child_count > 0; }

void race_host_stop(void) {
    if (!g_child_count) return;
    /* bots first (each sends DISCONNECT on SIGTERM), then the server */
    for (int i = g_child_count - 1; i >= 0; i--) {
#ifdef _WIN32
        TerminateProcess(g_children[i], 0);
        CloseHandle(g_children[i]);
#else
        kill(g_children[i], SIGTERM);
#endif
    }
#ifndef _WIN32
    for (int i = 0; i < g_child_count; i++) {
        int st;
        for (int t = 0; t < 50; t++) {               /* up to half a second each, then make sure */
            if (waitpid(g_children[i], &st, WNOHANG) == g_children[i]) break;
            struct timespec ts = { 0, 10000000L };
            nanosleep(&ts, NULL);
            if (t == 49) { kill(g_children[i], SIGKILL); waitpid(g_children[i], &st, 0); }
        }
    }
#endif
    printf("[race_host] stopped %d process(es)\n", g_child_count);
    g_child_count = 0;
}

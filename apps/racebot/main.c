/* shank_racebot -- a BEDROCK RACERS bot: a real player, as a process.
 *
 * Founder real-time, 2026-12-19: "in terms of bots just like how shankpit queue works currently those are like real
 * players". This is that, for racing: it CONNECTs to a shank_server --race over UDP like any client, reads the
 * server's PACKET_RACE_STATE (where its car is, the lights, the track) and answers with ordinary UserCmds -- throttle
 * and brake on fwd, steering on str, the handbrake on JUMP. It gets no help from the server and the server gives it no
 * special treatment; how it drives is racebot_drive.h + PARENA racebot_rules.prn, the same code the headless race test
 * drives. One process per bot; scripts/race_bot_pool.sh starts a field of them, and the lobby's BEDROCK RACERS cabinet
 * starts them next to the local server it hosts.
 *
 *   shank_racebot [--host 127.0.0.1] [--port 6969] [--slot N] [--quiet]
 *     --slot picks the driver (skill varies by slot) */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <time.h>
#include <signal.h>
#ifdef _WIN32
#include <winsock2.h>
#include <ws2tcpip.h>
#else
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <netdb.h>
#include <unistd.h>
#include <fcntl.h>
#endif

#include "../../packages/common/protocol.h"
#include "../../packages/simulation/racebot_drive.h"

int rally_surface_grip_permille(int surface);   /* PARENA rally_rules.c */

static volatile int g_run = 1;
static void on_sig(int s) { (void)s; g_run = 0; }

static unsigned int now_ms(void) {
#ifdef _WIN32
    return (unsigned int)GetTickCount();
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (unsigned int)(ts.tv_sec * 1000u + ts.tv_nsec / 1000000u);
#endif
}
static void sleep_ms(int ms) {
#ifdef _WIN32
    Sleep(ms);
#else
    usleep((useconds_t)ms * 1000u);
#endif
}

int main(int argc, char **argv) {
    const char *host = "127.0.0.1";
    int port = 6969, slot = 0, quiet = 0;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--host") && i + 1 < argc) host = argv[++i];
        else if (!strcmp(argv[i], "--port") && i + 1 < argc) port = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--slot") && i + 1 < argc) slot = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--quiet")) quiet = 1;
    }
    signal(SIGINT, on_sig);
    signal(SIGTERM, on_sig);
#ifdef _WIN32
    WSADATA wsa; WSAStartup(MAKEWORD(2, 2), &wsa);
#endif
    int sock = (int)socket(AF_INET, SOCK_DGRAM, 0);
    if (sock < 0) { perror("socket"); return 1; }
#ifdef _WIN32
    u_long nb = 1; ioctlsocket(sock, FIONBIO, &nb);
#else
    fcntl(sock, F_SETFL, fcntl(sock, F_GETFL, 0) | O_NONBLOCK);
#endif
    struct sockaddr_in srv;
    memset(&srv, 0, sizeof srv);
    srv.sin_family = AF_INET;
    srv.sin_port = htons((unsigned short)port);
    struct hostent *he = gethostbyname(host);
    if (!he) { fprintf(stderr, "racebot: cannot resolve %s\n", host); return 1; }
    memcpy(&srv.sin_addr, he->h_addr_list[0], (size_t)he->h_length);

    int my_id = -1;
    unsigned int last_rx = 0, last_connect = 0, seq = 0, last_log = 0;
    NetRaceState rs;
    memset(&rs, 0, sizeof rs);
    int have_rs = 0;
    RaceTrack track;
    memset(&track, 0, sizeof track);
    int track_loaded = -1;
    RacebotState bot;
    racebot_reset(&bot, slot);
    if (!quiet) printf("[RACEBOT %d] -> %s:%d\n", slot, host, port);

    while (g_run) {
        unsigned int now = now_ms();
        /* (re)connect until welcomed, and again if the server goes quiet (a restart) */
        if ((my_id < 0 && now - last_connect > 1000) || (my_id >= 0 && last_rx && now - last_rx > 4000)) {
            unsigned char buf[sizeof(NetHeader) + 1];
            memset(buf, 0, sizeof buf);
            ((NetHeader *)buf)->type = PACKET_CONNECT;
            buf[sizeof(NetHeader)] = (unsigned char)MODE_RACE;
            sendto(sock, (const char *)buf, sizeof buf, 0, (struct sockaddr *)&srv, sizeof srv);
            last_connect = now;
            if (my_id >= 0 && !quiet) printf("[RACEBOT %d] server quiet: reconnecting\n", slot);
            my_id = -1; last_rx = 0; have_rs = 0; seq = 0;
            racebot_reset(&bot, slot);
        }
        char pkt[8192];
        for (;;) {
            struct sockaddr_in from; socklen_t fl = sizeof from;
            int n = (int)recvfrom(sock, pkt, sizeof pkt, 0, (struct sockaddr *)&from, &fl);
            if (n <= 0) break;
            if (n < (int)sizeof(NetHeader)) continue;
            NetHeader *h = (NetHeader *)pkt;
            last_rx = now;
            if (h->type == PACKET_WELCOME) {
                if (my_id != h->client_id && !quiet) printf("[RACEBOT %d] welcomed as client %d\n", slot, h->client_id);
                my_id = h->client_id;
            } else if (h->type == PACKET_RACE_STATE && n >= (int)sizeof(NetRaceState)) {
                memcpy(&rs, pkt, sizeof rs);
                have_rs = 1;
            }
        }
        if (my_id >= 0) {
            UserCmd cmd;
            memset(&cmd, 0, sizeof cmd);
            cmd.sequence = ++seq;
            cmd.timestamp = now;
            cmd.msec = 16;
            if (have_rs) {
                if (track_loaded != rs.track) {
                    race_track_load(&track, rs.track);
                    track_loaded = rs.track;
                    racebot_reset(&bot, slot);
                }
                for (int k = 0; k < rs.car_count; k++) {
                    const NetRaceCar *c = &rs.cars[k];
                    if (c->player_id != my_id || c->buggy_id == 255) continue;
                    int can_go = rs.phase == RACE_PHASE_RACING && c->status == RACE_CAR_RACING;
                    int grip = rally_surface_grip_permille(c->surface);
                    RacebotOut o = racebot_drive(&bot, &track, c->x, c->z, c->yaw, c->kmh_x10 * 0.1f, grip, can_go, now);
                    if (rs.phase == RACE_PHASE_LOBBY || rs.phase == RACE_PHASE_RESULTS) o.fwd = 0.0f;
                    cmd.fwd = o.fwd;
                    cmd.str = o.steer;
                    cmd.yaw = c->yaw;
                    if (o.handbrake) cmd.buttons |= BTN_JUMP;
                    if (!quiet && now - last_log > 5000 && rs.phase == RACE_PHASE_RACING) {
                        printf("[RACEBOT %d] P%d lap %d %.0f km/h gear %d target %.0f\n", slot, c->position, c->lap,
                               c->kmh_x10 * 0.1f, c->gear, bot.target_kmh);
                        last_log = now;
                    }
                }
            }
            unsigned char out[sizeof(NetHeader) + 1 + sizeof(UserCmd)];
            memset(out, 0, sizeof out);
            NetHeader *oh = (NetHeader *)out;
            oh->type = PACKET_USERCMD;
            oh->client_id = (unsigned char)my_id;
            oh->entity_count = 1;
            out[sizeof(NetHeader)] = 1;
            memcpy(out + sizeof(NetHeader) + 1, &cmd, sizeof cmd);
            sendto(sock, (const char *)out, sizeof out, 0, (struct sockaddr *)&srv, sizeof srv);
        }
        sleep_ms(16);
    }
    /* leave cleanly so the car comes off the grid at once */
    unsigned char bye[sizeof(NetHeader)];
    memset(bye, 0, sizeof bye);
    ((NetHeader *)bye)->type = PACKET_DISCONNECT;
    sendto(sock, (const char *)bye, sizeof bye, 0, (struct sockaddr *)&srv, sizeof srv);
    return 0;
}

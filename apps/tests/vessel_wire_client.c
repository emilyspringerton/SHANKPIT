/* vessel_wire_client.c -- the boats, through a real UDP socket against the real bin/shank_server (make test-vessel-wire).
 *
 * SP-ARCH-VES-001 build step 3: the server floats skiffs on Poo Poo Island's sea and sends them as the fourth section of
 * PACKET_SNAPSHOT. vessel_test.c pins the physics in one address space; this pins what only a wire can get wrong -- a
 * section the server never writes, a NetVessel the two sides size differently, rows for the wrong scene, a pool that is
 * not ticked. It:
 *   1. connects and is welcomed, and reads its own player row out of every snapshot;
 *   2. walks the real portal route and presses Use at each (PORTAL_TRAVEL on the server): a deathmatch join lands in
 *      the Stadium, whose centre portal leads to the garage, whose island portal leads to Poo Poo Island;
 *   3. once the snapshots say it is on the island (header scene 6), reads the vessel section and checks there are
 *      the moored skiffs, active, unmanned, in scene 6, floating at the waterline (|y| < 1.5 m), level-ish, at the
 *      moorings (within 10 m), with sane health -- and that they are being SIMULATED: the server's timestamp moves
 *      and the rows keep arriving, and the wave field moves a hull (y or pitch/roll change between snapshots);
 *   4. checks the garage's snapshots carried no vessel rows (the scene filter).
 * Exit 0 on success. Not a human playthrough; the real binary over the real wire.
 */
#include <arpa/inet.h>
#include <math.h>
#include <netinet/in.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <unistd.h>

#include "protocol.h"

/* The garage's island portal (packages/common/physics.h GARAGE_POO_POO_PORTAL_*). Copied, not included: physics.h
 * drags in the whole simulation, which a socket client should not link. If the portal moves, this test cannot find it
 * and fails loudly at "travelled to Poo Poo Island" -- it does not pass silently. */
#define GARAGE_POO_POO_PORTAL_X 52.0f
#define GARAGE_POO_POO_PORTAL_Z -24.0f
#define GARAGE_POO_POO_PORTAL_RADIUS 6.5f
#define STADIUM_PORTAL_X 0.0f          /* physics.h STADIUM_PORTAL_*: the Stadium's way back to the garage */
#define STADIUM_PORTAL_Z 0.0f
#define STADIUM_PORTAL_RADIUS 16.0f

#define DEADLINE_MS 40000
static int g_fail = 0;
#define CHECK(c, msg) do { if (!(c)) { printf("FAIL: %s\n", msg); g_fail++; } else printf("ok   %s\n", msg); } while (0)

static int send_to(int fd, const struct sockaddr_in *srv, const void *p, int n) {
    return sendto(fd, p, (size_t)n, 0, (const struct sockaddr *)srv, sizeof *srv) == n;
}
static int recv_from(int fd, unsigned char *buf, int cap, int timeout_ms) {
    struct timeval tv = {timeout_ms / 1000, (timeout_ms % 1000) * 1000};
    setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &tv, sizeof tv);
    return (int)recvfrom(fd, buf, (size_t)cap, 0, NULL, NULL);
}

static void send_cmd(int fd, const struct sockaddr_in *srv, int my_id, unsigned int seq, float fwd, float yaw, unsigned int buttons) {
    UserCmd cmd;
    memset(&cmd, 0, sizeof cmd);
    cmd.sequence = seq;
    cmd.msec = 16;
    cmd.fwd = fwd;
    cmd.yaw = yaw;
    cmd.buttons = buttons;
    cmd.weapon_idx = -1;
    unsigned char pkt[sizeof(NetHeader) + 1 + sizeof(UserCmd)];
    memset(pkt, 0, sizeof pkt);
    NetHeader *h = (NetHeader *)pkt;
    h->type = PACKET_USERCMD;
    h->client_id = (unsigned char)my_id;
    pkt[sizeof(NetHeader)] = 1;
    memcpy(pkt + sizeof(NetHeader) + 1, &cmd, sizeof cmd);
    send_to(fd, srv, pkt, (int)sizeof pkt);
}

int main(int argc, char **argv) {
    const char *host = argc > 1 ? argv[1] : "127.0.0.1";
    int port = argc > 2 ? atoi(argv[2]) : 6980;
    struct sockaddr_in srv;
    memset(&srv, 0, sizeof srv);
    srv.sin_family = AF_INET;
    srv.sin_port = htons((unsigned short)port);
    inet_pton(AF_INET, host, &srv.sin_addr);
    int fd = socket(AF_INET, SOCK_DGRAM, 0);

    unsigned char hello[sizeof(NetHeader) + 1];
    memset(hello, 0, sizeof hello);
    ((NetHeader *)hello)->type = PACKET_CONNECT;
    hello[sizeof(NetHeader)] = (unsigned char)MODE_DEATHMATCH;
    send_to(fd, &srv, hello, (int)sizeof hello);

    unsigned char buf[16384];
    int my_id = -1, garage_vessel_rows = 0, garage_snaps = 0, island_snaps = 0;
    float me_x = 0, me_z = 0;
    int have_me = 0, scene = -1, last_scene = -1;
    unsigned int seq = 1, first_ts = 0, last_ts = 0;
    NetVessel first[NET_VESSEL_MAX_ENTRIES], last[NET_VESSEL_MAX_ENTRIES];
    int first_n = -1, last_n = 0, moved = 0;

    for (int t = 0; t < DEADLINE_MS / 20; t++) {
        int n = recv_from(fd, buf, (int)sizeof buf, 20);
        if (n > 0) {
            NetHeader *h = (NetHeader *)buf;
            if (h->type == PACKET_WELCOME) {
                if (my_id < 0) printf("wire: welcomed as client %d\n", h->client_id);
                my_id = h->client_id;
            } else if (h->type == PACKET_SNAPSHOT && my_id > 0) {
                scene = h->scene_id;
                if (scene != last_scene) { printf("wire: snapshots for scene %d\n", scene); last_scene = scene; }
                int cur = (int)sizeof(NetHeader);
                int players = buf[cur++];
                for (int i = 0; i < players && cur + (int)sizeof(NetPlayer) <= n; i++) {
                    NetPlayer *np = (NetPlayer *)(buf + cur);
                    if (np->id == my_id) { me_x = np->x; me_z = np->z; have_me = 1; }
                    cur += (int)sizeof(NetPlayer);
                }
                if (cur >= n) continue;
                int helis = buf[cur++]; cur += helis * (int)sizeof(NetHelicopter);
                if (cur >= n) continue;
                int buggies = buf[cur++]; cur += buggies * (int)sizeof(NetBuggy);
                if (cur >= n) { printf("wire: snapshot ends after the buggies (no vessel section)\n"); continue; }
                int vessels = buf[cur++];
                if (cur + vessels * (int)sizeof(NetVessel) > n) { printf("wire: vessel section runs past the datagram\n"); g_fail++; break; }
                if (scene == SCENE_GARAGE_OSAKA) { garage_snaps++; garage_vessel_rows += vessels; }
                if (scene == SCENE_POO_POO_ISLAND) {
                    island_snaps++;
                    if (first_n < 0 && island_snaps > 5) {
                        first_n = vessels; first_ts = h->timestamp;
                        memcpy(first, buf + cur, (size_t)vessels * sizeof(NetVessel));
                    } else if (first_n >= 0) {
                        last_n = vessels; last_ts = h->timestamp;
                        memcpy(last, buf + cur, (size_t)vessels * sizeof(NetVessel));
                        for (int i = 0; i < vessels && i < first_n; i++)
                            if (last[i].y != first[i].y || last[i].pitch != first[i].pitch || last[i].roll != first[i].roll) moved = 1;
                    }
                    if (last_n > 0 && last_ts > first_ts && last_ts - first_ts > 3000) break;   /* three seconds of harbour */
                }
            }
        }
        /* walk to this scene's next portal on the route and tap Use there */
        if (my_id > 0 && have_me && (scene == SCENE_GARAGE_OSAKA || scene == SCENE_STADIUM) && (t % 2) == 0) {
            int garage = scene == SCENE_GARAGE_OSAKA;
            float px = garage ? GARAGE_POO_POO_PORTAL_X : STADIUM_PORTAL_X, pz = garage ? GARAGE_POO_POO_PORTAL_Z : STADIUM_PORTAL_Z;
            float pr = garage ? GARAGE_POO_POO_PORTAL_RADIUS : STADIUM_PORTAL_RADIUS;
            float dx = px - me_x, dz = pz - me_z;
            float d = sqrtf(dx * dx + dz * dz);
            float yaw = atan2f(-dx, -dz) * 57.29578f;         /* a usercmd yaw walks the player along (-sin yaw, -cos yaw): measured on the wire */
            int use = d < pr * 0.6f && (t / 2) % 4 == 0;     /* tap Use (the server acts on the press edge) */
            send_cmd(fd, &srv, my_id, seq++, d < pr * 0.4f ? 0.0f : 1.0f, yaw, use ? BTN_USE : 0);
            if (t % 100 == 0) printf("wire: scene %d at (%.1f, %.1f), %.1f m from its portal\n", scene, me_x, me_z, d);
        } else if (my_id > 0 && (t % 5) == 0) {
            send_cmd(fd, &srv, my_id, seq++, 0.0f, 0.0f, 0);   /* keep-alive */
        }
    }

    CHECK(my_id > 0, "welcomed");
    CHECK(garage_snaps > 0 && garage_vessel_rows == 0, "the garage (no sea) carries a vessel section with no rows");
    CHECK(island_snaps > 0, "travelled to Poo Poo Island through the garage portal");
    CHECK(first_n == 3, "the island's snapshot carries the three moored skiffs");
    int sane = first_n > 0;
    for (int i = 0; i < first_n && i < last_n; i++) {
        const NetVessel *v = &last[i];
        float x = v->x / 1000.0f, y = v->y / 1000.0f, z = v->z / 1000.0f;
        printf("wire: skiff id %d scene %d flags %d helm %d sea %d at (%.2f, %.3f, %.2f) yaw %.1f pitch %.2f roll %.2f hp %d\n",
               v->id, v->scene_id, v->flags, v->helm_player, v->sea, x, y, z, v->yaw / 100.0f, v->pitch / 100.0f, v->roll / 100.0f, v->health);
        sane &= v->scene_id == SCENE_POO_POO_ISLAND && (v->flags & VESSEL_FLAG_ACTIVE) && v->helm_player == -1 && v->sea >= 0;
        sane &= fabsf(y) < 1.5f && abs(v->pitch) < 1500 && abs(v->roll) < 1500 && v->health > 0;
        float mx = -735.0f - 14.0f * i, mz = -395.0f + 9.0f * i;   /* vessel-moored-x/z-mm (PARENA) */
        sane &= sqrtf((x - mx) * (x - mx) + (z - mz) * (z - mz)) < 10.0f;
    }
    CHECK(sane && last_n == first_n, "every skiff: island, unmanned, afloat at the waterline, level, at her mooring");
    CHECK(last_n > 0 && last_ts > first_ts && last_ts - first_ts >= 3000, "three seconds of snapshots on the island");
    CHECK(moved, "the sea moves them (y, pitch or roll changed between snapshots): the server is ticking the pool");
    close(fd);
    printf(g_fail ? "vessel wire: %d FAILED\n" : "vessel wire: ok\n", g_fail);
    return g_fail ? 1 : 0;
}

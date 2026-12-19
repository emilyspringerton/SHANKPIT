/* race_host.h -- the BEDROCK RACERS cabinet's local race: shank_server --race + N shank_racebot processes on loopback
 * (race_host.c). The lobby joins it over UDP like any server. */
#ifndef SHANKPIT_RACE_HOST_H
#define SHANKPIT_RACE_HOST_H

/* start a race server on `port` (mode RACE_MODE_*, track race_tracks id) and `bots` bot processes against it.
   1 = running; 0 with the reason in err. Any race already hosted is stopped first. */
int race_host_start(const char *server_bin, const char *racebot_bin, int mode, int track, int bots, int port,
                    char *err, int errsz);
int race_host_running(void);
/* stop everything this host started (bots, then the server) */
void race_host_stop(void);

#endif

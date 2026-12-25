/* game_clock.h -- the time in the game. It is SDL's, but it stands still while the in-game menu holds a local run (main.c's game_hold), so
 * nothing in the run is any later for it: every timer in there is a time to come on this clock. Include after SDL; SDL_GetTicks() is then
 * this one, and (SDL_GetTicks)() the real one. A game on a server is never held. */
#ifndef SHANKPIT_GAME_CLOCK_H
#define SHANKPIT_GAME_CLOCK_H
Uint32 game_ticks(void);
#define SDL_GetTicks() game_ticks()
#endif

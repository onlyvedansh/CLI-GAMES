#ifndef GAME_BASE_H
#define GAME_BASE_H

#include "../curses_compat.h"
#include <time.h>

/* Maximum sizes for serialised state JSON */
#define GAME_STATE_SIZE 4096
#define PLAYER_NAME_LEN 64

/* Common game parameters shared by every game */
typedef struct {
    WINDOW     *win;            /* curses window (stdscr) */
    int         multiplayer;
    int         is_host;
    char        player_name[PLAYER_NAME_LEN];
    char        opponent_name[PLAYER_NAME_LEN];
    int         time_limit;     /* seconds; 0 = no limit */

    /* Runtime state */
    int         running;
    int         game_over;
    char        winner[PLAYER_NAME_LEN]; /* empty = no winner yet */
    time_t      start_time;
} GameBase;

/* Initialise a GameBase struct and configure curses for gameplay. */
void game_base_init(GameBase *g, WINDOW *win,
                    int multiplayer, int is_host,
                    const char *player_name, const char *opponent_name,
                    int time_limit);

/* Restore curses settings on exit. */
void game_base_cleanup(GameBase *g);

/*
 * Read one key from curses (non-blocking).
 * Returns the key value, or ERR if no key available.
 */
int  game_base_handle_input(GameBase *g);

#endif /* GAME_BASE_H */

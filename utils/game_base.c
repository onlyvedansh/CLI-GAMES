#include "game_base.h"
#include <string.h>

void game_base_init(GameBase *g, WINDOW *win,
                    int multiplayer, int is_host,
                    const char *player_name, const char *opponent_name,
                    int time_limit)
{
    memset(g, 0, sizeof(*g));
    g->win        = win;
    g->multiplayer = multiplayer;
    g->is_host    = is_host;
    g->time_limit = time_limit;
    g->running    = 1;

    strncpy(g->player_name,   player_name,   PLAYER_NAME_LEN - 1);
    strncpy(g->opponent_name, opponent_name, PLAYER_NAME_LEN - 1);

    /* Configure curses for real-time gameplay */
    curs_set(0);               /* hide cursor */
    nodelay(win, TRUE);        /* non-blocking getch */
    wtimeout(win, 100);        /* 100 ms timeout */
    keypad(win, TRUE);         /* capture arrow keys */
}

void game_base_cleanup(GameBase *g)
{
    curs_set(1);
    nodelay(g->win, FALSE);
}

int game_base_handle_input(GameBase *g)
{
    return wgetch(g->win);
}

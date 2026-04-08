#ifndef PACMAN_GAME_H
#define PACMAN_GAME_H

#include "../utils/game_base.h"

#define PAC_MAX_DOTS   512
#define PAC_MAX_GHOSTS 4

typedef struct { int row; int col; char dir; } Ghost;

typedef struct {
    GameBase base;

    int game_height;
    int game_width;

    char maze[24][44];     /* fixed upper bounds */

    /* Player 1 */
    int player_row;
    int player_col;
    int score;

    /* Player 2 (multiplayer) */
    int player2_row;
    int player2_col;
    int score2;

    /* Dots */
    int dots[PAC_MAX_DOTS][2];
    int dot_count;
    int total_dots;

    /* Ghosts */
    Ghost ghosts[PAC_MAX_GHOSTS];
    int   ghost_count;
    int   ghost_move_counter;

    double speed;
    double last_update;
} PacManGame;

void pacman_init(PacManGame *g, WINDOW *win,
                 int multiplayer, int is_host,
                 const char *player_name, const char *opponent_name,
                 int time_limit);

void pacman_start(PacManGame *g);

void pacman_get_state(PacManGame *g, char *json_out);
void pacman_set_state(PacManGame *g, const char *json);

#endif /* PACMAN_GAME_H */

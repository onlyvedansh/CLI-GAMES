#ifndef SNAKE_GAME_H
#define SNAKE_GAME_H

#include "../utils/game_base.h"

#define SNAKE_MAX_LEN 256

typedef struct {
    GameBase base;

    int game_height;
    int game_width;

    /* Player 1 */
    int snake[SNAKE_MAX_LEN][2];  /* [i][0]=row, [i][1]=col */
    int snake_len;
    int direction;                /* KEY_UP / KEY_DOWN / KEY_LEFT / KEY_RIGHT */
    int score;

    /* Player 2 (multiplayer only) */
    int snake2[SNAKE_MAX_LEN][2];
    int snake2_len;
    int direction2;
    int score2;

    /* Food */
    int food[2];

    /* Timing */
    double speed;       /* seconds per frame */
    double last_update; /* time of last state update */
} SnakeGame;

void snake_init(SnakeGame *g, WINDOW *win,
                int multiplayer, int is_host,
                const char *player_name, const char *opponent_name,
                int time_limit);

void snake_start(SnakeGame *g);

/* Serialise current state into json_out (caller provides GAME_STATE_SIZE buf) */
void snake_get_state(SnakeGame *g, char *json_out);

/* Update local state from peer's JSON */
void snake_set_state(SnakeGame *g, const char *json);

#endif /* SNAKE_GAME_H */

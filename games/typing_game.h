#ifndef TYPING_GAME_H
#define TYPING_GAME_H

#include "../utils/game_base.h"

#define TYPING_MAX_WORDS   30
#define TYPING_WORD_LEN    32
#define TYPING_INPUT_LEN   64

typedef struct {
    GameBase base;

    /* Word list */
    char target[TYPING_MAX_WORDS][TYPING_WORD_LEN];
    int  word_count;

    /* Progress */
    int  current_word_index;
    char current_input[TYPING_INPUT_LEN];
    int  input_len;

    /* Stats */
    int    errors;
    int    wpm;
    double accuracy;
    time_t end_time;

    /* Scores */
    int    score;

    /* Multiplayer opponent stats */
    int    opponent_progress;   /* 0–100 % */
    int    opponent_wpm;
    double opponent_accuracy;

} TypingGame;

void typing_init(TypingGame *g, WINDOW *win,
                 int multiplayer, int is_host,
                 const char *player_name, const char *opponent_name,
                 int time_limit);

void typing_start(TypingGame *g);

void typing_get_state(TypingGame *g, char *json_out);
void typing_set_state(TypingGame *g, const char *json);

#endif /* TYPING_GAME_H */
